#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Dsp.h"
#include <atomic>

class MasterProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    MasterProcessor();
    ~MasterProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "SNOOPSERVICES MASTER"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.2; }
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
    void setValue (const juce::String& id, float value);
    float value (const juce::String& id) const { return state.getRawParameterValue (id)->load(); }
    // Ganancia real que usa el DSP en una banda del EQ M/S (límite de -3 dB y candado del Side)
    float msGain (bool side, int band) const;

    juce::AudioProcessorValueTreeState state;
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f }, correlation { 1.0f }, clipReduction { 0.0f },
                       momentary { -100.0f }, shortTerm { -100.0f }, integrated { -100.0f };
    std::atomic<bool> resetLoudness { false };
    std::atomic<int> listen { 0 };   // 0 todo, 1 solo Mid, 2 solo Side (no se guarda ni se exporta)

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void processChunk (float* left, float* right, int n);
    void handleAsyncUpdate() override { setLatencySamples (pendingLatency.load()); }

    static constexpr int maxChunk = master::Stage::maxChunk;
    double sr = 44100.0;
    int latency = 0;
    std::atomic<int> pendingLatency { 0 };

    master::Stage satStage, clipStage;
    std::array<master::Svf, 2> satTone, dcIn, baxLow, baxHigh, lowCut, highCut;
    master::Coefs dcCoefs;
    std::array<std::array<master::Svf, 4>, 2> msFilters;
    master::Widener widener;
    master::Loudness loudness;
    std::array<std::array<float, 128>, 2> bypassLine {};
    int bypassWrite = 0;
    float corrLR = 0.0f, corrLL = 0.0f, corrRR = 0.0f;
    juce::AudioBuffer<float> monoScratch;

    enum Smoothed { sBypass, sGainOn, sInput, sBalance, sSatOn, sDrive, sSatMix, sSatOut, sMsOn, sBaxOn,
                    sLowCut, sHighCut, sWidthOn, sWidth, sSafe, sListenMid, sListenSide, sClipOn, sClipDrive, sCeiling, sOutput, numSmoothed };
    std::array<juce::SmoothedValue<float>, numSmoothed> smoothed;
    float target (int index) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterProcessor)
};
