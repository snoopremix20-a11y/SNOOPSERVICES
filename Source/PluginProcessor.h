#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Dsp.h"
#include <atomic>
#include <memory>

class SnoopProcessor : public juce::AudioProcessor
{
public:
    SnoopProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SNOOPSERVICES"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    juce::AudioProcessorParameter* getBypassParameter() const override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::StringArray presetNames();
    void applyPreset (int index);

    juce::AudioProcessorValueTreeState state;
    std::atomic<float> gainReduction { 0.0f }, outputPeak { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void processChunk (float* left, float* right, int numSamples, double bpm);

    static constexpr int maxChunk = 512;
    double sr = 44100.0;

    std::array<snoop::OnePole, 2> lowCutA, lowCutB, dcBlock;
    std::array<snoop::AirBand, 2> midAir, highAir;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    snoop::Opto opto;
    snoop::Widener widener;
    snoop::Echo echo;
    snoop::Plate plate;
    std::array<snoop::Line, 2> dryLine;
    juce::AudioBuffer<float> monoScratch;
    int latency = 0;

    enum Smoothed
    {
        sInput, sOutput, sLowCut, sMid, sHigh, sDrive, sReduction, sMakeup, sWidth,
        sFeedback, sDelayMix, sPre, sRevMix,
        sAirOn, sSatOn, sCompOn, sWideOn, sDelayOn, sRevOn, sBypass, numSmoothed
    };
    std::array<juce::SmoothedValue<float>, numSmoothed> smoothed;
    std::array<std::atomic<float>*, numSmoothed> raw {};
    float target (int index) const;

    std::atomic<float>* limitParam = nullptr;
    std::atomic<float>* timeParam = nullptr;
    std::atomic<float>* decayParam = nullptr;
    std::atomic<float>* toneParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SnoopProcessor)
};
