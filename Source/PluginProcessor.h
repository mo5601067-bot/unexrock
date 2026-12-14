#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Nuclear808.h"
#include "Presets.h"

class UnexrockProcessor : public juce::AudioProcessor
{
public:
    UnexrockProcessor();
    ~UnexrockProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "unexrock"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }

    int getNumPrograms() override { return (int) unex::getPresets().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void readParams();
    void renderChunk (juce::AudioBuffer<float>& buffer, int start, int end);

    static constexpr int kMaxChunk = 2048;
    static constexpr int kOversample = 4;  // 2^2

    unex::Params params;
    unex::Voice voice;
    unex::PostChain post;
    juce::dsp::Oversampling<float> oversampler { 1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> nuclearSmooth;

    std::vector<float> dryBuf, wetBuf, nucBuf;
    int currentProgram = 0;

    std::atomic<float> *pNuclear = nullptr, *pTune = nullptr, *pDecay = nullptr, *pGlide = nullptr, *pPunch = nullptr,
                       *pPunchTime = nullptr, *pTone = nullptr, *pSub = nullptr, *pLevel = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UnexrockProcessor)
};
