// Pruebas automáticas de SNOOPSERVICES DRUMS
#include "../Source/PluginEditor.h"
#include <chrono>
#include <cstdio>

static int failures = 0;
static void check (bool ok, const char* what)
{
    std::printf ("%s  %s\n", ok ? "OK   " : "FALLA", what);
    if (! ok) ++failures;
}

// Golpe sintético: barrido de graves con clic y un poco de ruido, cada medio segundo
static float hit (double sr, int t, juce::Random& random)
{
    const double s = std::fmod (t / sr, 0.5);
    const double phase = juce::MathConstants<double>::twoPi * (50.0 * s + 100.0 * 0.03 * (1.0 - std::exp (-s / 0.03)));
    return (float) (0.8 * std::exp (-s / 0.12) * std::sin (phase)
                    + 0.2 * std::exp (-s / 0.01) * (random.nextFloat() - 0.5f));
}

static float run (DrumsProcessor& p, double sr, int block, int samples, bool& finite)
{
    juce::Random random (1);
    juce::MidiBuffer midi;
    float peak = 0.0f;
    for (int t = 0; t < samples; )
    {
        juce::AudioBuffer<float> buffer (2, block);
        for (int i = 0; i < block; ++i, ++t)
        {
            const float x = hit (sr, t, random);
            buffer.setSample (0, i, x);
            buffer.setSample (1, i, x);
        }
        p.processBlock (buffer, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < block; ++i)
            {
                finite = finite && std::isfinite (buffer.getSample (c, i));
                peak = juce::jmax (peak, std::abs (buffer.getSample (c, i)));
            }
    }
    return peak;
}

static void prepare (DrumsProcessor& p, double sr, int block = 512)
{
    p.setPlayConfigDetails (2, 2, sr, block);
    p.prepareToPlay (sr, block);
}

static double pultecDb (const drums::PultecSettings& s, double f)
{
    drums::Pultec p;
    p.set (s, 48000.0);
    double db = 0.0;
    for (const auto& c : p.coefs) db += c.magnitudeDb (f, 48000.0);
    return db;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const int presets = DrumsProcessor::presetNames().size();

    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        DrumsProcessor p;
        prepare (p, sr);
        bool finite = true, under = true;
        for (int preset = 0; preset < presets; ++preset)
        {
            p.applyPreset (preset);
            for (int block : { 1, 33, 512, 2048 })
            {
                const float peak = run (p, sr, block, 12000, finite);
                under = under && (preset == 0 || peak <= 1.0f);
            }
        }
        std::printf ("%.0f Hz\n", sr);
        check (finite, "salida estable en todos los presets");
        check (under, "los presets no pasan de 0 dB");
    }

    for (int os = 0; os < 3; ++os)
    {
        DrumsProcessor p;
        p.setValue ("os", (float) os);
        p.setValue ("input", 18);
        p.setValue ("cdrive", 24);
        p.setValue ("hardness", 100);
        p.setValue ("ceiling", -1.0f);
        prepare (p, 48000.0);
        bool finite = true;
        const float peak = run (p, 48000.0, 256, 96000, finite);
        std::printf ("oversampling %d: latencia %d, pico %.4f\n", os, p.getLatencySamples(), peak);
        check (finite && peak <= drums::fromDb (-1.0f) + 1.0e-5f, "el Ceiling se respeta");
        check (os == 0 ? p.getLatencySamples() == 0 : p.getLatencySamples() < 12, "latencia minima");

        p.setValue ("bypass", 1);
        prepare (p, 48000.0);
        juce::AudioBuffer<float> buffer (2, 512);
        buffer.clear();
        buffer.setSample (0, 10, 0.5f);
        juce::MidiBuffer midi;
        p.processBlock (buffer, midi);
        check (std::abs (buffer.getSample (0, 10 + p.getLatencySamples()) - 0.5f) < 1.0e-5f, "bypass alineado");
    }

    {   // Con todo apagado el sonido pasa intacto
        DrumsProcessor p;
        for (auto* id : { "eq_on", "comp_on", "pul_on", "trans_on", "clip_on" }) p.setValue (id, 0);
        prepare (p, 48000.0);
        juce::AudioBuffer<float> buffer (2, 512);
        juce::Random random (3);
        for (int i = 0; i < 512; ++i)
            for (int c = 0; c < 2; ++c) buffer.setSample (c, i, random.nextFloat() - 0.5f);
        juce::AudioBuffer<float> original (buffer);
        juce::MidiBuffer midi;
        p.processBlock (buffer, midi);
        float error = 0.0f;
        for (int i = 0; i < 512; ++i) error = juce::jmax (error, std::abs (buffer.getSample (0, i) - original.getSample (0, i)));
        check (error < 1.0e-6f, "los 5 bypass dejan la senal intacta");
    }

    {   // Truco Pultec
        drums::PultecSettings s;
        s.lowFreq = 60; s.lowBoost = 6; s.lowAtten = 5;
        const double sub = pultecDb (s, 45.0), mud = pultecDb (s, 280.0);
        std::printf ("Pultec 60 Hz: 45 Hz %+.1f dB, 280 Hz %+.1f dB\n", sub, mud);
        check (sub > 2.0 && mud < -1.0, "truco Pultec: sube el grave y limpia el barro");
    }

    {   // Compresor: reducción correcta y estable en los dos modos
        for (bool fb : { false, true })
        {
            drums::Compressor c;
            c.set (48000.0, -20.0f, fb ? 0.03f : 1.0f, 100.0f, 10.0f, 0.0f, fb, 0);
            for (int i = 0; i < 48000; ++i) c.process (0.5f, 0.5f);
            const float expected = (drums::toDb (0.5f) + 20.0f) * 0.9f;
            check (std::abs (c.gr - expected) < 0.2f, fb ? "compresor feed-back" : "compresor feed-forward");
        }
    }

    {   // Transitorios: más ataque sube el golpe; menos sustain acorta la cola
        auto measure = [] (float attack, float sustain, int from, int to)
        {
            drums::Transient t;
            t.prepare (48000.0);
            float sum = 0.0f;
            for (int i = 0; i < to; ++i)
            {
                const float env = i < 480 ? 0.0f : 0.8f * std::exp (-(float) (i - 480) / 9600.0f);
                const float g = t.process (env, attack, sustain);
                if (i >= from) sum += env * g;
            }
            return sum;
        };
        check (measure (1, 0, 480, 720) > measure (0, 0, 480, 720) * 1.3f, "Attack da mas golpe");
        check (measure (0, -1, 9600, 24000) < measure (0, 0, 9600, 24000) * 0.8f, "Sustain negativo acorta la cola");
        check (measure (0, 1, 9600, 24000) > measure (0, 0, 9600, 24000) * 1.2f, "Sustain positivo la alarga");
    }

    {
        DrumsProcessor a, b;
        a.applyPreset (3);
        juce::MemoryBlock data;
        a.getStateInformation (data);
        b.setStateInformation (data.getData(), (int) data.getSize());
        check (std::abs (b.value ("b3_range") + 5.0f) < 0.11f && b.value ("b3_dyn") > 0.5f, "guardado y carga de ajustes");
    }

    {   // Consumo de CPU: caso pesado
        DrumsProcessor p;
        p.applyPreset (3);
        for (int i = 1; i <= 6; ++i) { p.setValue ("b" + juce::String (i) + "_on", 1); p.setValue ("b" + juce::String (i) + "_dyn", 1); }
        p.setValue ("os", 2);
        prepare (p, 48000.0);
        bool finite = true;
        const auto start = std::chrono::steady_clock::now();
        run (p, 48000.0, 512, 48000 * 10, finite);
        const double seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
        std::printf ("CPU (todo activo, 4x): %.1f %% de un nucleo\n", seconds * 10.0);
        check (seconds < 2.0, "consumo de CPU bajo");
    }

    if (argc > 1)
    {
        DrumsProcessor p;
        p.applyPreset (3);
        prepare (p, 48000.0);
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        bool finite = true;
        run (p, 48000.0, 512, 26000, finite);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds());
        juce::File file = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
        file.deleteFile();
        juce::FileOutputStream out (file);
        check (juce::PNGImageFormat().writeImageToStream (image, out), "captura de la interfaz");
    }
    return failures == 0 ? 0 : 1;
}
