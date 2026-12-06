#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
using FRange = juce::NormalisableRange<float>;
juce::String fmtPct (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
juce::String fmtHz (float v, int)  { return juce::String (v, v < 1.0f ? 2 : 1) + " Hz"; }

// division indices: 0 1/32, 1 1/16T, 2 1/16, 3 1/16., 4 1/8T, 5 1/8, 6 1/8.,
//                   7 1/4T, 8 1/4, 9 1/4., 10 1/2T, 11 1/2, 12 1/2., 13 1/1
struct Preset
{
    const char* name;
    int type;
    std::array<int, 4> div;      // L1, L2, R1, R2
    std::array<float, 4> fb, lvl;
    float cross, modDepth, modRate, mix;
};

const std::vector<Preset>& presets()
{
    using namespace fld;
    static const std::vector<Preset> list {
        { "Init - L 1/4 > 1/8. | R 1/8. > 1/4", Analog, { 8, 6, 6, 8 },
          { 0.30f, 0.30f, 0.30f, 0.30f }, { 0.80f, 0.70f, 0.80f, 0.70f }, 0.30f, 0.00f, 0.6f, 0.35f },
        { "Tape Echo Stack", Tape, { 6, 8, 8, 6 },
          { 0.35f, 0.25f, 0.35f, 0.25f }, { 0.80f, 0.60f, 0.80f, 0.60f }, 0.25f, 0.15f, 0.5f, 0.35f },
        { "Digital Ping Ladder", Digital, { 5, 8, 8, 5 },
          { 0.20f, 0.20f, 0.20f, 0.20f }, { 0.80f, 0.60f, 0.80f, 0.60f }, 0.60f, 0.00f, 0.6f, 0.30f },
        { "Analog Dotted Wash", Analog, { 6, 6, 8, 9 },
          { 0.45f, 0.45f, 0.45f, 0.45f }, { 0.75f, 0.65f, 0.75f, 0.65f }, 0.40f, 0.35f, 0.4f, 0.40f },
        { "Triplet Spread", Digital, { 4, 8, 7, 6 },
          { 0.25f, 0.25f, 0.25f, 0.25f }, { 0.80f, 0.65f, 0.80f, 0.65f }, 0.30f, 0.10f, 0.7f, 0.30f },
        { "Slap + Long Tape", Tape, { 2, 11, 3, 12 },
          { 0.10f, 0.35f, 0.10f, 0.30f }, { 0.90f, 0.50f, 0.90f, 0.50f }, 0.20f, 0.10f, 0.5f, 0.35f },
        { "Sixteenth Shimmer", Digital, { 2, 6, 3, 8 },
          { 0.30f, 0.30f, 0.30f, 0.30f }, { 0.70f, 0.60f, 0.70f, 0.60f }, 0.50f, 0.50f, 0.3f, 0.30f },
        { "Lead Space", Analog, { 8, 11, 9, 12 },
          { 0.40f, 0.40f, 0.40f, 0.40f }, { 0.70f, 0.50f, 0.70f, 0.50f }, 0.35f, 0.25f, 0.5f, 0.30f },
        { "Dub Tape Spiral", Tape, { 9, 8, 11, 9 },
          { 0.60f, 0.50f, 0.60f, 0.50f }, { 0.75f, 0.60f, 0.75f, 0.60f }, 0.50f, 0.20f, 0.35f, 0.40f },
    };
    return list;
}
} // namespace

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout FourLineProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;

    StringArray divs;
    for (int i = 0; i < fld::kNumDivisions; ++i) divs.add (fld::divisionName (i));
    static const char* names[] = { "Left 1", "Left 2", "Right 1", "Right 2" };
    const int defDiv[] = { 8, 6, 6, 8 };

    auto addF = [&ps] (const String& id, const String& name, FRange r, float def, String (*fmt) (float, int))
    {
        ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                                                             AudioParameterFloatAttributes().withStringFromValueFunction (fmt)));
    };

    for (int i = 0; i < fld::kDelays; ++i)
    {
        const String n = String (names[i]) + " ";
        ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pid (i, "div"), 1 }, n + "Time", divs, defDiv[i]));
        addF (pid (i, "fb"),    n + "Feedback", FRange (0.0f, 0.95f, 0.001f), 0.30f, fmtPct);
        addF (pid (i, "level"), n + "Level",    FRange (0.0f, 1.0f, 0.001f),  i % 2 == 0 ? 0.80f : 0.70f, fmtPct);
    }
    addF ("cross", "Cross Feed", FRange (0.0f, 1.0f, 0.001f), 0.30f, fmtPct);
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "type", 1 }, "Delay Type",
                                                          StringArray { "Analog", "Digital", "Tape" }, 0));
    addF ("moddepth", "Mod Depth", FRange (0.0f, 1.0f, 0.001f), 0.0f, fmtPct);
    FRange rate (0.1f, 5.0f); rate.setSkewForCentre (0.7f);
    addF ("modrate", "Mod Rate", rate, 0.6f, fmtHz);
    addF ("mix", "Mix", FRange (0.0f, 1.0f, 0.001f), 0.35f, fmtPct);

    return { ps.begin(), ps.end() };
}

//==============================================================================
FourLineProcessor::FourLineProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto get = [this] (const juce::String& id) { auto* v = apvts.getRawParameterValue (id); jassert (v != nullptr); return v; };
    for (int i = 0; i < fld::kDelays; ++i)
        dp[(size_t) i] = { get (pid (i, "div")), get (pid (i, "fb")), get (pid (i, "level")) };
    cross = get ("cross"); type = get ("type"); modDepth = get ("moddepth"); modRate = get ("modrate"); mix = get ("mix");
    preview.prepare (8000.0);
}

fld::Params FourLineProcessor::buildParams() const
{
    fld::Params p;
    for (int i = 0; i < fld::kDelays; ++i)
    {
        auto& d = p.d[(size_t) i];
        d.division = juce::roundToInt (dp[(size_t) i].div->load());
        d.feedback = dp[(size_t) i].fb->load();
        d.level    = dp[(size_t) i].level->load();
    }
    p.cross = cross->load();
    p.type = juce::roundToInt (type->load());
    p.modDepth = modDepth->load();
    p.modRate = modRate->load();
    p.mix = mix->load();
    return p;
}

bool FourLineProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const bool inOk  = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    return inOk && outOk && ! (in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::mono());
}

void FourLineProcessor::prepareToPlay (double sampleRate, int)
{
    sL.assign (kChunk, 0.0f); sR.assign (kChunk, 0.0f);
    oL.assign (kChunk, 0.0f); oR.assign (kChunk, 0.0f);
    dsp.prepare (sampleRate);
}

void FourLineProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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

double FourLineProcessor::renderPattern (std::vector<float>& envL, std::vector<float>& envR, int columns)
{
    constexpr double pfs = 8000.0;
    auto p = buildParams();
    p.mix = 1.0f;          // echoes only
    p.modDepth = 0.0f;     // show the rhythm, not the wobble
    const double bpm = hostBpm.load();

    auto ms = [&] (int i) { return fld::divisionBeats (p.d[(size_t) i].division) * 60000.0 / bpm; };
    const double pathL = ms (0) + ms (1), pathR = ms (2) + ms (3);
    bool anyFb = false;
    for (auto& d : p.d) anyFb = anyFb || d.feedback > 0.02f;
    const double winMs = juce::jlimit (300.0, 6000.0, std::max (pathL, pathR) * (anyFb ? 2.2 : 1.15));

    preview.setBpm (bpm);
    preview.setParams (p);
    preview.reset();

    const int total = (int) (winMs * pfs / 1000.0);
    envL.assign ((size_t) columns, 0.0f);
    envR.assign ((size_t) columns, 0.0f);
    std::vector<float> in (256, 0.0f), l (256), r (256);
    in[0] = 1.0f;
    for (int done = 0; done < total; )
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
    // remove the dry impulse at t = 0 (mix = 1 means no dry, but be safe)
    return winMs;
}

//==============================================================================
int FourLineProcessor::getNumPrograms() { return (int) presets().size(); }

const juce::String FourLineProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? juce::String (presets()[(size_t) index].name) : juce::String();
}

void FourLineProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    currentProgram = index;
    const auto& pr = presets()[(size_t) index];
    auto set = [this] (const juce::String& id, float v)
    {
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
    };
    for (int i = 0; i < fld::kDelays; ++i)
    {
        set (pid (i, "div"), (float) pr.div[(size_t) i]);
        set (pid (i, "fb"), pr.fb[(size_t) i]);
        set (pid (i, "level"), pr.lvl[(size_t) i]);
    }
    set ("cross", pr.cross);
    set ("type", (float) pr.type);
    set ("moddepth", pr.modDepth);
    set ("modrate", pr.modRate);
    set ("mix", pr.mix);
}

void FourLineProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void FourLineProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = tree.getProperty ("program", 0);
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* FourLineProcessor::createEditor() { return new FourLineEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FourLineProcessor(); }
