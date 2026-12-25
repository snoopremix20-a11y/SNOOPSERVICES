// SNOOPSERVICES MASTER - procesado (implementación propia, sin lookahead)
#pragma once
#include "../../drums/Source/Dsp.h"   // Coefs, Svf, clip
#include <memory>
#include <vector>

namespace master
{
using drums::Coefs;
using drums::Shape;
using drums::Svf;
using drums::fromDb;

// ---------------- Saturación suave: ganancia unidad en señales bajas, nunca recorta en duro ----------------
// modo: 0 Tape, 1 Tube, 2 Warm, 3 American; drive 0..1
inline float saturate (float x, int mode, float drive)
{
    const float g = 0.35f + drive * 1.65f;
    const float v = g * x;
    switch (mode)
    {
        case 0:  return std::tanh (v) / g;
        case 1:
        {
            constexpr float bias = 0.22f;
            const float t = std::tanh (bias);
            return (std::tanh (v + bias) - t) / (g * (1.0f - t * t));
        }
        case 2:  return v / std::sqrt (1.0f + v * v) / g;
        default: return v / std::pow (1.0f + std::pow (std::abs (v), 2.5f), 0.4f) / g;
    }
}

// Color tonal sutil de cada modo
inline Coefs toneFor (int mode, float drive, double sr)
{
    switch (mode)
    {
        case 0:  return Coefs::make (Shape::highShelf, 9000.0, 0.6, -1.2 * drive, sr);
        case 1:  return Coefs::make (Shape::bell, 2500.0, 0.5, 0.5 * drive, sr);
        case 2:  return Coefs::make (Shape::lowShelf, 180.0, 0.6, 1.0 * drive, sr);
        default: return Coefs::make (Shape::highShelf, 4500.0, 0.6, 0.9 * drive, sr);
    }
}

// ---------------- Etapa con sobremuestreo opcional, latencia entera y bypass alineado ----------------
struct Stage
{
    static constexpr int maxChunk = 512;
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 2> os;
    std::array<std::array<float, 64>, 2> line {};
    int write = 0, mode = 0;
    bool idle = true;

    void prepare()
    {
        for (size_t i = 0; i < 2; ++i)
        {
            os[i] = std::make_unique<juce::dsp::Oversampling<float>> (
                2, i + 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
            os[i]->initProcessing (maxChunk);
        }
        reset();
    }
    void reset()
    {
        for (auto& o : os) if (o != nullptr) o->reset();
        for (auto& l : line) l.fill (0.0f);
        idle = true;
    }
    int latency (int m) const { return m == 0 || os[0] == nullptr ? 0 : juce::roundToInt (os[(size_t) m - 1]->getLatencyInSamples()); }
    void setMode (int m) { if (m != mode) { mode = m; reset(); } }

    // on[i] = mezcla del módulo (0..1); fn(dato, canal, índice a frecuencia base) procesa una muestra
    template <typename Fn>
    void process (float* left, float* right, int n, const float* on, Fn&& fn)
    {
        float* io[2] = { left, right };
        const int delay = latency (mode);
        float dry[2][maxChunk];
        bool active = false;
        for (int i = 0; i < n; ++i)
        {
            active = active || on[i] > 0.0f;
            for (size_t c = 0; c < 2; ++c)
            {
                line[c][(size_t) write] = io[c][i];
                dry[c][i] = line[c][(size_t) ((write - delay) & 63)];
            }
            write = (write + 1) & 63;
        }
        if (! active)
        {
            for (size_t c = 0; c < 2; ++c) juce::FloatVectorOperations::copy (io[c], dry[c], n);
            idle = true;
            return;
        }
        if (mode == 0)
        {
            for (size_t c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i) io[c][i] = fn (io[c][i], c, i);
        }
        else
        {
            auto& o = *os[(size_t) mode - 1];
            if (idle) o.reset();
            juce::dsp::AudioBlock<float> block (io, 2, (size_t) n);
            auto up = o.processSamplesUp (block);
            for (size_t c = 0; c < 2; ++c)
            {
                auto* d = up.getChannelPointer (c);
                for (size_t s = 0; s < up.getNumSamples(); ++s) d[s] = fn (d[s], c, (int) (s >> mode));
            }
            o.processSamplesDown (block);
        }
        idle = false;
        for (size_t c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
                io[c][i] = dry[c][i] + (io[c][i] - dry[c][i]) * on[i];
    }
};

// ---------------- Cruce Linkwitz-Riley de 24 dB ----------------
struct Split
{
    Coefs lp, hp;
    Svf l1, l2, h1, h2;
    void set (double f, double sr)
    {
        lp = Coefs::make (Shape::lowPass, f, 0.7071, 0.0, sr);
        hp = Coefs::make (Shape::highPass, f, 0.7071, 0.0, sr);
    }
    void reset() { l1.reset(); l2.reset(); h1.reset(); h2.reset(); }
    void process (float x, float& low, float& high)
    {
        low = l2.process (lp, l1.process (lp, x));
        high = h2.process (hp, h1.process (hp, x));
    }
};

// Ensanchado en 3 bandas sobre la señal lateral; el centro recibe la misma fase
struct Widener3
{
    Split sideLow, sideHigh, lowComp, midLow, midHigh;
    void set (double f1, double f2, double sr)
    {
        sideLow.set (f1, sr); midLow.set (f1, sr);
        sideHigh.set (f2, sr); midHigh.set (f2, sr); lowComp.set (f2, sr);
    }
    void reset() { sideLow.reset(); sideHigh.reset(); lowComp.reset(); midLow.reset(); midHigh.reset(); }
    void process (float& left, float& right, float wLow, float wMid, float wHigh)
    {
        float m = 0.5f * (left + right);
        const float s = 0.5f * (left - right);
        float a, b;
        midLow.process (m, a, b);  m = a + b;
        midHigh.process (m, a, b); m = a + b;

        float low, rest, mid, high;
        sideLow.process (s, low, rest);
        sideHigh.process (rest, mid, high);
        lowComp.process (low, a, b); low = a + b;
        const float side = low * wLow + mid * wMid + high * wHigh;
        left = m + side;
        right = m - side;
    }
};

// ---------------- Medidor de sonoridad ITU-R BS.1770 ----------------
struct Loudness
{
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        double process (double x)
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        void clear() { z1 = z2 = 0; }
    };
    std::array<Biquad, 2> shelf, highPass;
    std::array<double, 30> blocks {};
    std::array<int, 1000> histogram {};   // bloques de 400 ms desde -70 LUFS, paso 0,1
    double sum = 0.0;
    int count = 0, blockLength = 4800, index = 0, filled = 0;
    float momentary = -100.0f, shortTerm = -100.0f, integrated = -100.0f;

    void prepare (double sr)
    {
        double K = std::tan (drums::pi * 1681.974450955533 / sr), Q = 0.7071752369554196;
        const double Vh = std::pow (10.0, 3.999843853973347 / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
        double a0 = 1 + K / Q + K * K;
        Biquad s { (Vh + Vb * K / Q + K * K) / a0, 2 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0,
                   2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0 };
        K = std::tan (drums::pi * 38.13547087602444 / sr); Q = 0.5003270373238773;
        a0 = 1 + K / Q + K * K;
        Biquad h { 1, -2, 1, 2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0 };
        shelf = { s, s };
        highPass = { h, h };
        blockLength = (int) (sr * 0.1);
        reset();
    }
    void reset()
    {
        for (auto& f : shelf) f.clear();
        for (auto& f : highPass) f.clear();
        blocks.fill (0.0); histogram.fill (0);
        sum = 0.0; count = index = filled = 0;
        momentary = shortTerm = integrated = -100.0f;
    }
    static double lufs (double power) { return -0.691 + 10.0 * std::log10 (power + 1.0e-12); }
    void process (float l, float r)
    {
        const double a = highPass[0].process (shelf[0].process (l));
        const double b = highPass[1].process (shelf[1].process (r));
        sum += a * a + b * b;
        if (++count < blockLength) return;
        blocks[(size_t) index] = sum / blockLength;
        index = (index + 1) % 30;
        filled = juce::jmin (30, filled + 1);
        sum = 0.0; count = 0;

        auto mean = [this] (int n)
        {
            double t = 0.0;
            for (int i = 1; i <= n; ++i) t += blocks[(size_t) ((index - i + 30) % 30)];
            return t / n;
        };
        if (filled >= 4)
        {
            momentary = (float) lufs (mean (4));
            if (momentary >= -70.0f) ++histogram[(size_t) juce::jlimit (0, 999, (int) ((momentary + 70.0f) * 10.0f))];
            updateIntegrated();
        }
        shortTerm = (float) lufs (mean (juce::jmax (1, filled)));
    }
    void updateIntegrated()
    {
        auto average = [this] (int from)
        {
            double power = 0.0; long total = 0;
            for (int i = juce::jmax (0, from); i < 1000; ++i)
                if (histogram[(size_t) i] > 0)
                {
                    power += histogram[(size_t) i] * std::pow (10.0, (-70.0 + (i + 0.5) * 0.1 + 0.691) / 10.0);
                    total += histogram[(size_t) i];
                }
            return total > 0 ? lufs (power / (double) total) : -100.0;
        };
        const double ungated = average (0);
        integrated = (float) average ((int) ((ungated - 10.0 + 70.0) * 10.0));
    }
};
} // namespace master
