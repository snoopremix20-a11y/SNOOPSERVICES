// Pruebas automáticas de SNOOPSERVICES MASTER
#include "../Source/PluginEditor.h"
#include <chrono>
#include <cstdio>

static int failures = 0;
static void check (bool ok, const char* what)
{
    std::printf ("%s  %s\n", ok ? "OK   " : "FALLA", what);
    if (! ok) ++failures;
}
static void prepare (MasterProcessor& p, double sr)
{
    p.setPlayConfigDetails (2, 2, sr, 512);
    p.prepareToPlay (sr, 512);
}
// Seno estéreo; side > 0 añade diferencia entre canales
static float run (MasterProcessor& p, double sr, int block, int samples, bool& finite, float amp = 0.5f, double f = 1000.0, float side = 0.0f)
{
    juce::MidiBuffer midi;
    float peak = 0.0f;
    for (int t = 0; t < samples; )
    {
        juce::AudioBuffer<float> buffer (2, block);
        for (int i = 0; i < block; ++i, ++t)
        {
            const float x = amp * (float) std::sin (juce::MathConstants<double>::twoPi * f * t / sr);
            const float s = side * (float) std::sin (juce::MathConstants<double>::twoPi * f * 1.37 * t / sr);
            buffer.setSample (0, i, x + s);
            buffer.setSample (1, i, x - s);
        }
        p.processBlock (buffer, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < block; ++i)
            {
                finite = finite && std::isfinite (buffer.getSample (c, i));
                if (t > samples / 2) peak = juce::jmax (peak, std::abs (buffer.getSample (c, i)));
            }
    }
    return peak;
}
static const char* const modules[] = { "gain_on", "sat_on", "ms_on", "bax_on", "width_on", "clip_on" };

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        MasterProcessor p;
        prepare (p, sr);
        bool finite = true, under = true;
        for (int preset = 0; preset < MasterProcessor::presetNames().size(); ++preset)
        {
            p.applyPreset (preset);
            for (int block : { 1, 33, 512, 2048 })
            {
                const float peak = run (p, sr, block, 16000, finite, 0.9f, 80.0, 0.1f);
                under = under && peak <= 1.0f;
            }
        }
        std::printf ("%.0f Hz\n", sr);
        check (finite && under, "estable y sin pasar de 0 dB en todos los presets");
    }

    for (int os = 0; os < 3; ++os)
    {
        MasterProcessor p;
        p.setValue ("os", (float) os); p.setValue ("gain", 12); p.setValue ("cdrive", 18);
        p.setValue ("curve", 1); p.setValue ("ceiling", -1); p.setValue ("width", 200);
        prepare (p, 48000.0);
        bool finite = true;
        const float peak = run (p, 48000.0, 256, 96000, finite, 0.9f, 3500.0, 0.3f);
        std::printf ("oversampling %d: latencia %d, pico %.4f\n", os, p.getLatencySamples(), peak);
        check (finite && peak <= drums::fromDb (-1.0f) + 1.0e-5f, "el Ceiling se respeta");
        check (p.getLatencySamples() < 16, "latencia minima");

        for (bool global : { true, false })   // bypass general y los 6 bypass por separado
        {
            MasterProcessor q;
            q.setValue ("os", (float) os);
            if (global) q.setValue ("bypass", 1);
            else for (auto* id : modules) q.setValue (id, 0);
            prepare (q, 48000.0);
            juce::AudioBuffer<float> buffer (2, 512);
            buffer.clear();
            buffer.setSample (0, 10, 0.5f);
            juce::MidiBuffer midi;
            q.processBlock (buffer, midi);
            check (std::abs (buffer.getSample (0, 10 + q.getLatencySamples()) - 0.5f) < 1.0e-5f,
                   global ? "bypass general alineado" : "6 modulos apagados: senal intacta");
        }
    }

    {   // LUFS: seno de 1 kHz a -20 dBFS en estéreo = -20 LUFS
        master::Loudness m;
        m.prepare (48000.0);
        for (int i = 0; i < 48000 * 5; ++i)
        {
            const float x = 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * i / 48000.0);
            m.process (x, x);
        }
        std::printf ("LUFS M %.2f S %.2f I %.2f\n", m.momentary, m.shortTerm, m.integrated);
        check (std::abs (m.integrated + 20.0f) < 0.15f && std::abs (m.momentary + 20.0f) < 0.15f, "medidor LUFS calibrado");
    }

    {   // Límite de -3 dB y candado del Side
        MasterProcessor p;
        for (auto* id : { "m_low", "m_mud", "m_pres", "m_air", "s_low", "s_mud" }) p.setValue (id, -20);
        check (p.msGain (false, 1) >= -3.0f && p.value ("m_mud") >= -3.0f, "ningun corte baja de -3 dB");
        check (p.msGain (true, 0) == 0.0f, "graves del Side protegidos por defecto");
        p.setValue ("side_lock", 0);
        check (std::abs (p.msGain (true, 0) + 3.0f) < 0.01f, "candado liberado permite hasta -3 dB");
    }

    {   // Saturación suave: sin recorte duro y con drive moderado
        bool smooth = true;
        for (int mode = 0; mode < 4; ++mode)
        {
            float last = master::saturate (-1.5f, mode, 1.0f);
            for (float x = -1.49f; x <= 1.5f; x += 0.01f)
            {
                const float y = master::saturate (x, mode, 1.0f);
                smooth = smooth && y > last;
                last = y;
            }
            smooth = smooth && std::abs (master::saturate (0.001f, mode, 1.0f) / 0.001f - 1.0f) < 0.02f;
        }
        check (smooth, "las 4 curvas son suaves y no cambian el nivel bajo");
    }

    {   // Stereo Width y Safe Bass
        auto sideRms = [] (float width, float lowGain, double f)
        {
            master::Widener w;
            w.set (120.0, 48000.0);
            double sum = 0.0;
            for (int i = 0; i < 48000; ++i)
            {
                float l = (float) std::sin (juce::MathConstants<double>::twoPi * f * i / 48000.0), r = -l;
                w.process (l, r, width, lowGain);
                if (i > 24000) sum += 0.25 * (l - r) * (l - r);
            }
            return std::sqrt (sum / 24000.0);
        };
        bool flat = true;
        for (double f : { 40.0, 120.0, 1000.0, 9000.0 }) flat = flat && std::abs (sideRms (1.0f, 1.0f, f) - 0.7071) < 0.01;
        check (flat, "width 100% no cambia el nivel");
        check (sideRms (0.0f, 1.0f, 1000.0) < 1.0e-4 && std::abs (sideRms (2.0f, 1.0f, 1000.0) - 1.414) < 0.02, "width 0% mono y 200% doble");
        check (sideRms (1.0f, 0.0f, 30.0) < 0.02 && sideRms (1.0f, 0.0f, 1000.0) > 0.69, "Safe Bass solo afecta a los graves");
    }

    {   // Cortes del Baxandall
        auto level = [] (const char* id, int step, double f)
        {
            MasterProcessor p;
            for (auto* m : modules) p.setValue (m, juce::String (m) == "bax_on" ? 1.0f : 0.0f);
            p.setValue (id, (float) step);
            prepare (p, 48000.0);
            bool finite = true;
            return run (p, 48000.0, 512, 48000, finite, 0.5f, f) / 0.5f;
        };
        check (level ("bax_hc", 7, 15000.0) < 0.3f && level ("bax_hc", 1, 1000.0) > 0.98f, "Hi Cut recorta agudos y respeta los medios");
        check (level ("bax_lc", 7, 20.0) < 0.2f && level ("bax_lc", 4, 1000.0) > 0.98f, "Low Cut recorta subgraves");
        check (level ("bax_hc", 0, 15000.0) > 0.99f, "en OUT no corta nada");
    }

    {   // Auriculares Mid / Side: no afectan la exportación
        auto hear = [] (int mode, bool offline)
        {
            MasterProcessor p;
            for (auto* m : modules) p.setValue (m, 0);
            p.listen = mode;
            p.setNonRealtime (offline);
            prepare (p, 48000.0);
            juce::AudioBuffer<float> buffer (2, 512);
            juce::MidiBuffer midi;
            for (int k = 0; k < 4; ++k)
            {
                for (int i = 0; i < 512; ++i) { buffer.setSample (0, i, 0.6f); buffer.setSample (1, i, 0.2f); }
                p.processBlock (buffer, midi);
            }
            return std::pair<float, float> (buffer.getSample (0, 511), buffer.getSample (1, 511));
        };
        check (std::abs (hear (1, false).first - 0.4f) < 1.0e-4f && std::abs (hear (1, false).second - 0.4f) < 1.0e-4f, "auricular Mid");
        check (std::abs (hear (2, false).first - 0.2f) < 1.0e-4f && std::abs (hear (2, false).second - 0.2f) < 1.0e-4f, "auricular Side");
        check (std::abs (hear (2, true).first - 0.6f) < 1.0e-4f, "al exportar se ignoran los auriculares");
    }

    {
        MasterProcessor a, b;
        a.applyPreset (1);
        juce::MemoryBlock data;
        a.getStateInformation (data);
        b.setStateInformation (data.getData(), (int) data.getSize());
        check (std::abs (b.value ("drive") - 30.0f) < 0.6f && juce::roundToInt (b.value ("os")) == 1, "guardado y carga de ajustes");
    }

    {
        MasterProcessor p;
        p.applyPreset (3);
        prepare (p, 48000.0);
        bool finite = true;
        const auto start = std::chrono::steady_clock::now();
        run (p, 48000.0, 512, 48000 * 10, finite, 0.5f, 200.0, 0.2f);
        const double seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
        std::printf ("CPU (todo activo, 4x): %.1f %% de un nucleo\n", seconds * 10.0);
        check (seconds < 2.0, "consumo de CPU bajo");
    }

    if (argc > 1)
    {
        MasterProcessor p;
        p.applyPreset (1);
        prepare (p, 48000.0);
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        bool finite = true;
        run (p, 48000.0, 512, 48000 * 4, finite, 0.6f, 220.0, 0.15f);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds());
        juce::File file = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
        file.deleteFile();
        juce::FileOutputStream out (file);
        check (juce::PNGImageFormat().writeImageToStream (image, out), "captura de la interfaz");
    }
    return failures == 0 ? 0 : 1;
}
