#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
// El orden coincide con el enum Smoothed
const char* const smoothedIds[] = {
    "input", "output", "lowcut", "midair", "highair", "drive", "reduction", "makeup", "width",
    "feedback", "delaymix", "predelay", "revmix",
    "airon", "saton", "compon", "wideon", "delayon", "revon", "bypass" };

// Tiempos del delay en negras (0 = slapback fijo)
const float delayBeats[] = { 0.0f, 0.25f, 0.5f, 0.75f, 2.0f / 3.0f, 1.0f, 2.0f };

struct Preset
{
    const char* name;
    float lowcut, midair, highair, drive, reduction, makeup, limit, width, time, feedback, delaymix, decay, predelay, tone, revmix;
};

const Preset presets[] = {
    //  nombre            HPF  mid high drv  red  gan lim wid tmp  fb  dmix decay pre tone rmix
    { "Voz limpia",        80,  20,  25, 15,  35,  3,  0,  20,  2, 20,   6, 1.4f, 25,  55, 12 },
    { "Pop brillante",    100,  40,  50, 22,  50,  5,  0,  45,  2, 25,  10, 1.8f, 35,  70, 16 },
    { "Urbano / Trap",    110,  35,  40, 40,  60,  7,  0,  40,  3, 35,  16, 1.6f, 20,  50, 12 },
    { "Balada",            90,  25,  35, 18,  45,  4,  0,  35,  5, 30,  12, 3.2f, 55,  50, 25 },
    { "Voz al frente",    100,  30,  30, 35,  65,  8,  1,  15,  0, 10,   8, 0.8f, 10,  50,  7 },
};
}

juce::AudioProcessorValueTreeState::ParameterLayout SnoopProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto knob = [&layout] (const char* id, const char* name, float lo, float hi, float def, const char* unit, float step = 0.1f)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                    NormalisableRange<float> (lo, hi, step), def,
                    AudioParameterFloatAttributes().withLabel (unit)));
    };
    auto toggle = [&layout] (const char* id, const char* name, bool def)
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };

    knob ("input",     "Entrada",          -24.0f, 24.0f,  0.0f, "dB");
    knob ("output",    "Salida",           -24.0f, 12.0f,  0.0f, "dB");
    knob ("lowcut",    "Corte de graves",   20.0f, 300.0f, 80.0f, "Hz", 1.0f);
    knob ("midair",    "Mid Air",            0.0f, 100.0f, 20.0f, "%");
    knob ("highair",   "High Air",           0.0f, 100.0f, 25.0f, "%");
    knob ("drive",     "Saturacion",         0.0f, 100.0f, 15.0f, "%");
    knob ("reduction", "Peak Reduction",     0.0f, 100.0f, 35.0f, "");
    knob ("makeup",    "Ganancia comp",      0.0f, 24.0f,  3.0f, "dB");
    knob ("width",     "Amplitud estereo",   0.0f, 100.0f, 20.0f, "%");
    knob ("feedback",  "Delay feedback",     0.0f, 85.0f, 20.0f, "%");
    knob ("delaymix",  "Delay mezcla",       0.0f, 100.0f,  6.0f, "%");
    knob ("decay",     "Reverb duracion",    0.3f, 6.0f,   1.4f, "s", 0.05f);
    knob ("predelay",  "Reverb pre-delay",   0.0f, 150.0f, 25.0f, "ms", 1.0f);
    knob ("tone",      "Reverb tono",        0.0f, 100.0f, 55.0f, "%");
    knob ("revmix",    "Reverb mezcla",      0.0f, 100.0f, 12.0f, "%");

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "time", 1 }, "Delay tiempo",
                StringArray { "Slap", "1/16", "1/8", "1/8 p", "1/4 t", "1/4", "1/2" }, 2));

    toggle ("limit",   "Modo Limit",     false);
    toggle ("airon",   "Aire activo",    true);
    toggle ("saton",   "Saturador activo", true);
    toggle ("compon",  "Compresor activo", true);
    toggle ("wideon",  "Estereo activo", true);
    toggle ("delayon", "Delay activo",   true);
    toggle ("revon",   "Reverb activa",  true);
    toggle ("bypass",  "Bypass",         false);
    return layout;
}

SnoopProcessor::SnoopProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "SNOOPSERVICES", createLayout())
{
    for (int i = 0; i < numSmoothed; ++i)
        raw[(size_t) i] = state.getRawParameterValue (smoothedIds[i]);
    limitParam = state.getRawParameterValue ("limit");
    timeParam  = state.getRawParameterValue ("time");
    decayParam = state.getRawParameterValue ("decay");
    toneParam  = state.getRawParameterValue ("tone");
}

juce::AudioProcessorParameter* SnoopProcessor::getBypassParameter() const { return state.getParameter ("bypass"); }

bool SnoopProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    const auto out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
        return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

// Convierte el valor del parámetro a la unidad que usa el audio
float SnoopProcessor::target (int i) const
{
    const float v = raw[(size_t) i]->load();
    switch (i)
    {
        case sInput: case sOutput: case sMakeup: return juce::Decibels::decibelsToGain (v);
        case sMid: case sHigh: case sDrive: case sReduction: case sWidth:
        case sFeedback: return v * 0.01f;
        case sDelayMix: case sRevMix: return v * 0.01f;
        case sPre: return juce::jmax (1.0f, v * 0.001f * (float) sr);
        default: return v;
    }
}

void SnoopProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    for (size_t c = 0; c < 2; ++c)
    {
        dcBlock[c].setCutoff (10.0f, sr);
        midAir[c].prepare (sr, 3000.0f);
        highAir[c].prepare (sr, 10000.0f);
    }
    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    oversampler->initProcessing (maxChunk);
    latency = juce::roundToInt (oversampler->getLatencyInSamples());
    setLatencySamples (latency);

    opto.prepare (sr);
    widener.prepare (sr);
    echo.prepare (sr);
    plate.prepare (sr);
    for (auto& d : dryLine) d.prepare (latency + 8);
    monoScratch.setSize (1, maxChunk);

    for (int i = 0; i < numSmoothed; ++i)
    {
        smoothed[(size_t) i].reset (sr, 0.03);
        smoothed[(size_t) i].setCurrentAndTargetValue (target (i));
    }
    reset();
}

void SnoopProcessor::reset()
{
    for (size_t c = 0; c < 2; ++c)
    {
        lowCutA[c].reset(); lowCutB[c].reset(); dcBlock[c].reset();
        midAir[c].reset(); highAir[c].reset();
        dryLine[c].reset();
    }
    if (oversampler != nullptr) oversampler->reset();
    opto.reset(); widener.reset(); echo.reset(); plate.reset();
    gainReduction = 0.0f;
    outputPeak = 0.0f;
}

void SnoopProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = juce::jmin (getTotalNumOutputChannels(), buffer.getNumChannels());
    if (total == 0 || numOut == 0 || oversampler == nullptr) return;

    if (numIn == 1 && numOut > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, total);

    double bpm = 120.0;
    if (auto* head = getPlayHead())
        if (auto position = head->getPosition())
            if (auto tempo = position->getBpm())
                bpm = juce::jlimit (30.0, 400.0, *tempo);

    // FL Studio puede enviar bloques de tamaño variable: se procesa por tramos
    for (int start = 0; start < total; start += maxChunk)
    {
        const int n = juce::jmin (maxChunk, total - start);
        float* left = buffer.getWritePointer (0, start);
        float* right;
        if (numOut > 1) right = buffer.getWritePointer (1, start);
        else { right = monoScratch.getWritePointer (0); juce::FloatVectorOperations::copy (right, left, n); }

        processChunk (left, right, n, bpm);

        if (numOut == 1)
            for (int i = 0; i < n; ++i) left[i] = 0.5f * (left[i] + right[i]);
    }
}

void SnoopProcessor::processChunk (float* left, float* right, int n, double bpm)
{
    for (int i = 0; i < numSmoothed; ++i)
        smoothed[(size_t) i].setTargetValue (target (i));
    auto next = [this] (Smoothed s) { return smoothed[(size_t) s].getNextValue(); };

    float dry[2][maxChunk];
    float* io[2] = { left, right };

    // 1) Entrada, corte de graves y AIRE
    for (int i = 0; i < n; ++i)
    {
        const float inGain = next (sInput), cut = next (sLowCut);
        const float mid = next (sMid), high = next (sHigh), on = next (sAirOn);
        for (size_t c = 0; c < 2; ++c)
        {
            float x = io[c][i];
            if (! std::isfinite (x)) x = 0.0f;
            dry[c][i] = x;
            x *= inGain;
            if ((i & 15) == 0) { lowCutA[c].setCutoff (cut, sr); lowCutB[c].setCutoff (cut, sr); }
            const float filtered = lowCutB[c].hp (lowCutA[c].hp (x));
            const float air = filtered + midAir[c].process (filtered, mid, 1.6f, 0.05f)
                                       + highAir[c].process (filtered, high, 2.6f, 0.02f);
            io[c][i] = x + (air - x) * on;
        }
    }

    // 2) Saturador con sobremuestreo x4
    juce::dsp::AudioBlock<float> block (io, 2, (size_t) n);
    auto up = oversampler->processSamplesUp (block);
    const float driveStart = smoothed[sDrive].getCurrentValue() * smoothed[sSatOn].getCurrentValue();
    smoothed[sDrive].skip (n);
    smoothed[sSatOn].skip (n);
    const float driveEnd = smoothed[sDrive].getCurrentValue() * smoothed[sSatOn].getCurrentValue();
    const auto upLength = up.getNumSamples();
    for (size_t c = 0; c < 2; ++c)
    {
        auto* d = up.getChannelPointer (c);
        for (size_t i = 0; i < upLength; ++i)
            d[i] = snoop::saturate (d[i], driveStart + (driveEnd - driveStart) * (float) i / (float) upLength);
    }
    oversampler->processSamplesDown (block);

    // 3..6) Compresor, estéreo, delay y reverb
    plate.setup (decayParam->load(), toneParam->load() * 0.01f);
    const bool limit = limitParam->load() > 0.5f;
    const int timeIndex = juce::jlimit (0, 6, juce::roundToInt (timeParam->load()));
    const float delaySamples = (float) (sr * (timeIndex == 0 ? 0.11 : delayBeats[timeIndex] * 60.0 / bpm));
    float maxReduction = 0.0f, peak = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        float l = dcBlock[0].hp (left[i]);
        float r = dcBlock[1].hp (right[i]);

        const float compOn = next (sCompOn);
        const float gr = opto.process (juce::jmax (std::abs (l), std::abs (r)), next (sReduction), limit);
        const float compGain = juce::Decibels::decibelsToGain (-gr) * next (sMakeup);
        const float g = 1.0f + (compGain - 1.0f) * compOn;
        l *= g; r *= g;
        maxReduction = juce::jmax (maxReduction, gr * compOn);

        widener.process (l, r, next (sWidth) * next (sWideOn));

        const float delayOn = next (sDelayOn);
        float echoL = 0.0f, echoR = 0.0f;
        echo.process (l * delayOn, r * delayOn, delaySamples, next (sFeedback), echoL, echoR);
        const float delayMix = next (sDelayMix);
        l += echoL * delayMix;
        r += echoR * delayMix;

        const float revOn = next (sRevOn);
        float revL = 0.0f, revR = 0.0f;
        plate.process (0.5f * (l + r) * revOn, next (sPre), revL, revR);
        const float revMix = next (sRevMix);
        l += revL * revMix;
        r += revR * revMix;

        const float outGain = next (sOutput);
        const float bypass = next (sBypass);
        float out[2] = { l * outGain, r * outGain };
        for (size_t c = 0; c < 2; ++c)
        {
            // En bypass la señal seca se retrasa igual que la procesada
            const float delayedDry = latency > 0 ? dryLine[c].read ((float) latency) : dry[c][i];
            dryLine[c].push (dry[c][i]);
            out[c] += (delayedDry - out[c]) * bypass;
            if (! std::isfinite (out[c])) out[c] = 0.0f;
            peak = juce::jmax (peak, std::abs (out[c]));
        }
        left[i] = out[0];
        right[i] = out[1];
    }

    gainReduction = maxReduction;
    outputPeak = juce::jmax (peak, outputPeak.load() * 0.9f);
}

juce::StringArray SnoopProcessor::presetNames()
{
    juce::StringArray names;
    for (const auto& p : presets) names.add (p.name);
    return names;
}

void SnoopProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) std::size (presets))) return;
    const auto& p = presets[index];
    auto set = [this] (const char* id, float value)
    {
        if (auto* param = state.getParameter (id))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 (value));
            param->endChangeGesture();
        }
    };
    set ("lowcut", p.lowcut);     set ("midair", p.midair);   set ("highair", p.highair);
    set ("drive", p.drive);       set ("reduction", p.reduction);
    set ("makeup", p.makeup);     set ("limit", p.limit);     set ("width", p.width);
    set ("time", p.time);         set ("feedback", p.feedback);
    set ("delaymix", p.delaymix); set ("decay", p.decay);     set ("predelay", p.predelay);
    set ("tone", p.tone);         set ("revmix", p.revmix);
    for (auto* id : { "airon", "saton", "compon", "wideon", "delayon", "revon" }) set (id, 1.0f);
}

void SnoopProcessor::getStateInformation (juce::MemoryBlock& data)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, data);
}

void SnoopProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* SnoopProcessor::createEditor() { return new SnoopEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SnoopProcessor(); }
