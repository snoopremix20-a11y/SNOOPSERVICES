#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Dsp.h"
#include <atomic>
#include <memory>

class DrumsProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    static constexpr int numBands = 6, scopeSize = 2048;

    DrumsProcessor();
    ~DrumsProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SNOOPSERVICES DRUMS"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }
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
    drums::BandSettings bandSettings (int index) const;
    drums::PultecSettings pultecSettings() const;

    juce::AudioProcessorValueTreeState state;
    std::atomic<float> compReduction { 0.0f }, clipReduction { 0.0f }, outputPeak { 0.0f };
    std::array<std::atomic<float>, numBands> dynamicGain {};
    std::array<std::atomic<float>, scopeSize> scope {};   // señal tras el EQ, para el espectro
    std::atomic<int> scopePosition { 0 };
    double currentSampleRate() const { return sr.load(); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void processChunk (float* left, float* right, int numSamples);
    void handleAsyncUpdate() override { setLatencySamples (pendingLatency.load()); }
    int latencyFor (int mode) const;

    static constexpr int maxChunk = 512, updateEvery = 16;
    std::atomic<double> sr { 44100.0 };

    struct BandParams { std::atomic<float> *on, *type, *freq, *gain, *q, *dyn, *range, *thr; };
    std::array<BandParams, numBands> bandParams {};
    std::array<drums::EqBand, numBands> bands;
    std::array<drums::BandSettings, numBands> settings;
    drums::Compressor compressor;
    drums::Pultec pultec;
    drums::Transient transient;

    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 2> oversamplers;
    std::array<std::array<float, 256>, 2> dryLine {};
    int dryWrite = 0, osMode = 0, latency = 0;
    std::atomic<int> pendingLatency { 0 };
    juce::AudioBuffer<float> monoScratch;

    enum Smoothed { sIn, sEqOn, sCompOn, sMakeup, sMix, sPulOn, sTransOn, sAttack, sSustain, sTDrive,
                    sClipOn, sClipDrive, sCeiling, sHardness, sBypass, numSmoothed };
    std::array<juce::SmoothedValue<float>, numSmoothed> smoothed;
    std::array<std::atomic<float>*, numSmoothed> raw {};
    float target (int index) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumsProcessor)
};
