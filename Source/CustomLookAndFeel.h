#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

namespace alj
{
    const juce::Colour black (0xff08090d), panel (0xff11131b), purple (0xffb829ff),
                       purpleHi (0xffd75cff), green (0xff39ff14), green2 (0xff00c853),
                       text (0xfff4f0ff), dim (0xffa8a0c0);
    void glow (juce::Graphics&, const juce::Path&, juce::Colour, float width);
}

class ALJLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ALJLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override  { return juce::Font (juce::FontOptions (18.0f)); }
};
