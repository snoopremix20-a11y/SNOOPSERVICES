#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include <memory>
#include <vector>

struct DrumsLook : public juce::LookAndFeel_V4
{
    DrumsLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
};

struct Knob : public juce::Component
{
    Knob (DrumsProcessor&, const juce::String& id, const char* text, juce::Colour cap);
    void resized() override;
    juce::Slider slider;
    juce::Label name, readout;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

struct Choice : public juce::Component
{
    Choice (DrumsProcessor&, const juce::String& id, const char* text);
    void resized() override;
    juce::ComboBox box;
    juce::Label name;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

struct Toggle : public juce::Component
{
    Toggle (DrumsProcessor&, const juce::String& id, const char* text);
    void resized() override { button.setBounds (getLocalBounds()); }
    juce::ToggleButton button;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

// Curva del EQ y espectro. Arrastrar = frecuencia/ganancia, rueda = Q, doble clic = activar
class EqGraph : public juce::Component
{
public:
    explicit EqGraph (DrumsProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void updateSpectrum();
    std::function<void (int)> onSelect;
    int selected = 2;

private:
    float xFor (double freq) const;
    double freqFor (float x) const;
    float yFor (double db) const;
    juce::Point<float> node (int band) const;
    int bandAt (juce::Point<float>) const;

    DrumsProcessor& processor;
    static constexpr int order = 11;
    juce::dsp::FFT fft { order };
    std::array<float, 2 * (1 << order)> data {};
    std::array<float, (1 << order) / 2> levels {};
    int dragging = -1;
};

class DrumsPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int width = 1120, height = 720;
    explicit DrumsPanel (DrumsProcessor&);
    ~DrumsPanel() override;
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    void selectBand (int);
    Knob& knob (const juce::String& id, const char* text, juce::Colour, juce::Rectangle<int>);
    Choice& choice (const juce::String& id, const char* text, juce::Rectangle<int>);
    Toggle& toggle (const juce::String& id, const char* text, juce::Rectangle<int>);
    void drawVu (juce::Graphics&);

    DrumsProcessor& processor;
    DrumsLook look;
    EqGraph graph;
    std::vector<std::unique_ptr<juce::Component>> controls, bandControls;
    juce::ComboBox presets;
    float needle = 0.0f;
};

class DrumsEditor : public juce::AudioProcessorEditor
{
public:
    explicit DrumsEditor (DrumsProcessor&);
    void resized() override;

private:
    DrumsPanel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumsEditor)
};
