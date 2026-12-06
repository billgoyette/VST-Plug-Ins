#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
using FRange = juce::NormalisableRange<float>;

juce::String fmtPct (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
juce::String fmtGain (float v, int) { return juce::String (v, 2); }
juce::String fmtMs (float v, int)
{
    return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : juce::String (juce::roundToInt (v)) + " ms";
}
juce::String fmtHz (float v, int) { return juce::String (v, v < 1.0f ? 2 : 1) + " Hz"; }

juce::StringArray divisionNames()
{
    juce::StringArray a;
    for (int i = 0; i < xdelay::kNumDivisions; ++i) a.add (xdelay::divisionName (i));
    return a;
}

struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values; // anything not listed = default
};

const std::vector<Preset>& presets()
{
    // division index: 0 1/32, 1 1/16, 2 1/16., 3 1/8, 4 1/8., 5 1/4, 6 1/4., 7 1/2, 8 1/2., 9 1/1
    static const std::vector<Preset> list {
        { "Init - Morphing Quarter / Dotted Eighth", {} },
        { "Dotted Wash",
          { { "diva", 4 }, { "divb", 5 }, { "feedback", 0.30f }, { "cross", 0.50f }, { "moddepth", 0.40f },
            { "damping", 0.60f }, { "mix", 0.35f } } },
        { "Ping-Pong Cross",
          { { "diva", 3 }, { "divb", 5 }, { "feedback", 0.0f }, { "cross", 0.70f }, { "moddepth", 0.10f },
            { "dirt", 0.10f }, { "damping", 0.30f }, { "width", 1.0f }, { "mix", 0.35f } } },
        { "Slapback Pair",
          { { "synca", 0 }, { "msa", 90 }, { "syncb", 0 }, { "msb", 130 }, { "feedback", 0.10f }, { "cross", 0.05f },
            { "moddepth", 0.10f }, { "dirt", 0.30f }, { "damping", 0.35f }, { "width", 0.7f }, { "mix", 0.30f } } },
        { "Dark Dub",
          { { "diva", 6 }, { "divb", 7 }, { "feedback", 0.50f }, { "cross", 0.35f }, { "moddepth", 0.30f },
            { "modrate", 0.4f }, { "dirt", 0.60f }, { "damping", 0.80f }, { "mix", 0.40f } } },
        { "Shimmer Drift",
          { { "diva", 1 }, { "divb", 4 }, { "feedback", 0.30f }, { "cross", 0.45f }, { "moddepth", 0.70f },
            { "modrate", 0.3f }, { "dirt", 0.05f }, { "damping", 0.20f }, { "width", 1.0f }, { "mix", 0.30f } } },
        { "Dotted Sixteenth Skitter",
          { { "diva", 2 }, { "divb", 1 }, { "feedback", 0.25f }, { "cross", 0.40f }, { "moddepth", 0.20f },
            { "damping", 0.45f }, { "mix", 0.30f } } },
        { "Long Ambient Swell",
          { { "diva", 7 }, { "divb", 8 }, { "feedback", 0.45f }, { "cross", 0.45f }, { "moddepth", 0.50f },
            { "modrate", 0.2f }, { "dirt", 0.15f }, { "damping", 0.55f }, { "width", 1.0f }, { "mix", 0.45f } } },
        { "Gritty Tape Echo",
          { { "diva", 4 }, { "divb", 6 }, { "feedback", 0.45f }, { "cross", 0.15f }, { "moddepth", 0.35f },
            { "modrate", 1.5f }, { "dirt", 0.75f }, { "damping", 0.65f }, { "width", 0.5f }, { "mix", 0.35f } } },
    };
    return list;
}
} // namespace

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout CrossDelayProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;

    auto addF = [&ps] (const char* id, const char* name, FRange range, float def, String (*fmt) (float, int))
    {
        ps.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { id, 1 }, name, range, def, AudioParameterFloatAttributes().withStringFromValueFunction (fmt)));
    };

    FRange msRange (1.0f, 4000.0f); msRange.setSkewForCentre (400.0f);
    FRange rateRange (0.1f, 5.0f);  rateRange.setSkewForCentre (0.7f); // exponential-feeling sweep

    ps.push_back (std::make_unique<AudioParameterBool>   (ParameterID { "synca", 1 }, "Delay A Sync", true));
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "diva", 1 }, "Delay A Division", divisionNames(), 5));
    addF ("msa", "Delay A Time", msRange, 500.0f, fmtMs);
    ps.push_back (std::make_unique<AudioParameterBool>   (ParameterID { "syncb", 1 }, "Delay B Sync", true));
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "divb", 1 }, "Delay B Division", divisionNames(), 4));
    addF ("msb", "Delay B Time", msRange, 375.0f, fmtMs);

    addF ("feedback", "Feedback",  FRange (0.0f, 0.9f, 0.001f), 0.35f, fmtGain);
    addF ("cross",    "Cross",     FRange (0.0f, 0.9f, 0.001f), 0.30f, fmtGain);
    addF ("moddepth", "Mod Depth", FRange (0.0f, 1.0f, 0.001f), 0.25f, fmtPct);
    addF ("modrate",  "Mod Rate",  rateRange,                   0.80f, fmtHz);
    addF ("dirt",     "Dirt",      FRange (0.0f, 1.0f, 0.001f), 0.25f, fmtPct);
    addF ("damping",  "Damping",   FRange (0.0f, 1.0f, 0.001f), 0.40f,
          [] (float v, int) { return juce::String (juce::roundToInt (18000.0 * std::pow (1100.0 / 18000.0, (double) v)) / 100 / 10.0, 1) + " kHz"; });
    addF ("width",    "Width",     FRange (0.0f, 1.0f, 0.001f), 0.85f, fmtPct);
    addF ("mix",      "Mix",       FRange (0.0f, 1.0f, 0.001f), 0.40f, fmtPct);

    return { ps.begin(), ps.end() };
}

//==============================================================================
CrossDelayProcessor::CrossDelayProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto bind = [this] (P& p, const char* id) { p.v = apvts.getRawParameterValue (id); jassert (p.v != nullptr); };
    bind (syncA, "synca"); bind (divA, "diva"); bind (msA, "msa");
    bind (syncB, "syncb"); bind (divB, "divb"); bind (msB, "msb");
    bind (feedback, "feedback"); bind (cross, "cross");
    bind (modDepth, "moddepth"); bind (modRate, "modrate");
    bind (dirt, "dirt"); bind (damping, "damping");
    bind (width, "width"); bind (mix, "mix");
}

bool CrossDelayProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const bool inOk  = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    // stereo->stereo, mono->stereo, mono->mono
    return inOk && outOk && ! (in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::mono());
}

void CrossDelayProcessor::prepareToPlay (double sampleRate, int)
{
    scratchL.assign (kChunk, 0.0f);    scratchR.assign (kChunk, 0.0f);
    scratchOutL.assign (kChunk, 0.0f); scratchOutR.assign (kChunk, 0.0f);
    dsp.prepare (sampleRate);
}

void CrossDelayProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    // host tempo, read every block
    double bpm = 120.0;
    bool haveTempo = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm()) { bpm = *b; haveTempo = true; }
    hostBpm.store ((float) bpm);
    hostHasTempo.store (haveTempo);
    dsp.setBpm (bpm);

    xdelay::Params p;
    p.syncA = syncA.get() > 0.5f;  p.divA = juce::roundToInt (divA.get());  p.msA = msA.get();
    p.syncB = syncB.get() > 0.5f;  p.divB = juce::roundToInt (divB.get());  p.msB = msB.get();
    p.feedback = feedback.get();   p.cross = cross.get();
    p.modDepth = modDepth.get();   p.modRate = modRate.get();
    p.dirt = dirt.get();           p.damping = damping.get();
    p.width = width.get();         p.mix = mix.get();
    dsp.setParams (p);

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();
    if (numIn <= 0 || numOut <= 0) return;

    for (int start = 0; start < n; start += kChunk)
    {
        const int len = juce::jmin (kChunk, n - start);
        const float* inL = buffer.getReadPointer (0, start);
        const float* inR = numIn > 1 ? buffer.getReadPointer (1, start) : inL;
        std::copy (inL, inL + len, scratchL.begin());
        std::copy (inR, inR + len, scratchR.begin());

        dsp.process (scratchL.data(), scratchR.data(), scratchOutL.data(), scratchOutR.data(), len);

        if (numOut > 1)
        {
            std::copy (scratchOutL.begin(), scratchOutL.begin() + len, buffer.getWritePointer (0, start));
            std::copy (scratchOutR.begin(), scratchOutR.begin() + len, buffer.getWritePointer (1, start));
        }
        else
        {
            auto* o = buffer.getWritePointer (0, start);
            for (int i = 0; i < len; ++i) o[i] = 0.5f * (scratchOutL[(size_t) i] + scratchOutR[(size_t) i]);
        }
    }
}

//==============================================================================
int CrossDelayProcessor::getNumPrograms() { return (int) presets().size(); }

const juce::String CrossDelayProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? juce::String (presets()[(size_t) index].name) : juce::String();
}

void CrossDelayProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    currentProgram = index;
    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
            rp->setValueNotifyingHost (rp->getDefaultValue());
    for (const auto& [id, value] : presets()[(size_t) index].values)
        if (auto* rp = apvts.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));
}

void CrossDelayProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void CrossDelayProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = tree.getProperty ("program", 0);
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* CrossDelayProcessor::createEditor() { return new CrossDelayEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CrossDelayProcessor(); }
