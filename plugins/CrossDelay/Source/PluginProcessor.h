#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "CrossDelayDSP.h"

class CrossDelayProcessor : public juce::AudioProcessor
{
public:
    CrossDelayProcessor();
    ~CrossDelayProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;
    xdelay::CrossDelay dsp;
    std::atomic<float> hostBpm { 120.0f };
    std::atomic<bool>  hostHasTempo { false };

private:
    struct P
    {
        std::atomic<float>* v = nullptr;
        float get() const { return v->load(); }
    };
    P syncA, divA, msA, syncB, divB, msB, feedback, cross, modDepth, modRate, dirt, damping, width, mix;

    static constexpr int kChunk = 512;
    std::vector<float> scratchL, scratchR, scratchOutL, scratchOutR;
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CrossDelayProcessor)
};
