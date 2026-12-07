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

juce::String fmtMs (float v, int)    { return juce::String (juce::roundToInt (v)) + " ms"; }
juce::String fmtPct (float v, int)   { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
juce::String fmtCents (float v, int) { return juce::String (v, 1) + " ct"; }
juce::String fmtSt (float v, int)    { return v < 0.05f ? juce::String ("Off") : juce::String (v, 1) + " st"; }
juce::String fmtDb (float v, int)    { return (v > 0.04f ? "+" : "") + juce::String (v, 1) + " dB"; }
juce::String fmtPush (float v, int)
{
    if (std::abs (v) < 0.5f) return "On beat";
    return juce::String (std::abs (juce::roundToInt (v))) + (v > 0 ? " ms late" : " ms early");
}
juce::String fmtFormant (float v, int) { return juce::String (v * 100.0f, 2) + "%/st"; }

constexpr double kMaxCaptureSeconds = 600.0; // 10 minutes

// ---- Presets -------------------------------------------------------------
// Each preset starts from the defaults (the settings chosen by ear) and changes
// only what makes it different. Key, Scale, Note Snap and Variation are left as
// they are: they belong to the song / the track, not to the harmony style.
struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list {
        { "Natural Backing (default)", {} },
        { "Tight - Double-Track Stack",   { { "looseness", 3.0f }, { "push", 2.0f }, { "drift", 1.5f }, { "vibrato", 0.5f }, { "transition", 50.0f }, { "jitter", 4.0f }, { "shimmer", 0.3f } } },
        { "Tight - Pop Harmony",          { { "looseness", 4.5f }, { "push", 3.0f }, { "drift", 2.0f }, { "vibrato", 0.6f }, { "transition", 55.0f } } },
        { "Tight - Locked to Lead",       { { "looseness", 1.5f }, { "push", 0.0f }, { "drift", 1.0f }, { "vibrato", 0.8f }, { "transition", 60.0f }, { "jitter", 3.0f }, { "shimmer", 0.25f } } },
        { "Loose - Relaxed Backing",      { { "looseness", 11.0f }, { "push", 8.0f }, { "drift", 4.5f }, { "vibrato", 0.8f }, { "transition", 85.0f } } },
        { "Loose - Live Band",            { { "looseness", 14.0f }, { "push", 10.0f }, { "drift", 6.0f }, { "vibrato", 0.85f }, { "transition", 90.0f }, { "jitter", 7.0f }, { "shimmer", 0.5f } } },
        { "Loose - Gang Vocal",           { { "looseness", 18.0f }, { "push", 12.0f }, { "drift", 9.0f }, { "vibrato", 1.0f }, { "transition", 110.0f }, { "jitter", 9.0f }, { "shimmer", 0.7f }, { "air", 0.9f } } },
        { "Feel - Laid-Back Country",     { { "looseness", 10.0f }, { "push", 14.0f }, { "drift", 4.0f }, { "vibrato", 0.8f }, { "transition", 85.0f } } },
        { "Feel - Pushed Rock",           { { "looseness", 7.0f }, { "push", -4.0f }, { "drift", 3.0f }, { "vibrato", 0.55f }, { "transition", 55.0f }, { "breath", -10.0f } } },
        { "Feel - Smooth Ballad",         { { "looseness", 9.0f }, { "push", 8.0f }, { "drift", 3.5f }, { "vibrato", 0.9f }, { "transition", 130.0f }, { "dips", 1.0f }, { "smoothing", 1.2f } } },
        { "Tone - Straight Tone (little vibrato)", { { "looseness", 6.0f }, { "push", 4.0f }, { "drift", 1.5f }, { "vibrato", 0.25f } } },
        { "Tone - Breathy & Soft",        { { "air", 1.0f }, { "breath", -4.0f }, { "smoothing", 1.2f }, { "shimmer", 0.5f } } },
        { "Tone - Extra Human (least robotic)", { { "air", 1.0f }, { "jitter", 9.0f }, { "shimmer", 0.6f }, { "blend", 0.2f } } },
        { "Tone - Keep Harmony's Own Voice", { { "source", 1.0f } } },
        { "Part - High Harmony (above lead)", { { "formant", 0.008f }, { "air", 0.85f }, { "vibrato", 0.65f } } },
        { "Part - Low Harmony (below lead)",  { { "formant", 0.005f }, { "vibrato", 0.6f }, { "breath", -10.0f } } },
        { "Fix - Problem Track (max cleanup)", { { "dips", 1.0f }, { "smoothing", 1.4f }, { "transition", 85.0f }, { "vibrato", 0.6f } } },
        { "Subtle - Light Touch",         { { "looseness", 3.0f }, { "push", 2.0f }, { "drift", 1.0f }, { "vibrato", 1.0f }, { "jitter", 3.0f }, { "shimmer", 0.2f }, { "dips", 3.0f }, { "breath", -4.0f } } },
    };
    return list;
}

bool presetKeeps (const juce::String& id)
{
    return id == "keyroot" || id == "scale" || id == "snap" || id == "variation" || id == "output" || id == "monitor";
}

// Parameters that only affect playback, not the render.
bool isLiveParam (const juce::String& id) { return id == "output" || id == "monitor"; }

int numWorkerThreads()
{
    return juce::jlimit (1, 3, juce::SystemStats::getNumCpus() - 1);
}

bool writeWav (const juce::File& f, const float* data, int64_t n, double rate)
{
    f.deleteFile();
    std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream());
    if (os == nullptr) return false;
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), rate, 1, 32, {}, 0));
    if (w == nullptr) return false;
    os.release(); // owned by the writer now
    const int chunk = 65536;
    for (int64_t pos = 0; pos < n; pos += chunk)
    {
        const float* ch[1] = { data + pos };
        if (! w->writeFromFloatArrays (ch, 1, (int) std::min<int64_t> (chunk, n - pos))) return false;
    }
    return true;
}

bool readWav (const juce::File& f, std::vector<float>& out)
{
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (f.createInputStream().release(), true));
    if (r == nullptr) return false;
    out.assign ((size_t) r->lengthInSamples, 0.0f);
    float* ch[1] = { out.data() };
    return r->read (ch, 1, 0, (int) r->lengthInSamples);
}
} // namespace

//==============================================================================
class HarmonyPrepProcessor::Worker : public juce::Thread
{
public:
    explicit Worker (HarmonyPrepProcessor& p) : juce::Thread ("Harmony Prep render"), owner (p) {}
    void run() override { owner.runRender(); }
private:
    HarmonyPrepProcessor& owner;
};

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout HarmonyPrepProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;
    auto add = [&ps] (const char* id, const char* name, FRange range, float def, String (*fmt) (float, int), const char* unit = "")
    {
        ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def,
            AudioParameterFloatAttributes().withLabel (unit).withStringFromValueFunction (fmt)));
    };
    auto choice = [&ps] (const char* id, const char* name, StringArray items, int def)
    {
        ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    };

    // Pitch
    add ("transition", "Transition", skewed (20.0f, 200.0f, 70.0f), 70.0f, fmtMs, "ms");
    add ("vibrato", "Vibrato", FRange (0.0f, 1.5f, 0.01f), 0.7f, fmtPct);
    add ("drift", "Drift", FRange (0.0f, 15.0f, 0.1f), 3.0f, fmtCents, "ct");
    add ("dips", "Dip Control", FRange (0.0f, 6.0f, 0.1f), 1.5f, fmtSt, "st");
    choice ("snap", "Note Snap", { "Off", "Semitone", "Key" }, 2);
    // Key
    choice ("keyroot", "Key", { "Auto", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0);
    {
        StringArray scales;
        for (int i = 0; i < hprep::kNumScales; ++i) scales.add (hprep::scaleName ((hprep::Scale) i));
        choice ("scale", "Scale", scales, 0);
    }
    // Timing
    add ("looseness", "Looseness", FRange (0.0f, 20.0f, 0.1f), 8.0f, fmtMs, "ms");
    add ("push", "Push / Lay Back", FRange (-20.0f, 20.0f, 0.1f), 6.0f, fmtPush, "ms");
    ps.push_back (std::make_unique<AudioParameterInt> (ParameterID { "variation", 1 }, "Variation", 1, 999, 1));
    // Voice
    choice ("source", "Voice Source", { "Lead", "Own" }, 0);
    add ("formant", "Formant Lift", FRange (0.0f, 0.015f, 0.0001f), 0.006f, fmtFormant);
    add ("smoothing", "Smoothing", FRange (0.0f, 2.0f, 0.01f), 1.0f, fmtPct);
    add ("air", "Air", FRange (0.3f, 1.2f, 0.01f), 0.8f, fmtPct);
    add ("breath", "Breath Level", FRange (-24.0f, 0.0f, 0.1f), -8.0f, fmtDb, "dB");
    add ("jitter", "Natural Jitter", FRange (0.0f, 15.0f, 0.1f), 6.0f, fmtCents, "ct");
    add ("shimmer", "Shimmer", FRange (0.0f, 1.5f, 0.01f), 0.4f, fmtDb, "dB");
    add ("blend", "Original Blend", FRange (0.0f, 1.0f, 0.01f), 0.0f, fmtPct);
    // Output (live)
    add ("output", "Output", FRange (-12.0f, 12.0f, 0.1f), 0.0f, fmtDb, "dB");
    choice ("monitor", "Monitor", { "Original", "Prepped" }, 1);

    return { ps.begin(), ps.end() };
}

//==============================================================================
HarmonyPrepProcessor::HarmonyPrepProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Harmony", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",  juce::AudioChannelSet::stereo(), true)
                          .withInput  ("Lead (sidechain)", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    instanceId = juce::Uuid().toString();
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! isLiveParam (rp->paramID))
                apvts.addParameterListener (rp->paramID, this);
    worker = std::make_unique<Worker> (*this);
}

HarmonyPrepProcessor::~HarmonyPrepProcessor()
{
    cancelFlag = true;
    worker->stopThread (10000);
}

bool HarmonyPrepProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto ok = [] (const juce::AudioChannelSet& s)
    {
        return s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo();
    };
    if (! ok (layouts.getMainInputChannelSet()) || ! ok (layouts.getMainOutputChannelSet())) return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto& sc = layouts.inputBuses.getReference (1);
        if (! sc.isDisabled() && ! ok (sc)) return false;
    }
    return true;
}

void HarmonyPrepProcessor::prepareToPlay (double newRate, int)
{
    if (std::abs (newRate - sampleRate) > 0.5 && stage.load() != Stage::Empty && stage.load() != Stage::Processing)
    {
        // a capture at another sample rate no longer lines up
        const juce::SpinLock::ScopedLockType lock (bufferLock);
        capLead.clear(); capHarm.clear(); prepped.clear(); capturedBlocks.clear();
        capStart = -1; capEnd = 0; preppedReady = false; captureArmed = false;
        stage = Stage::Empty;
        const juce::ScopedLock tl (textLock);
        statusText = "The sample rate changed: capture the song again.";
    }
    sampleRate = newRate;
}

void HarmonyPrepProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n <= 0) return;

    auto mainIn = getBusBuffer (buffer, true, 0);
    auto out = getBusBuffer (buffer, false, 0);
    const int numMain = mainIn.getNumChannels();

    // harmony -> mono in output channel 0's memory (shared with input 0)
    float* mono = buffer.getWritePointer (0);
    if (numMain > 1)
    {
        juce::FloatVectorOperations::add (mono, mainIn.getReadPointer (1), n);
        juce::FloatVectorOperations::multiply (mono, 0.5f, n);
    }
    else if (numMain == 0)
        juce::FloatVectorOperations::clear (mono, n);

    // lead from the sidechain
    // lead from the sidechain, folded to mono in its own first channel
    const float* lead = nullptr;
    const bool scActive = getBusCount (true) > 1 && getBus (true, 1) != nullptr && getBus (true, 1)->isEnabled();
    if (scActive)
    {
        auto sc = getBusBuffer (buffer, true, 1);
        if (sc.getNumChannels() > 0)
        {
            float* l = sc.getWritePointer (0);
            if (sc.getNumChannels() > 1)
            {
                juce::FloatVectorOperations::add (l, sc.getReadPointer (1), n);
                juce::FloatVectorOperations::multiply (l, 0.5f, n);
            }
            lead = l;
        }
    }
    sidechainConnected = scActive;
    {
        const auto hr = juce::FloatVectorOperations::findMinAndMax (mono, n);
        harmLevel = juce::jmax (harmLevel.load(), std::abs (hr.getStart()), std::abs (hr.getEnd()));
        if (lead != nullptr)
        {
            const auto lr = juce::FloatVectorOperations::findMinAndMax (lead, n);
            leadLevel = juce::jmax (leadLevel.load(), std::abs (lr.getStart()), std::abs (lr.getEnd()));
        }
    }

    int64_t pos = -1;
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto info = ph->getPosition())
        {
            playing = info->getIsPlaying();
            if (auto t = info->getTimeInSamples()) pos = *t;
        }

    const juce::SpinLock::ScopedTryLockType lock (bufferLock);
    const bool locked = lock.isLocked();

    // capture
    if (locked && captureArmed.load() && playing && pos >= 0 && ! capHarm.empty())
    {
        const int64_t cap = (int64_t) capHarm.size();
        const int64_t a = pos, b = std::min (cap, pos + n);
        if (a < b)
        {
            const int len = (int) (b - a);
            std::copy (mono, mono + len, capHarm.begin() + a);
            if (lead != nullptr) std::copy (lead, lead + len, capLead.begin() + a);
            else std::fill (capLead.begin() + a, capLead.begin() + b, 0.0f);
            for (int64_t blk = a / kCapBlock; blk <= (b - 1) / kCapBlock; ++blk) capturedBlocks[(size_t) blk] = 1;
            if (capStart.load() < 0 || a < capStart.load()) capStart = a;
            if (b > capEnd.load()) capEnd = b;
            ++captureGeneration;
        }
    }

    // output: prepped (while playing, when ready) or the original harmony
    const bool usePrepped = locked && preppedReady.load() && playing && pos >= 0
                            && apvts.getRawParameterValue ("monitor")->load() > 0.5f;
    if (usePrepped)
    {
        const float g = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load());
        const int64_t pn = (int64_t) prepped.size();
        for (int i = 0; i < n; ++i)
        {
            const int64_t k = pos + i - renderStart;
            mono[i] = (k >= 0 && k < pn) ? prepped[(size_t) k] * g : 0.0f;
        }
    }

    for (int ch = 1; ch < out.getNumChannels(); ++ch)
        out.copyFrom (ch, 0, buffer, 0, 0, n);
    for (int ch = out.getNumChannels(); ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, n);
}

//==============================================================================
hprep::Settings HarmonyPrepProcessor::currentSettings() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    hprep::Settings s;
    s.transitionMs  = v ("transition");
    s.vibratoKeep   = v ("vibrato");
    s.driftCents    = v ("drift");
    s.dipSt         = v ("dips");
    s.snap          = (hprep::SnapMode) juce::roundToInt (v ("snap"));
    s.keyRoot       = juce::roundToInt (v ("keyroot")) - 1;
    s.scale         = (hprep::Scale) juce::roundToInt (v ("scale"));
    s.loosenessMs   = v ("looseness");
    s.lateMs        = v ("push");
    s.variation     = (uint32_t) juce::roundToInt (v ("variation"));
    s.leadVoice     = v ("source") < 0.5f;
    s.formantPerSt  = v ("formant");
    s.smoothing     = v ("smoothing");
    s.air           = v ("air");
    s.breathDb      = v ("breath");
    s.jitterCents   = v ("jitter");
    s.shimmerDb     = v ("shimmer");
    s.originalBlend = v ("blend");
    s.outputDb      = 0.0; // applied live
    return s;
}

bool HarmonyPrepProcessor::allocateCapture()
{
    const auto len = (size_t) (kMaxCaptureSeconds * sampleRate);
    try
    {
        const juce::SpinLock::ScopedLockType lock (bufferLock);
        if (capHarm.size() != len)
        {
            capHarm.assign (len, 0.0f);
            capLead.assign (len, 0.0f);
            capturedBlocks.assign (len / kCapBlock + 1, 0);
        }
    }
    catch (const std::bad_alloc&)
    {
        const juce::ScopedLock tl (textLock);
        statusText = "Not enough memory to capture.";
        return false;
    }
    return true;
}

void HarmonyPrepProcessor::setCapture (bool on)
{
    if (stage.load() == Stage::Processing) return;
    if (on)
    {
        if (! allocateCapture()) return;
        captureArmed = true;
        stage = Stage::Capturing;
        const juce::ScopedLock tl (textLock);
        statusText = sidechainConnected.load()
            ? "Capturing: play the whole song (or the part with this harmony)."
            : "Capturing, but no sidechain is connected: route the lead to the plug-in's sidechain input.";
    }
    else
    {
        captureArmed = false;
        const bool have = capStart.load() >= 0 && capEnd.load() > capStart.load();
        stage = have ? (preppedReady.load() ? Stage::Ready : Stage::Captured) : Stage::Empty;
        const juce::ScopedLock tl (textLock);
        if (have && ! preppedReady.load())
            statusText = "Captured " + juce::String (getCapturedSeconds(), 1) + " s. Press PROCESS.";
        else if (have)
            statusText = "Capture updated. Press PROCESS to rebuild the harmony.";
        else
            statusText = "Nothing captured yet: press CAPTURE and play the song.";
        if (have) settingsDirty = true;
    }
}

void HarmonyPrepProcessor::startProcessing()
{
    if (worker->isThreadRunning()) return;
    captureArmed = false;
    if (capStart.load() < 0 || capEnd.load() <= capStart.load())
    {
        const juce::ScopedLock tl (textLock);
        statusText = "Nothing captured yet: press CAPTURE and play the song.";
        return;
    }
    cancelFlag = false;
    progress = 0.0;
    stage = Stage::Processing;
    worker->startThread();
}

void HarmonyPrepProcessor::cancelProcessing()
{
    cancelFlag = true;
}

void HarmonyPrepProcessor::runRender()
{
    const double fs = sampleRate;
    const int ifs = juce::roundToInt (fs);
    const int64_t start = (capStart.load() / ifs) * ifs;   // whole second
    const int64_t end = capEnd.load();
    const int64_t n = end - start;
    const uint32_t gen = captureGeneration.load();
    auto setStatus = [this] (const juce::String& s) { const juce::ScopedLock tl (textLock); statusText = s; };

    // the lead must be there
    double leadEnergy = 0;
    for (int64_t i = start; i < end; ++i) leadEnergy += (double) capLead[(size_t) i] * capLead[(size_t) i];
    if (n <= 0 || leadEnergy / (double) std::max<int64_t> (1, n) < 1.0e-8)
    {
        setStatus ("No lead vocal was captured: route the lead to the sidechain input and capture again.");
        stage = Stage::Failed;
        return;
    }

    const bool reanalyse = gen != analysedGeneration || start != analysedStart || end != analysedEnd || ! leadPitch.valid();
    const int threads = numWorkerThreads();
    hprep::Progress prog;
    prog.cancel = &cancelFlag;

    if (reanalyse)
    {
        prog.report = [this] (double p, const std::string&) { progress = 0.3 * p; };
        setStatus ("Analysing the lead's pitch...");
        if (! hprep::analysePitch (capLead.data() + start, n, ifs, leadPitch, prog, threads)) goto cancelled;
        prog.report = [this] (double p, const std::string&) { progress = 0.3 + 0.3 * p; };
        setStatus ("Analysing the harmony's pitch...");
        if (! hprep::analysePitch (capHarm.data() + start, n, ifs, harmPitch, prog, threads)) goto cancelled;
        analysedGeneration = gen; analysedStart = start; analysedEnd = end;
        {
            // a new capture gets its own cache folder (copies of this plug-in
            // made by duplicating the track keep the old one)
            const juce::ScopedLock tl (textLock);
            instanceId = juce::Uuid().toString();
        }
    }
    {
        const double base = reanalyse ? 0.6 : 0.0, span = 1.0 - base;
        prog.report = [this, base, span] (double p, const std::string&) { progress = base + span * p; };
        setStatus ("Rebuilding the harmony...");
        settingsDirty = false;
        auto r = hprep::render (capLead.data() + start, capHarm.data() + start, n, ifs,
                                leadPitch, harmPitch, currentSettings(), prog, threads);
        if (! r.ok)
        {
            if (cancelFlag.load()) goto cancelled;
            setStatus (juce::String (r.message));
            stage = Stage::Failed;
            return;
        }
        {
            const juce::SpinLock::ScopedLockType lock (bufferLock);
            prepped = std::move (r.audio);
            renderStart = start;
            preppedReady = true;
            ++renderCount;
        }
        {
            const juce::ScopedLock tl (textLock);
            keyText = juce::String (hprep::noteName (r.keyRoot)) + " " + hprep::scaleName (r.scale)
                    + (r.keyWasDetected ? " (detected)" : "");
            statusText = "Ready: " + juce::String (n / fs, 1) + " s prepped. Play to hear it, or EXPORT for ReSing.";
        }
        progress = 1.0;
        stage = Stage::Ready;
        saveCache();
        return;
    }

cancelled:
    setStatus ("Cancelled.");
    stage = preppedReady.load() ? Stage::Ready : Stage::Captured;
}

void HarmonyPrepProcessor::clearAll()
{
    if (worker->isThreadRunning()) return;
    {
        const juce::SpinLock::ScopedLockType lock (bufferLock);
        capLead = {}; capHarm = {}; prepped = {}; capturedBlocks = {};
        capStart = -1; capEnd = 0; preppedReady = false; captureArmed = false;
    }
    leadPitch = {}; harmPitch = {}; analysedGeneration = 0xffffffffu;
    stage = Stage::Empty;
    cacheDir().deleteRecursively();
    const juce::ScopedLock tl (textLock);
    statusText = "Cleared. Press CAPTURE and play the song.";
    keyText = {};
}

void HarmonyPrepProcessor::newVariation()
{
    if (auto* p = apvts.getParameter ("variation"))
    {
        const int next = juce::Random::getSystemRandom().nextInt ({ 1, 1000 });
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) next));
        p->endChangeGesture();
    }
}

juce::String HarmonyPrepProcessor::suggestedExportName() const
{
    auto base = trackName.isNotEmpty() ? trackName : juce::String ("Harmony");
    base = base.retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-.");
    return base + " prepped.wav";
}

bool HarmonyPrepProcessor::exportTo (const juce::File& file, juce::String& error)
{
    if (! preppedReady.load()) { error = "Nothing to export yet."; return false; }
    // from the start of the song, so it lines up when placed at bar 1
    const float g = juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load());
    std::vector<float> full ((size_t) (renderStart + (int64_t) prepped.size()), 0.0f);
    for (size_t i = 0; i < prepped.size(); ++i) full[(size_t) renderStart + i] = prepped[i] * g;
    if (! writeWav (file, full.data(), (int64_t) full.size(), sampleRate)) { error = "Could not write " + file.getFullPathName(); return false; }
    return true;
}

juce::File HarmonyPrepProcessor::fileForDrag (juce::String& error)
{
    const float gainDb = apvts.getRawParameterValue ("output")->load();
    if (dragFile.existsAsFile() && dragFileRender == renderCount.load() && std::abs (dragFileGainDb - gainDb) < 0.01f)
        return dragFile;
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile ("Harmony Prep").getChildFile ("Exports");
    if (! dir.createDirectory()) { error = "Could not create " + dir.getFullPathName(); return {}; }
    const auto stamp = juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H%M%S");
    auto f = dir.getNonexistentChildFile (suggestedExportName().upToLastOccurrenceOf (".wav", false, true) + " " + stamp, ".wav", false);
    if (! exportTo (f, error)) return {};
    dragFile = f;
    dragFileRender = renderCount.load();
    dragFileGainDb = gainDb;
    return f;
}

double HarmonyPrepProcessor::getCapturedSeconds() const
{
    const auto a = capStart.load(), b = capEnd.load();
    return a >= 0 && b > a ? (double) (b - a) / sampleRate : 0.0;
}

juce::String HarmonyPrepProcessor::getStatusText() const { const juce::ScopedLock tl (textLock); return statusText; }
juce::String HarmonyPrepProcessor::getKeyText() const    { const juce::ScopedLock tl (textLock); return keyText; }

//==============================================================================
int HarmonyPrepProcessor::getNumPrograms() { return (int) presets().size(); }

const juce::String HarmonyPrepProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? juce::String (presets()[(size_t) index].name) : juce::String();
}

void HarmonyPrepProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    currentProgram = index;
    const auto& pr = presets()[(size_t) index];
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            if (presetKeeps (rp->paramID)) continue;
            float target = rp->getDefaultValue();
            for (const auto& [id, v] : pr.values)
                if (rp->paramID == id) target = rp->convertTo0to1 (v);
            if (std::abs (rp->getValue() - target) > 1.0e-6f)
            {
                rp->beginChangeGesture();
                rp->setValueNotifyingHost (target);
                rp->endChangeGesture();
            }
        }
}

//==============================================================================
juce::File HarmonyPrepProcessor::cacheDir() const
{
    const juce::ScopedLock tl (textLock);
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("Harmony Prep").getChildFile ("Cache").getChildFile (instanceId);
}

void HarmonyPrepProcessor::saveCache()
{
    const auto dir = cacheDir();
    dir.createDirectory();
    const int64_t a = analysedStart, b = analysedEnd;
    if (a < 0 || b <= a) return;
    writeWav (dir.getChildFile ("lead.wav"), capLead.data() + a, b - a, sampleRate);
    writeWav (dir.getChildFile ("harmony.wav"), capHarm.data() + a, b - a, sampleRate);
    writeWav (dir.getChildFile ("prepped.wav"), prepped.data(), (int64_t) prepped.size(), sampleRate);
    // pitch analysis, so a reopened session can re-render without re-analysing
    juce::MemoryOutputStream mo;
    for (auto* t : { &leadPitch, &harmPitch })
    {
        mo.writeInt ((int) t->f0.size());
        mo.write (t->f0.data(), t->f0.size() * sizeof (double));
    }
    dir.getChildFile ("pitch.bin").replaceWithData (mo.getData(), mo.getDataSize());
    juce::XmlElement info ("HarmonyPrepCache");
    info.setAttribute ("start", juce::String (a));
    info.setAttribute ("end", juce::String (b));
    info.setAttribute ("rate", sampleRate);
    info.setAttribute ("key", keyText);
    info.writeTo (dir.getChildFile ("info.xml"));
}

void HarmonyPrepProcessor::loadCacheAsync()
{
    const auto dir = cacheDir();
    auto xml = juce::XmlDocument::parse (dir.getChildFile ("info.xml"));
    if (xml == nullptr) return;
    juce::Thread::launch ([this, dir, start = xml->getStringAttribute ("start").getLargeIntValue(),
                           end = xml->getStringAttribute ("end").getLargeIntValue(),
                           rate = xml->getDoubleAttribute ("rate"), key = xml->getStringAttribute ("key")]
    {
        std::vector<float> l, h, p;
        if (! readWav (dir.getChildFile ("lead.wav"), l) || ! readWav (dir.getChildFile ("harmony.wav"), h)) return;
        const bool haveP = readWav (dir.getChildFile ("prepped.wav"), p);
        const auto len = (size_t) (kMaxCaptureSeconds * rate);
        if (end <= start || (size_t) end > len) return;
        {
            const juce::SpinLock::ScopedLockType lock (bufferLock);
            capLead.assign (len, 0.0f); capHarm.assign (len, 0.0f);
            capturedBlocks.assign (len / kCapBlock + 1, 0);
            std::copy (l.begin(), l.begin() + (long) std::min<size_t> (l.size(), (size_t) (end - start)), capLead.begin() + start);
            std::copy (h.begin(), h.begin() + (long) std::min<size_t> (h.size(), (size_t) (end - start)), capHarm.begin() + start);
            capStart = start; capEnd = end;
            if (haveP) { prepped = std::move (p); renderStart = start; preppedReady = true; ++renderCount; }
        }
        // cached pitch analysis
        juce::MemoryBlock mb;
        if (dir.getChildFile ("pitch.bin").loadFileAsData (mb))
        {
            juce::MemoryInputStream mi (mb, false);
            hprep::PitchTrack* tracks[2] = { &leadPitch, &harmPitch };
            bool ok = true;
            for (auto* t : tracks)
            {
                const int nf = mi.readInt();
                if (nf <= 0 || mi.getNumBytesRemaining() < (int64_t) nf * (int64_t) sizeof (double)) { ok = false; break; }
                t->f0.resize ((size_t) nf);
                mi.read (t->f0.data(), nf * (int) sizeof (double));
                t->fs = juce::roundToInt (rate); t->numSamples = end - start;
            }
            if (ok) { analysedStart = start; analysedEnd = end; analysedGeneration = captureGeneration.load(); }
        }
        {
            const juce::ScopedLock tl (textLock);
            keyText = key;
            statusText = haveP ? "Ready (restored from the session)." : "Captured audio restored. Press PROCESS.";
        }
        stage = haveP ? Stage::Ready : Stage::Captured;
    });
}

void HarmonyPrepProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    {
        const juce::ScopedLock tl (textLock);
        state.setProperty ("instance", instanceId, nullptr);
    }
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void HarmonyPrepProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            const auto id = tree.getProperty ("instance").toString();
            currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
            apvts.replaceState (tree);
            settingsDirty = false;
            if (id.isNotEmpty() && id != instanceId && ! worker->isThreadRunning())
            {
                instanceId = id;
                loadCacheAsync();
            }
        }
}

juce::AudioProcessorEditor* HarmonyPrepProcessor::createEditor()
{
    return new HarmonyPrepEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HarmonyPrepProcessor();
}
