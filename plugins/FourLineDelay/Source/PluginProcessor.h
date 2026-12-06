#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "FourLineDSP.h"

class FourLineProcessor : public juce::AudioProcessor
{
public:
    FourLineProcessor();
    ~FourLineProcessor() override = default;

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
    static const char* delayPrefix (int i) { static const char* p[] = { "l1", "l2", "r1", "r2" }; return p[i]; }
    static juce::String pid (int i, const char* name) { return juce::String (delayPrefix (i)) + "_" + name; }

    fld::Params buildParams() const;

    // Message thread: echo pattern of the current settings for the display.
    // Returns the window length in ms.
    double renderPattern (std::vector<float>& envL, std::vector<float>& envR, int columns);

    juce::AudioProcessorValueTreeState apvts;
    fld::FourLineDelay dsp;
    std::atomic<float> hostBpm { 120.0f };
    std::atomic<bool>  hostHasTempo { false };

private:
    struct DelayPtrs { std::atomic<float> *div, *fb, *level; };
    std::array<DelayPtrs, fld::kDelays> dp {};
    std::atomic<float> *cross = nullptr, *type = nullptr, *modDepth = nullptr, *modRate = nullptr, *mix = nullptr;

    static constexpr int kChunk = 512;
    std::vector<float> sL, sR, oL, oR;
    int currentProgram = 0;
    fld::FourLineDelay preview;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FourLineProcessor)
};
