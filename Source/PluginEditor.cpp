#include "PluginEditor.h"

namespace
{
const juce::Colour ink      { 0xffe8e6e0 };
const juce::Colour dark     { 0xff2c2e30 };
const juce::Colour darker   { 0xff232527 };
const juce::Colour silver   { 0xffa9abad };
const juce::Colour red      { 0xff9e2a2b };
const juce::Colour green    { 0xff1f6b45 };
const juce::Colour blue     { 0xff20639b };
const juce::Colour brown    { 0xff7a4326 };
const juce::Colour grey     { 0xffb9bbbd };
const juce::Colour ochre    { 0xffb07d1a };

juce::Font boldFont (float size) { return juce::Font (juce::FontOptions (size, juce::Font::bold)); }
juce::Font serifFont (float size)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultSerifFontName(), size, juce::Font::bold));
}

// Meter de reducción: 0..20 dB
constexpr float meterStart = -0.68f, meterEnd = 0.68f;
const juce::Point<float> meterPivot { 340.0f, 205.0f };
}

ConsoleLook::ConsoleLook()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xffe2e2df));
    setColour (juce::ComboBox::textColourId, juce::Colours::black);
    setColour (juce::ComboBox::arrowColourId, juce::Colours::black);
    setColour (juce::ComboBox::outlineColourId, juce::Colours::black);
    setColour (juce::PopupMenu::backgroundColourId, darker);
    setColour (juce::BubbleComponent::backgroundColourId, juce::Colour (0xfff4f1e6));
    setColour (juce::TooltipWindow::textColourId, juce::Colours::black);
}

void ConsoleLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float startAngle, float endAngle, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    const auto c = area.getCentre();
    const float radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    g.setColour (ink.withAlpha (0.85f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
        const auto p = c.getPointOnCircumference (radius - 3.0f, a);
        g.fillEllipse (p.x - 1.6f, p.y - 1.6f, 3.2f, 3.2f);
    }

    const float skirt = radius * 0.72f;
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (c.x - skirt + 2.0f, c.y - skirt + 4.0f, skirt * 2.0f, skirt * 2.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd5d6d8), c.x - skirt, c.y - skirt,
                                             juce::Colour (0xff66696c), c.x + skirt, c.y + skirt, false));
    g.fillEllipse (c.x - skirt, c.y - skirt, skirt * 2.0f, skirt * 2.0f);

    const auto cap = s.findColour (juce::Slider::rotarySliderFillColourId);
    const float inner = skirt * 0.76f;
    g.setGradientFill (juce::ColourGradient (cap.brighter (0.35f), c.x - inner, c.y - inner,
                                             cap.darker (0.35f), c.x + inner, c.y + inner, false));
    g.fillEllipse (c.x - inner, c.y - inner, inner * 2.0f, inner * 2.0f);

    juce::Path pointer;
    pointer.startNewSubPath (c.getPointOnCircumference (inner * 0.15f, angle));
    pointer.lineTo (c.getPointOnCircumference (skirt * 0.97f, angle));
    g.setColour (cap.getBrightness() > 0.6f ? juce::Colours::black : juce::Colours::white);
    g.strokePath (pointer, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void ConsoleLook::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                    juce::Slider::SliderStyle, juce::Slider&)
{
    const float cx = (float) x + (float) w * 0.5f;
    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (cx - 4.0f, (float) y, 8.0f, (float) h, 4.0f);

    const juce::Rectangle<float> cap (cx - 17.0f, pos - 22.0f, 34.0f, 44.0f);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (cap.translated (3.0f, 4.0f), 3.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff55585b), cap.getX(), cap.getY(),
                                             juce::Colour (0xffd8dadc), cap.getX(), cap.getCentreY(), false));
    g.fillRoundedRectangle (cap, 3.0f);
    g.setColour (juce::Colours::black);
    g.fillRect (cap.getX(), cap.getCentreY() - 1.5f, cap.getWidth(), 3.0f);
}

void ConsoleLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    auto led = r.removeFromLeft (16.0f).withSizeKeepingCentre (10.0f, 10.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? juce::Colour (0xff4cff3b) : juce::Colour (0xff3b1414));
    g.fillEllipse (led);
    g.setColour (juce::Colours::black);
    g.drawEllipse (led, 1.0f);

    r.removeFromLeft (4.0f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (r.translated (1.0f, 2.0f), 3.0f);
    g.setColour (juce::Colour (0xffdcdcd8).darker (down ? 0.25f : (highlighted ? 0.0f : 0.07f)));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (juce::Colours::black);
    g.setFont (boldFont (12.0f));
    g.drawFittedText (b.getButtonText(), r.toNearestInt(), juce::Justification::centred, 1);
}

SnoopPanel::SnoopPanel (SnoopProcessor& p) : processor (p)
{
    setLookAndFeel (&look);
    setSize (width, height);

    // Columna 1: AIRE y SATURADOR
    addSwitch ("airon", "AIRE", { 62, 38, 100, 24 });
    addKnob ("lowcut",  "CORTE Hz", brown, 110, 68, 84);
    addKnob ("midair",  "MID AIR",  blue,  60, 180, 84);
    addKnob ("highair", "HIGH AIR", blue, 160, 180, 84);
    addSwitch ("saton", "SATURAR", { 62, 340, 100, 24 });
    addKnob ("drive", "DRIVE", red, 110, 378, 120);
    addKnob ("input", "ENTRADA dB", grey, 110, 522, 84);

    // Columna 2: compresor óptico
    addKnob ("reduction", "PEAK REDUCTION", grey, 340, 260, 130);
    addKnob ("makeup",    "GANANCIA dB",    grey, 340, 420, 104);
    addSwitch ("limit",  "LIMIT",      { 244, 570, 90, 26 });
    addSwitch ("compon", "COMP IN",    { 346, 570, 90, 26 });

    // Columna 3: estéreo y delay
    addSwitch ("wideon", "ESTÉREO", { 522, 38, 100, 24 });
    addKnob ("width", "AMPLITUD %", ochre, 570, 72, 120);
    addSwitch ("delayon", "DELAY", { 522, 262, 100, 24 });
    addKnob ("time",     "TIEMPO",     green, 570, 298, 104);
    addKnob ("feedback", "FEEDBACK %", green, 520, 446, 88);
    addKnob ("delaymix", "MEZCLA %",   green, 620, 446, 88);

    // Columna 4: reverb
    addSwitch ("revon", "REVERB", { 742, 38, 100, 24 });
    addKnob ("decay",    "DURACIÓN s",   red, 790,  72, 104);
    addKnob ("predelay", "PRE-DELAY ms", red, 790, 208, 104);
    addKnob ("tone",     "TONO %",       red, 790, 344, 104);
    addKnob ("revmix",   "MEZCLA %",     red, 790, 480, 104);

    // Columna 5: presets, fader y encendido
    presetBox.addItemList (SnoopProcessor::presetNames(), 1);
    presetBox.setTextWhenNothingSelected ("PRESETS");
    presetBox.onChange = [this] { processor.applyPreset (presetBox.getSelectedId() - 1); };
    presetBox.setBounds (900, 124, 160, 28);
    addAndMakeVisible (presetBox);

    fader.setSliderStyle (juce::Slider::LinearVertical);
    fader.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    fader.setPopupDisplayEnabled (true, true, this);
    fader.setTextValueSuffix (" dB");
    fader.setBounds (955, 170, 50, 330);
    addAndMakeVisible (fader);
    faderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.state, "output", fader);
    fader.setDoubleClickReturnValue (true, 0.0);

    power.setClickingTogglesState (true);
    power.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff55524a));
    power.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xfffff6cf));
    power.setColour (juce::TextButton::textColourOffId, ink);
    power.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    power.setBounds (950, 545, 60, 60);
    addAndMakeVisible (power);
    powerAttachment = std::make_unique<juce::ParameterAttachment> (
        *processor.state.getParameter ("bypass"),
        [this] (float bypassed) { power.setToggleState (bypassed < 0.5f, juce::dontSendNotification); });
    power.onClick = [this] { powerAttachment->setValueAsCompleteGesture (power.getToggleState() ? 0.0f : 1.0f); };
    powerAttachment->sendInitialUpdate();

    startTimerHz (30);
}

SnoopPanel::~SnoopPanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

SnoopPanel::Knob& SnoopPanel::addKnob (const char* id, const char* text, juce::Colour cap, int cx, int top, int size)
{
    auto k = std::make_unique<Knob>();
    auto& s = k->slider;
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setColour (juce::Slider::rotarySliderFillColourId, cap);
    s.setPopupDisplayEnabled (true, true, this);
    s.setBounds (cx - size / 2, top, size, size);
    addAndMakeVisible (s);
    k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.state, id, s);
    if (auto* param = processor.state.getParameter (id))
        s.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

    k->name.setText (juce::String::fromUTF8 (text), juce::dontSendNotification);
    k->name.setFont (boldFont (12.0f));
    k->name.setJustificationType (juce::Justification::centred);
    k->name.setColour (juce::Label::textColourId, ink);
    k->name.setBounds (cx - 65, top + size - 4, 130, 18);
    addAndMakeVisible (k->name);

    knobs.push_back (std::move (k));
    return *knobs.back();
}

SnoopPanel::Switch& SnoopPanel::addSwitch (const char* id, const char* text, juce::Rectangle<int> bounds)
{
    auto sw = std::make_unique<Switch>();
    sw->button.setButtonText (juce::String::fromUTF8 (text));
    sw->button.setBounds (bounds);
    addAndMakeVisible (sw->button);
    sw->attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.state, id, sw->button);
    switches.push_back (std::move (sw));
    return *switches.back();
}

void SnoopPanel::timerCallback()
{
    const float gr = juce::jlimit (0.0f, 20.0f, processor.gainReduction.load());
    needle += (gr - needle) * 0.35f;
    level = processor.outputPeak.load();
    processor.outputPeak = level * 0.85f;
    repaint (240, 40, 200, 190);
    repaint (900, 170, 50, 340);
}

void SnoopPanel::drawMeter (juce::Graphics& g)
{
    const juce::Rectangle<float> frame (252.0f, 52.0f, 176.0f, 170.0f);
    g.setColour (juce::Colour (0xff121314));
    g.fillRoundedRectangle (frame, 6.0f);
    const auto face = frame.reduced (12.0f, 14.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffff2cc), face.getCentreX(), face.getY(),
                                             juce::Colour (0xffd9c28c), face.getCentreX(), face.getBottom(), false));
    g.fillRect (face);

    g.setColour (juce::Colours::black);
    g.setFont (boldFont (12.0f));
    for (int db = 0; db <= 20; db += 4)
    {
        const float a = meterStart + (float) db / 20.0f * (meterEnd - meterStart);
        g.drawLine ({ meterPivot.getPointOnCircumference (94.0f, a), meterPivot.getPointOnCircumference (104.0f, a) }, 1.5f);
        const auto t = meterPivot.getPointOnCircumference (117.0f, a);
        g.drawText (juce::String (db), juce::Rectangle<float> (26.0f, 14.0f).withCentre (t), juce::Justification::centred);
    }
    g.drawText ("dB", juce::Rectangle<int> (300, 140, 80, 16), juce::Justification::centred);
    g.drawText (juce::String::fromUTF8 ("REDUCCIÓN"), juce::Rectangle<int> (280, 156, 120, 16), juce::Justification::centred);

    const float a = meterStart + needle / 20.0f * (meterEnd - meterStart);
    g.setColour (juce::Colour (0xffa31515));
    g.drawLine ({ meterPivot.getPointOnCircumference (18.0f, a), meterPivot.getPointOnCircumference (100.0f, a) }, 2.2f);
    g.setColour (juce::Colour (0xff121314));
    g.fillEllipse (meterPivot.x - 9.0f, meterPivot.y - 9.0f, 18.0f, 18.0f);
}

void SnoopPanel::paint (juce::Graphics& g)
{
    g.fillAll (dark);
    g.setColour (darker);
    g.fillRect (230, 0, 220, height);
    g.setColour (silver);
    g.fillRect (890, 0, 190, height);

    g.setColour (juce::Colours::black);
    for (int x : { 228, 448, 670, 888 })
        g.fillRect (x, 0, 4, height);
    g.fillRect (890, 108, 190, 3);
    g.fillRect (890, 522, 190, 3);

    // Líneas serigrafiadas entre secciones
    g.setColour (ink.withAlpha (0.7f));
    g.fillRect (12, 320, 200, 2);
    g.fillRect (460, 236, 200, 2);
    g.fillRect (240, 248, 200, 2);
    g.fillRect (240, 552, 200, 2);

    g.setFont (boldFont (13.0f));
    g.setColour (ink);
    g.drawText ("AIR EQ", 12, 8, 200, 18, juce::Justification::centredLeft);
    g.drawText ("SATURADOR", 12, 324, 200, 14, juce::Justification::centredLeft);
    g.drawText (juce::String::fromUTF8 ("COMPRESOR ÓPTICO"), 230, 16, 220, 18, juce::Justification::centred);
    g.drawText ("EXPANSOR", 460, 8, 200, 18, juce::Justification::centredLeft);
    g.drawText ("ECO", 460, 242, 200, 16, juce::Justification::centredLeft);
    g.drawText ("ESPACIO", 682, 8, 200, 18, juce::Justification::centredLeft);

    drawMeter (g);

    g.setColour (juce::Colour (0xff111111));
    g.setFont (serifFont (21.0f));
    g.drawFittedText ("SNOOPSERVICES", 894, 24, 182, 30, juce::Justification::centred, 1, 0.7f);
    g.setFont (boldFont (12.0f));
    g.drawText ("VOCAL CHANNEL", 890, 60, 190, 16, juce::Justification::centred);
    g.drawText ("SALIDA dB", 890, 502, 190, 16, juce::Justification::centred);

    for (int db : { 12, 6, 0, -6, -12, -18, -24 })
    {
        const float prop = (float) (db + 24) / 36.0f;
        const int y = juce::roundToInt (478.0f - prop * 286.0f);
        g.drawText (juce::String (db), 1012, y - 7, 30, 14, juce::Justification::centredLeft);
    }

    // Vúmetro de salida por LEDs
    const float levels[] = { 0.0f, -3.0f, -6.0f, -12.0f, -18.0f, -24.0f, -36.0f };
    const float now = juce::Decibels::gainToDecibels (level, -100.0f);
    for (int i = 0; i < 7; ++i)
    {
        const bool lit = now >= levels[i];
        const auto colour = i == 0 ? juce::Colour (0xffff3b30) : (i < 3 ? juce::Colour (0xffffc52e) : juce::Colour (0xff4cff3b));
        const float y = 200.0f + (float) i * 30.0f;
        g.setColour (lit ? colour : colour.darker (2.5f));
        g.fillEllipse (914.0f, y, 12.0f, 12.0f);
        g.setColour (juce::Colours::black);
        g.drawEllipse (914.0f, y, 12.0f, 12.0f, 1.0f);
    }
}

SnoopEditor::SnoopEditor (SnoopProcessor& p) : AudioProcessorEditor (&p), panel (p)
{
    addAndMakeVisible (panel);
    setResizable (true, true);
    setResizeLimits (SnoopPanel::width * 3 / 4, SnoopPanel::height * 3 / 4,
                     SnoopPanel::width * 2, SnoopPanel::height * 2);
    getConstrainer()->setFixedAspectRatio ((double) SnoopPanel::width / SnoopPanel::height);
    setSize (SnoopPanel::width, SnoopPanel::height);
}

void SnoopEditor::resized()
{
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) SnoopPanel::width));
}
