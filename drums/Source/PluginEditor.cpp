#include "PluginEditor.h"

namespace
{
const juce::Colour ink { 0xffe8e6e0 }, dark { 0xff2c2e30 }, darker { 0xff232527 }, silver { 0xffa9abad };
const juce::Colour red { 0xff9e2a2b }, green { 0xff1f6b45 }, blue { 0xff20639b }, brown { 0xff7a4326 },
                   grey { 0xffb9bbbd }, ochre { 0xffb07d1a };
const juce::Colour bandColours[] = { juce::Colour (0xffd95f5f), juce::Colour (0xffe29a3b), juce::Colour (0xffd8cf4a),
                                     juce::Colour (0xff5cc06a), juce::Colour (0xff4fa8e0), juce::Colour (0xffb583e0) };
juce::Font bold (float size) { return juce::Font (juce::FontOptions (size, juce::Font::bold)); }
juce::String utf (const char* s) { return juce::String::fromUTF8 (s); }
constexpr double graphRange = 24.0;
}

// ============================ Estética ============================
DrumsLook::DrumsLook()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xffdcdcd8));
    setColour (juce::ComboBox::textColourId, juce::Colours::black);
    setColour (juce::ComboBox::arrowColourId, juce::Colours::black);
    setColour (juce::ComboBox::outlineColourId, juce::Colours::black);
    setColour (juce::PopupMenu::backgroundColourId, darker);
}

void DrumsLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                  float startAngle, float endAngle, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    const auto c = area.getCentre();
    const float radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    g.setColour (ink.withAlpha (0.8f));
    for (int i = 0; i <= 10; ++i)
    {
        const auto p = c.getPointOnCircumference (radius - 2.0f, startAngle + (float) i / 10.0f * (endAngle - startAngle));
        g.fillEllipse (p.x - 1.3f, p.y - 1.3f, 2.6f, 2.6f);
    }
    const float skirt = radius * 0.74f;
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (c.x - skirt + 2.0f, c.y - skirt + 3.0f, skirt * 2.0f, skirt * 2.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd5d6d8), c.x - skirt, c.y - skirt,
                                             juce::Colour (0xff66696c), c.x + skirt, c.y + skirt, false));
    g.fillEllipse (c.x - skirt, c.y - skirt, skirt * 2.0f, skirt * 2.0f);
    const auto cap = s.findColour (juce::Slider::rotarySliderFillColourId);
    const float inner = skirt * 0.74f;
    g.setGradientFill (juce::ColourGradient (cap.brighter (0.35f), c.x - inner, c.y - inner,
                                             cap.darker (0.35f), c.x + inner, c.y + inner, false));
    g.fillEllipse (c.x - inner, c.y - inner, inner * 2.0f, inner * 2.0f);
    g.setColour (cap.getBrightness() > 0.6f ? juce::Colours::black : juce::Colours::white);
    juce::Path pointer;
    pointer.startNewSubPath (c.getPointOnCircumference (inner * 0.1f, angle));
    pointer.lineTo (c.getPointOnCircumference (skirt * 0.96f, angle));
    g.strokePath (pointer, juce::PathStrokeType (2.6f));
}

void DrumsLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    auto led = r.removeFromLeft (14.0f).withSizeKeepingCentre (9.0f, 9.0f);
    g.setColour (on ? juce::Colour (0xff4cff3b) : juce::Colour (0xff3b1414));
    g.fillEllipse (led);
    g.setColour (juce::Colours::black);
    g.drawEllipse (led, 1.0f);
    r.removeFromLeft (3.0f);
    g.setColour (juce::Colour (0xffdcdcd8).darker (down ? 0.25f : (highlighted ? 0.0f : 0.08f)));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (juce::Colours::black);
    g.setFont (bold (11.0f));
    g.drawFittedText (b.getButtonText(), r.toNearestInt(), juce::Justification::centred, 1);
}

// ============================ Controles ============================
Knob::Knob (DrumsProcessor& p, const juce::String& id, const char* text, juce::Colour cap)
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

Choice::Choice (DrumsProcessor& p, const juce::String& id, const char* text)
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

Toggle::Toggle (DrumsProcessor& p, const juce::String& id, const char* text)
{
    button.setButtonText (utf (text));
    addAndMakeVisible (button);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.state, id, button);
}

// ============================ Gráfica del EQ ============================
EqGraph::EqGraph (DrumsProcessor& p) : processor (p) { levels.fill (-100.0f); }

float EqGraph::xFor (double f) const { return (float) (std::log (f / 20.0) / std::log (1000.0) * getWidth()); }
double EqGraph::freqFor (float x) const { return 20.0 * std::pow (1000.0, juce::jlimit (0.0f, 1.0f, x / (float) getWidth())); }
float EqGraph::yFor (double db) const { return (float) (getHeight() * (0.5 - db / (2.0 * graphRange))); }

juce::Point<float> EqGraph::node (int b) const
{
    const auto s = processor.bandSettings (b);
    return { xFor (s.freq), yFor (drums::isCut (s.type) ? 0.0 : (double) s.gain) };
}

int EqGraph::bandAt (juce::Point<float> p) const
{
    if (node (selected).getDistanceFrom (p) < 11.0f) return selected;
    for (int b = 0; b < DrumsProcessor::numBands; ++b)
        if (node (b).getDistanceFrom (p) < 11.0f) return b;
    return -1;
}

void EqGraph::mouseDown (const juce::MouseEvent& e)
{
    dragging = bandAt (e.position);
    if (dragging < 0) return;
    selected = dragging;
    if (onSelect) onSelect (selected);
    const juce::String p = "b" + juce::String (dragging + 1) + "_";
    processor.state.getParameter (p + "freq")->beginChangeGesture();
    processor.state.getParameter (p + "gain")->beginChangeGesture();
}

void EqGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    const juce::String p = "b" + juce::String (dragging + 1) + "_";
    auto set = [this, &p] (const char* id, float v)
    {
        auto* param = processor.state.getParameter (p + id);
        param->setValueNotifyingHost (param->convertTo0to1 (v));
    };
    set ("freq", (float) freqFor (e.position.x));
    if (! drums::isCut (processor.bandSettings (dragging).type))
        set ("gain", juce::jlimit (-18.0f, 18.0f, (float) ((0.5 - e.position.y / (double) getHeight()) * 2.0 * graphRange)));
    repaint();
}

void EqGraph::mouseUp (const juce::MouseEvent&)
{
    if (dragging < 0) return;
    const juce::String p = "b" + juce::String (dragging + 1) + "_";
    processor.state.getParameter (p + "freq")->endChangeGesture();
    processor.state.getParameter (p + "gain")->endChangeGesture();
    dragging = -1;
}

void EqGraph::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int b = bandAt (e.position);
    if (b >= 0) processor.setValue ("b" + juce::String (b + 1) + "_on", processor.bandSettings (b).on ? 0.0f : 1.0f);
}

void EqGraph::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const int over = bandAt (e.position);
    const int b = over >= 0 ? over : selected;
    const float q = processor.bandSettings (b).q * std::pow (2.0f, wheel.deltaY);
    processor.setValue ("b" + juce::String (b + 1) + "_q", juce::jlimit (0.1f, 18.0f, q));
}

void EqGraph::updateSpectrum()
{
    constexpr int size = 1 << order;
    static_assert (size == DrumsProcessor::scopeSize, "tamaños distintos");
    const int start = processor.scopePosition.load();
    for (int i = 0; i < size; ++i)
    {
        const float window = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (size - 1));
        data[(size_t) i] = processor.scope[(size_t) ((start + i) % size)].load (std::memory_order_relaxed) * window;
    }
    std::fill (data.begin() + size, data.end(), 0.0f);
    fft.performFrequencyOnlyForwardTransform (data.data());
    for (size_t i = 0; i < levels.size(); ++i)
    {
        const float db = drums::toDb (data[i] * 4.0f / (float) size);
        levels[i] = juce::jmax (db, levels[i] - 2.5f);
    }
    repaint();
}

void EqGraph::paint (juce::Graphics& g)
{
    const auto w = (float) getWidth(), h = (float) getHeight();
    const double sr = processor.currentSampleRate();
    g.fillAll (juce::Colour (0xff101214));

    g.setFont (bold (10.0f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        g.setColour (ink.withAlpha (0.1f));
        g.drawVerticalLine ((int) xFor (f), 0.0f, h);
        g.setColour (ink.withAlpha (0.45f));
        g.drawText (f >= 1000.0 ? juce::String ((int) f / 1000) + "k" : juce::String ((int) f),
                    (int) xFor (f) + 3, (int) h - 14, 36, 12, juce::Justification::left);
    }
    for (int db = -18; db <= 18; db += 6)
    {
        g.setColour (ink.withAlpha (db == 0 ? 0.3f : 0.09f));
        g.drawHorizontalLine ((int) yFor (db), 0.0f, w);
        g.setColour (ink.withAlpha (0.45f));
        g.drawText (juce::String (db), 3, (int) yFor (db) - 12, 30, 12, juce::Justification::left);
    }

    // Espectro
    juce::Path spectrum;
    spectrum.startNewSubPath (0.0f, h);
    for (float x = 0.0f; x <= w; x += 3.0f)
    {
        const double bin = freqFor (x) / sr * (1 << order);
        const int i = juce::jlimit (1, (int) levels.size() - 2, (int) bin);
        const float t = juce::jlimit (0.0f, 1.0f, (float) (bin - i));
        const float db = levels[(size_t) i] + (levels[(size_t) i + 1] - levels[(size_t) i]) * t;
        spectrum.lineTo (x, juce::jmap (juce::jlimit (-90.0f, 0.0f, db), -90.0f, 0.0f, h, 4.0f));
    }
    spectrum.lineTo (w, h);
    spectrum.closeSubPath();
    g.setColour (juce::Colour (0xff4fa8e0).withAlpha (0.22f));
    g.fillPath (spectrum);

    // Curva total (incluye el movimiento de las bandas dinámicas)
    const bool eqOn = processor.value ("eq_on") > 0.5f;
    std::array<drums::Coefs, DrumsProcessor::numBands * 2> coefs;
    int count = 0;
    for (int b = 0; b < DrumsProcessor::numBands; ++b)
    {
        const auto s = processor.bandSettings (b);
        if (! s.on) continue;
        drums::Coefs first, second;
        const int stages = drums::designBand (s, s.gain + processor.dynamicGain[(size_t) b].load(), sr, first, second);
        coefs[(size_t) count++] = first;
        if (stages == 2) coefs[(size_t) count++] = second;
    }
    juce::Path curve;
    for (float x = 0.0f; x <= w; x += 2.0f)
    {
        double db = 0.0;
        for (int i = 0; i < count; ++i) db += coefs[(size_t) i].magnitudeDb (freqFor (x), sr);
        const float y = juce::jlimit (-4.0f, h + 4.0f, yFor (db));
        if (x == 0.0f) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
    }
    g.setColour (juce::Colour (0xffffe08a).withAlpha (eqOn ? 1.0f : 0.3f));
    g.strokePath (curve, juce::PathStrokeType (2.2f));

    for (int b = 0; b < DrumsProcessor::numBands; ++b)
    {
        const auto s = processor.bandSettings (b);
        const auto p = node (b);
        g.setColour (bandColours[b].withAlpha (s.on ? 1.0f : 0.3f));
        g.fillEllipse (p.x - 9.0f, p.y - 9.0f, 18.0f, 18.0f);
        g.setColour (juce::Colours::black);
        g.drawText (juce::String (b + 1), juce::Rectangle<float> (18.0f, 18.0f).withCentre (p), juce::Justification::centred);
        if (b == selected)
        {
            g.setColour (juce::Colours::white);
            g.drawEllipse (p.x - 11.0f, p.y - 11.0f, 22.0f, 22.0f, 1.8f);
        }
    }
}

// ============================ Panel ============================
Knob& DrumsPanel::knob (const juce::String& id, const char* text, juce::Colour cap, juce::Rectangle<int> r)
{
    auto k = std::make_unique<Knob> (processor, id, text, cap);
    auto& ref = *k;
    ref.setBounds (r);
    addAndMakeVisible (ref);
    controls.push_back (std::move (k));
    return ref;
}
Choice& DrumsPanel::choice (const juce::String& id, const char* text, juce::Rectangle<int> r)
{
    auto k = std::make_unique<Choice> (processor, id, text);
    auto& ref = *k;
    ref.setBounds (r);
    addAndMakeVisible (ref);
    controls.push_back (std::move (k));
    return ref;
}
Toggle& DrumsPanel::toggle (const juce::String& id, const char* text, juce::Rectangle<int> r)
{
    auto k = std::make_unique<Toggle> (processor, id, text);
    auto& ref = *k;
    ref.setBounds (r);
    addAndMakeVisible (ref);
    controls.push_back (std::move (k));
    return ref;
}

DrumsPanel::DrumsPanel (DrumsProcessor& p) : processor (p), graph (p)
{
    setLookAndFeel (&look);
    setSize (width, height);

    // Barra superior
    presets.addItemList (DrumsProcessor::presetNames(), 1);
    presets.setTextWhenNothingSelected ("PRESETS");
    presets.onChange = [this] { processor.applyPreset (presets.getSelectedId() - 1); };
    presets.setBounds (300, 9, 210, 26);
    addAndMakeVisible (presets);
    knob ("input", "ENTRADA dB", grey, { 930, 0, 80, 66 });
    toggle ("bypass", "BYPASS", { 1020, 10, 90, 24 });

    // 1. EQ
    toggle ("eq_on", "EQ ON", { 90, 44, 82, 22 });
    graph.setBounds (10, 70, 1100, 200);
    graph.onSelect = [this] (int b) { selectBand (b); };
    addAndMakeVisible (graph);
    selectBand (graph.selected);

    // 2. Compresor  (x 0..400)
    const int top = 372;
    toggle ("comp_on", "COMP ON", { 300, top + 8, 90, 22 });
    knob ("thresh", "THRESHOLD", grey, { 12, top + 130, 92, 98 });
    knob ("release", "RELEASE ms", grey, { 108, top + 130, 92, 98 });
    knob ("makeup", "MAKEUP dB", grey, { 204, top + 130, 92, 98 });
    knob ("mix", "MIX %", grey, { 300, top + 130, 92, 98 });
    choice ("attack_t", "ATTACK", { 14, top + 238, 90, 38 });
    choice ("ratio", "RATIO", { 110, top + 238, 90, 38 });
    choice ("knee", "KNEE", { 206, top + 238, 90, 38 });
    choice ("sc", "SIDECHAIN", { 302, top + 238, 90, 38 });
    toggle ("fb", "FEED-BACK", { 140, top + 292, 120, 24 });

    // 3. Pultec  (x 400..730)
    toggle ("pul_on", "PULTEC ON", { 620, top + 8, 100, 22 });
    choice ("low_f", "LOW Hz", { 414, top + 46, 90, 38 });
    knob ("low_boost", "BOOST", blue, { 510, top + 38, 100, 96 });
    knob ("low_att", "ATTEN", blue, { 616, top + 38, 100, 96 });
    choice ("high_f", "HIGH kHz", { 414, top + 152, 90, 38 });
    knob ("high_boost", "BOOST", blue, { 510, top + 144, 100, 96 });
    knob ("bandwidth", "BANDWIDTH", blue, { 616, top + 144, 100, 96 });
    choice ("att_f", "ATTEN SEL", { 414, top + 258, 90, 38 });
    knob ("high_att", "ATTEN", blue, { 510, top + 244, 100, 96 });

    // 4. Transitorios  (x 730..910)
    toggle ("trans_on", "ON", { 850, top + 8, 52, 22 });
    knob ("attack", "ATTACK", green, { 760, top + 38, 120, 112 });
    knob ("sustain", "SUSTAIN", green, { 760, top + 150, 120, 112 });
    knob ("tdrive", "DRIVE", ochre, { 775, top + 262, 90, 82 });

    // 5. Clipper  (x 910..1120)
    toggle ("clip_on", "ON", { 1058, top + 8, 52, 22 });
    knob ("cdrive", "DRIVE dB", red, { 955, top + 36, 120, 108 });
    knob ("hardness", "SOFT - HARD", red, { 920, top + 150, 95, 98 });
    knob ("ceiling", "CEILING dB", red, { 1015, top + 150, 95, 98 });
    choice ("os", "OVERSAMPLING", { 960, top + 262, 110, 38 });

    startTimerHz (30);
}

DrumsPanel::~DrumsPanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void DrumsPanel::selectBand (int b)
{
    bandControls.clear();
    graph.selected = b;
    const juce::String p = "b" + juce::String (b + 1) + "_";
    auto add = [this] (std::unique_ptr<juce::Component> c, juce::Rectangle<int> r)
    {
        c->setBounds (r);
        addAndMakeVisible (*c);
        bandControls.push_back (std::move (c));
    };
    add (std::make_unique<Toggle> (processor, p + "on", "BANDA ON"), { 90, 298, 100, 24 });
    add (std::make_unique<Choice> (processor, p + "type", "TIPO"), { 205, 290, 120, 40 });
    add (std::make_unique<Knob> (processor, p + "freq", "FREC Hz", grey), { 340, 276, 92, 90 });
    add (std::make_unique<Knob> (processor, p + "gain", "GANANCIA dB", grey), { 436, 276, 92, 90 });
    add (std::make_unique<Knob> (processor, p + "q", "Q", grey), { 532, 276, 92, 90 });
    add (std::make_unique<Toggle> (processor, p + "dyn", "DINÁMICO"), { 660, 298, 110, 24 });
    add (std::make_unique<Knob> (processor, p + "range", "RANGO dB", ochre), { 790, 276, 92, 90 });
    add (std::make_unique<Knob> (processor, p + "thr", "UMBRAL dB", ochre), { 886, 276, 92, 90 });
    repaint();
}

void DrumsPanel::timerCallback()
{
    needle += (juce::jlimit (0.0f, 20.0f, processor.compReduction.load()) - needle) * 0.35f;
    graph.updateSpectrum();
    repaint (10, 376, 280, 122);                       // vúmetro
    repaint (600, 8, 320, 30);                         // salida
    repaint (915, 686, 200, 30);                       // recorte
    processor.outputPeak = processor.outputPeak.load() * 0.85f;
}

void DrumsPanel::drawVu (juce::Graphics& g)
{
    const juce::Rectangle<float> face (40.0f, 380.0f, 220.0f, 112.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffff2cc), face.getCentreX(), face.getY(),
                                             juce::Colour (0xffd9c28c), face.getCentreX(), face.getBottom(), false));
    g.fillRect (face);
    const juce::Point<float> pivot (face.getCentreX(), 506.0f);
    constexpr float from = -0.75f, to = 0.75f;
    g.setColour (juce::Colours::black);
    g.setFont (bold (10.0f));
    for (int db = 0; db <= 20; db += 4)
    {
        const float a = from + (float) db / 20.0f * (to - from);
        g.drawLine ({ pivot.getPointOnCircumference (94.0f, a), pivot.getPointOnCircumference (102.0f, a) }, 1.3f);
        g.drawText (juce::String (db), juce::Rectangle<float> (24.0f, 12.0f).withCentre (pivot.getPointOnCircumference (112.0f, a)),
                    juce::Justification::centred);
    }
    g.drawText (utf ("dB REDUCCIÓN"), face.withTrimmedTop (50.0f).withHeight (16.0f), juce::Justification::centred);
    g.saveState();
    g.reduceClipRegion (face.toNearestInt());
    const float a = from + needle / 20.0f * (to - from);
    g.setColour (juce::Colour (0xffa31515));
    g.drawLine ({ pivot.getPointOnCircumference (20.0f, a), pivot.getPointOnCircumference (100.0f, a) }, 2.0f);
    g.restoreState();
}

void DrumsPanel::paint (juce::Graphics& g)
{
    g.fillAll (dark);
    g.setColour (silver);
    g.fillRect (0, 0, width, 44);
    g.setColour (juce::Colour (0xff111111));
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultSerifFontName(), 21.0f, juce::Font::bold)));
    g.drawText ("SNOOPSERVICES DRUMS", 12, 8, 280, 28, juce::Justification::centredLeft);

    // La barra superior es baja: la perilla de entrada se apoya sobre un fondo oscuro
    g.setColour (darker);
    g.fillRect (925, 0, 90, 66);

    // Medidor de salida
    const float db = drums::toDb (processor.outputPeak.load());
    for (int i = 0; i < 24; ++i)
    {
        const float threshold = -46.0f + (float) i * 2.0f;
        const auto colour = i >= 23 ? juce::Colour (0xffff3b30) : (i >= 18 ? juce::Colour (0xffffc52e) : juce::Colour (0xff35d42a));
        g.setColour (db >= threshold ? colour : juce::Colour (0xff4a4c4e));
        g.fillRect (600 + i * 12, 16, 9, 12);
    }

    g.setColour (darker);
    g.fillRect (400, 372, 330, 348);
    g.fillRect (910, 372, 210, 348);
    g.setColour (juce::Colours::black);
    g.fillRect (0, 368, width, 4);
    for (int x : { 398, 728, 908 }) g.fillRect (x, 372, 4, 348);

    g.setColour (ink);
    g.setFont (bold (13.0f));
    g.drawText ("1  EQ", 12, 47, 80, 18, juce::Justification::centredLeft);
    g.drawText (utf ("BANDA ") + juce::String (graph.selected + 1), 12, 300, 76, 20, juce::Justification::centredLeft);
    g.drawText ("2  COMPRESOR VCA", 12, 709 - 14, 200, 18, juce::Justification::centredLeft);
    g.drawText ("3  EQ PASIVO", 414, 695, 200, 18, juce::Justification::centredLeft);
    g.drawText ("4  TRANSIENT", 742, 380, 110, 18, juce::Justification::centredLeft);
    g.drawText ("5  CLIPPER", 920, 380, 130, 18, juce::Justification::centredLeft);
    g.setFont (bold (10.0f));
    g.setColour (ink.withAlpha (0.55f));
    g.drawText (utf ("Arrastra un punto · rueda: Q · doble clic: activar"), 610, 47, 300, 18, juce::Justification::centredRight);

    drawVu (g);
    const float cut = processor.clipReduction.load();
    g.setColour (cut > 0.1f ? juce::Colour (0xffffc52e) : ink.withAlpha (0.5f));
    g.setFont (bold (12.0f));
    g.drawText ("RECORTE " + juce::String (cut, 1) + " dB", 915, 692, 200, 18, juce::Justification::centred);
}

DrumsEditor::DrumsEditor (DrumsProcessor& p) : AudioProcessorEditor (&p), panel (p)
{
    addAndMakeVisible (panel);
    setResizable (true, true);
    setResizeLimits (DrumsPanel::width * 3 / 4, DrumsPanel::height * 3 / 4, DrumsPanel::width * 2, DrumsPanel::height * 2);
    getConstrainer()->setFixedAspectRatio ((double) DrumsPanel::width / DrumsPanel::height);
    setSize (DrumsPanel::width, DrumsPanel::height);
}

void DrumsEditor::resized()
{
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) DrumsPanel::width));
}
