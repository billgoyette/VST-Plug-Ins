#include "PluginEditor.h"

using namespace juce;

const Colour VocalLook::bg        { 0xff15181b };
const Colour VocalLook::panel     { 0xff1d2328 };
const Colour VocalLook::panelEdge { 0xff2f3a42 };
const Colour VocalLook::accent    { 0xff5fb8c9 };
const Colour VocalLook::cream     { 0xffe6eef0 };
const Colour VocalLook::dim       { 0xff8c9ba3 };
const Colour VocalLook::meterBg   { 0xff0f1214 };

//==============================================================================
VocalLook::VocalLook()
{
    setColour (Slider::textBoxTextColourId, cream);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId, accent.withAlpha (0.4f));
    setColour (Label::textColourId, dim);
    setColour (ComboBox::backgroundColourId, panel);
    setColour (ComboBox::outlineColourId, panelEdge);
    setColour (ComboBox::textColourId, cream);
    setColour (ComboBox::arrowColourId, accent);
    setColour (PopupMenu::backgroundColourId, panel);
    setColour (PopupMenu::textColourId, cream);
    setColour (PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.35f));
    setColour (PopupMenu::highlightedTextColourId, cream);
    setColour (TextButton::textColourOffId, dim);
    setColour (TextButton::textColourOnId, bg);
}

void VocalLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                  float startAngle, float endAngle, Slider& slider)
{
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float arcR = radius - 2.0f;

    Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (meterBg);
    g.strokePath (track, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));

    // bipolar params (range straddles 0) draw from the centre
    const auto range = slider.getRange();
    const bool bipolar = range.getStart() < 0.0 && range.getEnd() > 0.0;
    const float from = bipolar ? startAngle + (float) slider.valueToProportionOfLength (0.0) * (endAngle - startAngle)
                               : startAngle;
    if (std::abs (angle - from) > 0.001f)
    {
        Path value;
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, jmin (from, angle), jmax (from, angle), true);
        g.setColour (accent.withAlpha (slider.isEnabled() ? 1.0f : 0.4f));
        g.strokePath (value, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    const float bodyR = radius * 0.72f;
    g.setGradientFill (ColourGradient (Colour (0xff3a454d), centre.x, centre.y - bodyR,
                                       Colour (0xff1a1f23), centre.x, centre.y + bodyR, false));
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
    g.setColour (panelEdge.brighter (0.2f));
    g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

    Path pointer;
    pointer.addRoundedRectangle (-1.5f, -bodyR + 3.0f, 3.0f, bodyR * 0.55f, 1.5f);
    g.setColour (cream.withAlpha (slider.isEnabled() ? 1.0f : 0.4f));
    g.fillPath (pointer, AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

void VocalLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? accent : meterBg);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (highlighted || down ? accent : panelEdge.brighter (0.3f));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

//==============================================================================
void ReductionMeter::tick()
{
    const float v = jlimit (0.0f, scale, src.load());
    shown = v > shown ? v : shown + (v - shown) * 0.25f; // fast up, eased down
    if (v >= peakHold) { peakHold = v; holdCounter = 45; }
    else if (--holdCounter <= 0) peakHold = jmax (0.0f, peakHold - 0.2f);
    repaint();
}

void ReductionMeter::paint (Graphics& g)
{
    auto r = getLocalBounds();
    g.setColour (VocalLook::dim);
    g.setFont (FontOptions (10.5f, Font::bold));
    g.drawFittedText (title, r.removeFromTop (16), Justification::centred, 1, 0.7f);

    auto readout = r.removeFromBottom (16);
    g.setColour (VocalLook::cream);
    g.setFont (FontOptions (11.0f));
    g.drawText (shown > 0.05f ? "-" + String (shown, 1) : String ("0.0"), readout, Justification::centred);

    auto bar = r.withSizeKeepingCentre (14, r.getHeight() - 6).toFloat();
    g.setColour (VocalLook::meterBg);
    g.fillRoundedRectangle (bar, 3.0f);

    g.setColour (VocalLook::panelEdge.brighter (0.2f));
    const float step = scale > 12.0f ? 6.0f : 3.0f;
    for (float db = step; db < scale; db += step)
    {
        const float yy = bar.getY() + bar.getHeight() * db / scale;
        g.drawHorizontalLine ((int) yy, bar.getX() - 4.0f, bar.getX());
        g.drawHorizontalLine ((int) yy, bar.getRight(), bar.getRight() + 4.0f);
    }

    // reduction grows downward from the top
    g.setColour (VocalLook::accent);
    g.fillRoundedRectangle (bar.withHeight (bar.getHeight() * shown / scale), 3.0f);

    if (peakHold > 0.05f)
    {
        const float yy = bar.getY() + bar.getHeight() * peakHold / scale;
        g.setColour (VocalLook::cream);
        g.fillRect (bar.getX(), yy - 1.0f, bar.getWidth(), 2.0f);
    }
}

//==============================================================================
VocalStripEditor::VocalStripEditor (VocalStripProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      gateMeter ("GATE", p.dsp.gateGrDb, 24.0f), comp1Meter ("COMP 1", p.dsp.comp1GrDb, 12.0f),
      deEssMeter ("DE-ESS", p.dsp.deEssGrDb, 12.0f), comp2Meter ("COMP 2", p.dsp.comp2GrDb, 12.0f)
{
    setLookAndFeel (&look);

    addKnob ("input", "INPUT");
    addKnob ("hpf", "HPF");
    addKnob ("gatethr", "THRESHOLD");
    addKnob ("gaterange", "RANGE");
    addKnob ("gatehold", "HOLD");
    addKnob ("gaterel", "RELEASE");
    for (auto* c : { "c1", "c2" })
    {
        const String pre (c);
        addKnob (pre + "thr", "THRESHOLD");
        addKnob (pre + "ratio", "RATIO");
        addKnob (pre + "att", "ATTACK");
        addKnob (pre + "rel", "RELEASE");
        addKnob (pre + "gain", "GAIN");
        addKnob (pre + "mix", "MIX");
    }
    addKnob ("body", "BODY");
    addKnob ("bodyfreq", "BODY FREQ");
    addKnob ("lmid", "LOW-MID");
    addKnob ("lmidfreq", "FREQ");
    addKnob ("lmidq", "Q");
    addKnob ("mid", "MID");
    addKnob ("midfreq", "FREQ");
    addKnob ("midq", "Q");
    addKnob ("pres", "PRESENCE");
    addKnob ("presfreq", "FREQ");
    addKnob ("presq", "Q");
    addKnob ("air", "AIR");
    addKnob ("airfreq", "AIR FREQ");
    addKnob ("dsfreq", "FREQ");
    addKnob ("dsthr", "THRESHOLD");
    addKnob ("dsrange", "RANGE");
    addKnob ("output", "OUTPUT");

    byId["c1mix"]->slider.setTooltip ("Parallel compression: 100% = fully compressed, lower blends in the uncompressed vocal.");
    byId["c2mix"]->slider.setTooltip ("Parallel compression: 100% = fully compressed, lower blends in the uncompressed vocal.");
    byId["dsthr"]->slider.setTooltip ("Sibilance above this level is turned down. Use LISTEN to hear what the de-esser reacts to.");

    // ---- Non-knob controls ---------------------------------------------------
    hpfSlope.addItemList ({ "12 dB", "24 dB" }, 1);
    hpfSlope.setJustificationType (Justification::centred);
    hpfSlopeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "hpfslope", hpfSlope);
    addWidget ("hpfslope", "SLOPE", hpfSlope, 72, 26);

    gateOn.setClickingTogglesState (true);
    gateOn.setButtonText ("ON");
    gateOnAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "gateon", gateOn);
    addWidget ("gateon", "GATE", gateOn, 60, 28);

    dsMode.addItemList ({ "Split", "Wide" }, 1);
    dsMode.setJustificationType (Justification::centred);
    dsMode.setTooltip ("Split turns down only the band above Freq. Wide turns down the whole vocal.");
    dsModeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "dsmode", dsMode);
    addWidget ("dsmode", "MODE", dsMode, 70, 26);

    dsListen.setClickingTogglesState (true);
    dsListen.setTooltip ("Hear only the band the de-esser is listening to. Turn off when done!");
    dsListenAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "dslisten", dsListen);
    addWidget ("dslisten", "AUDITION", dsListen, 70, 28);

    // ---- Setup panel ------------------------------------------------------------
    styleSectionLabel (micLabel, "MIC");
    styleSectionLabel (voiceLabel, "VOICE");
    styleSectionLabel (styleLabel, "STYLE");

    const char* micNames[] = { "NEUTRAL", "SM58", "SM7", "MED COND", "LARGE COND" };
    const char* micTips[] = {
        "No correction.",
        "SM58: tames proximity bass and the presence bump, adds air.",
        "SM7: opens up presence and top on this dark mic.",
        "Medium condenser: trims a little edge and sibilance.",
        "Large-diaphragm condenser: cuts proximity boom and mud, softens the sibilance peak." };
    auto* micParam = proc.apvts.getParameter ("mic");
    for (int i = 0; i < vsdsp::kNumMics; ++i)
    {
        auto& b = micButtons[(size_t) i];
        b.setButtonText (micNames[i]);
        b.setTooltip (micTips[i]);
        b.onClick = [this, i] { if (micAttachment) micAttachment->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    micAttachment = std::make_unique<ParameterAttachment> (*micParam, [this] (float v) { showMic (roundToInt (v)); });
    micAttachment->sendInitialUpdate();

    corrLabel.setText ("CORRECTION", dontSendNotification);
    corrLabel.setFont (FontOptions (11.0f, Font::bold));
    corrLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (corrLabel);
    corrSlider.setSliderStyle (Slider::LinearHorizontal);
    corrSlider.setTextBoxStyle (Slider::TextBoxRight, false, 48, 20);
    corrSlider.setColour (Slider::trackColourId, VocalLook::accent);
    corrSlider.setColour (Slider::backgroundColourId, VocalLook::meterBg);
    corrSlider.setColour (Slider::thumbColourId, VocalLook::cream);
    corrSlider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    corrSlider.setColour (Slider::textBoxTextColourId, VocalLook::cream);
    corrSlider.setTooltip ("How much of the mic correction curve is applied.");
    addAndMakeVisible (corrSlider);
    corrAttachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "miccorr", corrSlider);
    corrSlider.setDoubleClickReturnValue (true, 1.0);

    const char* voiceNames[] = { "MALE", "FEMALE" };
    for (int i = 0; i < 2; ++i)
    {
        auto& b = voiceButtons[(size_t) i];
        b.setButtonText (voiceNames[i]);
        b.setTooltip ("Load the starting HPF, EQ, de-esser and compressor settings for this voice.");
        b.onClick = [this, i] { proc.applySetup (i, proc.getStyle()); refreshSetupButtons(); };
        addAndMakeVisible (b);
    }
    const char* styleNames[] = { "ROCK", "COUNTRY", "FOLK" };
    for (int i = 0; i < 3; ++i)
    {
        auto& b = styleButtons[(size_t) i];
        b.setButtonText (styleNames[i]);
        b.setTooltip ("Load the starting EQ, de-esser and compressor settings for this style.");
        b.onClick = [this, i] { proc.applySetup (proc.getVoice(), i); refreshSetupButtons(); };
        addAndMakeVisible (b);
    }
    undoButton.setTooltip ("Put every setting back to how it was before the last Voice / Style click.");
    undoButton.onClick = [this] { proc.undo(); refreshSetupButtons(); };
    addAndMakeVisible (undoButton);

    setupInfo.setFont (FontOptions (12.0f));
    setupInfo.setColour (Label::textColourId, VocalLook::dim);
    addAndMakeVisible (setupInfo);

    // ---- Presets -------------------------------------------------------------------
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0) { proc.setCurrentProgram (idx); refreshSetupButtons(); }
    };
    addAndMakeVisible (presetBox);
    presetLabel.setText ("PRESET", dontSendNotification);
    presetLabel.setFont (FontOptions (11.0f, Font::bold));
    presetLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (presetLabel);

    laterNote.setText ("Coming in later versions: Learn, delay, slapback, reverb, exciter and doubler.",
                       dontSendNotification);
    laterNote.setFont (FontOptions (11.5f));
    laterNote.setJustificationType (Justification::topLeft);
    addAndMakeVisible (laterNote);

    for (auto* m : { &gateMeter, &comp1Meter, &deEssMeter, &comp2Meter })
        addAndMakeVisible (*m);

    refreshSetupButtons();
    setSize (1040, 908);
    startTimerHz (30);
}

VocalStripEditor::~VocalStripEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VocalStripEditor::styleSectionLabel (Label& l, const String& text)
{
    l.setText (text, dontSendNotification);
    l.setFont (FontOptions (12.0f, Font::bold));
    l.setColour (Label::textColourId, VocalLook::accent);
    addAndMakeVisible (l);
}

VocalStripEditor::Knob& VocalStripEditor::addKnob (const String& paramId, const String& text)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (Slider::TextBoxBelow, false, 72, 18);
    k->slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    k->slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    k->slider.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    k->slider.setColour (Slider::textBoxTextColourId, VocalLook::cream);
    addAndMakeVisible (k->slider);

    k->attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, k->slider);
    if (auto* param = proc.apvts.getParameter (paramId))
        k->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

    k->label.setText (text, dontSendNotification);
    k->label.setJustificationType (Justification::centred);
    k->label.setFont (FontOptions (11.0f, Font::bold));
    addAndMakeVisible (k->label);

    auto* raw = k.get();
    byId[paramId] = raw;
    knobs.push_back (std::move (k));
    return *raw;
}

void VocalStripEditor::addWidget (const String& id, const String& text, Component& c, int w, int h)
{
    auto wd = std::make_unique<Widget>();
    wd->label.setText (text, dontSendNotification);
    wd->label.setJustificationType (Justification::centred);
    wd->label.setFont (FontOptions (11.0f, Font::bold));
    addAndMakeVisible (wd->label);
    wd->comp = &c; wd->w = w; wd->h = h;
    addAndMakeVisible (c);
    widgets[id] = std::move (wd);
}

void VocalStripEditor::showMic (int index)
{
    for (int i = 0; i < vsdsp::kNumMics; ++i)
        micButtons[(size_t) i].setToggleState (i == index, dontSendNotification);
    corrSlider.setEnabled (index != 0);
}

void VocalStripEditor::refreshSetupButtons()
{
    const int v = proc.getVoice(), s = proc.getStyle();
    for (int i = 0; i < 2; ++i) voiceButtons[(size_t) i].setToggleState (i == v, dontSendNotification);
    for (int i = 0; i < 3; ++i) styleButtons[(size_t) i].setToggleState (i == s, dontSendNotification);
    undoButton.setEnabled (proc.canUndo());

    const String text = (v < 0 || s < 0)
        ? "Click a Voice and a Style to load a starting setup."
        : "Loaded " + String (vsdsp::voiceName ((vsdsp::Voice) v)) + " / " + vsdsp::styleName ((vsdsp::Style) s)
              + " setup. Adjust Input so the vocal peaks around -10 to -6 dBFS.";
    if (setupInfo.getText() != text) setupInfo.setText (text, dontSendNotification);
}

void VocalStripEditor::placeKnob (Knob& k, Rectangle<int> slot)
{
    k.label.setBounds (slot.removeFromTop (18));
    k.slider.setBounds (slot.reduced (2, 0));
}

void VocalStripEditor::timerCallback()
{
    for (auto* m : { &gateMeter, &comp1Meter, &deEssMeter, &comp2Meter })
        m->tick();

    // dim the gate controls while it's off
    const bool gateEnabled = gateOn.getToggleState();
    for (auto* id : { "gatethr", "gaterange", "gatehold", "gaterel" })
        byId[id]->slider.setEnabled (gateEnabled);

    refreshSetupButtons();

    const int id = proc.getCurrentProgram() + 1;
    if (presetBox.getSelectedId() != id)
        presetBox.setSelectedId (id, dontSendNotification);
}

void VocalStripEditor::paint (Graphics& g)
{
    g.fillAll (VocalLook::bg);

    auto header = getLocalBounds().removeFromTop (58).reduced (20, 0);
    g.setColour (VocalLook::cream);
    g.setFont (FontOptions (22.0f, Font::bold));
    g.drawText ("VOCAL STRIP", header.removeFromTop (36).withTrimmedTop (10), Justification::centredLeft);
    g.setColour (VocalLook::dim);
    g.setFont (FontOptions (12.0f));
    g.drawText (CharPointer_UTF8 ("HPF \xe2\x86\x92 Gate \xe2\x86\x92 Comp 1 \xe2\x86\x92 EQ \xe2\x86\x92 De-ess \xe2\x86\x92 Comp 2"
                                  "   \xc2\xb7   for edited, pitch-corrected vocals"),
                header, Justification::topLeft);

    g.setColour (VocalLook::accent);
    g.fillRect (20, 60, getWidth() - 40, 1);

    for (auto& s : sections)
    {
        auto r = s.area.toFloat();
        g.setColour (VocalLook::panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (VocalLook::panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);

        g.setColour (VocalLook::accent);
        g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (s.title, s.area.withHeight (28).withTrimmedLeft (14), Justification::centredLeft);
    }
}

void VocalStripEditor::resized()
{
    sections.clear();

    auto headerRight = Rectangle<int> (getWidth() - 330, 16, 310, 28);
    presetBox.setBounds (headerRight.removeFromRight (240));
    presetLabel.setBounds (headerRight);

    constexpr int slotH = 112, pad = 12;

    auto layoutRow = [&] (Rectangle<int> area, const String& title, std::initializer_list<const char*> ids,
                          int extraRight) -> Rectangle<int>
    {
        sections.push_back ({ title, area });
        auto inner = area.reduced (pad, 0).withTrimmedTop (32).withHeight (slotH + 20);
        auto extra = inner.removeFromRight (extraRight);
        const int n = (int) ids.size();
        const int w = jmin (96, jmax (70, inner.getWidth() / jmax (1, n)));
        inner = inner.withSizeKeepingCentre (w * n, inner.getHeight());
        for (auto* id : ids)
        {
            auto slot = inner.removeFromLeft (w);
            if (auto it = widgets.find (id); it != widgets.end())
            {
                auto& wd = *it->second;
                wd.label.setBounds (slot.removeFromTop (18));
                wd.comp->setBounds (slot.withSizeKeepingCentre (wd.w, wd.h).translated (0, -12));
            }
            else
                placeKnob (*byId[id], slot);
        }
        return extra;
    };

    // ---- Setup panel ----
    {
        Rectangle<int> area (16, 72, getWidth() - 32, 84);
        sections.push_back ({ "", area });
        auto r = area.reduced (14, 0);

        auto top = r.removeFromTop (40).withTrimmedTop (10);
        micLabel.setBounds (top.removeFromLeft (52));
        for (auto& b : micButtons)
            b.setBounds (top.removeFromLeft (108).reduced (3, 0));
        corrSlider.setBounds (top.removeFromRight (170));
        corrLabel.setBounds (top.removeFromRight (90));

        auto bottom = r.removeFromTop (34).withTrimmedTop (4);
        voiceLabel.setBounds (bottom.removeFromLeft (52));
        for (auto& b : voiceButtons)
            b.setBounds (bottom.removeFromLeft (92).reduced (3, 0));
        bottom.removeFromLeft (16);
        styleLabel.setBounds (bottom.removeFromLeft (52));
        for (auto& b : styleButtons)
            b.setBounds (bottom.removeFromLeft (92).reduced (3, 0));
        bottom.removeFromLeft (8);
        undoButton.setBounds (bottom.removeFromLeft (70).reduced (3, 0));
        setupInfo.setBounds (bottom.withTrimmedLeft (10));
    }

    const int fullW = getWidth() - 32;
    const int leftW = 540, rightX = 16 + leftW + 12, rightW = fullW - leftW - 12;
    const int rowH = 172, row1 = 168, row2 = row1 + rowH + 12, row3 = row2 + rowH + 12, row4 = row3 + rowH + 12;
    const int meterW = 50, meterH = slotH;

    // Row 1: input / HPF, gate
    layoutRow ({ 16, row1, 300, rowH }, "INPUT & HIGH-PASS", { "input", "hpf", "hpfslope" }, 0);
    auto gm = layoutRow ({ 328, row1, fullW - 312, rowH }, "GATE",
                         { "gateon", "gatethr", "gaterange", "gatehold", "gaterel" }, meterW);
    gateMeter.setBounds (gm.withHeight (meterH));

    // Row 2: comp 1, de-esser
    auto c1m = layoutRow ({ 16, row2, leftW, rowH }, CharPointer_UTF8 ("COMP 1 \xc2\xb7 PEAK"),
                          { "c1thr", "c1ratio", "c1att", "c1rel", "c1gain", "c1mix" }, meterW);
    comp1Meter.setBounds (c1m.withHeight (meterH));
    auto dsm = layoutRow ({ rightX, row2, rightW, rowH }, "DE-ESSER",
                          { "dsfreq", "dsthr", "dsrange", "dsmode", "dslisten" }, meterW);
    deEssMeter.setBounds (dsm.withHeight (meterH));

    // Row 3: EQ
    layoutRow ({ 16, row3, fullW, rowH }, "EQ",
               { "body", "bodyfreq", "lmid", "lmidfreq", "lmidq", "mid", "midfreq", "midq",
                 "pres", "presfreq", "presq", "air", "airfreq" }, 0);

    // Row 4: comp 2, output
    auto c2m = layoutRow ({ 16, row4, leftW, rowH }, CharPointer_UTF8 ("COMP 2 \xc2\xb7 LEVEL"),
                          { "c2thr", "c2ratio", "c2att", "c2rel", "c2gain", "c2mix" }, meterW);
    comp2Meter.setBounds (c2m.withHeight (meterH));
    auto note = layoutRow ({ rightX, row4, rightW, rowH }, "OUTPUT", { "output" }, rightW - 24 - 96);
    laterNote.setBounds (note.withTrimmedTop (24).withTrimmedRight (8));
}
