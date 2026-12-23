// SNOOPSERVICES DRUMS - procesado de audio (implementación propia, sin lookahead)
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <complex>

namespace drums
{
constexpr double pi = juce::MathConstants<double>::pi;

inline float timeCoef (float ms, double sr) { return std::exp (-1.0f / (0.001f * ms * (float) sr)); }
inline float toDb (float x) { return 20.0f * std::log10 (x + 1.0e-9f); }
inline float fromDb (float db) { return std::pow (10.0f, db * 0.05f); }

// ---------------- Filtro de estado variable (TPT): base de los dos ecualizadores ----------------
enum class Shape { highPass, lowShelf, bell, highShelf, lowPass };

struct Coefs
{
    double g = 0.1, k = 1.0, a1 = 1.0, a2 = 0.0, a3 = 0.0, m0 = 1.0, m1 = 0.0, m2 = 0.0;

    static Coefs make (Shape shape, double freq, double q, double gainDb, double sr)
    {
        Coefs c;
        const double A = std::pow (10.0, gainDb / 40.0);
        double g = std::tan (pi * juce::jlimit (10.0, sr * 0.47, freq) / sr);
        double k = 1.0 / juce::jmax (0.05, q);
        switch (shape)
        {
            case Shape::highPass:  c.m0 = 1; c.m1 = -k; c.m2 = -1; break;
            case Shape::lowPass:   c.m0 = 0; c.m1 = 0;  c.m2 = 1;  break;
            case Shape::bell:      k /= A; c.m0 = 1; c.m1 = k * (A * A - 1); c.m2 = 0; break;
            case Shape::lowShelf:  g /= std::sqrt (A); c.m0 = 1; c.m1 = k * (A - 1); c.m2 = A * A - 1; break;
            case Shape::highShelf: g *= std::sqrt (A); c.m0 = A * A; c.m1 = k * (1 - A) * A; c.m2 = 1 - A * A; break;
        }
        c.g = g; c.k = k;
        c.a1 = 1.0 / (1.0 + g * (g + k));
        c.a2 = g * c.a1;
        c.a3 = g * c.a2;
        return c;
    }

    // Respuesta en magnitud, para dibujar la curva
    double magnitudeDb (double freq, double sr) const
    {
        const std::complex<double> s (0.0, std::tan (pi * juce::jmin (freq, sr * 0.499) / sr) / g);
        const auto den = s * s + k * s + 1.0;
        const auto h = m0 + (m1 * s + m2) / den;
        return 20.0 * std::log10 (std::abs (h) + 1.0e-12);
    }
};

struct Svf
{
    double ic1 = 0.0, ic2 = 0.0;
    void reset() { ic1 = ic2 = 0.0; }
    float process (const Coefs& c, float x)
    {
        const double v3 = x - ic2;
        const double v1 = c.a1 * ic1 + c.a2 * v3;
        const double v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        return (float) (c.m0 * x + c.m1 * v1 + c.m2 * v2);
    }
};

// ---------------- 1. Banda de EQ con modo dinámico ----------------
// Tipos: HP 12, HP 24, Low Shelf, Bell, High Shelf, LP 12, LP 24
struct BandSettings
{
    bool on = false, dynamic = false;
    int type = 3;
    float freq = 1000.0f, gain = 0.0f, q = 1.0f, range = -6.0f, threshold = -24.0f;
};

inline Shape shapeOf (int type)
{
    static const Shape shapes[] = { Shape::highPass, Shape::highPass, Shape::lowShelf, Shape::bell,
                                    Shape::highShelf, Shape::lowPass, Shape::lowPass };
    return shapes[juce::jlimit (0, 6, type)];
}
inline bool isCut (int type)   { return type <= 1 || type >= 5; }
inline bool isSteep (int type) { return type == 1 || type == 6; }

// Calcula los coeficientes de una o dos etapas
inline int designBand (const BandSettings& s, float gainDb, double sr, Coefs& first, Coefs& second)
{
    if (isSteep (s.type))
    {
        const double scale = s.q / 0.707;
        first  = Coefs::make (shapeOf (s.type), s.freq, 0.5412, 0.0, sr);
        second = Coefs::make (shapeOf (s.type), s.freq, 1.3066 * scale, 0.0, sr);
        return 2;
    }
    first = Coefs::make (shapeOf (s.type), s.freq, s.q, gainDb, sr);
    return 1;
}

struct EqBand
{
    Coefs first, second, detectorCoefs;
    std::array<Svf, 2> a, b;
    Svf detector;
    float env = 0.0f, att = 0.0f, rel = 0.0f, offset = 0.0f;
    int stages = 1;

    void prepare (double sr) { att = timeCoef (3.0f, sr); rel = timeCoef (90.0f, sr); reset(); }
    void reset()
    {
        for (auto& f : a) f.reset();
        for (auto& f : b) f.reset();
        detector.reset();
        env = offset = 0.0f;
    }
    void update (const BandSettings& s, double sr)   // cada pocas muestras
    {
        offset = 0.0f;
        if (s.dynamic && ! isCut (s.type))
        {
            const float over = toDb (env) - s.threshold;
            offset = s.range * juce::jlimit (0.0f, 1.0f, over / 12.0f);
            detectorCoefs = Coefs::make (Shape::bell, s.freq, s.q, 0.0, sr);
        }
        stages = designBand (s, s.gain + offset, sr, first, second);
    }
    void process (const BandSettings& s, float& l, float& r)
    {
        if (s.dynamic && ! isCut (s.type))
        {
            // Detector: solo la zona de la banda (salida pasa-banda normalizada)
            Coefs bp = detectorCoefs;
            bp.m0 = 0; bp.m1 = bp.k; bp.m2 = 0;
            const float shaped = s.type == 3 ? detector.process (bp, 0.5f * (l + r)) : 0.5f * (l + r);
            const float mag = std::abs (shaped);
            const float c = mag > env ? att : rel;
            env = c * env + (1.0f - c) * mag;
        }
        l = a[0].process (first, l);
        r = a[1].process (first, r);
        if (stages == 2)
        {
            l = b[0].process (second, l);
            r = b[1].process (second, r);
        }
    }
};

// ---------------- 2. Compresor VCA, hacia delante o realimentado ----------------
struct Compressor
{
    std::array<Svf, 2> scA, scB;
    Coefs first, second;
    float gr = 0.0f, att = 0.0f, rel = 0.0f, ratio = 4.0f, threshold = -12.0f, knee = 6.0f;
    bool feedback = false;
    int scMode = 0;

    void reset() { for (auto& f : scA) f.reset(); for (auto& f : scB) f.reset(); gr = 0.0f; }

    // scMode: 0 libre, 1 HPF 90, 2 HPF 150, 3 Thrust (menos graves, más agudos en el detector)
    void set (double sr, float thr, float attackMs, float releaseMs, float r, float kneeDb, bool fb, int mode)
    {
        threshold = thr; ratio = r; knee = kneeDb; feedback = fb; scMode = mode;
        att = timeCoef (attackMs, sr);
        rel = timeCoef (releaseMs, sr);
        if (mode == 1 || mode == 2)
            first = Coefs::make (Shape::highPass, mode == 1 ? 90.0 : 150.0, 0.707, 0.0, sr);
        else if (mode == 3)
        {
            first  = Coefs::make (Shape::lowShelf, 200.0, 0.6, -10.0, sr);
            second = Coefs::make (Shape::highShelf, 2500.0, 0.6, 6.0, sr);
        }
    }
    float sidechain (float x, size_t ch)
    {
        if (scMode == 0) return x;
        x = scA[ch].process (first, x);
        return scMode == 3 ? scB[ch].process (second, x) : x;
    }
    // Devuelve la ganancia lineal (sin makeup)
    float process (float l, float r)
    {
        const float peak = juce::jmax (std::abs (sidechain (l, 0)), std::abs (sidechain (r, 1)));
        float over = toDb (peak) - threshold;
        if (knee > 0.0f && std::abs (over) < knee * 0.5f) over = juce::square (over + knee * 0.5f) / (2.0f * knee);
        else over = juce::jmax (0.0f, over);

        if (feedback)
        {
            // Realimentación resuelta sin retardo (estable con cualquier ataque y ratio)
            const float slope = ratio - 1.0f;
            const bool attacking = over * (ratio - 1.0f) / ratio > gr;
            const float c = attacking ? att : rel;
            gr = (c * gr + (1.0f - c) * slope * over) / (1.0f + (1.0f - c) * slope);
        }
        else
        {
            const float target = over * (1.0f - 1.0f / ratio);
            const float c = target > gr ? att : rel;
            gr = c * gr + (1.0f - c) * target;
        }
        if (gr < 1.0e-6f) gr = 0.0f;
        return fromDb (-gr);
    }
};

// ---------------- 3. EQ pasivo estilo Pultec ----------------
struct PultecSettings
{
    float lowFreq = 60, lowBoost = 0, lowAtten = 0, highFreq = 8000, highBoost = 0, bandwidth = 5,
          attenFreq = 10000, highAtten = 0;
};

struct Pultec
{
    static constexpr int stages = 4;
    std::array<Coefs, stages> coefs;
    std::array<std::array<Svf, stages>, 2> filters;

    void reset() { for (auto& ch : filters) for (auto& f : ch) f.reset(); }
    void set (const PultecSettings& s, double sr)
    {
        // Realce y atenuación de graves usan curvas distintas: de ahí el "truco Pultec"
        coefs[0] = Coefs::make (Shape::lowShelf, s.lowFreq * 1.5, 0.75, s.lowBoost * 1.4, sr);
        coefs[1] = Coefs::make (Shape::lowShelf, s.lowFreq * 6.0, 0.5, -s.lowAtten * 1.0, sr);
        const double bw = s.bandwidth / 10.0;
        coefs[2] = Coefs::make (Shape::bell, s.highFreq, 2.2 - 1.7 * bw, s.highBoost * (1.6 - 0.6 * bw), sr);
        coefs[3] = Coefs::make (Shape::highShelf, s.attenFreq, 0.6, -s.highAtten * 1.6, sr);
    }
    void process (float& l, float& r)
    {
        for (size_t i = 0; i < stages; ++i)
        {
            l = filters[0][i].process (coefs[i], l);
            r = filters[1][i].process (coefs[i], r);
        }
    }
};

// ---------------- 4. Moldeador de transitorios ----------------
struct Follower
{
    float env = 0.0f, a = 0.0f, r = 0.0f;
    void set (float attackMs, float releaseMs, double sr) { a = timeCoef (attackMs, sr); r = timeCoef (releaseMs, sr); }
    float process (float x) { const float c = x > env ? a : r; env = c * env + (1.0f - c) * x; return env; }
};

struct Transient
{
    Follower fast, slow, longTail, shortTail;
    float gainDb = 0.0f, smooth = 0.0f;

    void prepare (double sr)
    {
        fast.set (0.3f, 60.0f, sr);
        slow.set (25.0f, 60.0f, sr);
        longTail.set (2.0f, 400.0f, sr);
        shortTail.set (2.0f, 45.0f, sr);
        smooth = timeCoef (0.7f, sr);
        reset();
    }
    void reset() { fast.env = slow.env = longTail.env = shortTail.env = 0.0f; gainDb = 0.0f; }

    // attack y sustain en -1..1
    float process (float peak, float attack, float sustain)
    {
        const float x = juce::jmax (peak, 0.001f);   // suelo en -60 dB: no levanta el ruido
        const float onset = juce::jmax (0.0f, toDb (fast.process (x)) - toDb (slow.process (x)));
        const float tail  = juce::jmax (0.0f, toDb (longTail.process (x)) - toDb (shortTail.process (x)));
        const float target = juce::jlimit (-18.0f, 18.0f,
                                           attack * juce::jmin (onset, 15.0f) * 0.9f + sustain * juce::jmin (tail, 18.0f));
        gainDb = smooth * gainDb + (1.0f - smooth) * target;
        return fromDb (gainDb);
    }
};

inline float warm (float x, float amount)   // drive sutil, amount 0..1
{
    if (amount <= 0.0f) return x;
    const float g = 1.0f + amount * 3.0f;
    const float wet = std::tanh (g * x) / std::tanh (g * 0.6f) * 0.6f;
    return x + (wet - x) * juce::jmin (1.0f, amount * 3.0f);
}

// ---------------- 5. Clipper: de suave (0) a duro (1) ----------------
inline float clip (float x, float ceiling, float hardness)
{
    const float v = std::abs (x) / ceiling;
    if (v <= hardness) return x;
    const float room = 1.0f - hardness;
    const float y = room < 0.001f ? 1.0f : hardness + room * std::tanh ((v - hardness) / room);
    return std::copysign (juce::jmin (y, 1.0f) * ceiling, x);
}
} // namespace drums
