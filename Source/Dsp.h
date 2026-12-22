// SNOOPSERVICES - procesado de audio (implementación propia)
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <vector>

namespace snoop
{
constexpr float pi = juce::MathConstants<float>::pi;

// Filtro de un polo (TPT), estable a cualquier frecuencia de muestreo
struct OnePole
{
    float g = 0.0f, z = 0.0f;
    void setCutoff (float hz, double sr)
    {
        const float w = std::tan (pi * juce::jmin (hz, (float) sr * 0.45f) / (float) sr);
        g = w / (1.0f + w);
    }
    float lp (float x) { const float v = (x - z) * g; const float y = v + z; z = y + v; return y; }
    float hp (float x) { return x - lp (x); }
    void reset() { z = 0.0f; }
};

inline float timeCoef (float ms, double sr) { return std::exp (-1.0f / (0.001f * ms * (float) sr)); }

// ---------------- AIRE: realce dinámico de medios-agudos y agudos ----------------
struct AirBand
{
    OnePole filter;
    float env = 0.0f, att = 0.0f, rel = 0.0f;

    void prepare (double sr, float hz)
    {
        filter.setCutoff (hz, sr);
        att = timeCoef (2.0f, sr);
        rel = timeCoef (80.0f, sr);
        reset();
    }
    void reset() { filter.reset(); env = 0.0f; }

    // amount 0..1. Lo suave se realza más que lo fuerte, así no se vuelve áspero.
    float process (float x, float amount, float maxGain, float ref)
    {
        const float band = filter.hp (x);
        const float mag = std::abs (band);
        const float c = mag > env ? att : rel;
        env = c * env + (1.0f - c) * mag;
        const float dyn = juce::jlimit (0.45f, 1.4f, std::pow (ref / (env + 1.0e-4f), 0.3f));
        return band * amount * maxGain * dyn;
    }
};

// ---------------- SATURADOR ----------------
inline float saturate (float x, float drive)   // drive 0..1
{
    if (drive <= 0.0f) return x;
    const float g = 1.0f + drive * 8.0f;
    constexpr float bias = 0.15f, ref = 0.25f;
    const float tb = std::tanh (bias);
    const float wet = (std::tanh (g * x + bias) - tb) * ref / (std::tanh (g * ref + bias) - tb);
    const float blend = juce::jmin (1.0f, drive * 5.0f);
    return x + (wet - x) * blend;
}

// ---------------- COMPRESOR ÓPTICO (carácter tipo LA-2A) ----------------
struct Opto
{
    float fast = 0.0f, slow = 0.0f;
    float aF = 0, rF = 0, aS = 0, rS = 0;

    void prepare (double sr)
    {
        aF = timeCoef (10.0f, sr);
        rF = timeCoef (60.0f, sr);
        aS = timeCoef (400.0f, sr);
        rS = timeCoef (1800.0f, sr);
        reset();
    }
    void reset() { fast = slow = 0.0f; }

    // Devuelve la reducción de ganancia en dB (valor positivo)
    float process (float peak, float reduction, bool limit)
    {
        const float level = juce::Decibels::gainToDecibels (peak, -100.0f);
        const float threshold = -reduction * 42.0f;
        const float ratio = limit ? 12.0f : 3.0f;
        constexpr float knee = 10.0f;
        const float over = level - threshold;
        float target = 0.0f;
        if (over >= knee * 0.5f)       target = over * (1.0f - 1.0f / ratio);
        else if (over > -knee * 0.5f)  target = (1.0f - 1.0f / ratio) * juce::square (over + knee * 0.5f) / (2.0f * knee);
        if (reduction <= 0.0f)         target = 0.0f;

        const float cF = target > fast ? aF : rF;
        fast = cF * fast + (1.0f - cF) * target;
        const float half = target * 0.6f;                 // "memoria" de la celda óptica
        const float cS = half > slow ? aS : rS;
        slow = cS * slow + (1.0f - cS) * half;
        return juce::jmax (fast, slow);
    }
};

// Línea de retardo con lectura interpolada
struct Line
{
    std::vector<float> buf;
    int w = 0;
    void prepare (int size) { buf.assign ((size_t) juce::jmax (4, size), 0.0f); w = 0; }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    void push (float x) { buf[(size_t) w] = x; if (++w == (int) buf.size()) w = 0; }
    float read (float delay) const   // delay >= 1, en muestras, medido antes del push
    {
        const int n = (int) buf.size();
        float pos = (float) w - juce::jlimit (1.0f, (float) (n - 2), delay);
        if (pos < 0.0f) pos += (float) n;
        const int i = (int) pos;
        const float f = pos - (float) i;
        return buf[(size_t) (i % n)] * (1.0f - f) + buf[(size_t) ((i + 1) % n)] * f;
    }
};

// ---------------- EXPANSOR ESTÉREO (compatible con mono) ----------------
struct Widener
{
    Line line;
    OnePole bass, top;
    float delay = 1.0f;

    void prepare (double sr)
    {
        delay = (float) (0.011 * sr);
        line.prepare ((int) (0.02 * sr) + 4);
        bass.setCutoff (250.0f, sr);
        top.setCutoff (9000.0f, sr);
        reset();
    }
    void reset() { line.reset(); bass.reset(); top.reset(); }

    // Solo modifica la señal lateral: al sumar a mono el resultado es el original.
    void process (float& l, float& r, float amount)
    {
        const float mid = 0.5f * (l + r);
        float side = 0.5f * (l - r);
        const float deco = top.lp (bass.hp (line.read (delay)));
        line.push (mid);
        side = side * (1.0f + amount) + deco * amount * 0.6f;
        l = mid + side;
        r = mid - side;
    }
};

// ---------------- DELAY sincronizado al tempo ----------------
struct Echo
{
    std::array<Line, 2> line;
    std::array<OnePole, 2> hp, lp;
    float current = 1.0f, smooth = 0.0f;
    bool primed = false;

    void prepare (double sr)
    {
        for (int c = 0; c < 2; ++c)
        {
            line[(size_t) c].prepare ((int) (4.1 * sr));
            hp[(size_t) c].setCutoff (220.0f, sr);
            lp[(size_t) c].setCutoff (4800.0f, sr);
        }
        smooth = 1.0f - timeCoef (120.0f, sr);
        reset();
    }
    void reset()
    {
        for (int c = 0; c < 2; ++c) { line[(size_t) c].reset(); hp[(size_t) c].reset(); lp[(size_t) c].reset(); }
        primed = false;
    }
    void process (float inL, float inR, float samples, float feedback, float& outL, float& outR)
    {
        if (! primed) { current = samples; primed = true; }
        current += (samples - current) * smooth;
        outL = lp[0].lp (hp[0].hp (line[0].read (current)));
        outR = lp[1].lp (hp[1].hp (line[1].read (current)));
        line[0].push (inL + outL * feedback);
        line[1].push (inR + outR * feedback);
    }
};

// ---------------- REVERB: red de 8 retardos con difusión ----------------
struct Plate
{
    static constexpr int N = 8;
    std::array<Line, N> lines;
    std::array<OnePole, N> damp;
    std::array<Line, 4> diff;
    std::array<float, 4> diffLen {};
    std::array<float, N> len {}, gain {};
    Line pre;
    OnePole lowCut;
    double sr = 44100.0;
    float lfo = 0.0f, lfoInc = 0.0f;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const float ms[N] = { 29.7f, 34.1f, 39.9f, 44.3f, 50.9f, 56.3f, 61.7f, 68.9f };
        const float dms[4] = { 4.3f, 6.7f, 9.9f, 13.1f };
        for (int i = 0; i < N; ++i)
        {
            len[(size_t) i] = ms[i] * 0.001f * (float) sr;
            lines[(size_t) i].prepare ((int) len[(size_t) i] + 64);
        }
        for (int i = 0; i < 4; ++i)
        {
            diffLen[(size_t) i] = dms[i] * 0.001f * (float) sr;
            diff[(size_t) i].prepare ((int) diffLen[(size_t) i] + 4);
        }
        pre.prepare ((int) (0.25 * sr));
        lowCut.setCutoff (180.0f, sr);
        lfoInc = 2.0f * pi * 0.7f / (float) sr;
        reset();
    }
    void reset()
    {
        for (auto& l : lines) l.reset();
        for (auto& d : damp) d.reset();
        for (auto& d : diff) d.reset();
        pre.reset(); lowCut.reset();
    }
    void setup (float decaySeconds, float tone)   // una vez por bloque
    {
        const float cutoff = 1500.0f * std::pow (8.0f, tone);
        for (int i = 0; i < N; ++i)
        {
            gain[(size_t) i] = std::pow (10.0f, -3.0f * len[(size_t) i] / (decaySeconds * (float) sr));
            damp[(size_t) i].setCutoff (cutoff, sr);
        }
    }
    void process (float in, float preSamples, float& outL, float& outR)
    {
        float x = lowCut.hp (pre.read (preSamples));
        pre.push (in);
        for (int i = 0; i < 4; ++i)
        {
            auto& d = diff[(size_t) i];
            const float z = d.read (diffLen[(size_t) i]);
            const float v = x - 0.6f * z;
            d.push (v);
            x = z + 0.6f * v;
        }
        lfo += lfoInc;
        if (lfo > 2.0f * pi) lfo -= 2.0f * pi;
        const float m = std::sin (lfo) * 6.0f;

        std::array<float, N> s;
        float sum = 0.0f;
        for (int i = 0; i < N; ++i)
        {
            const float wobble = i == 1 ? m : (i == 6 ? -m : 0.0f);
            s[(size_t) i] = damp[(size_t) i].lp (lines[(size_t) i].read (len[(size_t) i] + wobble)) * gain[(size_t) i];
            sum += s[(size_t) i];
        }
        const float h = sum * (2.0f / N);                  // matriz de Householder
        for (int i = 0; i < N; ++i)
            lines[(size_t) i].push (s[(size_t) i] - h + x * ((i & 1) ? -0.5f : 0.5f));

        outL = 0.5f * (s[0] - s[2] + s[4] - s[6] + s[1]);
        outR = 0.5f * (s[1] - s[3] + s[5] - s[7] + s[0]);
    }
};
} // namespace snoop
