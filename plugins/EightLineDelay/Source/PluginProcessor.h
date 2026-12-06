#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "EightLinePresets.h"

class EightLineProcessor : public juce::AudioProcessor
{
public:
    EightLineProcessor();
    ~EightLineProcessor() override = default;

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
    static juce::String pid (int band, const char* name) { return "b" + juce::String (band + 1) + "_" + name; }

    // Builds engine parameters from the current parameter values (any thread).
    eld::Params buildParams() const;

    // Message thread: renders the echo pattern of the current settings for the
    // rhythm display (peak envelope per column). Returns the window length in ms.
    double renderPattern (std::vector<float>& envL, std::vector<float>& envR, int columns);

    juce::AudioProcessorValueTreeState apvts;
    eld::EightLineDelay dsp;
    std::atomic<float> hostBpm { 120.0f };
    std::atomic<bool>  hostHasTempo { false };
    double lastPreviewPatternMs = 0.0; // set by renderPattern

private:
    struct BandPtrs
    {
        std::atomic<float> *on, *in, *phase, *group, *wave, *time, *lcf, *hcf, *fb, *tap, *speed, *depth, *pan, *level;
    };
    std::array<BandPtrs, eld::kBands> bp {};
    std::atomic<float> *effect = nullptr, *direct = nullptr, *sync = nullptr, *length = nullptr;

    static constexpr int kChunk = 512;
    std::vector<float> sL, sR, oL, oR;
    int currentProgram = 0;

    eld::EightLineDelay preview; // offline engine for the rhythm display

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EightLineProcessor)
};
