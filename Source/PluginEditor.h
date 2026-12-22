#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include <memory>
#include <vector>

// Perillas y botones con estética de consola analógica (diseño propio)
struct ConsoleLook : public juce::LookAndFeel_V4
{
    ConsoleLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
};

// Toda la interfaz se dibuja a tamaño fijo y el editor la escala
class SnoopPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int width = 1080, height = 640;

    explicit SnoopPanel (SnoopProcessor&);
    ~SnoopPanel() override;
    void paint (juce::Graphics&) override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label name;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    struct Switch
    {
        juce::ToggleButton button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };

    Knob& addKnob (const char* id, const char* text, juce::Colour cap, int cx, int top, int size);
    Switch& addSwitch (const char* id, const char* text, juce::Rectangle<int> bounds);
    void timerCallback() override;
    void drawMeter (juce::Graphics&);

    SnoopProcessor& processor;
    ConsoleLook look;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Switch>> switches;

    juce::ComboBox presetBox;
    juce::TextButton power { "ON" };
    std::unique_ptr<juce::ParameterAttachment> powerAttachment;
    juce::Slider fader;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> faderAttachment;

    float needle = 0.0f, level = 0.0f;
};

class SnoopEditor : public juce::AudioProcessorEditor
{
public:
    explicit SnoopEditor (SnoopProcessor&);
    void resized() override;

private:
    SnoopPanel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SnoopEditor)
};
