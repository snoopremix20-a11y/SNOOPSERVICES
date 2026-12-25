#include "PluginEditor.h"

namespace
{
const juce::Colour ink { 0xfff4f4f2 }, orange { 0xffff5a1f }, dark { 0xff19191a }, darker { 0xff111112 };
const juce::Colour red { orange }, blue { orange }, brown { orange }, grey { orange }, ochre { orange }, green { orange };
juce::Font bold (float size) { return juce::Font (juce::FontOptions (size, juce::Font::bold)); }
juce::String utf (const char* s) { return juce::String::fromUTF8 (s); }
}

// ============================ Estética ============================
MasterLook::MasterLook()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0b0b0c));
    setColour (juce::ComboBox::textColourId, orange);
    setColour (juce::ComboBox::arrowColourId, ink);
    setColour (juce::ComboBox::outlineColourId, ink.withAlpha (0.7f));
    setColour (juce::PopupMenu::backgroundColourId, darker);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, orange);
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff0b0b0c));
    setColour (juce::TextButton::textColourOffId, ink);
}

void MasterLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                   float startAngle, float endAngle, juce::Slider& s)
{
    const auto c = juce::Rectangle<int> (x, y, w, h).toFloat().getCentre();
    const float radius = (float) juce::jmin (w, h) * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const auto steps = juce::StringArray::fromTokens (s.getProperties()["labels"].toString(), "|", "");
    const bool numbered = radius >= 36.0f;
    const float body = numbered ? juce::jmin (radius * 0.62f, radius - 18.5f) : radius * 0.76f;

    auto tick = [&] (float prop, const juce::String& text, juce::Colour colour)
    {
        const float a = startAngle + prop * (endAngle - startAngle);
        g.setColour (ink);
        g.drawLine ({ c.getPointOnCircumference (body + 3.0f, a), c.getPointOnCircumference (body + 7.0f, a) }, 1.8f);
        if (text.isEmpty()) return;
        g.setColour (colour);
        g.setFont (bold (10.5f));
        const auto t = c.getPointOnCircumference (body + 13.0f, a);
        g.drawText (text, juce::Rectangle<float> (34.0f, 11.0f).withCentre (t), juce::Justification::centred, false);
    };

    if (! steps.isEmpty())
        for (int i = 0; i < steps.size(); ++i)
            tick ((float) i / (float) (steps.size() - 1), steps[i], ink);
    else
    {
        for (int i = 0; i <= 10; ++i) tick ((float) i / 10.0f, {}, ink);
        if (numbered)
        {
            const double lo = s.getMinimum(), hi = s.getMaximum();
            auto text = [] (double v) { return std::abs (v) >= 1000.0 ? juce::String (v / 1000.0, 0) + "k" : juce::String (juce::roundToInt (v)); };
            tick (0.0f, text (lo), ink);
            tick (1.0f, text (hi), ink);
            if (lo < 0.0 && hi > 0.0) tick ((float) s.valueToProportionOfLength (0.0), "0", orange);
        }
    }

    g.setColour (juce::Colours::black.withAlpha (0.65f));
    g.fillEllipse (c.x - body + 2.0f, c.y - body + 4.0f, body * 2.0f, body * 2.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a3c), c.x - body, c.y - body,
                                             juce::Colour (0xff09090a), c.x + body, c.y + body, false));
    g.fillEllipse (c.x - body, c.y - body, body * 2.0f, body * 2.0f);
    g.setColour (juce::Colour (0xff4a4a4d));
    g.drawEllipse (c.x - body, c.y - body, body * 2.0f, body * 2.0f, 1.0f);

    // Barra de agarre con la marca naranja
    juce::Path grip;
    grip.addRoundedRectangle (c.x - body * 0.24f, c.y - body * 0.96f, body * 0.48f, body * 1.92f, body * 0.1f);
    const auto turn = juce::AffineTransform::rotation (angle, c.x, c.y);
    g.setColour (juce::Colour (0xff1f1f21));
    g.fillPath (grip, turn);
    g.setColour (juce::Colour (0xff48484b));
    g.strokePath (grip, juce::PathStrokeType (1.0f), turn);
    g.setColour (orange);
    g.drawLine ({ c.getPointOnCircumference (body * 0.45f, angle), c.getPointOnCircumference (body * 0.93f, angle) },
                juce::jmax (2.5f, body * 0.09f));
}

void MasterLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    auto led = r.removeFromLeft (16.0f).withSizeKeepingCentre (12.0f, 12.0f);
    g.setColour (juce::Colours::black);
    g.fillEllipse (led);
    g.setColour (on ? juce::Colour (0xffcfe9ff) : juce::Colour (0xff33363a));
    g.fillEllipse (led.reduced (3.0f));
    r.removeFromLeft (3.0f);
    g.setColour (juce::Colour (down || highlighted ? 0xff2a2a2c : 0xff0b0b0c));
    g.fillRect (r);
    g.setColour (on ? ink : ink.withAlpha (0.35f));
    g.drawRect (r, 1.6f);
    g.setFont (bold (11.0f));
    g.drawFittedText (b.getButtonText(), r.toNearestInt(), juce::Justification::centred, 1);
}

// ============================ Controles ============================
Knob::Knob (MasterProcessor& p, const juce::String& id, const char* text, juce::Colour cap)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour (juce::Slider::rotarySliderFillColourId, cap);
    addAndMakeVisible (slider);
    for (auto* label : { &name, &readout })
    {
        label->setJustificationType (juce::Justification::centred);
        label->setColour (juce::Label::textColourId, ink);
        label->setBorderSize ({});
        label->setInterceptsMouseClicks (false, false);
        addAndMakeVisible (*label);
    }
    name.setText (utf (text), juce::dontSendNotification);
    name.setFont (bold (11.0f));
    readout.setFont (juce::Font (juce::FontOptions (11.0f)));
    slider.onValueChange = [this]
    {
        const double v = slider.getValue();
        readout.setText (juce::String (v, std::abs (v) >= 100.0 ? 0 : 1), juce::dontSendNotification);
    };
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.state, id, slider);
    if (auto* param = p.state.getParameter (id))
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    slider.onValueChange();
}

void Knob::resized()
{
    auto r = getLocalBounds();
    name.setBounds (r.removeFromTop (13));
    readout.setBounds (r.removeFromBottom (13));
    slider.setBounds (r);
}

Choice::Choice (MasterProcessor& p, const juce::String& id, const char* text)
{
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (p.state.getParameter (id)))
        box.addItemList (param->choices, 1);
    name.setText (utf (text), juce::dontSendNotification);
    name.setFont (bold (11.0f));
    name.setJustificationType (juce::Justification::centred);
    name.setColour (juce::Label::textColourId, ink);
    name.setBorderSize ({});
    addAndMakeVisible (name);
    addAndMakeVisible (box);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.state, id, box);
}

void Choice::resized()
{
    auto r = getLocalBounds();
    name.setBounds (r.removeFromTop (14));
    box.setBounds (r);
}

Toggle::Toggle (MasterProcessor& p, const juce::String& id, const char* text)
{
    button.setButtonText (utf (text));
    addAndMakeVisible (button);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.state, id, button);
}

void PhonesButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const bool on = getToggleState();
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (on ? orange : juce::Colour (down || highlighted ? 0xff2a2a2c : 0xff0b0b0c));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (ink.withAlpha (0.8f));
    g.drawRoundedRectangle (r, 4.0f, 1.4f);
    const auto c = r.getCentre();
    g.setColour (on ? juce::Colours::black : ink);
    juce::Path band;
    band.addCentredArc (c.x, c.y + 1.0f, 11.0f, 11.0f, 0.0f, -juce::MathConstants<float>::halfPi,
                        juce::MathConstants<float>::halfPi, true);
    g.strokePath (band, juce::PathStrokeType (2.4f));
    g.fillRoundedRectangle (c.x - 14.0f, c.y - 1.0f, 7.0f, 11.0f, 2.5f);
    g.fillRoundedRectangle (c.x + 7.0f, c.y - 1.0f, 7.0f, 11.0f, 2.5f);
}

// ============================ Panel ============================
Knob& MasterPanel::knob (const juce::String& id, const char* text, juce::Colour cap, juce::Rectangle<int> r)
{
    auto k = std::make_unique<Knob> (processor, id, text, cap);
    auto& ref = *k;
    ref.setBounds (r);
    addAndMakeVisible (ref);
    controls.push_back (std::move (k));
    return ref;
}
Choice& MasterPanel::choice (const juce::String& id, const char* text, juce::Rectangle<int> r)
{
    auto k = std::make_unique<Choice> (processor, id, text);
    auto& ref = *k;
    ref.setBounds (r);
    addAndMakeVisible (ref);
    controls.push_back (std::move (k));
    return ref;
}
Toggle& MasterPanel::toggle (const juce::String& id, const char* text, juce::Rectangle<int> r)
{
    auto k = std::make_unique<Toggle> (processor, id, text);
    auto& ref = *k;
    ref.setBounds (r);
    addAndMakeVisible (ref);
    controls.push_back (std::move (k));
    return ref;
}

MasterPanel::MasterPanel (MasterProcessor& p) : processor (p)
{
    setLookAndFeel (&look);
    // Textura de metal cepillado (se genera una sola vez)
    metal = juce::Image (juce::Image::RGB, width, height, true);
    {
        juce::Graphics mg (metal);
        mg.fillAll (dark);
        juce::Random random (7);
        for (int x = 0; x < width; ++x)
            for (int i = 0; i < 3; ++i)
            {
                mg.setColour ((random.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (random.nextFloat() * 0.07f));
                mg.fillRect (x, random.nextInt (height) - 100, 1, 80 + random.nextInt (400));
            }
    }
    setSize (width, height);
    presets.addItemList (MasterProcessor::presetNames(), 1);
    presets.setTextWhenNothingSelected ("PRESETS");
    presets.onChange = [this] { processor.applyPreset (presets.getSelectedId() - 1); };
    presets.setBounds (350, 9, 220, 26);
    addAndMakeVisible (presets);
    toggle ("bypass", "BYPASS TODO", { 988, 10, 122, 24 });

    // 1. Balance y medidores (x 0..300)
    toggle ("gain_on", "ON", { 240, 52, 52, 22 });
    knob ("gain", "GANANCIA dB", grey, { 30, 80, 130, 130 });
    knob ("balance", "BALANCE", grey, { 180, 100, 90, 96 });
    resetButton.setBounds (90, 340, 120, 22);
    resetButton.onClick = [this] { processor.resetLoudness = true; };
    addAndMakeVisible (resetButton);

    // 2. Saturador (x 300..600)
    toggle ("sat_on", "ON", { 540, 52, 52, 22 });
    choice ("sat_mode", "MODO", { 380, 82, 140, 40 });
    knob ("drive", "DRIVE", red, { 390, 136, 120, 126 });
    knob ("sat_mix", "MIX %", grey, { 340, 268, 90, 96 });
    knob ("sat_out", "COMPENSA dB", grey, { 470, 268, 90, 96 });

    // 3. EQ Mid/Side (x 600..1120)
    toggle ("ms_on", "ON", { 1058, 52, 52, 22 });
    const char* ids[] = { "low", "mud", "pres", "air" };
    const char* names[] = { "SUB / LOW 90", "MUD 300", "PRES 3.5k", "AIR 11k" };
    for (int b = 0; b < 4; ++b)
    {
        knob ("m_" + juce::String (ids[b]), names[b], blue, { 668 + b * 110, 82, 100, 106 });
        knob ("s_" + juce::String (ids[b]), names[b], ochre, { 668 + b * 110, 214, 100, 106 });
    }
    toggle ("side_lock", "PROTEGER GRAVES SIDE", { 760, 334, 200, 24 });

    // 4. Baxandall (x 0..300)
    toggle ("bax_on", "ON", { 240, 388, 52, 22 });
    auto stepped = [this] (const char* id, const char* name, const char* labels, juce::Rectangle<int> r)
    {
        auto& k = knob (id, name, orange, r);
        k.slider.getProperties().set ("labels", labels);
        k.readout.setVisible (false);
        k.resized();
    };
    knob ("bax_high", "HI SHELF dB", orange, { 6, 411, 142, 105 });
    stepped ("bax_hf", "HI kHz", "1.6|3.5|7.1|12|18", { 152, 411, 142, 102 });
    knob ("bax_low", "LOW SHELF dB", orange, { 6, 514, 142, 105 });
    stepped ("bax_lf", "LOW Hz", "40|74|131|230|361", { 152, 514, 142, 102 });
    stepped ("bax_lc", "LOW CUT Hz", "OUT|12|18|24|30|36|45|54", { 6, 617, 142, 102 });
    stepped ("bax_hc", "HI CUT kHz", "OUT|20|18|16|12.6|11|9|7.5", { 152, 617, 142, 102 });

    // 5. Estéreo (x 300..700)
    toggle ("width_on", "ON", { 640, 388, 52, 22 });
    knob ("width", "STEREO WIDTH %", orange, { 420, 538, 160, 134 });
    knob ("safe_freq", "SAFE BASS Hz", orange, { 588, 560, 100, 104 });
    toggle ("safe_bass", "SAFE BASS", { 312, 600, 104, 24 });

    // Auriculares: escuchar solo Mid o solo Side
    auto setListen = [this] (int mode)
    {
        processor.listen = processor.listen.load() == mode ? 0 : mode;
        hearMid.setToggleState (processor.listen.load() == 1, juce::dontSendNotification);
        hearSide.setToggleState (processor.listen.load() == 2, juce::dontSendNotification);
        repaint();
    };
    hearMid.onClick = [setListen] { setListen (1); };
    hearSide.onClick = [setListen] { setListen (2); };
    hearMid.setBounds (614, 146, 42, 36);
    hearSide.setBounds (614, 278, 42, 36);
    addAndMakeVisible (hearMid);
    addAndMakeVisible (hearSide);
    hearMid.setToggleState (processor.listen.load() == 1, juce::dontSendNotification);
    hearSide.setToggleState (processor.listen.load() == 2, juce::dontSendNotification);

    // 6. Clipper y salida (x 700..1120)
    toggle ("clip_on", "ON", { 978, 388, 52, 22 });
    knob ("cdrive", "DRIVE dB", red, { 790, 418, 140, 140 });
    knob ("ceiling", "CEILING dB", red, { 735, 570, 100, 104 });
    choice ("curve", "CURVA", { 860, 578, 120, 40 });
    choice ("os", "OVERSAMPLING", { 860, 630, 120, 40 });
    knob ("output", "SALIDA dB", grey, { 1028, 530, 86, 96 });
    startTimerHz (24);
}

MasterPanel::~MasterPanel()
{
    stopTimer();
    processor.listen = 0;   // al cerrar la ventana vuelve a sonar todo
    setLookAndFeel (nullptr);
}

void MasterPanel::timerCallback()
{
    repaint (0, 215, 300, 125);    // medidores
    repaint (300, 660, 400, 60);   // correlación
    repaint (330, 412, 340, 126);  // abanico de ancho
    repaint (700, 682, 420, 30);   // recorte
    processor.inputPeak = processor.inputPeak.load() * 0.85f;
    processor.outputPeak = processor.outputPeak.load() * 0.85f;
}

void MasterPanel::paint (juce::Graphics& g)
{
    g.drawImageAt (metal, 0, 0);
    g.setColour (darker.withAlpha (0.8f));
    g.fillRect (0, 0, width, 44);
    g.setColour (orange);
    g.setFont (bold (23.0f));
    g.drawText ("SNOOPSERVICES MASTER", 36, 8, 290, 28, juce::Justification::centredLeft);

    // Ranuras entre módulos
    g.setColour (juce::Colours::black);
    g.fillRect (0, 376, width, 4);
    g.fillRect (298, 44, 4, 676);
    g.fillRect (598, 44, 4, 332);
    g.fillRect (698, 380, 4, 340);
    g.setColour (ink.withAlpha (0.12f));
    g.fillRect (0, 380, width, 1);
    g.fillRect (302, 44, 1, 676);

    for (auto p : { juce::Point<float> (18.0f, 22.0f), juce::Point<float> (964.0f, 22.0f),
                    juce::Point<float> (1104.0f, 704.0f), juce::Point<float> (716.0f, 704.0f) })
    {
        g.setColour (juce::Colour (0xff3c3c3f));
        g.fillEllipse (juce::Rectangle<float> (18.0f, 18.0f).withCentre (p));
        juce::Path hex;
        hex.addPolygon (p, 6, 5.0f);
        g.setColour (juce::Colours::black);
        g.fillPath (hex);
    }

    g.setColour (ink);
    g.setFont (bold (13.0f));
    g.drawRect (12, 52, 110, 22, 2);
    g.drawText ("1  BALANCE", 12, 52, 110, 22, juce::Justification::centred);
    g.drawRect (312, 52, 130, 22, 2);
    g.drawText ("2  SATURADOR", 312, 52, 130, 22, juce::Justification::centred);
    g.drawRect (612, 52, 150, 22, 2);
    g.drawText ("3  EQ MID / SIDE", 612, 52, 150, 22, juce::Justification::centred);
    g.drawRect (12, 388, 126, 22, 2);
    g.drawText ("4  BAXANDALL", 12, 388, 126, 22, juce::Justification::centred);
    g.drawRect (312, 388, 176, 22, 2);
    g.drawText ("5  STEREO WIDTH", 312, 388, 176, 22, juce::Justification::centred);
    g.drawRect (712, 388, 110, 22, 2);
    g.drawText ("6  CLIPPER", 712, 388, 110, 22, juce::Justification::centred);
    g.drawText ("MID", 616, 124, 50, 20, juce::Justification::centredLeft);
    g.drawText ("SIDE", 616, 256, 50, 20, juce::Justification::centredLeft);
    g.setFont (bold (10.0f));
    g.setColour (ink.withAlpha (0.55f));
    g.drawText (utf ("corte máximo -3 dB"), 860, 54, 190, 18, juce::Justification::centredRight);

    // Picos de entrada y salida
    auto meter = [&g] (const char* label, float peak, int y)
    {
        const float db = drums::toDb (peak);
        g.setColour (ink);
        g.setFont (bold (11.0f));
        g.drawText (label, 12, y, 30, 12, juce::Justification::centredLeft);
        for (int i = 0; i < 24; ++i)
        {
            const float t = -46.0f + (float) i * 2.0f;
            const auto colour = i >= 23 ? juce::Colour (0xffff3b30) : (i >= 18 ? juce::Colour (0xffffc52e) : juce::Colour (0xff35d42a));
            g.setColour (db >= t ? colour : juce::Colour (0xff4a4c4e));
            g.fillRect (44 + i * 8, y, 6, 11);
        }
        g.setColour (ink);
        g.drawText (db < -90.0f ? juce::String ("-inf") : juce::String (db, 1), 240, y, 52, 12, juce::Justification::centredRight);
    };
    meter ("IN", processor.inputPeak.load(), 220);
    meter ("OUT", processor.outputPeak.load(), 240);

    const float values[] = { processor.momentary.load(), processor.shortTerm.load(), processor.integrated.load() };
    const char* labels[] = { "MOMENTARY", "SHORT", "INTEGRADO" };
    for (int i = 0; i < 3; ++i)
    {
        const juce::Rectangle<int> box (10 + i * 95, 264, 90, 64);
        g.setColour (juce::Colours::black);
        g.fillRoundedRectangle (box.toFloat(), 4.0f);
        g.setColour (orange);
        g.setFont (bold (21.0f));
        g.drawText (values[i] < -70.0f ? juce::String ("--") : juce::String (values[i], 1), box.withTrimmedBottom (20), juce::Justification::centred);
        g.setColour (ink.withAlpha (0.7f));
        g.setFont (bold (10.0f));
        g.drawText (juce::String (labels[i]) + " LUFS", box.withTrimmedTop (42), juce::Justification::centred);
    }

    // Abanico: muestra cuánto se abre la imagen (0 % = mono, 200 % = máximo)
    {
        const juce::Point<float> centre (500.0f, 532.0f);
        constexpr float radius = 112.0f, half = juce::MathConstants<float>::halfPi;
        const bool on = processor.value ("width_on") > 0.5f;
        const float spread = half * (on ? processor.value ("width") : 100.0f) / 200.0f;
        juce::Path back, fan;
        back.addPieSegment (juce::Rectangle<float> (radius * 2, radius * 2).withCentre (centre), -half, half, 0.0f);
        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.fillPath (back);
        fan.addPieSegment (juce::Rectangle<float> (radius * 2, radius * 2).withCentre (centre), -spread, spread, 0.0f);
        g.setColour (orange.withAlpha (on ? 0.55f : 0.2f));
        g.fillPath (fan);
        g.setColour (orange);
        g.strokePath (fan, juce::PathStrokeType (1.6f));
        g.setColour (ink.withAlpha (0.35f));
        g.drawLine ({ centre, centre.getPointOnCircumference (radius, 0.0f) }, 1.0f);
        for (float a : { -half * 0.5f, half * 0.5f })
            g.drawLine ({ centre.getPointOnCircumference (radius - 7.0f, a), centre.getPointOnCircumference (radius, a) }, 1.5f);
        g.setColour (ink);
        g.setFont (bold (13.0f));
        g.drawText ("L", 364, 516, 20, 16, juce::Justification::centred);
        g.drawText ("R", 616, 516, 20, 16, juce::Justification::centred);
    }

    if (const int mode = processor.listen.load(); mode != 0)
    {
        g.setColour (orange);
        g.fillRect (600, 10, 340, 24);
        g.setColour (juce::Colours::black);
        g.setFont (bold (13.0f));
        g.drawText (mode == 1 ? "ESCUCHANDO SOLO MID" : "ESCUCHANDO SOLO SIDE", 600, 10, 340, 24, juce::Justification::centred);
    }

    // Correlación de fase: -1 .. +1
    const float corr = processor.correlation.load();
    const juce::Rectangle<float> bar (340.0f, 678.0f, 320.0f, 10.0f);
    g.setColour (juce::Colours::black);
    g.fillRect (bar);
    g.setColour (ink.withAlpha (0.4f));
    g.fillRect (bar.getCentreX() - 0.5f, bar.getY(), 1.0f, bar.getHeight());
    g.setColour (corr < 0.0f ? juce::Colour (0xffff3b30) : juce::Colour (0xff35d42a));
    g.fillRect (bar.getX() + (corr + 1.0f) * 0.5f * (bar.getWidth() - 6.0f), bar.getY(), 6.0f, bar.getHeight());
    g.setColour (ink);
    g.setFont (bold (10.0f));
    g.drawText ("-1", 318, 677, 18, 12, juce::Justification::centred);
    g.drawText ("+1", 664, 677, 18, 12, juce::Justification::centred);
    g.drawText (utf ("CORRELACIÓN ") + juce::String (corr, 2), 340, 694, 320, 14, juce::Justification::centred);

    const float cut = processor.clipReduction.load();
    g.setColour (cut > 0.1f ? juce::Colour (0xffffc52e) : ink.withAlpha (0.5f));
    g.setFont (bold (12.0f));
    g.drawText ("RECORTE " + juce::String (cut, 1) + " dB", 735, 688, 250, 18, juce::Justification::centred);
}

MasterEditor::MasterEditor (MasterProcessor& p) : AudioProcessorEditor (&p), panel (p)
{
    addAndMakeVisible (panel);
    setResizable (true, true);
    setResizeLimits (MasterPanel::width * 3 / 4, MasterPanel::height * 3 / 4, MasterPanel::width * 2, MasterPanel::height * 2);
    getConstrainer()->setFixedAspectRatio ((double) MasterPanel::width / MasterPanel::height);
    setSize (MasterPanel::width, MasterPanel::height);
}

void MasterEditor::resized()
{
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) MasterPanel::width));
}
