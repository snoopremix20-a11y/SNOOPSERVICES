// Pruebas automáticas: estabilidad, latencia, bypass, mono, guardado y captura de la interfaz
#include "../Source/PluginEditor.h"
#include <cstdio>

static int failures = 0;
static void check (bool ok, const char* what)
{
    std::printf ("%s  %s\n", ok ? "OK   " : "FALLA", what);
    if (! ok) ++failures;
}

static void set (SnoopProcessor& p, const char* id, float value)
{
    auto* param = p.state.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

static float run (SnoopProcessor& p, double sr, int block, int blocks, bool& finite)
{
    juce::Random random (1);
    juce::MidiBuffer midi;
    float peak = 0.0f;
    int t = 0;
    for (int b = 0; b < blocks; ++b)
    {
        juce::AudioBuffer<float> buffer (2, block);
        for (int i = 0; i < block; ++i, ++t)
        {
            const float x = 0.4f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * t / sr)
                          + 0.05f * (random.nextFloat() - 0.5f);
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

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        SnoopProcessor p;
        p.setPlayConfigDetails (2, 2, sr, 512);
        p.prepareToPlay (sr, 512);
        bool finite = true;
        float peak = 0.0f;
        for (int preset = 0; preset < SnoopProcessor::presetNames().size(); ++preset)
        {
            p.applyPreset (preset);
            for (int block : { 1, 17, 64, 512, 2048 })   // bloques variables, como FL Studio
                peak = juce::jmax (peak, run (p, sr, block, 40, finite));
        }
        std::printf ("%.0f Hz, pico %.2f, latencia %d\n", sr, peak, p.getLatencySamples());
        check (finite && peak > 0.05f && peak < 4.0f, "salida estable en todos los presets");
    }

    {   // extremos
        SnoopProcessor p;
        p.setPlayConfigDetails (2, 2, 48000.0, 256);
        p.prepareToPlay (48000.0, 256);
        for (auto* param : p.getParameters()) param->setValueNotifyingHost (1.0f);
        set (p, "bypass", 0.0f);
        bool finite = true;
        const float peak = run (p, 48000.0, 256, 2000, finite);
        std::printf ("extremos: pico %.2f\n", peak);
        check (finite && peak < 100.0f, "todo al maximo sin explotar");
    }

    {   // bypass = entrada retrasada exactamente por la latencia declarada
        SnoopProcessor p;
        p.setPlayConfigDetails (2, 2, 48000.0, 512);
        set (p, "bypass", 1.0f);
        p.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buffer (2, 512);
        buffer.clear();
        buffer.setSample (0, 10, 1.0f);
        juce::MidiBuffer midi;
        p.processBlock (buffer, midi);
        check (std::abs (buffer.getSample (0, 10 + p.getLatencySamples()) - 1.0f) < 1.0e-4f, "bypass alineado con la latencia");
    }

    {   // compatibilidad mono del expansor
        snoop::Widener w;
        w.prepare (48000.0);
        juce::Random random (2);
        float error = 0.0f, side = 0.0f;
        for (int i = 0; i < 48000; ++i)
        {
            const float x = random.nextFloat() - 0.5f;
            float l = x, r = x;
            w.process (l, r, 1.0f);
            error = juce::jmax (error, std::abs (0.5f * (l + r) - x));
            side = juce::jmax (side, std::abs (l - r));
        }
        check (error < 1.0e-5f && side > 0.1f, "expansor abre el estereo y suma a mono sin cambios");
    }

    {   // FL Studio guarda y recupera el proyecto
        SnoopProcessor a, b;
        set (a, "drive", 73.0f);
        set (a, "time", 5.0f);
        juce::MemoryBlock data;
        a.getStateInformation (data);
        b.setStateInformation (data.getData(), (int) data.getSize());
        check (std::abs (b.state.getRawParameterValue ("drive")->load() - 73.0f) < 0.11f
               && juce::roundToInt (b.state.getRawParameterValue ("time")->load()) == 5, "guardado y carga de ajustes");
    }

    if (argc > 1)
    {
        SnoopProcessor p;
        p.setPlayConfigDetails (2, 2, 48000.0, 512);
        p.prepareToPlay (48000.0, 512);
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        bool finite = true;
        run (p, 48000.0, 512, 40, finite);
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds());
        juce::File file = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
        file.deleteFile();
        juce::FileOutputStream out (file);
        check (juce::PNGImageFormat().writeImageToStream (image, out), "captura de la interfaz");
    }
    return failures == 0 ? 0 : 1;
}
