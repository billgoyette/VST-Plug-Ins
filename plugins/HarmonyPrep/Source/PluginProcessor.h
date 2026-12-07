#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "PrepCore.h"

// Harmony Prep works like a capture-then-render tool:
//   1. CAPTURE: while the song plays, the harmony (main input) and the lead
//      (sidechain input) are recorded at their timeline positions.
//   2. PROCESS: the harmony is rebuilt on a background thread.
//   3. While playing, the plug-in outputs the prepped harmony in time with the
//      song (or the original, for A/B). EXPORT writes it to a WAV file that
//      starts at the beginning of the song, ready for ReSing.
// Captured and prepped audio are kept in a cache folder so they come back
// with the session.
class HarmonyPrepProcessor : public juce::AudioProcessor,
                             private juce::AudioProcessorValueTreeState::Listener
{
public:
    HarmonyPrepProcessor();
    ~HarmonyPrepProcessor() override;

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
    void updateTrackProperties (const TrackProperties& p) override { trackName = p.name; }

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // ---- workflow (message thread) ----
    enum class Stage { Empty, Capturing, Captured, Processing, Ready, Failed };
    Stage getStage() const { return stage.load(); }
    void setCapture (bool on);
    bool isCaptureArmed() const { return captureArmed.load(); }
    void startProcessing();
    void cancelProcessing();
    void clearAll();
    bool canExport() const { return stage.load() == Stage::Ready; }
    bool exportTo (const juce::File& file, juce::String& error);
    juce::String suggestedExportName() const;
    // A WAV of the prepped harmony for dragging onto a track: written to
    // Documents/Harmony Prep/Exports (not the cache, so CLEAR never breaks a
    // clip that uses it), and reused while the render and Output are unchanged.
    juce::File fileForDrag (juce::String& error);
    void newVariation();

    double getProgress() const { return progress.load(); }
    juce::String getStatusText() const;
    juce::String getKeyText() const;
    double getCapturedSeconds() const;
    bool settingsChangedSinceRender() const { return settingsDirty.load() && stage.load() == Stage::Ready; }

    // level indicators for the editor (peak, decays in the editor)
    std::atomic<float> harmLevel { 0.0f }, leadLevel { 0.0f };
    std::atomic<bool> sidechainConnected { false };

private:
    void parameterChanged (const juce::String&, float) override { settingsDirty = true; }
    hprep::Settings currentSettings() const;
    bool allocateCapture();
    void runRender();               // background thread body
    void saveCache();
    void loadCacheAsync();
    juce::File cacheDir() const;

    class Worker;
    std::unique_ptr<Worker> worker;

    // capture (mono, from timeline sample 0)
    juce::SpinLock bufferLock;      // audio thread try-locks; message thread locks to (re)allocate
    std::vector<float> capLead, capHarm, prepped;
    std::vector<uint8_t> capturedBlocks;   // one flag per kCapBlock samples
    static constexpr int kCapBlock = 1024;
    std::atomic<int64_t> capStart { -1 }, capEnd { 0 };
    std::atomic<bool> captureArmed { false }, preppedReady { false };
    std::atomic<Stage> stage { Stage::Empty };
    std::atomic<double> progress { 0.0 };
    std::atomic<bool> cancelFlag { false }, settingsDirty { false };
    double sampleRate = 44100.0;
    int64_t renderStart = 0;        // timeline sample where `prepped` starts

    // cached pitch analysis (reused while the capture is unchanged)
    hprep::PitchTrack leadPitch, harmPitch;
    int64_t analysedStart = -1, analysedEnd = -1;
    std::atomic<uint32_t> captureGeneration { 0 };
    uint32_t analysedGeneration = 0xffffffffu;

    mutable juce::CriticalSection textLock;
    juce::String statusText { "Route the lead vocal to the sidechain, press CAPTURE and play the song." };
    juce::String keyText;
    juce::String instanceId;
    int currentProgram = 0;
    std::atomic<uint32_t> renderCount { 0 };
    juce::File dragFile;
    uint32_t dragFileRender = 0;
    float dragFileGainDb = 0.0f;
    juce::String trackName;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HarmonyPrepProcessor)
};
