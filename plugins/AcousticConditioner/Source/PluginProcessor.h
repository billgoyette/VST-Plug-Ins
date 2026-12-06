#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "AcousticDSP.h"
#include "AutoLearn.h"

class AcousticConditionerProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    AcousticConditionerProcessor();
    ~AcousticConditionerProcessor() override { stopTimer(); }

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
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;
    acdsp::Conditioner dsp;

    // ---- Auto Learn (message thread only) ----
    enum class LearnStatus { Idle, Listening, Done, Failed };
    void startLearn();
    void cancelLearn();
    void undoLearn();
    bool canUndoLearn() const { return undoState.isValid(); }
    LearnStatus getLearnStatus() const { return learnStatus; }
    float getLearnProgress() const { return dsp.learn.progress(); }
    juce::String getLearnMessage() const;
    juce::String getLearnDetail() const { return learnDetail; }
    int  getLearnTarget() const { return (int) apvts.state.getProperty ("learnTarget", 0); }
    void setLearnTarget (int t) { apvts.state.setProperty ("learnTarget", t, nullptr); }

private:
    struct P
    {
        std::atomic<float>* v = nullptr;
        float get() const { return v->load(); }
    };
    P input, invert, lowCut, notchFreq, notchDepth, notchQ, boomFreq, boomAmt, quackFreq, quackAmt,
      bass, lowMid, mid, midFreq, midQ, presence, treble, air, hiCut, comp, blend, output,
      satDrive, satType, exciteFreq, exciteTreble, exciteBass, source, voicing;

    int currentProgram = 0;

    void timerCallback() override;
    void finishLearn (int samples);
    void applyLearnResult (const acdsp::learn::Result&);

    LearnStatus learnStatus = LearnStatus::Idle;
    juce::String learnMessage, learnDetail;
    juce::ValueTree undoState;
    double learnStartMs = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AcousticConditionerProcessor)
};
