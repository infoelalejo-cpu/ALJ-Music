#include "PluginProcessor.h"
#include "PluginEditor.h"

ALJProcessor::ALJProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ALJ", createLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout ALJProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout p;

    auto num = [&p] (const String& id, const String& name, float lo, float hi, float def, const String& unit)
    {
        auto text = [unit] (float v, int) { return (unit == " dB" ? String (v, 1) : String (roundToInt (v))) + unit; };
        p.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
               NormalisableRange<float> (lo, hi, 0.1f), def,
               AudioParameterFloatAttributes().withStringFromValueFunction (text)));
    };
    auto list = [&p] (const char* id, const String& name, StringArray items, int def)
    { p.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto flag = [&p] (const String& id, const String& name, bool def)
    { p.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };

    num ("inGain", "Input Gain", -24, 24, 0, " dB");
    list ("key", "Tonalidad", { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" }, 0);
    list ("scale", "Escala", { "Major","Minor","Harmonic Minor","Melodic Minor","Chromatic" }, 0);
    flag ("keyTrack", "Key Tracking", true);

    StringArray types;
    for (auto* t : { "Tercera superior", "Tercera inferior", "Quinta superior", "Quinta inferior",
                     "Sexta superior", "Octava superior", "Octava inferior", "Tercera + Quinta",
                     "Tercera + Sexta", "Quinta + Octava", "Automática inteligente" })
        types.add (u (t));
    list ("type", u ("Tipo de armonía"), types, 7);
    p.add (std::make_unique<AudioParameterInt> (ParameterID { "layers", 1 }, "Capas", 1, 4, 3));
    list ("intervals", "Intervalos", { u ("3ª / 5ª / 8ª"), u ("3ª / 5ª"), u ("3ª / 6ª"), u ("5ª / 8ª") }, 0);

    num ("intensity", "Intensidad", 0, 100, 85, "%");
    num ("mix", "Mezcla", 0, 100, 75, "%");
    num ("density", "Densidad", 0, 100, 70, "%");
    num ("offset", "Desfase", 0, 50, 20, " ms");
    num ("reverb", "Reverb", 0, 100, 40, "%");
    num ("delay", "Delay", 0, 100, 30, "%");
    num ("pitch", "Pitch Correction", 0, 100, 15, "%");
    num ("sat", "Saturation", 0, 100, 0, "%");
    num ("chorus", "Chorus", 0, 100, 0, "%");

    const float vols[] { 0.0f, -1.5f, -3.0f };
    const char* names[] { "Voz", u8"Armonias", "Coros" };
    for (int i = 0; i < 3; ++i)
    {
        const String n (i + 1), name (names[i]);
        num ("vol" + n, name + " volumen", -60, 6, vols[i], " dB");
        num ("pan" + n, name + " pan", -100, 100, 0, "");
        flag ("mute" + n, name + " mute", false);
        flag ("solo" + n, name + " solo", false);
    }
    flag ("active", "Activar", true);
    return p;
}

void ALJProcessor::prepareToPlay (double sampleRate, int)
{
    for (auto* s : { &inGain, &gainL, &gainR })
        s->reset (sampleRate, 0.02);
    detector.prepare (sampleRate);
    for (auto& v : voices) v = {};
    corrector = {};
    for (auto& e : echo) e.assign ((size_t) (sampleRate * 0.35), 0.0f);
    for (auto& c : chorusBuf) c.assign ((size_t) (sampleRate * 0.03), 0.0f);
    echoPos = chorusPos = 0;
    reverbFx.setSampleRate (sampleRate);
    reverbFx.reset();
}

bool ALJProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void ALJProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (getTotalNumInputChannels() == 1 && buffer.getNumChannels() > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);
    if (value ("active") < 0.5f) return;

    const float sr = (float) getSampleRate();
    const bool anySolo = value ("solo1") > 0.5f || value ("solo2") > 0.5f || value ("solo3") > 0.5f;
    float chL[3], chR[3];
    for (int c = 0; c < 3; ++c)
    {
        const juce::String k (c + 1);
        const bool on = apvts.getRawParameterValue ("mute" + k)->load() < 0.5f
                     && (! anySolo || apvts.getRawParameterValue ("solo" + k)->load() > 0.5f);
        const float v = on ? juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("vol" + k)->load(), -60.0f) : 0.0f;
        const float pan = apvts.getRawParameterValue ("pan" + k)->load() / 100.0f;
        chL[c] = v * juce::jmin (1.0f, 1.0f - pan);
        chR[c] = v * juce::jmin (1.0f, 1.0f + pan);
    }

    // Grados de la escala para cada tipo de armonía (2 = tercera, 4 = quinta...)
    const std::vector<int>* lists;
    static const std::vector<int> types[] { {2}, {-2}, {4}, {-4}, {5}, {7}, {-7}, {2,4}, {2,5}, {4,7} };
    static const std::vector<int> autos[] { {2,4,7}, {2,4}, {2,5}, {4,7} };
    const int type = (int) value ("type");
    lists = type < 10 ? &types[type] : &autos[(int) value ("intervals")];
    int steps[6], total = 0;
    for (int x : *lists) steps[total++] = x;
    for (int x : { 7, -7, -3, 9 })
        if (total < 4 && std::find (steps, steps + total, x) == steps + total) steps[total++] = x;

    const int layers = (int) value ("layers"), key = (int) value ("key"), scale = (int) value ("scale");
    const bool track = value ("keyTrack") > 0.5f;
    const float mix = value ("mix") / 100.0f, amount = value ("intensity") / 100.0f * mix * 1.2f;
    const float density = 0.4f + 0.6f * value ("density") / 100.0f;
    const float offset = value ("offset") * 0.001f * sr, window = 0.03f * sr;
    const float tune = value ("pitch") / 100.0f, sat = value ("sat") / 100.0f;
    const float cho = value ("chorus") / 100.0f, del = value ("delay") / 100.0f;

    inGain.setTargetValue (juce::Decibels::decibelsToGain (value ("inGain")));
    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);
    float inPk = 0, outPk = 0;

    for (int i = 0; i < n; ++i)
    {
        const float g = inGain.getNextValue();
        float l = left[i] * g, r = right[i] * g;
        const float mono = 0.5f * (l + r);
        inPk = juce::jmax (inPk, std::abs (mono));
        detector.push (mono);
        const bool voiced = detector.hz > 0;
        const float midi = voiced ? 69.0f + 12.0f * std::log2 (detector.hz / 440.0f) : 0.0f;

        if (i % 64 == 0 && voiced)
            for (int v = 0; v < 4; ++v)
            {
                int snapped = 0, target = 0;
                alj::harmonise (midi, key, scale, track, steps[v], snapped, target);
                ratios[v] = std::pow (2.0f, (float) (target - snapped) / 12.0f);
                fix = std::pow (2.0f, ((float) snapped - midi) * tune / 12.0f);
            }

        const float tuned = corrector.process (mono, voiced ? fix : 1.0f, window, 0);
        if (tune > 0) l = r = tuned;
        outPk = juce::jmax (outPk, std::abs (l * chL[0]));
        float outL = l * chL[0] * (1.0f - 0.4f * mix), outR = r * chR[0] * (1.0f - 0.4f * mix);

        for (int v = 0; v < 4; ++v)
        {
            const float want = (voiced && v < layers) ? amount * (v == 0 ? 1.0f : density) : 0.0f;
            level[v] += (want - level[v]) * 0.002f;
            const float y = voices[v].process (mono, ratios[v], window, offset * (float) (v + 1) * 0.5f) * level[v];
            const int c = v < 2 ? 1 : 2;
            const float spread = (v % 2 == 0) ? -0.5f : 0.5f;
            outL += y * chL[c] * (1.0f - spread);
            outR += y * chR[c] * (1.0f + spread);
        }

        float out[2] { outL, outR };
        lfo += 0.8f / sr;
        lfo -= std::floor (lfo);
        const int cs = (int) chorusBuf[0].size(), es = (int) echo[0].size();
        for (int ch = 0; ch < 2; ++ch)
        {
            float x = out[ch];
            x += (std::tanh (x * 4.0f) / 2.5f - x) * sat;
            chorusBuf[ch][(size_t) chorusPos] = x;
            const float d = sr * (0.015f + 0.005f * std::sin (6.2831853f * (lfo + 0.25f * ch)));
            x += chorusBuf[ch][(size_t) ((chorusPos - (int) d + cs) % cs)] * cho * 0.7f;
            const float e = echo[ch][(size_t) echoPos];
            echo[ch][(size_t) echoPos] = x * del + e * 0.35f;
            out[ch] = x + e * 0.6f;
        }
        chorusPos = (chorusPos + 1) % cs;
        echoPos = (echoPos + 1) % es;
        left[i] = out[0];
        right[i] = out[1];
    }

    juce::Reverb::Parameters rv;
    const float wet = value ("reverb") / 100.0f;
    rv.roomSize = 0.6f;
    rv.wetLevel = wet * 0.35f;
    rv.dryLevel = 0.5f;   // juce::Reverb duplica la señal seca (0.5 = unidad)
    reverbFx.setParameters (rv);
    reverbFx.processStereo (left, right, n);

    inputPeak = juce::jmax (inputPeak.load(), inPk);
    voicePeak = juce::jmax (voicePeak.load(), outPk);
}

void ALJProcessor::getStateInformation (juce::MemoryBlock& data)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, data);
}

void ALJProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* ALJProcessor::createEditor() { return new ALJEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ALJProcessor(); }
