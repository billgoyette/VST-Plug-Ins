// PluginCheck: loads each VST3 bundle given on the command line like a host's
// scanner does (describe, instantiate, prepare, process, save/restore state,
// open the editor) and prints what happens. Exit code is non-zero on failure.
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::VST3PluginFormat fmt;
    int failures = 0;

    for (int a = 1; a < argc; ++a)
    {
        const juce::String path (argv[a]);
        juce::OwnedArray<juce::PluginDescription> descs;
        fmt.findAllTypesForFile (descs, path);
        std::printf ("== %s: %d plug-in type(s)\n", path.toRawUTF8(), descs.size());
        if (descs.isEmpty()) { std::printf ("   FAIL: no plug-in found in bundle\n"); ++failures; continue; }

        for (auto* d : descs)
        {
            std::printf ("   name='%s' vendor='%s' version='%s' id=%08x category='%s'\n",
                         d->name.toRawUTF8(), d->manufacturerName.toRawUTF8(), d->version.toRawUTF8(),
                         (unsigned) d->uniqueId, d->category.toRawUTF8());
            for (double sr : { 44100.0, 48000.0, 96000.0 })
            {
                juce::String err;
                auto inst = fmt.createInstanceFromDescription (*d, sr, 512, err);
                if (inst == nullptr) { std::printf ("   FAIL: could not create at %.0f Hz: %s\n", sr, err.toRawUTF8()); ++failures; continue; }
                inst->enableAllBuses();
                inst->setRateAndBufferSizeDetails (sr, 512);
                inst->prepareToPlay (sr, 512);
                juce::AudioBuffer<float> buf (juce::jmax (2, inst->getTotalNumInputChannels(), inst->getTotalNumOutputChannels()), 512); // room for sidechain inputs too
                juce::MidiBuffer midi;
                bool finite = true;
                for (int k = 0; k < 100; ++k)
                {
                    buf.clear();
                    if (k == 0) buf.setSample (0, 0, 0.5f);
                    inst->processBlock (buf, midi);
                    for (int c = 0; c < buf.getNumChannels(); ++c)
                        for (int i = 0; i < buf.getNumSamples(); ++i)
                            if (! std::isfinite (buf.getSample (c, i))) finite = false;
                }
                juce::MemoryBlock mb;
                inst->getStateInformation (mb);
                inst->setStateInformation (mb.getData(), (int) mb.getSize());
                int edW = 0, edH = 0;
                if (inst->hasEditor())
                    if (std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorIfNeeded()); ed != nullptr)
                    { edW = ed->getWidth(); edH = ed->getHeight(); }
                inst->releaseResources();
                std::printf ("   %.0f Hz: params=%d programs=%d state=%d bytes audio=%s editor=%dx%d\n",
                             sr, (int) inst->getParameters().size(), inst->getNumPrograms(), (int) mb.getSize(),
                             finite ? "ok" : "NOT FINITE", edW, edH);
                if (! finite) ++failures;
            }
        }
    }
    std::printf (failures == 0 ? "ALL PLUG-INS LOADED OK\n" : "%d FAILURE(S)\n", failures);
    return failures == 0 ? 0 : 1;
}
