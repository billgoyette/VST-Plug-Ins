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
    int model; float timeMs; bool sync; int subdiv;
    float repeats, tweak, tweez, mix;
    int reverb; float rDecay, rTweak, rMix; int routing;
};

// subdiv: 1 = 1/8, 2 = 1/8., 4 = 1/4, 5 = 1/4.
const std::vector<Preset>& presets()
{
    using namespace ebk;
    static const std::vector<Preset> list {
        { "Init - Vintage Digital",       VintageDigital, 500, false, 4, 0.35f, 0.55f, 0.20f, 0.35f, RevOff, 0.4f, 0.3f, 0.25f, RevPost },
        { "Criss-Cross Wide",             CrissCross,     450, true,  4, 0.35f, 0.18f, 0.40f, 0.35f, Hall, 0.35f, 0.2f, 0.20f, RevPost },
        { "Euclidean 5 of 8",             Euclidean,      500, true,  4, 0.30f, 0.57f, 0.25f, 0.40f, RevOff, 0.4f, 0.3f, 0.2f, RevPost },
        { "Pitch Echo +7 Climb",          PitchEcho,      400, true,  2, 0.45f, 0.77f, 0.50f, 0.35f, Plate, 0.45f, 0.1f, 0.25f, RevPost },
        { "ADT Double",                   ADT,            400, false, 4, 0.30f, 0.30f, 0.30f, 0.50f, RevOff, 0.4f, 0.3f, 0.2f, RevPost },
        { "Ducked Lead",                  Ducked,         375, true,  2, 0.45f, 0.20f, 0.50f, 0.45f, Room, 0.3f, 0.2f, 0.20f, RevPost },
        { "Harmony 3rds in G",            Harmony,        300, false, 4, 0.20f, 0.88f, 0.05f, 0.40f, RevOff, 0.4f, 0.3f, 0.2f, RevPost },
        { "Reverb Echo Ambient",          ReverbEcho,     600, true,  5, 0.55f, 0.65f, 0.40f, 0.45f, RevOff, 0.4f, 0.3f, 0.2f, RevPost },
        { "Transistor Tape Slap",         TransistorTape, 120, false, 4, 0.20f, 0.65f, 0.45f, 0.35f, Spring, 0.35f, 0.5f, 0.20f, RevPre },
        { "Space Tape 3 Heads",           SpaceTape,      600, false, 4, 0.40f, 0.95f, 0.35f, 0.35f, Spring, 0.4f, 0.7f, 0.25f, RevPost },
        { "Multi Pass Gallop",            MultiPass,      500, true,  4, 0.35f, 0.45f, 0.70f, 0.40f, RevOff, 0.4f, 0.3f, 0.2f, RevPost },
        { "Modded Analog Lush",           ModdedAnalog,   450, false, 4, 0.45f, 0.25f, 0.45f, 0.35f, Plate, 0.4f, 0.1f, 0.20f, RevPost },
        { "Big Analog Chorus",            BigAnalog,      380, false, 4, 0.40f, 0.55f, 0.20f, 0.40f, RevOff, 0.4f, 0.3f, 0.2f, RevPost },
        { "Glitch Stutter",               Glitch,         500, true,  4, 0.40f, 0.40f, 0.50f, 0.45f, RevOff, 0.4f, 0.3f, 0.2f, RevPost },
        { "Legacy Tube Echo",             TubeEcho,       450, false, 4, 0.40f, 0.35f, 0.40f, 0.35f, RevOff, 0.4f, 0.3f, 0.2f, RevPost },
        { "Legacy Tape Echo",             TapeEcho,       500, true,  4, 0.40f, 0.50f, 0.40f, 0.35f, Spring, 0.3f, 0.4f, 0.20f, RevPost },
        { "Legacy Analog w/ Mod",         AnalogMod,      420, false, 4, 0.40f, 0.30f, 0.50f, 0.35f, RevOff, 0.4f, 0.3f, 0.2f, RevPost },
        { "Legacy Ping Pong",             PingPong,       375, true,  2, 0.40f, 0.50f, 1.00f, 0.35f, RevOff, 0.4f, 0.3f, 0.2f, RevPost },
        { "Legacy Reverse",               Reverse,        600, false, 4, 0.40f, 0.20f, 0.20f, 0.50f, Hall, 0.5f, 0.1f, 0.25f, RevPost },
        { "Legacy Multi-Head",            MultiHead,      700, false, 4, 0.45f, 0.85f, 0.85f, 0.35f, RevOff, 0.4f, 0.3f, 0.2f, RevPost },
        { "Legacy Sweep",                 Sweep,          375, true,  2, 0.45f, 0.40f, 0.70f, 0.45f, RevOff, 0.4f, 0.3f, 0.2f, RevPost },
        { "Legacy Auto-Vol Swells",       AutoVol,        600, false, 4, 0.55f, 0.40f, 0.50f, 0.50f, Hall, 0.6f, 0.2f, 0.30f, RevPost },
        { "Legacy Lo Res",                LoRes,          350, false, 4, 0.40f, 0.40f, 0.30f, 0.35f, RevOff, 0.4f, 0.3f, 0.2f, RevPost },
        { "Drum Echo + Spring",           DrumEcho,       380, false, 4, 0.45f, 0.45f, 0.40f, 0.35f, Spring, 0.45f, 0.7f, 0.25f, RevPre },
        { "Octo Shimmer Pad",             Digital,        500, true,  5, 0.40f, 0.50f, 0.50f, 0.35f, Octo, 0.9f, 0.6f, 0.45f, RevPost },
        { "Searchlight Swell",            AutoVol,        600, false, 4, 0.45f, 0.30f, 0.60f, 0.45f, Searchlight, 0.85f, 0.7f, 0.50f, RevPost },
    };
    return list;
}
} // namespace

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout EchoBankProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;
    auto addF = [&ps] (const char* id, const char* name, FRange r, float def, String (*fmt) (float, int))
    {
        ps.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                                                             AudioParameterFloatAttributes().withStringFromValueFunction (fmt)));
    };
    StringArray models, subs, revs;
    for (int i = 0; i < ebk::kNumModels; ++i)
        models.add (String (i < 15 ? "MkII: " : "Legacy: ") + ebk::modelInfo (i).name);
    for (int i = 0; i < ebk::kNumSubdivs; ++i) subs.add (ebk::subdivName (i));
    for (int i = 0; i < ebk::kNumReverbs; ++i) revs.add (ebk::reverbName (i));

    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "model", 1 }, "Delay Model", models, 0));
    FRange timeR (20.0f, 4000.0f, 0.1f); timeR.setSkewForCentre (500.0f);
    addF ("time", "Delay Time", timeR, 500.0f, fmtMs);
    ps.push_back (std::make_unique<AudioParameterBool> (ParameterID { "sync", 1 }, "Tempo Sync", false));
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "subdiv", 1 }, "Subdivision", subs, 4));
    addF ("repeats", "Repeats", FRange (0.0f, 1.0f, 0.001f), 0.35f, fmtPct);
    addF ("tweak",   "Tweak",   FRange (0.0f, 1.0f, 0.001f), 0.55f, fmtPct);
    addF ("tweez",   "Tweez",   FRange (0.0f, 1.0f, 0.001f), 0.20f, fmtPct);
    addF ("mix",     "Mix",     FRange (0.0f, 1.0f, 0.001f), 0.35f, fmtPct);
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "reverb", 1 }, "Reverb", revs, 0));
    addF ("rdecay", "Reverb Decay", FRange (0.0f, 1.0f, 0.001f), 0.40f, fmtPct);
    addF ("rtweak", "Reverb Tweak", FRange (0.0f, 1.0f, 0.001f), 0.30f, fmtPct);
    ps.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "routing", 1 }, "Reverb Routing",
                                                          StringArray { "Reverb > Delay", "Parallel", "Delay > Reverb" }, 2));
    addF ("rmix", "Reverb Mix", FRange (0.0f, 1.0f, 0.001f), 0.25f, fmtPct);
    return { ps.begin(), ps.end() };
}

EchoBankProcessor::EchoBankProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto get = [this] (const char* id) { auto* v = apvts.getRawParameterValue (id); jassert (v != nullptr); return v; };
    model = get ("model"); time = get ("time"); sync = get ("sync"); subdiv = get ("subdiv");
    repeats = get ("repeats"); tweak = get ("tweak"); tweez = get ("tweez"); mix = get ("mix");
    reverb = get ("reverb"); rDecay = get ("rdecay"); rTweak = get ("rtweak"); routing = get ("routing"); rMix = get ("rmix");
}

ebk::Params EchoBankProcessor::buildParams() const
{
    ebk::Params p;
    p.model = juce::roundToInt (model->load());
    p.timeMs = time->load(); p.sync = sync->load() > 0.5f; p.subdiv = juce::roundToInt (subdiv->load());
    p.repeats = repeats->load(); p.tweak = tweak->load(); p.tweez = tweez->load(); p.mix = mix->load();
    p.reverb = juce::roundToInt (reverb->load()); p.revDecay = rDecay->load(); p.revTweak = rTweak->load();
    p.routing = juce::roundToInt (routing->load()); p.revMix = rMix->load();
    return p;
}

bool EchoBankProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const bool inOk  = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    return inOk && outOk && ! (in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::mono());
}

void EchoBankProcessor::prepareToPlay (double sampleRate, int)
{
    sL.assign (kChunk, 0.0f); sR.assign (kChunk, 0.0f);
    oL.assign (kChunk, 0.0f); oR.assign (kChunk, 0.0f);
    dsp.prepare (sampleRate);
}

void EchoBankProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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

int EchoBankProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String EchoBankProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? juce::String (presets()[(size_t) index].name) : juce::String();
}

void EchoBankProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    currentProgram = index;
    const auto& pr = presets()[(size_t) index];
    auto set = [this] (const char* id, float v) { if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    set ("model", (float) pr.model); set ("time", pr.timeMs); set ("sync", pr.sync ? 1.0f : 0.0f); set ("subdiv", (float) pr.subdiv);
    set ("repeats", pr.repeats); set ("tweak", pr.tweak); set ("tweez", pr.tweez); set ("mix", pr.mix);
    set ("reverb", (float) pr.reverb); set ("rdecay", pr.rDecay); set ("rtweak", pr.rTweak); set ("rmix", pr.rMix);
    set ("routing", (float) pr.routing);
}

void EchoBankProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void EchoBankProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = tree.getProperty ("program", 0);
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* EchoBankProcessor::createEditor() { return new EchoBankEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EchoBankProcessor(); }
