#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
const float baxLowFreqs[]  = { 40.0f, 74.0f, 131.0f, 230.0f, 361.0f };
const float baxHighFreqs[] = { 1600.0f, 3500.0f, 7100.0f, 12000.0f, 18000.0f };
const float lowCutFreqs[]  = { 20.0f, 12.0f, 18.0f, 24.0f, 30.0f, 36.0f, 45.0f, 54.0f };      // 0 = OUT
const float highCutFreqs[] = { 20000.0f, 20000.0f, 18000.0f, 16000.0f, 12600.0f, 11100.0f, 9000.0f, 7500.0f };
const char* const msNames[] = { "low", "mud", "pres", "air" };

struct Setting { const char* id; float value; };
struct Preset { const char* name; std::vector<Setting> values; };
const std::vector<Preset>& presetList()
{
    static const std::vector<Preset> list {
        { "Inicial (transparente)", {} },
        { "Urbano / Trap", { { "gain", -3 }, { "sat_mode", 0 }, { "drive", 30 }, { "m_low", 1 }, { "m_mud", -1.5f },
                             { "s_air", 1.5f }, { "bax_lf", 1 }, { "bax_low", 1 }, { "bax_high", 1 }, { "width", 110 },
                             { "cdrive", 5 }, { "os", 1 }, { "ceiling", -1 } } },
        { "Pop brillante", { { "gain", -3 }, { "sat_mode", 3 }, { "drive", 25 }, { "m_mud", -1 }, { "m_pres", 0.5f },
                             { "s_air", 2 }, { "bax_high", 1.5f }, { "bax_hf", 3 }, { "width", 115 },
                             { "cdrive", 4 }, { "os", 1 }, { "ceiling", -1 } } },
        { "Calido y pegado", { { "gain", -3 }, { "sat_mode", 1 }, { "drive", 40 }, { "sat_mix", 70 }, { "m_mud", -1 },
                               { "bax_low", 1 }, { "bax_high", -0.5f }, { "cdrive", 3 }, { "curve", 0 }, { "os", 2 },
                               { "ceiling", -1 } } },
    };
    return list;
}
}

juce::AudioProcessorValueTreeState::ParameterLayout MasterProcessor::createLayout()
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

    toggle ("bypass", "Bypass general", false);

    toggle ("gain_on", "Balance activo", true);
    knob ("gain", "Entrada dB", -24, 12, 0, 0.1f);
    knob ("balance", "Balance", -100, 100, 0, 1);

    toggle ("sat_on", "Saturador activo", true);
    choice ("sat_mode", "Modo", { "Tape", "Tube", "Warm", "American" }, 0);
    knob ("drive", "Drive", 0, 100, 20, 1);
    knob ("sat_mix", "Mix", 0, 100, 100, 1);
    knob ("sat_out", "Compensacion dB", -6, 6, 0, 0.1f);

    toggle ("ms_on", "EQ Mid Side activo", true);
    const char* bandNames[] = { "Sub/Low", "Mud", "Presencia", "Air" };
    for (auto* prefix : { "m_", "s_" })
        for (int b = 0; b < 4; ++b)
            knob (String (prefix) + msNames[b], String (prefix[0] == 'm' ? "Mid " : "Side ") + bandNames[b], -3, 4, 0, 0.1f);
    toggle ("side_lock", "Proteger graves del Side", true);

    toggle ("bax_on", "Baxandall activo", true);
    choice ("bax_lf", "Bax graves Hz", { "40", "74", "131", "230", "361" }, 1);
    knob ("bax_low", "Bax graves dB", -4, 4, 0, 0.1f);
    choice ("bax_hf", "Bax agudos Hz", { "1.6k", "3.5k", "7.1k", "12k", "18k" }, 2);
    knob ("bax_high", "Bax agudos dB", -4, 4, 0, 0.1f);
    choice ("bax_lc", "Low Cut Hz", { "OUT", "12", "18", "24", "30", "36", "45", "54" }, 0);
    choice ("bax_hc", "Hi Cut", { "OUT", "20k", "18k", "16k", "12.6k", "11.1k", "9k", "7.5k" }, 0);

    toggle ("width_on", "Estereo activo", true);
    knob ("width", "Stereo Width %", 0, 200, 100, 1);
    toggle ("safe_bass", "Safe Bass", true);
    knob ("safe_freq", "Safe Bass Hz", 20, 500, 120, 1, 120.0f);

    toggle ("clip_on", "Clipper activo", true);
    knob ("cdrive", "Clip Drive dB", 0, 18, 0, 0.1f);
    knob ("ceiling", "Ceiling dB", -6, 0, -0.3f, 0.1f);
    choice ("curve", "Curva", { "Soft", "Hard" }, 0);
    choice ("os", "Oversampling", { "Off", "2x", "4x" }, 0);
    knob ("output", "Salida dB", -24, 0, 0, 0.1f);
    return layout;
}

MasterProcessor::MasterProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "SNOOPMASTER", createLayout()) {}

juce::AudioProcessorParameter* MasterProcessor::getBypassParameter() const { return state.getParameter ("bypass"); }

bool MasterProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

float MasterProcessor::msGain (bool side, int band) const
{
    float g = juce::jlimit (-3.0f, 4.0f, value (juce::String (side ? "s_" : "m_") + msNames[band]));
    if (side && band == 0 && value ("side_lock") > 0.5f) g = juce::jmax (0.0f, g);
    return g;
}

float MasterProcessor::target (int i) const
{
    switch (i)
    {
        case sBypass:    return value ("bypass");
        case sGainOn:    return value ("gain_on");
        case sInput:     return master::fromDb (value ("gain"));
        case sBalance:   return value ("balance") * 0.01f;
        case sSatOn:     return value ("sat_on");
        case sDrive:     return value ("drive") * 0.01f;
        case sSatMix:    return value ("sat_mix") * 0.01f;
        case sSatOut:    return master::fromDb (value ("sat_out"));
        case sMsOn:      return value ("ms_on");
        case sBaxOn:     return value ("bax_on");
        case sWidthOn:   return value ("width_on");
        case sLowCut:    return value ("bax_lc") > 0.5f ? 1.0f : 0.0f;
        case sHighCut:   return value ("bax_hc") > 0.5f ? 1.0f : 0.0f;
        case sWidth:     return value ("width") * 0.01f;
        case sSafe:      return value ("safe_bass") > 0.5f ? 0.0f : 1.0f;
        case sListenMid:  return listen.load() == 1 && ! isNonRealtime() ? 1.0f : 0.0f;
        case sListenSide: return listen.load() == 2 && ! isNonRealtime() ? 1.0f : 0.0f;
        case sClipOn:    return value ("clip_on");
        case sClipDrive: return master::fromDb (value ("cdrive"));
        case sCeiling:   return master::fromDb (value ("ceiling"));
        default:         return master::fromDb (value ("output"));
    }
}

void MasterProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    satStage.prepare();
    clipStage.prepare();
    satStage.mode = 1;                                   // el saturador trabaja siempre a 2x
    clipStage.mode = juce::roundToInt (value ("os"));
    latency = satStage.latency (1) + clipStage.latency (clipStage.mode);
    pendingLatency = latency;
    setLatencySamples (latency);
    loudness.prepare (sampleRate);
    dcCoefs = master::Coefs::make (master::Shape::highPass, 8.0, 0.707, 0.0, sampleRate);
    monoScratch.setSize (1, maxChunk);
    for (int i = 0; i < numSmoothed; ++i)
    {
        smoothed[(size_t) i].reset (sampleRate, 0.02);
        smoothed[(size_t) i].setCurrentAndTargetValue (target (i));
    }
    reset();
}

void MasterProcessor::reset()
{
    satStage.reset(); clipStage.reset();
    for (size_t c = 0; c < 2; ++c)
    {
        satTone[c].reset(); dcIn[c].reset(); baxLow[c].reset(); baxHigh[c].reset(); lowCut[c].reset(); highCut[c].reset();
        for (auto& f : msFilters[c]) f.reset();
        bypassLine[c].fill (0.0f);
    }
    widener.reset();
    loudness.reset();
    corrLR = corrLL = corrRR = 0.0f;
    inputPeak = 0.0f; outputPeak = 0.0f; clipReduction = 0.0f; correlation = 1.0f;
}

void MasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    const int numOut = juce::jmin (getTotalNumOutputChannels(), buffer.getNumChannels());
    if (total == 0 || numOut == 0 || satStage.os[0] == nullptr) return;
    if (getTotalNumInputChannels() == 1 && numOut > 1) buffer.copyFrom (1, 0, buffer, 0, 0, total);

    const int osMode = juce::jlimit (0, 2, juce::roundToInt (value ("os")));
    if (osMode != clipStage.mode)
    {
        clipStage.setMode (osMode);
        latency = satStage.latency (1) + clipStage.latency (osMode);
        pendingLatency = latency;
        triggerAsyncUpdate();
    }
    if (resetLoudness.exchange (false)) loudness.reset();

    for (int start = 0; start < total; start += maxChunk)
    {
        const int n = juce::jmin (maxChunk, total - start);
        float* left = buffer.getWritePointer (0, start);
        float* right;
        if (numOut > 1) right = buffer.getWritePointer (1, start);
        else { right = monoScratch.getWritePointer (0); juce::FloatVectorOperations::copy (right, left, n); }
        processChunk (left, right, n);
        if (numOut == 1) for (int i = 0; i < n; ++i) left[i] = 0.5f * (left[i] + right[i]);
    }
}

void MasterProcessor::processChunk (float* left, float* right, int n)
{
    for (int i = 0; i < numSmoothed; ++i) smoothed[(size_t) i].setTargetValue (target (i));
    auto fill = [this, n] (Smoothed s, float* dest) { for (int i = 0; i < n; ++i) dest[i] = smoothed[(size_t) s].getNextValue(); };
    float* io[2] = { left, right };
    float dry[2][maxChunk], a[maxChunk], b[maxChunk], c[maxChunk], d[maxChunk];

    // ---- 1. Balance / ganancia ----
    fill (sGainOn, a); fill (sInput, b); fill (sBalance, c);
    float peakIn = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        for (size_t ch = 0; ch < 2; ++ch)
        {
            if (! std::isfinite (io[ch][i])) io[ch][i] = 0.0f;
            dry[ch][i] = io[ch][i];
            const float pan = ch == 0 ? juce::jmin (1.0f, 1.0f - c[i]) : juce::jmin (1.0f, 1.0f + c[i]);
            io[ch][i] *= 1.0f + (b[i] * pan - 1.0f) * a[i];
            peakIn = juce::jmax (peakIn, std::abs (io[ch][i]));
        }
    }
    inputPeak = juce::jmax (peakIn, inputPeak.load() * 0.9f);

    // ---- 2. Saturador (2x, mezcla paralela en fase) ----
    fill (sSatOn, a); fill (sDrive, b); fill (sSatMix, c); fill (sSatOut, d);
    const int satMode = juce::roundToInt (value ("sat_mode"));
    satStage.process (left, right, n, a, [&] (float x, size_t, int i)
    {
        const float wet = master::saturate (x, satMode, b[i]) * d[i];
        return x + (wet - x) * c[i];
    });
    const auto tone = master::toneFor (satMode, value ("drive") * 0.01f * value ("sat_mix") * 0.01f, sr);
    for (int i = 0; i < n; ++i)
        for (size_t ch = 0; ch < 2; ++ch)
        {
            float y = satTone[ch].process (tone, io[ch][i]);
            if (satMode == 1) y = dcIn[ch].process (dcCoefs, y);   // la asimetría genera DC
            io[ch][i] += (y - io[ch][i]) * a[i];
        }

    // ---- 3. EQ Mid/Side ----
    std::array<std::array<master::Coefs, 4>, 2> ms;
    for (int side = 0; side < 2; ++side)
    {
        using master::Coefs; using master::Shape;
        ms[(size_t) side] = { Coefs::make (Shape::lowShelf, 90.0, 0.65, msGain (side == 1, 0), sr),
                              Coefs::make (Shape::bell, 300.0, 0.8, msGain (side == 1, 1), sr),
                              Coefs::make (Shape::bell, 3500.0, 0.6, msGain (side == 1, 2), sr),
                              Coefs::make (Shape::highShelf, 11000.0, 0.65, msGain (side == 1, 3), sr) };
    }
    fill (sMsOn, a);
    for (int i = 0; i < n; ++i)
    {
        float m = 0.5f * (left[i] + right[i]), s = 0.5f * (left[i] - right[i]);
        for (size_t f = 0; f < 4; ++f)
        {
            m = msFilters[0][f].process (ms[0][f], m);
            s = msFilters[1][f].process (ms[1][f], s);
        }
        left[i] += (m + s - left[i]) * a[i];
        right[i] += (m - s - right[i]) * a[i];
    }

    // ---- 4. Baxandall ----
    const auto lowShelf = master::Coefs::make (master::Shape::lowShelf,
        baxLowFreqs[juce::roundToInt (value ("bax_lf"))], 0.5, value ("bax_low"), sr);
    const auto highShelf = master::Coefs::make (master::Shape::highShelf,
        baxHighFreqs[juce::roundToInt (value ("bax_hf"))], 0.5, value ("bax_high"), sr);
    const auto lowPassOut = master::Coefs::make (master::Shape::highPass,
        lowCutFreqs[juce::roundToInt (value ("bax_lc"))], 0.707, 0.0, sr);
    const auto highPassOut = master::Coefs::make (master::Shape::lowPass,
        highCutFreqs[juce::roundToInt (value ("bax_hc"))], 0.707, 0.0, sr);
    fill (sBaxOn, a); fill (sLowCut, b); fill (sHighCut, c);
    for (int i = 0; i < n; ++i)
        for (size_t ch = 0; ch < 2; ++ch)
        {
            float y = baxHigh[ch].process (highShelf, baxLow[ch].process (lowShelf, io[ch][i]));
            y += (lowCut[ch].process (lowPassOut, y) - y) * b[i];
            y += (highCut[ch].process (highPassOut, y) - y) * c[i];
            io[ch][i] += (y - io[ch][i]) * a[i];
        }

    // ---- 5. Ancho estéreo y Safe Bass ----
    widener.set (value ("safe_freq"), sr);
    fill (sWidthOn, a); fill (sWidth, b); fill (sSafe, c);
    for (int i = 0; i < n; ++i)
    {
        float l = left[i], r = right[i];
        widener.process (l, r, b[i], c[i]);
        left[i] += (l - left[i]) * a[i];
        right[i] += (r - right[i]) * a[i];
    }

    // ---- 6. Clipper y fader final ----
    fill (sClipOn, a); fill (sClipDrive, b); fill (sCeiling, c);
    const float hardness = value ("curve") > 0.5f ? 1.0f : 0.4f;
    float before = 0.0f, after = 0.0f;
    clipStage.process (left, right, n, a, [&] (float x, size_t, int i)
    {
        const float driven = x * b[i];
        const float y = drums::clip (driven, c[i], hardness);
        before = juce::jmax (before, std::abs (driven));
        after = juce::jmax (after, std::abs (y));
        return y;
    });
    clipReduction = before > after && after > 0.0f ? drums::toDb (before) - drums::toDb (after) : 0.0f;

    float bypass[maxChunk];
    fill (sOutput, d); fill (sBypass, bypass);
    float listenMid[maxChunk], listenSide[maxChunk];
    fill (sListenMid, listenMid); fill (sListenSide, listenSide);
    float peak = 0.0f;
    const float decay = std::exp (-1.0f / (0.3f * (float) sr));
    for (int i = 0; i < n; ++i)
    {
        for (size_t ch = 0; ch < 2; ++ch)
        {
            float y = io[ch][i];
            if (a[i] >= 1.0f) y = juce::jlimit (-c[i], c[i], y);   // el filtro de sobremuestreo puede rebasar
            y *= d[i];
            bypassLine[ch][(size_t) bypassWrite] = dry[ch][i];
            const float delayed = bypassLine[ch][(size_t) ((bypassWrite - latency) & 127)];
            y += (delayed - y) * bypass[i];
            if (! std::isfinite (y)) y = 0.0f;
            io[ch][i] = y;
            peak = juce::jmax (peak, std::abs (y));
        }
        bypassWrite = (bypassWrite + 1) & 127;
        loudness.process (left[i], right[i]);
        corrLR = decay * corrLR + (1.0f - decay) * left[i] * right[i];
        corrLL = decay * corrLL + (1.0f - decay) * left[i] * left[i];
        corrRR = decay * corrRR + (1.0f - decay) * right[i] * right[i];

        // Auriculares del EQ: solo cambia lo que se oye, los medidores siguen midiendo la mezcla
        const float m = 0.5f * (left[i] + right[i]), s = 0.5f * (left[i] - right[i]);
        left[i] += (m - left[i]) * listenMid[i] + (s - left[i]) * listenSide[i];
        right[i] += (m - right[i]) * listenMid[i] + (s - right[i]) * listenSide[i];
    }
    outputPeak = juce::jmax (peak, outputPeak.load() * 0.9f);
    const float power = std::sqrt (corrLL * corrRR);
    correlation = power > 1.0e-8f ? juce::jlimit (-1.0f, 1.0f, corrLR / power) : 1.0f;
    momentary = loudness.momentary;
    shortTerm = loudness.shortTerm;
    integrated = loudness.integrated;
}

juce::StringArray MasterProcessor::presetNames()
{
    juce::StringArray names;
    for (const auto& p : presetList()) names.add (p.name);
    return names;
}

void MasterProcessor::setValue (const juce::String& id, float v)
{
    if (auto* param = state.getParameter (id))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (v));
        param->endChangeGesture();
    }
}

void MasterProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presetList().size())) return;
    for (auto* p : getParameters())
        if (p != getBypassParameter()) p->setValueNotifyingHost (p->getDefaultValue());
    for (const auto& s : presetList()[(size_t) index].values) setValue (s.id, s.value);
}

void MasterProcessor::getStateInformation (juce::MemoryBlock& data)
{
    if (auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, data);
}

void MasterProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType())) state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* MasterProcessor::createEditor() { return new MasterEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MasterProcessor(); }
