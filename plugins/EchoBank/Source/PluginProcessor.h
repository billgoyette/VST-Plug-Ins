#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "EchoBankDSP.h"

class EchoBankProcessor : public juce::AudioProcessor
{
public:
    EchoBankProcessor();
    ~EchoBankProcessor() override = default;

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
    double getTailLengthSeconds() const override { return 15.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    ebk::Params buildParams() const;

    juce::AudioProcessorValueTreeState apvts;
    ebk::EchoBank dsp;
    std::atomic<float> hostBpm { 120.0f };
    std::atomic<bool>  hostHasTempo { false };

private:
    std::atomic<float> *model, *time, *sync, *subdiv, *repeats, *tweak, *tweez, *mix, *reverb, *rDecay, *rTweak, *routing, *rMix;
    static constexpr int kChunk = 512;
    std::vector<float> sL, sR, oL, oR;
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EchoBankProcessor)
};
