#pragma once
#include "PluginProcessor.h"
#include "CustomLookAndFeel.h"

class ALJEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ALJEditor (ALJProcessor&);
    ~ALJEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (alj::black); }
    void resized() override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;

    // Lienzo fijo de 1536x1024 (igual que la referencia); se escala completo.
    struct Canvas : juce::Component
    {
        std::function<void (juce::Graphics&)> draw;
        void paint (juce::Graphics& g) override { draw (g); }
    };

    void timerCallback() override;
    void paintCanvas (juce::Graphics&);
    juce::Slider& slider (const juce::String& id, juce::Rectangle<int>, juce::Slider::SliderStyle, const char* tip);
    void combo (juce::ComboBox&, const char* id, juce::Rectangle<int>, const char* tip);
    void toggle (juce::ToggleButton&, const juce::String& id, juce::Rectangle<int>, const char* tip);
    void pending (juce::Component&, juce::Rectangle<int>, const char* tip);
    void selectPan (int channel);

    ALJProcessor& proc;
    ALJLookAndFeel lnf;
    Canvas canvas;
    juce::TooltipWindow tooltips { this };

    juce::ComboBox source, key, scale, type, intervals, preset, userPreset;
    juce::TextButton detect { "Detectar" }, loadBtn { "Abrir" }, saveBtn { "Guardar" },
                     saveUser { "Guardar Preset" }, manage { "Gestionar Presets" };
    juce::ToggleButton keyTrack, power, mute[3], solo[3];
    juce::TextButton channel[3];
    juce::Slider pan;
    juce::OwnedArray<juce::Slider> sliders;

    // Los attachments van al final para destruirse antes que sus controles.
    juce::OwnedArray<APVTS::SliderAttachment> sliderAtts;
    juce::OwnedArray<APVTS::ComboBoxAttachment> comboAtts;
    juce::OwnedArray<APVTS::ButtonAttachment> buttonAtts;
    std::unique_ptr<APVTS::SliderAttachment> panAtt;

    std::array<float, 90> history {};
    float meter = 0.0f;
};
