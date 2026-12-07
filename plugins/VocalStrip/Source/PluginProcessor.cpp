#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
using FRange = juce::NormalisableRange<float>;

FRange skewed (float lo, float hi, float centre)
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
juce::String fmtDb (float v, int)    { return (v > 0.04f ? "+" : "") + juce::String (v, 1) + " dB"; }
juce::String fmtDbAbs (float v, int) { return juce::String (v, 1) + " dB"; }
juce::String fmtPct (float v, int)   { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
juce::String fmtQ (float v, int)     { return "Q " + juce::String (v, 1); }
juce::String fmtMs (float v, int)    { return v < 10.0f ? juce::String (v, 1) + " ms" : juce::String (juce::roundToInt (v)) + " ms"; }
juce::String fmtRatio (float v, int) { return juce::String (v, v < 10.0f ? 1 : 0) + ":1"; }
juce::String fmtSec (float v, int)   { return juce::String (v, 1) + " s"; }
juce::String fmtCents (float v, int) { return juce::String (v, 1) + " ct"; }

// ---- Factory presets --------------------------------------------------------
struct Preset
{
    juce::String name;
    int voice = -1, style = -1;  // -1 = Init
};

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list = []
    {
        std::vector<Preset> l { { "Init", -1, -1 } };
        for (int v = 0; v < 2; ++v)
            for (int s = 0; s < 3; ++s)
                l.push_back ({ juce::String (vsdsp::voiceName ((vsdsp::Voice) v)) + " - "
                                   + vsdsp::styleName ((vsdsp::Style) s), v, s });
        return l;
    }();
    return list;
}
} // namespace

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout VocalStripProcessor::createLayout()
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
    auto choice = [&ps] (const char* id, const char* name, StringArray items, int def)
    {
        ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    };
    auto toggle = [&ps] (const char* id, const char* name, bool def)
    {
        ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };

    const FRange thrRange (-50.0f, 0.0f, 0.1f);
    const FRange gainRange (-12.0f, 12.0f, 0.1f);
    const FRange eqRange (-12.0f, 12.0f, 0.1f);

    add ("input", "Input", FRange (-18.0f, 18.0f, 0.1f), 0.0f, fmtDb, "dB");
    choice ("mic", "Mic", { "Neutral", "SM58", "SM7", "Medium Condenser", "Large Condenser" }, 0);
    add ("miccorr", "Mic Correction", FRange (0.0f, 1.0f, 0.01f), 1.0f, fmtPct);
    add ("hpf", "HPF", skewed (20.0f, 300.0f, 90.0f), 80.0f, fmtHz, "Hz");
    choice ("hpfslope", "HPF Slope", { "12 dB/oct", "24 dB/oct" }, 1);

    toggle ("gateon", "Gate On", false);
    add ("gatethr", "Gate Threshold", FRange (-80.0f, -10.0f, 0.1f), -50.0f, fmtDbAbs, "dB");
    add ("gaterange", "Gate Range", FRange (0.0f, 60.0f, 0.1f), 18.0f, fmtDbAbs, "dB");
    add ("gatehold", "Gate Hold", skewed (0.0f, 500.0f, 80.0f), 60.0f, fmtMs, "ms");
    add ("gaterel", "Gate Release", skewed (10.0f, 1000.0f, 150.0f), 150.0f, fmtMs, "ms");

    add ("c1thr", "Comp 1 Threshold", thrRange, -12.0f, fmtDbAbs, "dB");
    add ("c1ratio", "Comp 1 Ratio", skewed (1.0f, 20.0f, 4.0f), 4.0f, fmtRatio);
    add ("c1att", "Comp 1 Attack", skewed (0.1f, 50.0f, 5.0f), 3.0f, fmtMs, "ms");
    add ("c1rel", "Comp 1 Release", skewed (10.0f, 1000.0f, 100.0f), 70.0f, fmtMs, "ms");
    add ("c1gain", "Comp 1 Gain", gainRange, 0.0f, fmtDb, "dB");
    add ("c1mix", "Comp 1 Mix", FRange (0.0f, 1.0f, 0.01f), 1.0f, fmtPct);

    add ("body", "Body", eqRange, 0.0f, fmtDb, "dB");
    add ("bodyfreq", "Body Freq", skewed (60.0f, 400.0f, 160.0f), 150.0f, fmtHz, "Hz");
    add ("lmid", "Low-Mid", eqRange, 0.0f, fmtDb, "dB");
    add ("lmidfreq", "Low-Mid Freq", skewed (150.0f, 1000.0f, 350.0f), 300.0f, fmtHz, "Hz");
    add ("lmidq", "Low-Mid Q", skewed (0.4f, 6.0f, 1.2f), 1.2f, fmtQ);
    add ("mid", "Mid", eqRange, 0.0f, fmtDb, "dB");
    add ("midfreq", "Mid Freq", skewed (400.0f, 3000.0f, 1100.0f), 1000.0f, fmtHz, "Hz");
    add ("midq", "Mid Q", skewed (0.4f, 6.0f, 1.2f), 1.0f, fmtQ);
    add ("pres", "Presence", eqRange, 0.0f, fmtDb, "dB");
    add ("presfreq", "Presence Freq", skewed (1500.0f, 8000.0f, 3800.0f), 4000.0f, fmtHz, "Hz");
    add ("presq", "Presence Q", skewed (0.4f, 6.0f, 1.2f), 1.0f, fmtQ);
    add ("air", "Air", eqRange, 0.0f, fmtDb, "dB");
    add ("airfreq", "Air Freq", skewed (6000.0f, 16000.0f, 11000.0f), 12000.0f, fmtHz, "Hz");

    add ("dsfreq", "De-ess Freq", skewed (3000.0f, 12000.0f, 6500.0f), 6500.0f, fmtHz, "Hz");
    add ("dsthr", "De-ess Threshold", thrRange, -30.0f, fmtDbAbs, "dB");
    add ("dsrange", "De-ess Range", FRange (0.0f, 20.0f, 0.1f), 8.0f, fmtDbAbs, "dB");
    choice ("dsmode", "De-ess Mode", { "Split", "Wide" }, 0);
    toggle ("dslisten", "De-ess Listen", false);

    add ("c2thr", "Comp 2 Threshold", thrRange, -20.0f, fmtDbAbs, "dB");
    add ("c2ratio", "Comp 2 Ratio", skewed (1.0f, 20.0f, 4.0f), 2.5f, fmtRatio);
    add ("c2att", "Comp 2 Attack", skewed (0.1f, 100.0f, 10.0f), 20.0f, fmtMs, "ms");
    add ("c2rel", "Comp 2 Release", skewed (10.0f, 2000.0f, 200.0f), 200.0f, fmtMs, "ms");
    add ("c2gain", "Comp 2 Gain", gainRange, 0.0f, fmtDb, "dB");
    add ("c2mix", "Comp 2 Mix", FRange (0.0f, 1.0f, 0.01f), 1.0f, fmtPct);

    // ---- Exciter / doubler (stage 5)
    toggle ("excon", "Exciter On", false);
    add ("excfreq", "Exciter Tune", skewed (2000.0f, 10000.0f, 5000.0f), 5000.0f, fmtHz, "Hz");
    add ("excamt", "Exciter Amount", FRange (0.0f, 1.0f, 0.01f), 0.3f, fmtPct);
    toggle ("dblon", "Doubler On", false);
    add ("dbltime", "Doubler Time", skewed (5.0f, 40.0f, 15.0f), 18.0f, fmtMs, "ms");
    add ("dbldetune", "Doubler Detune", FRange (0.0f, 25.0f, 0.1f), 8.0f, fmtCents, "ct");
    add ("dblwidth", "Doubler Width", FRange (0.0f, 1.0f, 0.01f), 0.8f, fmtPct);
    add ("dblmix", "Doubler Level", FRange (0.0f, 1.0f, 0.01f), 0.5f, fmtPct);

    // ---- Delay / slapback / routing (stage 3)
    toggle ("dlyon", "Delay On", false);
    {
        StringArray notes;
        for (int i = 0; i < vsdsp::kNumDelayNotes; ++i) notes.add (vsdsp::delayNoteName (i));
        choice ("dlynote", "Delay Sync", notes, 3);
    }
    add ("dlytime", "Delay Time", skewed (20.0f, 2000.0f, 350.0f), 500.0f, fmtMs, "ms");
    add ("dlyfb", "Delay Feedback", FRange (0.0f, 0.95f, 0.01f), 0.3f, fmtPct);
    toggle ("dlyping", "Delay Ping-Pong", false);
    add ("dlymod", "Delay Modulation", FRange (0.0f, 1.0f, 0.01f), 0.2f, fmtPct);
    add ("dlylocut", "Delay Low Cut", skewed (20.0f, 1000.0f, 200.0f), 200.0f, fmtHz, "Hz");
    add ("dlyhicut", "Delay High Cut", skewed (1000.0f, 16000.0f, 5000.0f), 5000.0f, fmtHz, "Hz");
    add ("dlylevel", "Delay Level", FRange (0.0f, 1.0f, 0.01f), 0.25f, fmtPct);
    toggle ("slapon", "Slapback On", false);
    add ("slaptime", "Slapback Time", FRange (40.0f, 200.0f, 1.0f), 110.0f, fmtMs, "ms");
    add ("slaplevel", "Slapback Level", FRange (0.0f, 1.0f, 0.01f), 0.2f, fmtPct);
    choice ("fxroute", "FX Routing", { "Parallel", "Series" }, 0);
    add ("fxblend", "Delay to Reverb", FRange (0.0f, 1.0f, 0.01f), 0.5f, fmtPct);
    add ("duck", "FX Ducking", FRange (0.0f, 18.0f, 0.1f), 0.0f, fmtDbAbs, "dB");

    // ---- Reverb (stage 4)
    toggle ("revon", "Reverb On", false);
    choice ("revtype", "Reverb Type", { "Plate", "Room", "Hall" }, 0);
    add ("revdecay", "Reverb Decay", skewed (0.2f, 6.0f, 1.5f), 1.6f, fmtSec, "s");
    add ("revpre", "Reverb Pre-delay", FRange (0.0f, 150.0f, 1.0f), 30.0f, fmtMs, "ms");
    add ("revtone", "Reverb Tone", skewed (2000.0f, 12000.0f, 6000.0f), 6000.0f, fmtHz, "Hz");
    add ("revlevel", "Reverb Level", FRange (0.0f, 1.0f, 0.01f), 0.2f, fmtPct);

    add ("output", "Output", FRange (-18.0f, 18.0f, 0.1f), 0.0f, fmtDb, "dB");
    toggle ("monocheck", "Mono Check", false);

    return { ps.begin(), ps.end() };
}

//==============================================================================
VocalStripProcessor::VocalStripProcessor()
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
    bind (input, "input");     bind (mic, "mic");           bind (micCorr, "miccorr");
    bind (hpf, "hpf");         bind (hpfSlope, "hpfslope");
    bind (gateOn, "gateon");   bind (gateThr, "gatethr");   bind (gateRange, "gaterange");
    bind (gateHold, "gatehold"); bind (gateRel, "gaterel");
    bind (c1Thr, "c1thr");     bind (c1Ratio, "c1ratio");   bind (c1Att, "c1att");
    bind (c1Rel, "c1rel");     bind (c1Gain, "c1gain");     bind (c1Mix, "c1mix");
    bind (body, "body");       bind (bodyFreq, "bodyfreq");
    bind (lmid, "lmid");       bind (lmidFreq, "lmidfreq"); bind (lmidQ, "lmidq");
    bind (mid, "mid");         bind (midFreq, "midfreq");   bind (midQ, "midq");
    bind (pres, "pres");       bind (presFreq, "presfreq"); bind (presQ, "presq");
    bind (air, "air");         bind (airFreq, "airfreq");
    bind (dsFreq, "dsfreq");   bind (dsThr, "dsthr");       bind (dsRange, "dsrange");
    bind (dsMode, "dsmode");   bind (dsListen, "dslisten");
    bind (c2Thr, "c2thr");     bind (c2Ratio, "c2ratio");   bind (c2Att, "c2att");
    bind (c2Rel, "c2rel");     bind (c2Gain, "c2gain");     bind (c2Mix, "c2mix");
    bind (output, "output");
    bind (excOn, "excon");     bind (excFreq, "excfreq");   bind (excAmt, "excamt");
    bind (dblOn, "dblon");     bind (dblTime, "dbltime");   bind (dblDetune, "dbldetune");
    bind (dblWidth, "dblwidth"); bind (dblMix, "dblmix");
    bind (dlyOn, "dlyon");     bind (dlyNote, "dlynote");   bind (dlyTime, "dlytime");
    bind (dlyFb, "dlyfb");     bind (dlyPing, "dlyping");   bind (dlyMod, "dlymod");
    bind (dlyLoCut, "dlylocut"); bind (dlyHiCut, "dlyhicut"); bind (dlyLevel, "dlylevel");
    bind (slapOn, "slapon");   bind (slapTime, "slaptime"); bind (slapLevel, "slaplevel");
    bind (revOn, "revon");     bind (revType, "revtype");   bind (revDecay, "revdecay");
    bind (revPre, "revpre");   bind (revTone, "revtone");   bind (revLevel, "revlevel");
    bind (fxRoute, "fxroute"); bind (fxBlend, "fxblend");   bind (duck, "duck");
    bind (monoCheck, "monocheck");
}

VocalStripProcessor::~VocalStripProcessor()
{
    stopTimer();
    joinLearnThread();
}

bool VocalStripProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Mono or stereo in (a stereo input is folded to mono), mono or stereo out.
    auto ok = [] (const juce::AudioChannelSet& s)
    {
        return s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo();
    };
    return ok (layouts.getMainInputChannelSet()) && ok (layouts.getMainOutputChannelSet());
}

void VocalStripProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    dsp.prepare (sampleRate);
    joinLearnThread();               // the analysis may still be reading the capture buffer
    if (learnStatus == LearnStatus::Listening || learnStatus == LearnStatus::Analysing)
    {
        learnStatus  = LearnStatus::Failed;
        learnMessage = "Learn was interrupted (the audio engine restarted) - please try again.";
        stopTimer();
    }
    capture.prepare (sampleRate);
    scratch.setSize (1, juce::jmax (1, samplesPerBlock));
}

void VocalStripProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = juce::jmin (getTotalNumInputChannels(), buffer.getNumChannels());
    const int numOut = juce::jmin (getTotalNumOutputChannels(), buffer.getNumChannels());
    const int n = buffer.getNumSamples();
    if (numOut <= 0 || n <= 0) return;

    // Fold the input to mono in channel 0.
    float* mono = buffer.getWritePointer (0);
    if (numIn <= 0)
        buffer.clear (0, 0, n);
    else if (numIn > 1)
    {
        for (int ch = 1; ch < numIn; ++ch)
            juce::FloatVectorOperations::add (mono, buffer.getReadPointer (ch), n);
        juce::FloatVectorOperations::multiply (mono, 1.0f / (float) numIn, n);
    }

    capture.push (mono, n);          // Learn hears the raw input, before Input trim

    vsdsp::Params p;
    p.inputDb     = input.get();
    p.mic         = juce::roundToInt (mic.get());
    p.micAmount   = micCorr.get();
    p.hpfHz       = hpf.get();
    p.hpfSlope    = juce::roundToInt (hpfSlope.get());
    p.gateOn      = gateOn.get() > 0.5f;
    p.gateThrDb   = gateThr.get();
    p.gateRangeDb = gateRange.get();
    p.gateHoldMs  = gateHold.get();
    p.gateRelMs   = gateRel.get();
    p.c1ThrDb = c1Thr.get(); p.c1Ratio = c1Ratio.get(); p.c1AtkMs = c1Att.get();
    p.c1RelMs = c1Rel.get(); p.c1GainDb = c1Gain.get(); p.c1Mix = c1Mix.get();
    p.bodyDb = body.get();   p.bodyHz = bodyFreq.get();
    p.lmidDb = lmid.get();   p.lmidHz = lmidFreq.get(); p.lmidQ = lmidQ.get();
    p.midDb  = mid.get();    p.midHz  = midFreq.get();  p.midQ  = midQ.get();
    p.presDb = pres.get();   p.presHz = presFreq.get(); p.presQ = presQ.get();
    p.airDb  = air.get();    p.airHz  = airFreq.get();
    p.dsHz = dsFreq.get(); p.dsThrDb = dsThr.get(); p.dsRangeDb = dsRange.get();
    p.dsWide = dsMode.get() > 0.5f; p.dsListen = dsListen.get() > 0.5f;
    p.c2ThrDb = c2Thr.get(); p.c2Ratio = c2Ratio.get(); p.c2AtkMs = c2Att.get();
    p.c2RelMs = c2Rel.get(); p.c2GainDb = c2Gain.get(); p.c2Mix = c2Mix.get();
    p.outputDb = output.get();
    p.monoCheck = monoCheck.get() > 0.5f;

    p.excOn = excOn.get() > 0.5f; p.excHz = excFreq.get(); p.excAmt = excAmt.get();
    p.dblOn = dblOn.get() > 0.5f; p.dblMs = dblTime.get(); p.dblCents = dblDetune.get();
    p.dblWidth = dblWidth.get(); p.dblMix = dblMix.get();

    double bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm(); b.hasValue() && *b > 10.0)
                bpm = *b;
    hostBpm.store ((float) bpm);

    p.dlyOn = dlyOn.get() > 0.5f;
    p.dlyMs = (float) vsdsp::delayTimeMs (juce::roundToInt (dlyNote.get()), bpm, dlyTime.get());
    p.dlyFb = dlyFb.get(); p.dlyPing = dlyPing.get() > 0.5f; p.dlyMod = dlyMod.get();
    p.dlyLoCutHz = dlyLoCut.get(); p.dlyHiCutHz = dlyHiCut.get(); p.dlyLevel = dlyLevel.get();
    p.slapOn = slapOn.get() > 0.5f; p.slapMs = slapTime.get(); p.slapLevel = slapLevel.get();
    p.revOn = revOn.get() > 0.5f; p.revType = juce::roundToInt (revType.get());
    p.revDecayS = revDecay.get(); p.revPreMs = revPre.get(); p.revToneHz = revTone.get(); p.revLevel = revLevel.get();
    p.fxSeries = fxRoute.get() > 0.5f; p.fxBlend = fxBlend.get(); p.duckDb = duck.get();
    dsp.setParams (p);

    // Stereo out: channel 0 holds the mono input and receives the left output.
    if (numOut >= 2)
        dsp.process (mono, buffer.getWritePointer (1), n);
    else
    {
        // mono out: run stereo into a scratch channel and fold it back
        scratch.setSize (1, n, false, false, true);
        float* r = scratch.getWritePointer (0);
        dsp.process (mono, r, n);
        for (int i = 0; i < n; ++i) mono[i] = 0.5f * (mono[i] + r[i]);
    }
    for (int ch = juce::jmax (2, numOut); ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, n);
}

//==============================================================================
int VocalStripProcessor::getNumPrograms() { return (int) presets().size(); }

const juce::String VocalStripProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? presets()[(size_t) index].name : juce::String();
}

void VocalStripProcessor::setParam (const char* id, float value)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

void VocalStripProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms()))
        return;

    currentProgram = index;
    const auto& pr = presets()[(size_t) index];

    // Reset everything to default, then apply the preset's setup.
    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
            rp->setValueNotifyingHost (rp->getDefaultValue());

    apvts.state.setProperty ("voice", pr.voice, nullptr);
    apvts.state.setProperty ("style", pr.style, nullptr);
    if (pr.voice >= 0 && pr.style >= 0)
    {
        auto values = vsdsp::setupFor ((vsdsp::Voice) pr.voice, (vsdsp::Style) pr.style);
        const auto fx = vsdsp::fxFor ((vsdsp::Style) pr.style);
        values.insert (values.end(), fx.begin(), fx.end());
        for (const auto& [id, value] : values)
            if (auto* rp = apvts.getParameter (id))
                rp->setValueNotifyingHost (rp->convertTo0to1 (value));
    }
}

void VocalStripProcessor::applySetup (int voice, int style)
{
    voice = juce::jlimit (0, 1, voice < 0 ? 0 : voice);
    style = juce::jlimit (0, 2, style < 0 ? 1 : style);

    undoState = apvts.copyState();
    apvts.state.setProperty ("voice", voice, nullptr);
    apvts.state.setProperty ("style", style, nullptr);
    for (const auto& [id, value] : vsdsp::setupFor ((vsdsp::Voice) voice, (vsdsp::Style) style))
        setParam (id, value);
    if (learnStatus != LearnStatus::Listening && learnStatus != LearnStatus::Analysing)
    {
        learnStatus = LearnStatus::Idle;
        learnMessage.clear();
    }
}

void VocalStripProcessor::undo()
{
    if (! undoState.isValid()) return;
    apvts.replaceState (undoState.createCopy());
    undoState = {};
    if (learnStatus != LearnStatus::Listening && learnStatus != LearnStatus::Analysing)
    {
        learnStatus = LearnStatus::Idle;
        learnMessage = "Settings put back to how they were.";
    }
}

//==============================================================================
// Learn
void VocalStripProcessor::startLearn()
{
    if (learnStatus == LearnStatus::Analysing) return;
    capture.start();
    learnStatus  = LearnStatus::Listening;
    learnStartMs = juce::Time::getMillisecondCounterHiRes();
    learnMessage.clear();
    startTimerHz (10);
}

void VocalStripProcessor::cancelLearn()
{
    if (learnStatus != LearnStatus::Listening) return;
    capture.cancel();
    stopTimer();
    learnStatus  = LearnStatus::Idle;
    learnMessage = "Learn cancelled.";
}

juce::String VocalStripProcessor::getLearnMessage() const
{
    switch (learnStatus)
    {
        case LearnStatus::Listening:
        {
            const double secs = (juce::Time::getMillisecondCounterHiRes() - learnStartMs) / 1000.0;
            if (capture.samplesCaptured() == 0 && secs > 2.0)
                return "Listening... nothing heard yet - press play so the vocal runs through Vocal Strip.";
            return "Listening... keep the vocal playing (" + juce::String (juce::roundToInt (getLearnProgress() * 100.0f)) + "%)";
        }
        case LearnStatus::Analysing: return "Analysing the take...";
        case LearnStatus::Idle: case LearnStatus::Done: case LearnStatus::Failed: break;
    }
    return learnMessage;
}

void VocalStripProcessor::joinLearnThread()
{
    if (learnThread.joinable()) learnThread.join();
}

void VocalStripProcessor::timerCallback()
{
    if (learnStatus == LearnStatus::Analysing)
    {
        if (! learnResultReady.load()) return;
        joinLearnThread();
        stopTimer();
        const auto& r = learnResult;
        learnMessage = r.message;
        if (! r.ok) { learnStatus = LearnStatus::Failed; return; }

        undoState = apvts.copyState();
        apvts.state.setProperty ("voice", r.voice, nullptr);
        apvts.state.setProperty ("style", r.style, nullptr);
        for (const auto& [id, value] : r.values)
            setParam (id, value);
        apvts.state.setProperty ("learnDetail", juce::String (r.detail), nullptr);
        learnStatus = LearnStatus::Done;
        return;
    }

    if (learnStatus != LearnStatus::Listening) { stopTimer(); return; }

    const int state = capture.getState();
    const double secs = (juce::Time::getMillisecondCounterHiRes() - learnStartMs) / 1000.0;
    if (state == vsdsp::learn::Capture::Ready)
        finishLearn (capture.samplesCaptured());
    else if (secs > 90.0)
    {
        // waited long enough: use what we have if it's enough singing
        if (capture.voicedSeconds() >= 6.0) finishLearn (capture.samplesCaptured());
        else
        {
            capture.cancel();
            stopTimer();
            learnStatus  = LearnStatus::Failed;
            learnMessage = "Didn't hear enough singing - play the vocal while Learn is listening.";
        }
    }
}

void VocalStripProcessor::finishLearn (int samples)
{
    capture.cancel();                // the audio thread stops writing; [0, samples) is stable
    learnStatus = LearnStatus::Analysing;
    learnResultReady.store (false);

    const int voice = getVoice(), style = getStyle();
    const int micType = juce::roundToInt (mic.get());
    const float micAmt = micCorr.get();
    const float* data = capture.data();
    const double fs = capture.sampleRate();

    joinLearnThread();
    learnThread = std::thread ([this, data, samples, fs, voice, style, micType, micAmt]
    {
        learnResult = vsdsp::learn::analyse (data, samples, fs, voice, style, micType, micAmt);
        learnResultReady.store (true);
    });
}

//==============================================================================
void VocalStripProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VocalStripProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = tree.getProperty ("program", 0);
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* VocalStripProcessor::createEditor()
{
    return new VocalStripEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VocalStripProcessor();
}
