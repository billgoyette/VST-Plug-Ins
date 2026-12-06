#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
using FRange = juce::NormalisableRange<float>;

FRange freqRange (float lo, float hi, float centre)
{
    FRange r (lo, hi);
    r.setSkewForCentre (centre);
    return r;
}

juce::String fmtHz (float v, int)
{
    return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz"
                        : juce::String (juce::roundToInt (v)) + " Hz";
}
juce::String fmtDb (float v, int)  { return (v > 0.04f ? "+" : "") + juce::String (v, 1) + " dB"; }
juce::String fmtPct (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
juce::String fmtQ (float v, int)   { return "Q " + juce::String (v, 1); }

// ---- Factory presets --------------------------------------------------------
struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values; // anything not listed = default
};

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list {
        { "Init (Flat)", {} },
        { "Piezo DI - Mix Ready",
          { { "source", 1 }, { "lowcut", 80 }, { "boomfreq", 160 }, { "boomamt", 0.4f }, { "quackfreq", 1200 }, { "quackamt", 0.6f },
            { "bass", -2 }, { "lowmid", -2 }, { "mid", -3 }, { "midfreq", 1000 }, { "midq", 1.2f },
            { "presence", 2 }, { "treble", 1 }, { "air", 3 }, { "hicut", 14000 }, { "comp", 0.4f },
            { "satdrive", 0.2f }, { "sattype", 1 } } },
        { "Strummed Rhythm Bed",
          { { "lowcut", 120 }, { "boomfreq", 180 }, { "boomamt", 0.5f }, { "quackfreq", 1300 }, { "quackamt", 0.3f },
            { "bass", -3 }, { "lowmid", -4 }, { "mid", -1 }, { "midfreq", 600 },
            { "presence", 2 }, { "treble", 2 }, { "air", 3 }, { "hicut", 16000 }, { "comp", 0.55f },
            { "excfreq", 5000 }, { "exctreble", 0.35f } } },
        { "Fingerpicked Feature",
          { { "lowcut", 60 }, { "boomfreq", 140 }, { "boomamt", 0.3f }, { "quackamt", 0.2f },
            { "bass", 1 }, { "lowmid", -1 }, { "presence", 1.5f }, { "treble", 1 }, { "air", 2 }, { "comp", 0.3f } } },
        { "Mic'd Dreadnought - Tame Boom",
          { { "source", 3 }, { "lowcut", 90 }, { "boomfreq", 120 }, { "boomamt", 0.6f },
            { "bass", -2 }, { "lowmid", -3 }, { "mid", -2 }, { "midfreq", 400 }, { "midq", 1.0f },
            { "presence", 1.5f }, { "air", 2 }, { "comp", 0.35f } } },
        { "Singer-Songwriter Upfront",
          { { "lowcut", 70 }, { "boomamt", 0.35f }, { "quackamt", 0.3f },
            { "lowmid", -2 }, { "mid", -2 }, { "midfreq", 500 }, { "presence", 3 }, { "air", 3 }, { "comp", 0.45f },
            { "satdrive", 0.25f }, { "excfreq", 4000 }, { "exctreble", 0.3f }, { "excbass", 0.2f } } },
        { "Live - Feedback Fighter",
          { { "source", 1 }, { "lowcut", 100 }, { "notchfreq", 110 }, { "notchdepth", 12 }, { "notchq", 8 },
            { "boomamt", 0.5f }, { "quackamt", 0.4f }, { "lowmid", -2 }, { "presence", 1 },
            { "hicut", 12000 }, { "comp", 0.3f } } },
        { "Lap Steel / Resonator Smooth",
          { { "lowcut", 90 }, { "quackfreq", 1800 }, { "quackamt", 0.5f },
            { "lowmid", -2 }, { "mid", -2 }, { "midfreq", 2200 }, { "midq", 1.5f },
            { "presence", -1 }, { "hicut", 11000 }, { "comp", 0.35f }, { "satdrive", 0.3f }, { "sattype", 1 } } },
        { "Vintage Tube Warmth",
          { { "lowcut", 70 }, { "boomamt", 0.3f }, { "quackamt", 0.4f }, { "lowmid", -1 },
            { "treble", -1.5f }, { "hicut", 13000 }, { "satdrive", 0.45f }, { "sattype", 1 },
            { "excbass", 0.25f }, { "comp", 0.4f } } },
        { "Studio Sheen (Tape + Exciter)",
          { { "lowcut", 90 }, { "boomamt", 0.35f }, { "quackamt", 0.3f }, { "lowmid", -2 }, { "presence", 1 },
            { "satdrive", 0.25f }, { "sattype", 0 }, { "excfreq", 4500 }, { "exctreble", 0.5f },
            { "excbass", 0.15f }, { "comp", 0.4f } } },
        { "Condenser 12in @ 12th - Natural",
          { { "source", 3 }, { "lowcut", 70 }, { "boomfreq", 150 }, { "boomamt", 0.3f },
            { "lowmid", -1 }, { "presence", 1 }, { "air", 2 }, { "satdrive", 0.15f }, { "comp", 0.3f } } },
        { "Condenser - Strummed in Dense Mix",
          { { "source", 3 }, { "lowcut", 130 }, { "boomfreq", 180 }, { "boomamt", 0.45f },
            { "lowmid", -3 }, { "mid", -1.5f }, { "midfreq", 700 }, { "presence", 2 }, { "air", 3 },
            { "excfreq", 5000 }, { "exctreble", 0.3f }, { "comp", 0.5f } } },
        { "Condenser - Fingerstyle Intimate",
          { { "source", 3 }, { "lowcut", 60 }, { "boomfreq", 130 }, { "boomamt", 0.3f },
            { "bass", 1 }, { "air", 2 }, { "satdrive", 0.2f }, { "sattype", 1 },
            { "excbass", 0.2f }, { "comp", 0.35f } } },
        { "Magnetic Soundhole - Acoustic Tone",
          { { "source", 2 }, { "lowcut", 80 }, { "boomfreq", 120 }, { "boomamt", 0.3f },
            { "mid", -1 }, { "midfreq", 800 }, { "presence", 1 }, { "excfreq", 4500 },
            { "exctreble", 0.35f }, { "comp", 0.35f } } },
    };
    return list;
}
} // namespace

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout AcousticConditionerProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;

    auto add = [&ps] (const char* id, const char* name, FRange range, float def,
                      String (*fmt) (float, int), const char* unit = "")
    {
        ps.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { id, 1 }, name, range, def,
            AudioParameterFloatAttributes().withLabel (unit).withStringFromValueFunction (fmt)));
    };

    add ("input",      "Input",        FRange (-18.0f, 18.0f, 0.1f), 0.0f, fmtDb, "dB");
    ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { "invert", 1 }, "Polarity Invert", false));
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "source", 1 }, "Source",
                      StringArray { "Neutral", "Piezo DI", "Magnetic DI", "Condenser Mic" }, 0));
    add ("voicing",    "Voicing",      FRange (0.0f, 1.0f, 0.01f),             1.0f, fmtPct);
    add ("lowcut",     "Low Cut",      freqRange (20.0f, 400.0f, 90.0f),       40.0f, fmtHz, "Hz");
    add ("notchfreq",  "Notch Freq",   freqRange (50.0f, 500.0f, 150.0f),     120.0f, fmtHz, "Hz");
    add ("notchdepth", "Notch Depth",  FRange (0.0f, 18.0f, 0.1f),               0.0f,
         [] (float v, int) { return v < 0.05f ? juce::String ("0.0 dB") : "-" + juce::String (v, 1) + " dB"; }, "dB");
    add ("notchq",     "Notch Width",  freqRange (1.0f, 12.0f, 4.0f),           4.0f, fmtQ);
    add ("boomfreq",   "Boom Freq",    freqRange (80.0f, 400.0f, 180.0f),     180.0f, fmtHz, "Hz");
    add ("boomamt",    "Boom Tamer",   FRange (0.0f, 1.0f, 0.01f),               0.0f, fmtPct);
    add ("quackfreq",  "Quack Freq",   freqRange (600.0f, 3000.0f, 1300.0f), 1200.0f, fmtHz, "Hz");
    add ("quackamt",   "Quack Tamer",  FRange (0.0f, 1.0f, 0.01f),               0.0f, fmtPct);
    add ("bass",       "Bass",         FRange (-12.0f, 12.0f, 0.1f),             0.0f, fmtDb, "dB");
    add ("lowmid",     "Low-Mid",      FRange (-12.0f, 12.0f, 0.1f),             0.0f, fmtDb, "dB");
    add ("mid",        "Mid",          FRange (-12.0f, 12.0f, 0.1f),             0.0f, fmtDb, "dB");
    add ("midfreq",    "Mid Freq",     freqRange (200.0f, 5000.0f, 1000.0f),  800.0f, fmtHz, "Hz");
    add ("midq",       "Mid Q",        freqRange (0.4f, 4.0f, 1.2f),            1.0f, fmtQ);
    add ("presence",   "Presence",     FRange (-12.0f, 12.0f, 0.1f),             0.0f, fmtDb, "dB");
    add ("treble",     "Treble",       FRange (-12.0f, 12.0f, 0.1f),             0.0f, fmtDb, "dB");
    add ("air",        "Air",          FRange (0.0f, 9.0f, 0.1f),                0.0f, fmtDb, "dB");
    add ("satdrive",   "Saturation",   FRange (0.0f, 1.0f, 0.01f),             0.0f, fmtPct);
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "sattype", 1 }, "Saturation Type",
                                                          StringArray { "Tape", "Tube" }, 0));
    add ("excfreq",    "Exciter Tune", freqRange (1500.0f, 10000.0f, 4000.0f), 4000.0f, fmtHz, "Hz");
    add ("exctreble",  "Exciter Treble", FRange (0.0f, 1.0f, 0.01f),           0.0f, fmtPct);
    add ("excbass",    "Exciter Bass", FRange (0.0f, 1.0f, 0.01f),             0.0f, fmtPct);
    add ("hicut",      "Hi Cut",       freqRange (3000.0f, 20000.0f, 9000.0f), 20000.0f,
         [] (float v, int i) { return v >= 19900.0f ? juce::String ("Off") : fmtHz (v, i); }, "Hz");
    add ("comp",       "Compressor",   FRange (0.0f, 1.0f, 0.01f),               0.0f, fmtPct);
    add ("blend",      "Blend",        FRange (0.0f, 1.0f, 0.01f),               1.0f, fmtPct);
    add ("output",     "Output",       FRange (-18.0f, 18.0f, 0.1f),             0.0f, fmtDb, "dB");

    return { ps.begin(), ps.end() };
}

//==============================================================================
AcousticConditionerProcessor::AcousticConditionerProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto bind = [this] (P& p, const char* id)
    {
        p.v = apvts.getRawParameterValue (id);
        jassert (p.v != nullptr);
    };
    bind (input, "input");       bind (invert, "invert");     bind (lowCut, "lowcut");
    bind (notchFreq, "notchfreq"); bind (notchDepth, "notchdepth"); bind (notchQ, "notchq");
    bind (boomFreq, "boomfreq"); bind (boomAmt, "boomamt");   bind (quackFreq, "quackfreq");
    bind (quackAmt, "quackamt"); bind (bass, "bass");         bind (lowMid, "lowmid");
    bind (mid, "mid");           bind (midFreq, "midfreq");   bind (midQ, "midq");
    bind (presence, "presence"); bind (treble, "treble");     bind (air, "air");
    bind (hiCut, "hicut");       bind (comp, "comp");         bind (blend, "blend");
    bind (output, "output");
    bind (satDrive, "satdrive"); bind (satType, "sattype");
    bind (source, "source"); bind (voicing, "voicing");
    bind (exciteFreq, "excfreq"); bind (exciteTreble, "exctreble"); bind (exciteBass, "excbass");
}

bool AcousticConditionerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void AcousticConditionerProcessor::prepareToPlay (double sampleRate, int)
{
    dsp.prepare (sampleRate);
}

void AcousticConditionerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    acdsp::Params p;
    p.inputDb      = input.get();
    p.invert       = invert.get() > 0.5f;
    p.sourceMode   = juce::roundToInt (source.get());
    p.voicing      = voicing.get();
    p.lowCutHz     = lowCut.get();
    p.notchHz      = notchFreq.get();
    p.notchDepthDb = notchDepth.get();
    p.notchQ       = notchQ.get();
    p.boomHz       = boomFreq.get();
    p.boomAmt      = boomAmt.get();
    p.quackHz      = quackFreq.get();
    p.quackAmt     = quackAmt.get();
    p.bassDb       = bass.get();
    p.lowMidDb     = lowMid.get();
    p.midDb        = mid.get();
    p.midHz        = midFreq.get();
    p.midQ         = midQ.get();
    p.presenceDb   = presence.get();
    p.trebleDb     = treble.get();
    p.airDb        = air.get();
    p.satDrive     = satDrive.get();
    p.satTube      = satType.get() > 0.5f;
    p.exciteHz     = exciteFreq.get();
    p.exciteTreble = exciteTreble.get();
    p.exciteBass   = exciteBass.get();
    p.hiCutHz      = hiCut.get();
    p.comp         = comp.get();
    p.blend        = blend.get();
    p.outputDb     = output.get();
    dsp.setParams (p);

    dsp.process (buffer.getArrayOfWritePointers(), juce::jmin (numIn, numOut), buffer.getNumSamples());
}

//==============================================================================
int AcousticConditionerProcessor::getNumPrograms() { return (int) presets().size(); }

const juce::String AcousticConditionerProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? juce::String (presets()[(size_t) index].name)
                                                              : juce::String();
}

void AcousticConditionerProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms()))
        return;

    currentProgram = index;

    // Reset everything to default, then apply the preset's values.
    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
            rp->setValueNotifyingHost (rp->getDefaultValue());

    for (const auto& [id, value] : presets()[(size_t) index].values)
        if (auto* rp = apvts.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));
}

//==============================================================================
void AcousticConditionerProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void AcousticConditionerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = tree.getProperty ("program", 0);
            apvts.replaceState (tree);
        }
}

//==============================================================================
// Auto Learn
void AcousticConditionerProcessor::startLearn()
{
    dsp.learn.start();
    learnStatus  = LearnStatus::Listening;
    learnStartMs = juce::Time::getMillisecondCounterHiRes();
    learnDetail.clear();
    startTimerHz (10);
}

void AcousticConditionerProcessor::cancelLearn()
{
    dsp.learn.cancel();
    stopTimer();
    learnStatus  = LearnStatus::Idle;
    learnMessage = "Learn cancelled.";
}

void AcousticConditionerProcessor::undoLearn()
{
    if (! undoState.isValid()) return;
    apvts.replaceState (undoState.createCopy());
    undoState = {};
    learnStatus  = LearnStatus::Idle;
    learnMessage = "Settings restored to how they were before Learn.";
}

juce::String AcousticConditionerProcessor::getLearnMessage() const
{
    if (learnStatus == LearnStatus::Listening)
    {
        const double secs = (juce::Time::getMillisecondCounterHiRes() - learnStartMs) / 1000.0;
        if (dsp.learn.samplesCaptured() == 0 && secs > 2.0)
            return "Waiting for audio... start playback of the guitar track.";
        return "Listening... keep playing (" + juce::String (juce::roundToInt (getLearnProgress() * 100.0f)) + "%)";
    }
    if (learnMessage.isEmpty())
        return "Press LEARN, then play 15+ seconds of the part.";
    return learnMessage;
}

void AcousticConditionerProcessor::timerCallback()
{
    if (learnStatus != LearnStatus::Listening) { stopTimer(); return; }

    const int state = dsp.learn.getState();
    const double secs = (juce::Time::getMillisecondCounterHiRes() - learnStartMs) / 1000.0;

    if (state == acdsp::LearnCapture::Ready)
        finishLearn (dsp.learn.samplesCaptured());
    else if (state == acdsp::LearnCapture::Idle) // audio engine was reset (sample rate change etc.)
    {
        stopTimer();
        learnStatus  = LearnStatus::Failed;
        learnMessage = "Learning was interrupted - please try again.";
    }
    else if (secs > 90.0)
    {
        // timed out: use what we have if it's enough
        const int got = dsp.learn.samplesCaptured();
        if (got > (int) (dsp.learn.sampleRate() * 4.0)) finishLearn (got);
        else
        {
            dsp.learn.cancel();
            stopTimer();
            learnStatus  = LearnStatus::Failed;
            learnMessage = "Didn't hear enough guitar - play the track while learning.";
        }
    }
}

void AcousticConditionerProcessor::finishLearn (int samples)
{
    dsp.learn.cancel(); // stop the audio thread writing; [0, samples) is stable
    stopTimer();

    const auto target = getLearnTarget() == 1 ? acdsp::learn::Target::Sparse : acdsp::learn::Target::BandMix;
    const auto result = acdsp::learn::analyse (dsp.learn.data(), samples, dsp.learn.sampleRate(), target);

    learnMessage = result.message;
    learnDetail  = result.detail;
    if (! result.ok) { learnStatus = LearnStatus::Failed; return; }

    applyLearnResult (result);
    learnStatus = LearnStatus::Done;
}

void AcousticConditionerProcessor::applyLearnResult (const acdsp::learn::Result& r)
{
    undoState = apvts.copyState();

    auto set = [this] (const char* id, float value)
    {
        if (auto* p = apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (value));
            p->endChangeGesture();
        }
    };

    set ("input", r.inputDb);       set ("output", r.outputDb);
    set ("lowcut", r.lowCutHz);     set ("hicut", r.hiCutHz);
    set ("notchdepth", r.notchDepthDb);
    if (r.notchDepthDb > 0.0f) { set ("notchfreq", r.notchHz); set ("notchq", r.notchQ); }
    set ("boomamt", r.boomAmt);     set ("boomfreq", r.boomHz);
    set ("quackamt", r.quackAmt);   set ("quackfreq", r.quackHz);
    set ("bass", r.bassDb);         set ("lowmid", r.lowMidDb);
    set ("mid", r.midDb);           set ("midfreq", r.midHz);       set ("midq", r.midQ);
    set ("presence", r.presenceDb); set ("treble", r.trebleDb);     set ("air", r.airDb);
    set ("comp", r.comp);
}

juce::AudioProcessorEditor* AcousticConditionerProcessor::createEditor()
{
    return new AcousticConditionerEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AcousticConditionerProcessor();
}
