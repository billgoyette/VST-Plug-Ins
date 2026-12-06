#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "MachineDSP.h"

class TwelveMachineProcessor : public juce::AudioProcessor
{
public:
    TwelveMachineProcessor();
    ~TwelveMachineProcessor() override = default;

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
    tmd::Params buildParams() const;

    juce::AudioProcessorValueTreeState apvts;
    tmd::MachineDelay dsp;
    std::atomic<float> hostBpm { 120.0f };
    std::atomic<bool>  hostHasTempo { false };

private:
    std::atomic<float> *machine, *time, *sync, *division, *repeats, *mix, *filter, *grit, *speed, *depth, *p1, *p2;
    static constexpr int kChunk = 512;
    std::vector<float> sL, sR, oL, oR;
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TwelveMachineProcessor)
};
