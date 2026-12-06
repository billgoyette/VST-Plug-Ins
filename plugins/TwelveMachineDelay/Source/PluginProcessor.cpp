#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
using FRange = juce::NormalisableRange<float>;
juce::String fmtPct (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
juce::String fmtMs (float v, int)
{
    return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : juce::String (juce::roundToInt (v)) + " ms";
}

struct Preset
{
    const char* name;
    int machine; float timeMs; bool sync; int division;
    float repeats, mix, filter, grit, speed, depth, p1, p2;
};

// division index: 5 = 1/8, 6 = 1/8., 8 = 1/4
const std::vector<Preset>& presets()
{
    using namespace tmd;
    static const std::vector<Preset> list {
        { "Digital - Clean Studio",      Digital, 450, false, 8, 0.35f, 0.35f, 0.10f, 0.00f, 0.30f, 0.05f, 0.20f, 0.00f },
        { "Dual - Quarter + Dotted",     Dual,    500, true,  8, 0.35f, 0.40f, 0.20f, 0.05f, 0.30f, 0.10f, 0.29f, 0.80f },
        { "Pattern - Dotted Gallop",     Pattern, 500, true,  8, 0.35f, 0.40f, 0.25f, 0.00f, 0.30f, 0.05f, 0.19f, 0.80f },
        { "Reverse - Backwards Wash",    Reverse, 600, false, 8, 0.40f, 0.45f, 0.20f, 0.00f, 0.30f, 0.15f, 0.70f, 0.60f },
        { "Ice - Octave Shimmer",        Ice,     500, false, 8, 0.45f, 0.40f, 0.20f, 0.00f, 0.25f, 0.10f, 0.64f, 0.60f },
        { "Duck - Clear Lead",           Duck,    375, true,  6, 0.45f, 0.45f, 0.20f, 0.00f, 0.30f, 0.10f, 0.50f, 0.30f },
        { "Swell - Ambient Pads",        Swell,   600, false, 8, 0.55f, 0.50f, 0.25f, 0.00f, 0.25f, 0.20f, 0.50f, 1.00f },
        { "Trem - Pulsing Repeats",      Trem,    500, true,  8, 0.40f, 0.40f, 0.15f, 0.00f, 0.30f, 0.05f, 0.45f, 0.70f },
        { "Filter - Auto-Wah Repeats",   Filter,  375, true,  6, 0.45f, 0.45f, 0.55f, 0.00f, 0.35f, 0.70f, 0.60f, 0.00f },
        { "Lo-Fi - Old Radio",           LoFi,    350, false, 8, 0.40f, 0.40f, 0.20f, 0.30f, 0.30f, 0.05f, 0.45f, 0.35f },
        { "Tape - Vintage Echo",         Tape,    500, true,  8, 0.40f, 0.35f, 0.45f, 0.35f, 0.20f, 0.35f, 0.00f, 0.50f },
        { "Bucket - Warm Analog",        Bucket,  320, false, 8, 0.45f, 0.35f, 0.35f, 0.30f, 0.25f, 0.15f, 0.00f, 0.40f },
        { "Tape - Dub Spiral",           Tape,    375, true,  6, 0.75f, 0.45f, 0.60f, 0.55f, 0.15f, 0.45f, 0.00f, 0.70f },
        { "Bucket - Long Double Range",  Bucket,  700, false, 8, 0.50f, 0.35f, 0.25f, 0.40f, 0.20f, 0.25f, 1.00f, 0.40f },
    };
    return list;
}
} // namespace

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout TwelveMachineProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;
    auto addF = [&ps] (const char* id, const char* name, FRange r, float def, String (*fmt) (float, int))
    {
        ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                                                             AudioParameterFloatAttributes().withStringFromValueFunction (fmt)));
    };

    StringArray machines, divs;
    for (int i = 0; i < tmd::kNumMachines; ++i) machines.add (tmd::machineName (i));
    for (int i = 0; i < tmd::kNumDivisions; ++i) divs.add (tmd::divisionName (i));

    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "machine", 1 }, "Machine", machines, 0));
    FRange timeR (2.0f, 2500.0f, 0.1f); timeR.setSkewForCentre (450.0f);
    addF ("time", "Time", timeR, 450.0f, fmtMs);
    ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { "sync", 1 }, "Tempo Sync", false));
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "division", 1 }, "Sync Division", divs, 8));
    addF ("repeats", "Repeats", FRange (0.0f, 1.0f, 0.001f), 0.35f, fmtPct);
    addF ("mix",     "Mix",     FRange (0.0f, 1.0f, 0.001f), 0.35f, fmtPct);
    addF ("filter",  "Filter",  FRange (0.0f, 1.0f, 0.001f), 0.10f, fmtPct);
    addF ("grit",    "Grit",    FRange (0.0f, 1.0f, 0.001f), 0.00f, fmtPct);
    addF ("speed",   "Mod Speed", FRange (0.0f, 1.0f, 0.001f), 0.30f, fmtPct);
    addF ("depth",   "Mod Depth", FRange (0.0f, 1.0f, 0.001f), 0.05f, fmtPct);
    addF ("p1",      "Param 1", FRange (0.0f, 1.0f, 0.001f), 0.20f, fmtPct);
    addF ("p2",      "Param 2", FRange (0.0f, 1.0f, 0.001f), 0.00f, fmtPct);
    return { ps.begin(), ps.end() };
}

TwelveMachineProcessor::TwelveMachineProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto get = [this] (const char* id) { auto* v = apvts.getRawParameterValue (id); jassert (v != nullptr); return v; };
    machine = get ("machine"); time = get ("time"); sync = get ("sync"); division = get ("division");
    repeats = get ("repeats"); mix = get ("mix"); filter = get ("filter"); grit = get ("grit");
    speed = get ("speed"); depth = get ("depth"); p1 = get ("p1"); p2 = get ("p2");
}

tmd::Params TwelveMachineProcessor::buildParams() const
{
    tmd::Params p;
    p.machine = juce::roundToInt (machine->load());
    p.timeMs = time->load();
    p.sync = sync->load() > 0.5f;
    p.division = juce::roundToInt (division->load());
    p.repeats = repeats->load(); p.mix = mix->load();
    p.filter = filter->load();   p.grit = grit->load();
    p.speed = speed->load();     p.depth = depth->load();
    p.p1 = p1->load();           p.p2 = p2->load();
    return p;
}

bool TwelveMachineProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const bool inOk  = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    return inOk && outOk && ! (in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::mono());
}

void TwelveMachineProcessor::prepareToPlay (double sampleRate, int)
{
    sL.assign (kChunk, 0.0f); sR.assign (kChunk, 0.0f);
    oL.assign (kChunk, 0.0f); oR.assign (kChunk, 0.0f);
    dsp.prepare (sampleRate);
}

void TwelveMachineProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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

int TwelveMachineProcessor::getNumPrograms() { return (int) presets().size(); }

const juce::String TwelveMachineProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? juce::String (presets()[(size_t) index].name) : juce::String();
}

void TwelveMachineProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    currentProgram = index;
    const auto& pr = presets()[(size_t) index];
    auto set = [this] (const char* id, float v) { if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    set ("machine", (float) pr.machine); set ("time", pr.timeMs); set ("sync", pr.sync ? 1.0f : 0.0f);
    set ("division", (float) pr.division); set ("repeats", pr.repeats); set ("mix", pr.mix);
    set ("filter", pr.filter); set ("grit", pr.grit); set ("speed", pr.speed); set ("depth", pr.depth);
    set ("p1", pr.p1); set ("p2", pr.p2);
}

void TwelveMachineProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void TwelveMachineProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = tree.getProperty ("program", 0);
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* TwelveMachineProcessor::createEditor() { return new TwelveMachineEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TwelveMachineProcessor(); }
