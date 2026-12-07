#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "VocalEngine.h"
#include "VocalSetup.h"

class VocalStripProcessor : public juce::AudioProcessor
{
public:
    VocalStripProcessor();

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
    double getTailLengthSeconds() const override { return 8.0; } // delay / reverb tails

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;
    vsdsp::Engine dsp;

    // ---- Voice / Style setup (message thread only) ----
    // -1 = not chosen yet
    int getVoice() const { return (int) apvts.state.getProperty ("voice", -1); }
    int getStyle() const { return (int) apvts.state.getProperty ("style", -1); }
    // Loads the starting setup for the chosen voice and style (a missing one
    // defaults to Male / Country) and keeps the previous settings for Undo.
    void applySetup (int voice, int style);
    void undo();
    bool canUndo() const { return undoState.isValid(); }

    // Host tempo (or 120 if the host doesn't give one), for the delay readout.
    std::atomic<float> hostBpm { 120.0f };

private:
    struct P
    {
        std::atomic<float>* v = nullptr;
        float get() const { return v->load(); }
    };
    P input, mic, micCorr, hpf, hpfSlope, gateOn, gateThr, gateRange, gateHold, gateRel,
      c1Thr, c1Ratio, c1Att, c1Rel, c1Gain, c1Mix,
      body, bodyFreq, lmid, lmidFreq, lmidQ, mid, midFreq, midQ, pres, presFreq, presQ, air, airFreq,
      dsFreq, dsThr, dsRange, dsMode, dsListen,
      c2Thr, c2Ratio, c2Att, c2Rel, c2Gain, c2Mix, output,
      excOn, excFreq, excAmt, dblOn, dblTime, dblDetune, dblWidth, dblMix,
      dlyOn, dlyNote, dlyTime, dlyFb, dlyPing, dlyMod, dlyLoCut, dlyHiCut, dlyLevel,
      slapOn, slapTime, slapLevel, revOn, revType, revDecay, revPre, revTone, revLevel,
      fxRoute, fxBlend, duck, monoCheck;

    void setParam (const char* id, float value);

    int currentProgram = 0;
    juce::ValueTree undoState;
    juce::AudioBuffer<float> scratch; // right channel when the output is mono

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalStripProcessor)
};
