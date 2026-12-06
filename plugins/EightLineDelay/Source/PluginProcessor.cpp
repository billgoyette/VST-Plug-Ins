#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
using FRange = juce::NormalisableRange<float>;

juce::String fmtMs (float v, int)
{
    return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : juce::String (v, v < 100.0f ? 1 : 0) + " ms";
}
juce::String fmt1 (float v, int)   { return v < 0.05f ? juce::String ("OFF") : juce::String (v, 1); }
juce::String fmtNum (float v, int) { return juce::String (v, 1); }
juce::String fmtPct (float v, int) { return juce::String (v, 1) + "%"; }
juce::String fmtPan (float v, int)
{
    if (std::abs (v) < 0.05f) return "C";
    return (v < 0 ? "L" : "R") + juce::String (std::abs (v), 1);
}
} // namespace

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout EightLineProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;

    auto addF = [&ps] (const String& id, const String& name, FRange range, float def, String (*fmt) (float, int))
    {
        ps.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { id, 1 }, name, range, def, AudioParameterFloatAttributes().withStringFromValueFunction (fmt)));
    };

    StringArray inputs { "IN" }, groups { "Own line" };
    for (int i = 1; i <= eld::kBands; ++i) { inputs.add ("Band " + String (i)); groups.add ("Line " + String (i)); }

    FRange timeRange (1.0f, 6000.0f, 0.1f); timeRange.setSkewForCentre (300.0f);

    for (int b = 0; b < eld::kBands; ++b)
    {
        const String n = "Band " + String (b + 1) + " ";
        ps.push_back (std::make_unique<AudioParameterBool>   (ParameterID { pid (b, "on"), 1 }, n + "On", b == 0));
        ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pid (b, "in"), 1 }, n + "Input", inputs, 0));
        ps.push_back (std::make_unique<AudioParameterBool>   (ParameterID { pid (b, "phase"), 1 }, n + "Reverse Phase", false));
        ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pid (b, "group"), 1 }, n + "Line", groups, 0));
        ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pid (b, "wave"), 1 }, n + "Mod Wave",
                                                              StringArray { "Sine", "Triangle", "Saw Up", "Saw Down" }, 0));
        addF (pid (b, "time"),  n + "Time",      timeRange,                      300.0f, fmtMs);
        addF (pid (b, "lcf"),   n + "Low Cut",   FRange (0.0f, 10.0f, 0.1f),     0.0f,   fmt1);
        addF (pid (b, "hcf"),   n + "High Cut",  FRange (0.0f, 10.0f, 0.1f),     0.0f,   fmt1);
        addF (pid (b, "fb"),    n + "Feedback",  FRange (0.0f, 100.0f, 0.1f),    0.0f,   fmtNum);
        addF (pid (b, "tap"),   n + "Tap",       FRange (0.0f, 100.0f, 0.05f),   100.0f, fmtPct);
        addF (pid (b, "speed"), n + "Mod Speed", FRange (0.0f, 10.0f, 0.1f),     0.0f,   fmtNum);
        addF (pid (b, "depth"), n + "Mod Depth", FRange (0.0f, 10.0f, 0.1f),     0.0f,   fmtNum);
        addF (pid (b, "pan"),   n + "Pan",       FRange (-10.0f, 10.0f, 0.1f),   0.0f,   fmtPan);
        addF (pid (b, "level"), n + "Level",     FRange (0.0f, 100.0f, 0.5f),    100.0f, fmtNum);
    }

    addF ("effect", "Effect Level", FRange (0.0f, 10.0f, 0.1f), 8.5f, fmtNum);
    addF ("direct", "Direct Level", FRange (0.0f, 10.0f, 0.1f), 10.0f, fmtNum);
    ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { "sync", 1 }, "Tempo Sync", false));
    StringArray lengths;
    for (int i = 0; i < eld::kNumLengths; ++i) lengths.add (eld::lengthName (i));
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "length", 1 }, "Pattern Length", lengths, 4));

    return { ps.begin(), ps.end() };
}

//==============================================================================
EightLineProcessor::EightLineProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto get = [this] (const juce::String& id)
    {
        auto* v = apvts.getRawParameterValue (id);
        jassert (v != nullptr);
        return v;
    };
    for (int b = 0; b < eld::kBands; ++b)
    {
        auto& p = bp[(size_t) b];
        p.on = get (pid (b, "on"));       p.in = get (pid (b, "in"));       p.phase = get (pid (b, "phase"));
        p.group = get (pid (b, "group")); p.wave = get (pid (b, "wave"));   p.time = get (pid (b, "time"));
        p.lcf = get (pid (b, "lcf"));     p.hcf = get (pid (b, "hcf"));     p.fb = get (pid (b, "fb"));
        p.tap = get (pid (b, "tap"));     p.speed = get (pid (b, "speed")); p.depth = get (pid (b, "depth"));
        p.pan = get (pid (b, "pan"));     p.level = get (pid (b, "level"));
    }
    effect = get ("effect"); direct = get ("direct"); sync = get ("sync"); length = get ("length");

    preview.prepare (8000.0);
    setCurrentProgram (0);
}

eld::Params EightLineProcessor::buildParams() const
{
    eld::Params p;
    for (int b = 0; b < eld::kBands; ++b)
    {
        const auto& s = bp[(size_t) b];
        auto& d = p.b[(size_t) b];
        d.on = s.on->load() > 0.5f;
        d.input = juce::roundToInt (s.in->load());
        d.rev = s.phase->load() > 0.5f;
        const int g = juce::roundToInt (s.group->load());
        d.head = (g == 0 || g - 1 == b) ? -1 : g - 1;
        d.wave = juce::roundToInt (s.wave->load());
        d.timeMs = s.time->load(); d.lcf = s.lcf->load(); d.hcf = s.hcf->load();
        d.fb = s.fb->load(); d.tap = s.tap->load();
        d.speed = s.speed->load(); d.depth = s.depth->load();
        d.pan = s.pan->load(); d.level = s.level->load();
    }
    p.effectLevel = effect->load();
    p.directLevel = direct->load();
    p.sync = sync->load() > 0.5f;
    p.length = juce::roundToInt (length->load());
    return p;
}

bool EightLineProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const bool inOk  = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    return inOk && outOk && ! (in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::mono());
}

void EightLineProcessor::prepareToPlay (double sampleRate, int)
{
    sL.assign (kChunk, 0.0f); sR.assign (kChunk, 0.0f);
    oL.assign (kChunk, 0.0f); oR.assign (kChunk, 0.0f);
    dsp.prepare (sampleRate);
}

void EightLineProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    double bpm = 120.0;
    bool haveTempo = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm()) { bpm = *b; haveTempo = true; }
    hostBpm.store ((float) bpm);
    hostHasTempo.store (haveTempo);
    dsp.setBpm (bpm);
    dsp.setParams (buildParams());

    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();
    if (numIn <= 0 || numOut <= 0) return;

    for (int start = 0; start < n; start += kChunk)
    {
        const int len = juce::jmin (kChunk, n - start);
        const float* inL = buffer.getReadPointer (0, start);
        const float* inR = numIn > 1 ? buffer.getReadPointer (1, start) : inL;
        std::copy (inL, inL + len, sL.begin());
        std::copy (inR, inR + len, sR.begin());
        dsp.process (sL.data(), sR.data(), oL.data(), oR.data(), len);
        if (numOut > 1)
        {
            std::copy (oL.begin(), oL.begin() + len, buffer.getWritePointer (0, start));
            std::copy (oR.begin(), oR.begin() + len, buffer.getWritePointer (1, start));
        }
        else
        {
            auto* o = buffer.getWritePointer (0, start);
            for (int i = 0; i < len; ++i) o[i] = 0.5f * (oL[(size_t) i] + oR[(size_t) i]);
        }
    }
}

double EightLineProcessor::renderPattern (std::vector<float>& envL, std::vector<float>& envR, int columns)
{
    constexpr double pfs = 8000.0;
    auto p = buildParams();
    p.directLevel = 0.0f;   // echoes only
    p.effectLevel = 10.0f;

    preview.setBpm (hostBpm.load());
    preview.setParams (p);
    preview.reset();

    // find the pattern length, then show ~2.4 patterns (0.4 .. 8 s)
    float z = 0.0f, a = 0.0f, b = 0.0f;
    preview.process (&z, &z, &a, &b, 1);
    const double patMs = preview.patternMs.load();
    lastPreviewPatternMs = patMs;
    bool anyFeedback = false;
    for (const auto& b : p.b) anyFeedback = anyFeedback || (b.on && b.head < 0 && b.fb > 0.5f);
    const double winMs = juce::jlimit (400.0, 8000.0, patMs * (anyFeedback ? 2.4 : 1.15));
    preview.reset();

    const int total = (int) (winMs * pfs / 1000.0);
    envL.assign ((size_t) columns, 0.0f);
    envR.assign ((size_t) columns, 0.0f);
    std::vector<float> in (256, 0.0f), l (256), r (256);
    in[0] = 1.0f;
    int done = 0;
    while (done < total)
    {
        const int len = juce::jmin (256, total - done);
        preview.process (in.data(), in.data(), l.data(), r.data(), len);
        for (int i = 0; i < len; ++i)
        {
            const int col = juce::jlimit (0, columns - 1, (int) ((double) (done + i) / total * columns));
            envL[(size_t) col] = juce::jmax (envL[(size_t) col], std::abs (l[(size_t) i]));
            envR[(size_t) col] = juce::jmax (envR[(size_t) col], std::abs (r[(size_t) i]));
        }
        if (done == 0) in[0] = 0.0f;
        done += len;
    }
    return winMs;
}

//==============================================================================
int EightLineProcessor::getNumPrograms() { return (int) eld::factoryPresets().size(); }

const juce::String EightLineProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? juce::String (eld::factoryPresets()[(size_t) index].name)
                                                              : juce::String();
}

void EightLineProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    currentProgram = index;
    const auto params = eld::toParams (eld::factoryPresets()[(size_t) index]);

    auto set = [this] (const juce::String& id, float v)
    {
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
    };
    for (int b = 0; b < eld::kBands; ++b)
    {
        const auto& d = params.b[(size_t) b];
        set (pid (b, "on"), d.on ? 1.0f : 0.0f);
        set (pid (b, "in"), (float) d.input);
        set (pid (b, "phase"), d.rev ? 1.0f : 0.0f);
        set (pid (b, "group"), d.head < 0 ? 0.0f : (float) (d.head + 1));
        set (pid (b, "wave"), (float) d.wave);
        set (pid (b, "time"), d.timeMs);   set (pid (b, "lcf"), d.lcf);     set (pid (b, "hcf"), d.hcf);
        set (pid (b, "fb"), d.fb);         set (pid (b, "tap"), d.tap);
        set (pid (b, "speed"), d.speed);   set (pid (b, "depth"), d.depth);
        set (pid (b, "pan"), d.pan);       set (pid (b, "level"), d.level);
    }
    set ("effect", params.effectLevel);
    set ("direct", params.directLevel);
    set ("sync", params.sync ? 1.0f : 0.0f);
    set ("length", (float) params.length);
}

void EightLineProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void EightLineProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = tree.getProperty ("program", 0);
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* EightLineProcessor::createEditor() { return new EightLineEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EightLineProcessor(); }
