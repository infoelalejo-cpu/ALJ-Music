#include "PluginEditor.h"
using namespace juce;
using R = Rectangle<int>;

ALJEditor::ALJEditor (ALJProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    canvas.draw = [this] (Graphics& g) { paintCanvas (g); };
    addAndMakeVisible (canvas);
    const auto rot = Slider::RotaryHorizontalVerticalDrag;

    // Panel A
    source.addItem ("Voz Principal", 1);
    source.setSelectedId (1);
    source.setBounds (44, 272, 267, 40);
    canvas.addAndMakeVisible (source);
    combo (key, "key", { 42, 505, 68, 42 }, "Tonalidad");
    combo (scale, "scale", { 114, 505, 102, 42 }, "Escala");
    pending (detect, { 222, 505, 100, 42 }, u8"Detección de tonalidad: llega en la Etapa 3");
    toggle (keyTrack, "keyTrack", { 254, 590, 58, 32 }, "Key Tracking");
    keyTrack.setComponentID ("switch");
    slider ("inGain", { 110, 618, 210, 30 }, Slider::LinearHorizontal, "Input Gain")
        .setTextBoxStyle (Slider::TextBoxRight, false, 66, 22);

    // Panel B
    preset.addItem ("Pop Urbano", 1);
    preset.setSelectedId (1);
    pending (preset, { 890, 215, 190, 40 }, u8"Banco de presets: llega en la Etapa 2");
    pending (loadBtn, { 1096, 215, 45, 40 }, "Cargar preset: Etapa 2");
    pending (saveBtn, { 1148, 215, 45, 40 }, "Guardar preset: Etapa 2");
    combo (type, "type", { 415, 325, 383, 80 }, u8"Tipo de armonía");
    slider ("layers", { 895, 308, 86, 90 }, rot, u8"Capas de armonía (1 a 4)")
        .setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
    combo (intervals, "intervals", { 1015, 398, 157, 40 }, "Intervalos");
    const char* big[] { "intensity", "mix", "density", "offset" };
    for (int i = 0; i < 4; ++i)
        slider (big[i], { 405 + i * 208, 500, 140, 140 }, rot, "Arrastra para ajustar");

    // Panel C
    for (int i = 0; i < 3; ++i)
    {
        const int x = 1226 + i * 96;
        const String n (i + 1);
        channel[i].setButtonText (i == 0 ? "Voz\nPrincipal" : i == 1 ? u (u8"Armonías") : String ("Coros\nExtra"));
        channel[i].setTooltip (u8"Elegir canal para el panorama");
        channel[i].setClickingTogglesState (true);
        channel[i].setRadioGroupId (1);
        channel[i].setBounds (x, 272, 82, 52);
        channel[i].onClick = [this, i] { selectPan (i); };
        canvas.addAndMakeVisible (channel[i]);
        toggle (mute[i], "mute" + n, { x + 12, 328, 28, 22 }, "Mute");
        toggle (solo[i], "solo" + n, { x + 44, 328, 28, 22 }, "Solo");
        mute[i].setButtonText ("M");
        solo[i].setButtonText ("S");
        auto& f = slider ("vol" + n, { x + 2, 352, 68, 212 }, Slider::LinearVertical, "Volumen del canal");
        if (i == 1) f.setComponentID ("green");
    }
    pan.setSliderStyle (Slider::LinearHorizontal);
    pan.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
    pan.setPopupDisplayEnabled (true, false, this);
    pan.setBounds (1248, 608, 232, 32);
    canvas.addAndMakeVisible (pan);
    channel[0].setToggleState (true, dontSendNotification);
    selectPan (0);

    // Panel D (5 efectos en el espacio de la referencia)
    const char* fx[] { "reverb", "delay", "pitch", "sat", "chorus" };
    for (int i = 0; i < 5; ++i)
        slider (fx[i], { 34 + i * 88, 752, 80, 105 }, rot, "Intensidad del efecto (audio en Etapa 4)");

    // Paneles F y G
    userPreset.setTextWhenNothingSelected ("Mis presets");
    pending (userPreset, { 1231, 733, 267, 38 }, "Presets de usuario: Etapa 2");
    pending (saveUser, { 1231, 782, 267, 36 }, "Etapa 2");
    manage.setBounds (1231, 828, 267, 36);
    manage.onClick = [this]
    {
        PopupMenu m;
        m.addItem (u (u8"Restaurar valores predeterminados"), [this]
        {
            for (auto* param : proc.getParameters())
                param->setValueNotifyingHost (param->getDefaultValue());
        });
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (manage));
    };
    canvas.addAndMakeVisible (manage);
    toggle (power, "active", { 30, 888, 270, 82 }, "Activar / bypass general");
    power.setComponentID ("power");

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (1.5);
    setResizeLimits (768, 512, 1536, 1024);
    setSize (1152, 768);
    startTimerHz (30);
}

ALJEditor::~ALJEditor() { setLookAndFeel (nullptr); }

Slider& ALJEditor::slider (const String& id, R bounds, Slider::SliderStyle style, const char* tip)
{
    auto* s = sliders.add (new Slider (style, Slider::TextBoxBelow));
    s->setTextBoxStyle (Slider::TextBoxBelow, false, 70, 24);
    s->setTooltip (u (tip));
    s->setBounds (bounds);
    canvas.addAndMakeVisible (s);
    sliderAtts.add (new APVTS::SliderAttachment (proc.apvts, id, *s));
    return *s;
}

void ALJEditor::combo (ComboBox& c, const char* id, R bounds, const char* tip)
{
    c.addItemList (proc.apvts.getParameter (id)->getAllValueStrings(), 1);
    c.setTooltip (u (tip));
    c.setBounds (bounds);
    canvas.addAndMakeVisible (c);
    comboAtts.add (new APVTS::ComboBoxAttachment (proc.apvts, id, c));
}

void ALJEditor::toggle (ToggleButton& b, const String& id, R bounds, const char* tip)
{
    b.setTooltip (u (tip));
    b.setBounds (bounds);
    canvas.addAndMakeVisible (b);
    buttonAtts.add (new APVTS::ButtonAttachment (proc.apvts, id, b));
}

// Controles de etapas posteriores: visibles pero deshabilitados.
void ALJEditor::pending (Component& c, R bounds, const char* tip)
{
    if (auto* t = dynamic_cast<SettableTooltipClient*> (&c)) t->setTooltip (u (tip));
    c.setBounds (bounds);
    c.setEnabled (false);
    canvas.addAndMakeVisible (c);
}

void ALJEditor::selectPan (int i)
{
    panAtt.reset();
    panAtt = std::make_unique<APVTS::SliderAttachment> (proc.apvts, "pan" + String (i + 1), pan);
}

void ALJEditor::resized()
{
    canvas.setTransform (AffineTransform::scale ((float) getWidth() / 1536.0f));
    canvas.setBounds (0, 0, 1536, 1024);
}

void ALJEditor::timerCallback()
{
    std::rotate (history.begin(), history.begin() + 1, history.end());
    history.back() = jmin (1.0f, proc.inputPeak.exchange (0.0f));
    meter = jmax (jmin (1.0f, proc.voicePeak.exchange (0.0f)), meter * 0.85f);
    canvas.repaint (34, 320, 290, 125);
    canvas.repaint (497, 718, 690, 160);
    canvas.repaint (1226, 352, 90, 180);
}

void ALJEditor::paintCanvas (Graphics& g)
{
    g.fillAll (alj::black);
    auto label = [&g] (const String& t, R r, float size, Colour c, Justification j = Justification::centred)
    {
        g.setColour (c);
        g.setFont (FontOptions (size, Font::bold));
        g.drawFittedText (t, r, j, 2);
    };
    auto box = [&g] (R r, Colour c, float width)
    {
        Path p;  p.addRoundedRectangle (r.toFloat(), 16.0f);
        g.setColour (alj::panel);  g.fillPath (p);
        alj::glow (g, p, c, width);
    };

    // Marco, líneas superiores y paneles
    box ({ 8, 8, 1520, 1008 }, alj::purple, 2.0f);
    for (int side = 0; side < 2; ++side)
    {
        Path l;
        l.startNewSubPath (20, 165);  l.lineTo (200, 150);  l.lineTo (330, 40);  l.lineTo (540, 14);
        if (side == 1) l.applyTransform (AffineTransform::scale (-1, 1).translated (1536, 0));
        alj::glow (g, l, side == 0 ? alj::purple : alj::green, 4.0f);
    }
    box ({ 14, 185, 330, 470 }, alj::green, 2.5f);
    box ({ 352, 198, 848, 462 }, alj::purple.withAlpha (0.7f), 1.5f);
    box ({ 1214, 182, 310, 486 }, alj::green, 2.5f);
    box ({ 14, 680, 466, 195 }, alj::purple, 1.5f);
    box ({ 498, 680, 692, 195 }, alj::purple, 1.5f);
    box ({ 1208, 682, 316, 193 }, alj::green2, 1.5f);

    // Logo
    Path crown;
    crown.startNewSubPath (533, 62);  crown.lineTo (522, 28);  crown.lineTo (550, 42);
    crown.lineTo (567, 12);  crown.lineTo (584, 42);  crown.lineTo (612, 28);  crown.lineTo (601, 62);
    crown.closeSubPath();
    g.setColour (alj::purple);  g.fillPath (crown);
    g.setFont (FontOptions (82.0f, Font::bold | Font::italic));
    g.setColour (alj::text);    g.drawText ("ALJ", 380, 55, 200, 82, Justification::centredRight);
    g.setColour (alj::green);   g.drawText ("MusiC", 595, 55, 260, 82, Justification::centredLeft);
    label ("V O C A L   H A R M O N I Z E R", { 380, 130, 500, 28 }, 24, alj::text);
    label (u (u8"H A R M O N Í A S   Q U E   E N A M O R A N"), { 380, 160, 480, 20 }, 15, alj::green);

    // Ecualizadores decorativos de la cabecera
    for (int i = 0; i < 24; ++i)
    {
        const float a = 12.0f + 80.0f * std::abs (std::sin (i * 0.7f)) * std::abs (std::sin (i * 0.13f + 0.5f));
        g.setColour (alj::purple);
        g.fillRoundedRectangle (40.0f + i * 5, 92 - a * 0.5f, 3.0f, a, 1.5f);
        g.setColour (i < 12 ? alj::purple : alj::green2);
        g.fillRect (870.0f + i * 13, 128 - a * 0.7f, 8.0f, a * 0.7f);
    }

    const auto head = Justification::centredLeft;
    label ("ENTRADA", { 60, 212, 200, 30 }, 24, alj::text, head);
    label ("TONALIDAD", { 45, 465, 200, 24 }, 18, alj::text, head);
    label ("KEY TRACKING", { 46, 592, 180, 28 }, 17, alj::text, head);
    label ("INPUT", { 38, 621, 70, 24 }, 14, alj::dim, head);
    label (u (u8"HARMONIZACIÓN"), { 380, 216, 280, 32 }, 25, alj::purpleHi, head);
    label ("Preset:", { 800, 220, 80, 30 }, 20, alj::text);
    label (u (u8"TIPO DE ARMONÍA"), { 415, 288, 383, 24 }, 18, alj::text);
    label (u (u8"CAPAS DE ARMONÍA"), { 870, 280, 240, 24 }, 18, alj::text);
    label ("INTERVALOS", { 880, 406, 130, 24 }, 16, alj::text);
    label (String ((int) proc.apvts.getRawParameterValue ("layers")->load()), { 1003, 328, 98, 50 }, 32, alj::green);
    const char* knobs[] { "INTENSIDAD", "MEZCLA", "DENSIDAD", "DESFASE" };
    for (int i = 0; i < 4; ++i)
        label (knobs[i], { 405 + i * 208, 470, 140, 24 }, 18, alj::text);
    label ("MEZCLA", { 1290, 214, 180, 30 }, 24, alj::text, head);
    label (u (u8"PANORAMA ESTÉREO"), { 1230, 582, 270, 22 }, 15, alj::text);
    label ("L", { 1228, 612, 20, 24 }, 15, alj::text);
    label ("R", { 1482, 612, 20, 24 }, 15, alj::text);
    label ("EFECTOS", { 68, 690, 200, 28 }, 20, alj::text, head);
    const char* fx[] { "REVERB", "DELAY", "PITCH CORR.", "SATURATION", "CHORUS" };
    for (int i = 0; i < 5; ++i)
        label (fx[i], { 30 + i * 88, 728, 88, 20 }, 12, alj::text);
    label (u (u8"VISTA DE ARMONÍAS"), { 530, 690, 300, 28 }, 19, alj::text, head);
    label ("PRESETS Y AJUSTES", { 1245, 694, 260, 28 }, 17, alj::text, head);

    // Forma de onda real de la entrada
    auto wave = [&g] (const std::array<float, 90>& h, float x, float y, float w, float height, Colour c)
    {
        g.setColour (c);
        const float step = w / (float) h.size();
        for (size_t i = 0; i < h.size(); ++i)
        {
            const float a = jmax (1.0f, h[i] * height);
            g.fillRect (x + step * (float) i, y - a * 0.5f, step * 0.7f, a);
        }
    };
    g.setColour (alj::black);
    g.fillRoundedRectangle (34, 320, 290, 125, 10);
    wave (history, 44, 382, 270, 110, alj::purple);

    // Vista de armonías: las voces generadas quedan en silencio hasta la Etapa 3
    g.setColour (alj::black);
    g.fillRoundedRectangle (510, 722, 668, 142, 10);
    const char* rows[] { u8"Principal", u8"Armonía +1", u8"Armonía +2", u8"Armonía -1" };
    const Colour cols[] { alj::purple, alj::green, Colour (0xff29d9ff), alj::purpleHi };
    const std::array<float, 90> silent {};
    for (int i = 0; i < 4; ++i)
    {
        label (u (rows[i]), { 520, 728 + i * 34, 120, 30 }, 16, cols[i], head);
        wave (i == 0 ? history : silent, 648, 743.0f + i * 34, 518, 30, cols[i]);
    }

    // Medidor de la voz principal
    g.setColour (alj::green);
    g.fillRect (1300.0f, 532.0f - meter * 170.0f, 5.0f, meter * 170.0f);

    // Pie y teclado
    label (u (u8"C R E A   •   A R M O N I Z A   •   P R O D U C E"), { 430, 900, 680, 30 }, 20, alj::text);
    g.setFont (FontOptions (36.0f, Font::italic));
    g.drawText ("ALJ Music", 1300, 915, 200, 50, Justification::centred);
    g.setColour (alj::text.withAlpha (0.85f));
    for (int i = 0; i < 42; ++i)
        g.fillRect (138 + i * 30, 960, 28, 50);
    g.setColour (alj::black);
    for (int i = 0; i < 41; ++i)
        if (i % 7 != 2 && i % 7 != 6)
            g.fillRect (157 + i * 30, 960, 19, 30);
}
