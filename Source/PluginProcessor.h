#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

// Texto con acentos (UTF-8)
inline juce::String u (const char* s) { return juce::String::fromUTF8 (s); }

class ALJProcessor : public juce::AudioProcessor
{
public:
    ALJProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                   { return true; }
    const juce::String getName() const override       { return "ALJ Music Vocal Harmonizer"; }
    bool acceptsMidi() const override                 { return false; }
    bool producesMidi() const override                { return false; }
    double getTailLengthSeconds() const override      { return 0.0; }
    int getNumPrograms() override                     { return 1; }
    int getCurrentProgram() override                  { return 0; }
    void setCurrentProgram (int) override             {}
    const juce::String getProgramName (int) override  { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> inputPeak { 0.0f }, voicePeak { 0.0f };

private:
    float value (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    juce::SmoothedValue<float> inGain, gainL, gainR;
};
