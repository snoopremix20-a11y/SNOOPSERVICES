#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
// Mismo orden que el enum Smoothed
const char* const smoothedIds[] = { "input", "eq_on", "comp_on", "makeup", "mix", "pul_on", "trans_on",
                                    "attack", "sustain", "tdrive", "clip_on", "cdrive", "ceiling", "hardness", "bypass" };
const float attackTimes[]  = { 0.03f, 0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 30.0f };
const float ratios[]       = { 1.5f, 2.0f, 3.0f, 4.0f, 6.0f, 10.0f };
const float knees[]        = { 0.0f, 6.0f, 12.0f };
const float lowFreqs[]     = { 20.0f, 30.0f, 60.0f, 100.0f };
const float highFreqs[]    = { 3000.0f, 4000.0f, 5000.0f, 8000.0f, 10000.0f, 12000.0f, 16000.0f };
const float attenFreqs[]   = { 5000.0f, 10000.0f, 20000.0f };

struct Setting { const char* id; float value; };
struct Preset { const char* name; std::vector<Setting> values; };

const std::vector<Preset>& presetList()
{
    static const std::vector<Preset> list {
        { "Inicial", {} },
        { "Kick con pegada", {
            { "b1_on", 1 }, { "b1_freq", 28 }, { "b3_freq", 320 }, { "b3_gain", -4 }, { "b3_q", 1.4f },
            { "thresh", -14 }, { "attack_t", 6 }, { "release", 110 }, { "ratio", 3 }, { "sc", 1 }, { "makeup", 3 },
            { "low_f", 2 }, { "low_boost", 4 }, { "low_att", 3 }, { "high_f", 1 }, { "high_boost", 2.5f },
            { "attack", 30 }, { "sustain", -15 }, { "cdrive", 4 }, { "hardness", 60 }, { "os", 1 } } },
        { "Kick 808 largo", {
            { "b1_on", 1 }, { "b1_freq", 22 }, { "b3_freq", 220 }, { "b3_gain", -2.5f },
            { "thresh", -10 }, { "attack_t", 6 }, { "release", 300 }, { "ratio", 1 }, { "sc", 2 }, { "makeup", 1.5f },
            { "low_f", 1 }, { "low_boost", 3 }, { "low_att", 2 }, { "attack", 10 }, { "sustain", 20 },
            { "tdrive", 30 }, { "cdrive", 3 }, { "hardness", 30 }, { "os", 2 } } },
        { "Snare con chasquido", {
            { "b1_on", 1 }, { "b1_freq", 90 }, { "b3_freq", 450 }, { "b3_gain", -3 }, { "b3_q", 2 },
            { "b3_dyn", 1 }, { "b3_range", -5 }, { "b3_thr", -30 },
            { "thresh", -15 }, { "attack_t", 5 }, { "release", 120 }, { "ratio", 3 }, { "sc", 3 }, { "makeup", 3.5f },
            { "high_f", 3 }, { "high_boost", 4 }, { "attack", 40 }, { "sustain", -5 },
            { "cdrive", 5 }, { "hardness", 75 }, { "os", 1 } } },
        { "Snare gordo", {
            { "b1_on", 1 }, { "b1_freq", 70 }, { "b2_freq", 200 }, { "b2_type", 3 }, { "b2_gain", 3 },
            { "b4_freq", 900 }, { "b4_gain", -2.5f }, { "thresh", -18 }, { "attack_t", 6 }, { "release", 200 },
            { "ratio", 3 }, { "fb", 1 }, { "makeup", 4 }, { "mix", 70 }, { "high_f", 4 }, { "high_boost", 3 },
            { "bandwidth", 8 }, { "attack", 10 }, { "sustain", 30 }, { "tdrive", 25 }, { "cdrive", 4 },
            { "hardness", 40 }, { "os", 1 } } },
    };
    return list;
}
}

juce::AudioProcessorValueTreeState::ParameterLayout DrumsProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto knob = [&layout] (const String& id, const String& name, float lo, float hi, float def, float step, float centre = 0.0f)
    {
        NormalisableRange<float> range (lo, hi, step);
        if (centre > 0.0f) range.setSkewForCentre (centre);
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def));
    };
    auto toggle = [&layout] (const String& id, const String& name, bool def)
    { layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto choice = [&layout] (const String& id, const String& name, const StringArray& items, int def)
    { layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };

    knob ("input", "Entrada dB", -24, 24, 0, 0.1f);
    toggle ("bypass", "Bypass", false);

    // 1. EQ
    toggle ("eq_on", "EQ activo", true);
    const StringArray types { "HP 12", "HP 24", "Low Shelf", "Bell", "High Shelf", "LP 12", "LP 24" };
    const int defType[]    = { 1, 2, 3, 3, 4, 5 };
    const float defFreq[]  = { 30, 90, 350, 1800, 7000, 18000 };
    const float defQ[]     = { 0.71f, 0.71f, 1.2f, 1.0f, 0.71f, 0.71f };
    for (int i = 0; i < numBands; ++i)
    {
        const String p = "b" + String (i + 1) + "_", n = "EQ" + String (i + 1) + " ";
        toggle (p + "on", n + "activa", i >= 1 && i <= 4);
        choice (p + "type", n + "tipo", types, defType[i]);
        knob (p + "freq", n + "Hz", 20, 20000, defFreq[i], 0.1f, 632.0f);
        knob (p + "gain", n + "dB", -18, 18, 0, 0.1f);
        knob (p + "q", n + "Q", 0.1f, 18.0f, defQ[i], 0.01f, 1.2f);
        toggle (p + "dyn", n + "dinamica", false);
        knob (p + "range", n + "rango dB", -18, 18, -6, 0.1f);
        knob (p + "thr", n + "umbral dB", -60, 0, -24, 0.1f);
    }

    // 2. Compresor
    toggle ("comp_on", "Compresor activo", true);
    knob ("thresh", "Threshold dB", -40, 0, -10, 0.1f);
    choice ("attack_t", "Attack", { "0.03 ms", "0.1 ms", "0.3 ms", "1 ms", "3 ms", "10 ms", "30 ms" }, 5);
    knob ("release", "Release ms", 50, 3000, 150, 1, 300.0f);
    choice ("ratio", "Ratio", { "1.5:1", "2:1", "3:1", "4:1", "6:1", "10:1" }, 3);
    choice ("knee", "Knee", { "Hard", "Med", "Soft" }, 1);
    toggle ("fb", "Feed-Back", false);
    choice ("sc", "Sidechain", { "Libre", "HPF 90", "HPF 150", "Thrust" }, 0);
    knob ("makeup", "Makeup dB", 0, 24, 0, 0.1f);
    knob ("mix", "Mix %", 0, 100, 100, 1);

    // 3. Pultec
    toggle ("pul_on", "Pultec activo", true);
    choice ("low_f", "Low Hz", { "20", "30", "60", "100" }, 2);
    knob ("low_boost", "Low Boost", 0, 10, 0, 0.1f);
    knob ("low_att", "Low Atten", 0, 10, 0, 0.1f);
    choice ("high_f", "High kHz", { "3", "4", "5", "8", "10", "12", "16" }, 3);
    knob ("high_boost", "High Boost", 0, 10, 0, 0.1f);
    knob ("bandwidth", "Bandwidth", 0, 10, 5, 0.1f);
    choice ("att_f", "Atten Sel kHz", { "5", "10", "20" }, 1);
    knob ("high_att", "High Atten", 0, 10, 0, 0.1f);

    // 4. Transitorios
    toggle ("trans_on", "Transient activo", true);
    knob ("attack", "Transient Attack", -100, 100, 0, 1);
    knob ("sustain", "Transient Sustain", -100, 100, 0, 1);
    knob ("tdrive", "Transient Drive", 0, 100, 0, 1);

    // 5. Clipper
    toggle ("clip_on", "Clipper activo", true);
    knob ("cdrive", "Clip Drive dB", 0, 24, 0, 0.1f);
    knob ("hardness", "Soft-Hard %", 0, 100, 70, 1);
    knob ("ceiling", "Ceiling dB", -12, 0, -0.3f, 0.1f);
    choice ("os", "Oversampling", { "Off", "2x", "4x" }, 0);
    return layout;
}

DrumsProcessor::DrumsProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "SNOOPDRUMS", createLayout())
{
    for (int i = 0; i < numSmoothed; ++i)
        raw[(size_t) i] = state.getRawParameterValue (smoothedIds[i]);
    for (int i = 0; i < numBands; ++i)
    {
        const juce::String p = "b" + juce::String (i + 1) + "_";
        auto get = [this, &p] (const char* s) { return state.getRawParameterValue (p + s); };
        bandParams[(size_t) i] = { get ("on"), get ("type"), get ("freq"), get ("gain"),
                                   get ("q"), get ("dyn"), get ("range"), get ("thr") };
    }
}

juce::AudioProcessorParameter* DrumsProcessor::getBypassParameter() const { return state.getParameter ("bypass"); }

bool DrumsProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
        return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

drums::BandSettings DrumsProcessor::bandSettings (int i) const
{
    const auto& p = bandParams[(size_t) i];
    drums::BandSettings s;
    s.on = p.on->load() > 0.5f;
    s.type = juce::roundToInt (p.type->load());
    s.freq = p.freq->load();
    s.gain = p.gain->load();
    s.q = p.q->load();
    s.dynamic = p.dyn->load() > 0.5f;
    s.range = p.range->load();
    s.threshold = p.thr->load();
    return s;
}

drums::PultecSettings DrumsProcessor::pultecSettings() const
{
    auto pick = [this] (const char* id, const float* table, int size)
    { return table[juce::jlimit (0, size - 1, juce::roundToInt (value (id)))]; };
    return { pick ("low_f", lowFreqs, 4), value ("low_boost"), value ("low_att"),
             pick ("high_f", highFreqs, 7), value ("high_boost"), value ("bandwidth"),
             pick ("att_f", attenFreqs, 3), value ("high_att") };
}

float DrumsProcessor::target (int i) const
{
    const float v = raw[(size_t) i]->load();
    switch (i)
    {
        case sIn: case sMakeup: case sClipDrive: case sCeiling: return drums::fromDb (v);
        case sMix: case sAttack: case sSustain: case sTDrive: case sHardness: return v * 0.01f;
        default: return v;
    }
}

int DrumsProcessor::latencyFor (int mode) const
{
    if (mode == 0 || oversamplers[0] == nullptr) return 0;
    return juce::roundToInt (oversamplers[(size_t) mode - 1]->getLatencyInSamples());
}

void DrumsProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    for (size_t i = 0; i < 2; ++i)
    {
        // Filtros IIR de fase mínima: pocos samples de latencia
        oversamplers[i] = std::make_unique<juce::dsp::Oversampling<float>> (
            2, i + 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversamplers[i]->initProcessing (maxChunk);
    }
    for (auto& b : bands) b.prepare (sampleRate);
    transient.prepare (sampleRate);
    monoScratch.setSize (1, maxChunk);

    for (int i = 0; i < numSmoothed; ++i)
    {
        smoothed[(size_t) i].reset (sampleRate, 0.02);
        smoothed[(size_t) i].setCurrentAndTargetValue (target (i));
    }
    osMode = juce::roundToInt (value ("os"));
    latency = latencyFor (osMode);
    pendingLatency = latency;
    setLatencySamples (latency);
    reset();
}

void DrumsProcessor::reset()
{
    for (auto& b : bands) b.reset();
    compressor.reset();
    pultec.reset();
    transient.reset();
    for (auto& o : oversamplers) if (o != nullptr) o->reset();
    for (auto& d : dryLine) d.fill (0.0f);
    compReduction = 0.0f; clipReduction = 0.0f; outputPeak = 0.0f;
}

void DrumsProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    const int numOut = juce::jmin (getTotalNumOutputChannels(), buffer.getNumChannels());
    if (total == 0 || numOut == 0 || oversamplers[0] == nullptr) return;
    if (getTotalNumInputChannels() == 1 && numOut > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, total);

    const int mode = juce::jlimit (0, 2, juce::roundToInt (value ("os")));
    if (mode != osMode)
    {
        osMode = mode;
        if (mode > 0) oversamplers[(size_t) mode - 1]->reset();
        latency = latencyFor (mode);
        pendingLatency = latency;
        triggerAsyncUpdate();   // avisa a FL Studio fuera del hilo de audio
    }

    for (int start = 0; start < total; start += maxChunk)
    {
        const int n = juce::jmin (maxChunk, total - start);
        float* left = buffer.getWritePointer (0, start);
        float* right;
        if (numOut > 1) right = buffer.getWritePointer (1, start);
        else { right = monoScratch.getWritePointer (0); juce::FloatVectorOperations::copy (right, left, n); }
        processChunk (left, right, n);
    }
}

void DrumsProcessor::processChunk (float* left, float* right, int n)
{
    for (int i = 0; i < numSmoothed; ++i)
        smoothed[(size_t) i].setTargetValue (target (i));
    auto next = [this] (Smoothed s) { return smoothed[(size_t) s].getNextValue(); };
    const double rate = sr.load();

    float dry[2][maxChunk];
    for (int i = 0; i < n; ++i)
    {
        dry[0][i] = std::isfinite (left[i]) ? left[i] : 0.0f;
        dry[1][i] = std::isfinite (right[i]) ? right[i] : 0.0f;
        const float g = next (sIn);
        left[i] = dry[0][i] * g;
        right[i] = dry[1][i] * g;
    }

    // ---- 1. EQ ----
    for (int b = 0; b < numBands; ++b)
    {
        const bool was = settings[(size_t) b].on;
        settings[(size_t) b] = bandSettings (b);
        if (settings[(size_t) b].on && ! was) bands[(size_t) b].reset();
    }
    int position = scopePosition.load();
    for (int i = 0; i < n; ++i)
    {
        const float on = next (sEqOn);
        float l = left[i], r = right[i];
        for (size_t b = 0; b < numBands; ++b)
        {
            if (! settings[b].on) continue;
            if (i % updateEvery == 0) bands[b].update (settings[b], rate);
            bands[b].process (settings[b], l, r);
        }
        left[i] += (l - left[i]) * on;
        right[i] += (r - right[i]) * on;
        scope[(size_t) position].store (0.5f * (left[i] + right[i]), std::memory_order_relaxed);
        position = (position + 1) % scopeSize;
    }
    scopePosition = position;
    for (size_t b = 0; b < numBands; ++b)
        dynamicGain[b] = settings[b].on ? bands[b].offset : 0.0f;

    // ---- 2. Compresor ----
    compressor.set (rate, value ("thresh"), attackTimes[juce::roundToInt (value ("attack_t"))], value ("release"),
                    ratios[juce::roundToInt (value ("ratio"))], knees[juce::roundToInt (value ("knee"))],
                    value ("fb") > 0.5f, juce::roundToInt (value ("sc")));
    float maxGr = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float on = next (sCompOn), makeup = next (sMakeup), mix = next (sMix);
        const float gain = compressor.process (left[i], right[i]) * makeup;
        const float total = 1.0f + (gain - 1.0f) * mix * on;
        left[i] *= total;
        right[i] *= total;
        maxGr = juce::jmax (maxGr, compressor.gr * on);
    }
    compReduction = maxGr;

    // ---- 3. Pultec y 4. Transitorios ----
    pultec.set (pultecSettings(), rate);
    for (int i = 0; i < n; ++i)
    {
        const float pulOn = next (sPulOn);
        float l = left[i], r = right[i];
        pultec.process (l, r);
        left[i] += (l - left[i]) * pulOn;
        right[i] += (r - right[i]) * pulOn;

        const float on = next (sTransOn), attack = next (sAttack), sustain = next (sSustain), drive = next (sTDrive) * on;
        l = drums::warm (left[i], drive);
        r = drums::warm (right[i], drive);
        const float g = transient.process (juce::jmax (std::abs (l), std::abs (r)), attack, sustain);
        left[i] = l * (1.0f + (g - 1.0f) * on);
        right[i] = r * (1.0f + (g - 1.0f) * on);
    }

    // ---- 5. Clipper ----
    float drive[maxChunk], ceiling[maxChunk], hard[maxChunk], on[maxChunk];
    for (int i = 0; i < n; ++i)
    {
        drive[i] = next (sClipDrive);
        ceiling[i] = next (sCeiling);
        hard[i] = next (sHardness);
        on[i] = next (sClipOn);
    }
    float before = 0.0f, after = 0.0f;
    auto shape = [&] (float* data, size_t length, int factor)
    {
        for (size_t s = 0; s < length; ++s)
        {
            const size_t i = s / (size_t) factor;
            const float x = data[s], driven = x * drive[i];
            const float y = drums::clip (driven, ceiling[i], hard[i]);
            if (on[i] > 0.0f) { before = juce::jmax (before, std::abs (driven)); after = juce::jmax (after, std::abs (y)); }
            data[s] = x + (y - x) * on[i];
        }
    };
    if (osMode == 0)
    {
        shape (left, (size_t) n, 1);
        shape (right, (size_t) n, 1);
    }
    else
    {
        float* channels[] = { left, right };
        juce::dsp::AudioBlock<float> block (channels, 2, (size_t) n);
        auto& os = *oversamplers[(size_t) osMode - 1];
        auto up = os.processSamplesUp (block);
        for (size_t c = 0; c < 2; ++c)
            shape (up.getChannelPointer (c), up.getNumSamples(), 1 << osMode);
        os.processSamplesDown (block);
    }
    clipReduction = before > after && after > 0.0f ? drums::toDb (before) - drums::toDb (after) : 0.0f;

    // ---- Salida: el techo se garantiza y el bypass queda alineado ----
    float peak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float bypass = next (sBypass);
        float* out[] = { left + i, right + i };
        for (size_t c = 0; c < 2; ++c)
        {
            float y = *out[c];
            // El filtro de sobremuestreo puede rebasar: recorte final al Ceiling
            if (on[i] >= 1.0f) y = juce::jlimit (-ceiling[i], ceiling[i], y);
            dryLine[c][(size_t) dryWrite] = dry[c][i];
            const float delayed = dryLine[c][(size_t) ((dryWrite - latency) & 255)];
            y += (delayed - y) * bypass;
            if (! std::isfinite (y)) y = 0.0f;
            *out[c] = y;
            peak = juce::jmax (peak, std::abs (y));
        }
        dryWrite = (dryWrite + 1) & 255;
    }
    outputPeak = juce::jmax (peak, outputPeak.load() * 0.9f);

    if (getTotalNumOutputChannels() == 1)
        for (int i = 0; i < n; ++i) left[i] = 0.5f * (left[i] + right[i]);
}

juce::StringArray DrumsProcessor::presetNames()
{
    juce::StringArray names;
    for (const auto& p : presetList()) names.add (p.name);
    return names;
}

void DrumsProcessor::setValue (const juce::String& id, float v)
{
    if (auto* param = state.getParameter (id))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (v));
        param->endChangeGesture();
    }
}

void DrumsProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presetList().size())) return;
    for (auto* p : getParameters())
        if (p != getBypassParameter())
            p->setValueNotifyingHost (p->getDefaultValue());
    for (const auto& s : presetList()[(size_t) index].values)
        setValue (s.id, s.value);
}

void DrumsProcessor::getStateInformation (juce::MemoryBlock& data)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, data);
}

void DrumsProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* DrumsProcessor::createEditor() { return new DrumsEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DrumsProcessor(); }
