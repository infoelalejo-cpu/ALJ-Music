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
}

bool ALJProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

// Etapa 1: ganancia de entrada, canal de voz principal y bypass.
void ALJProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (getTotalNumInputChannels() == 1 && buffer.getNumChannels() > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);

    const bool active = value ("active") > 0.5f;
    const bool anySolo = value ("solo1") > 0.5f || value ("solo2") > 0.5f || value ("solo3") > 0.5f;
    const bool audible = value ("mute1") < 0.5f && (! anySolo || value ("solo1") > 0.5f);
    const float vol = audible ? juce::Decibels::decibelsToGain (value ("vol1"), -60.0f) : 0.0f;
    const float pan = value ("pan1") / 100.0f;

    inGain.setTargetValue (active ? juce::Decibels::decibelsToGain (value ("inGain")) : 1.0f);
    gainL.setTargetValue (active ? vol * juce::jmin (1.0f, 1.0f - pan) : 1.0f);
    gainR.setTargetValue (active ? vol * juce::jmin (1.0f, 1.0f + pan) : 1.0f);

    float inPk = 0.0f, outPk = 0.0f;
    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);
    for (int i = 0; i < n; ++i)
    {
        const float g = inGain.getNextValue();
        left[i] *= g;
        right[i] *= g;
        inPk = juce::jmax (inPk, std::abs (left[i]), std::abs (right[i]));
        left[i] *= gainL.getNextValue();
        right[i] *= gainR.getNextValue();
        outPk = juce::jmax (outPk, std::abs (left[i]), std::abs (right[i]));
    }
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
