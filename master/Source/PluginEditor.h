#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include <memory>
#include <vector>

struct MasterLook : public juce::LookAndFeel_V4
{
    MasterLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
};

struct Knob : public juce::Component
{
    Knob (MasterProcessor&, const juce::String& id, const char* text, juce::Colour cap);
    void resized() override;
    juce::Slider slider;
    juce::Label name, readout;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

struct Choice : public juce::Component
{
    Choice (MasterProcessor&, const juce::String& id, const char* text);
    void resized() override;
    juce::ComboBox box;
    juce::Label name;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

struct Toggle : public juce::Component
{
    Toggle (MasterProcessor&, const juce::String& id, const char* text);
    void resized() override { button.setBounds (getLocalBounds()); }
    juce::ToggleButton button;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

// Botón con dibujo de auriculares
struct PhonesButton : public juce::Button
{
    PhonesButton() : juce::Button ("auriculares") {}
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

class MasterPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int width = 1120, height = 720;
    explicit MasterPanel (MasterProcessor&);
    ~MasterPanel() override;
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    Knob& knob (const juce::String& id, const char* text, juce::Colour, juce::Rectangle<int>);
    Choice& choice (const juce::String& id, const char* text, juce::Rectangle<int>);
    Toggle& toggle (const juce::String& id, const char* text, juce::Rectangle<int>);

    MasterProcessor& processor;
    MasterLook look;
    std::vector<std::unique_ptr<juce::Component>> controls;
    juce::ComboBox presets;
    juce::Image metal;
    juce::TextButton resetButton { "RESET LUFS" };
    PhonesButton hearMid, hearSide;
};

class MasterEditor : public juce::AudioProcessorEditor
{
public:
    explicit MasterEditor (MasterProcessor&);
    void resized() override;

private:
    MasterPanel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterEditor)
};
