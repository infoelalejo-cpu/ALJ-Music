#include "CustomLookAndFeel.h"
using namespace juce;

void alj::glow (Graphics& g, const Path& p, Colour c, float width)
{
    const float spread[] { 5.0f, 3.0f, 1.8f }, alpha[] { 0.07f, 0.14f, 0.28f };
    for (int i = 0; i < 3; ++i)
    {
        g.setColour (c.withAlpha (alpha[i]));
        g.strokePath (p, PathStrokeType (width * spread[i], PathStrokeType::curved, PathStrokeType::rounded));
    }
    g.setColour (c);
    g.strokePath (p, PathStrokeType (width, PathStrokeType::curved, PathStrokeType::rounded));
}

ALJLookAndFeel::ALJLookAndFeel()
{
    setColour (ComboBox::backgroundColourId, alj::panel);
    setColour (ComboBox::outlineColourId, alj::dim.withAlpha (0.45f));
    setColour (ComboBox::textColourId, alj::text);
    setColour (ComboBox::arrowColourId, alj::text);
    setColour (PopupMenu::backgroundColourId, alj::panel);
    setColour (PopupMenu::highlightedBackgroundColourId, alj::purple.withAlpha (0.5f));
    setColour (TextButton::buttonColourId, alj::panel);
    setColour (TextButton::buttonOnColourId, alj::purple.withAlpha (0.45f));
    setColour (TextButton::textColourOffId, alj::text);
    setColour (Slider::textBoxTextColourId, alj::text);
    setColour (Slider::textBoxBackgroundColourId, alj::black);
    setColour (Slider::textBoxOutlineColourId, alj::purple.withAlpha (0.25f));
}

void ALJLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                       float start, float end, Slider&)
{
    auto area = Rectangle<int> (x, y, w, h).toFloat();
    const float r = jmin (area.getWidth(), area.getHeight()) * 0.5f - 7.0f;
    const auto c = area.getCentre();
    const float angle = start + pos * (end - start);
    auto arc = [&] (float a, float b)
    { Path p; p.addCentredArc (c.x, c.y, r, r, 0.0f, a, b, true); return p; };

    alj::glow (g, arc (angle, end), alj::green2.withAlpha (0.6f), 3.5f);
    alj::glow (g, arc (start, angle), alj::purple, 4.5f);

    const float k = r * 0.76f;
    g.setGradientFill (ColourGradient (Colour (0xff3a3d4c), c.x - k, c.y - k, alj::black, c.x + k, c.y + k, false));
    g.fillEllipse (c.x - k, c.y - k, k * 2, k * 2);
    g.setColour (Colours::black);
    g.drawEllipse (c.x - k, c.y - k, k * 2, k * 2, 2.0f);
    g.setColour (alj::text);
    g.drawLine ({ c.getPointOnCircumference (k * 0.35f, angle), c.getPointOnCircumference (k * 0.85f, angle) }, 3.0f);
}

void ALJLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                       Slider::SliderStyle style, Slider& s)
{
    const bool vertical = style == Slider::LinearVertical;
    const auto colour = s.getComponentID() == "green" ? alj::green : alj::purple;
    const float cx = x + w * 0.5f, cy = y + h * 0.5f;
    Path track, fill;
    if (vertical)
    {
        track.startNewSubPath (cx, (float) y);  track.lineTo (cx, (float) (y + h));
        fill.startNewSubPath (cx, pos);         fill.lineTo (cx, (float) (y + h));
    }
    else
    {
        track.startNewSubPath ((float) x, cy);  track.lineTo ((float) (x + w), cy);
        fill.startNewSubPath ((float) x, cy);   fill.lineTo (pos, cy);
    }
    g.setColour (vertical ? alj::black : alj::green2);
    g.strokePath (track, PathStrokeType (7.0f));
    alj::glow (g, fill, colour, 5.0f);

    auto thumb = vertical ? Rectangle<float> (32, 22).withCentre ({ cx, pos })
                          : Rectangle<float> (22, 22).withCentre ({ pos, cy });
    g.setColour (Colour (0xff4a4560));
    g.fillRoundedRectangle (thumb, vertical ? 4.0f : 11.0f);
    g.setColour (alj::text);
    g.fillRect (thumb.reduced (4.0f, 9.0f));
}

void ALJLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    const bool on = b.getToggleState();
    const auto id = b.getComponentID();

    if (id == "switch")
    {
        g.setColour (on ? alj::green.withAlpha (0.85f) : Colour (0xff343747));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        const float d = r.getHeight() - 4.0f;
        g.setColour (alj::text);
        g.fillEllipse (on ? r.getRight() - d - 2.0f : r.getX() + 2.0f, r.getY() + 2.0f, d, d);
    }
    else if (id == "power")
    {
        const auto col = on ? alj::green : alj::dim;
        auto circle = r.withWidth (r.getHeight()).reduced (6.0f);
        Path ring;  ring.addEllipse (circle);
        alj::glow (g, ring, col, 4.0f);
        const auto c = circle.getCentre();
        Path icon;
        icon.addCentredArc (c.x, c.y, 15, 15, 0, 0.6f, MathConstants<float>::twoPi - 0.6f, true);
        icon.startNewSubPath (c.x, c.y - 20);  icon.lineTo (c.x, c.y - 2);
        alj::glow (g, icon, col, 3.5f);
        g.setColour (col);
        g.setFont (FontOptions (24.0f, Font::bold));
        g.drawText (on ? "ACTIVO" : "ACTIVAR", r.withTrimmedLeft (r.getHeight() + 8.0f), Justification::centredLeft);
    }
    else // M / S
    {
        const auto col = b.getButtonText() == "M" ? Colour (0xffff4d6d) : alj::green;
        g.setColour (on ? col : alj::black);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (over ? alj::text : alj::dim.withAlpha (0.5f));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        g.setColour (on ? alj::black : alj::text);
        g.setFont (FontOptions (13.0f, Font::bold));
        g.drawText (b.getButtonText(), r, Justification::centred);
    }
}
