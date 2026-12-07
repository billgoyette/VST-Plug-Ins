#include "PluginEditor.h"

using namespace juce;

const Colour VocalLook::bg        { 0xff15181b };
const Colour VocalLook::panel     { 0xff1d2328 };
const Colour VocalLook::panelEdge { 0xff2f3a42 };
const Colour VocalLook::accent    { 0xff5fb8c9 };
const Colour VocalLook::cream     { 0xffe6eef0 };
const Colour VocalLook::dim       { 0xff8c9ba3 };
const Colour VocalLook::meterBg   { 0xff0f1214 };

namespace
{
// Design-size layout constants
constexpr int kMargin = 14, kGap = 8, kPad = 8;
constexpr int kSlotW = 56, kLabelH = 13, kKnobH = 44, kValueH = 15;
constexpr int kSlotH = kLabelH + kKnobH + kValueH;   // 72
constexpr int kTitleH = 22, kRowH = kTitleH + kSlotH + 6, kMeterW = 34;
} // namespace

//==============================================================================
VocalLook::VocalLook()
{
    setColour (Slider::textBoxTextColourId, cream);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId, accent.withAlpha (0.4f));
    setColour (Label::textColourId, dim);
    setColour (ComboBox::backgroundColourId, meterBg);
    setColour (ComboBox::outlineColourId, panelEdge.brighter (0.3f));
    setColour (ComboBox::textColourId, cream);
    setColour (ComboBox::arrowColourId, accent);
    setColour (PopupMenu::backgroundColourId, panel);
    setColour (PopupMenu::textColourId, cream);
    setColour (PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.35f));
    setColour (PopupMenu::highlightedTextColourId, cream);
    setColour (TextButton::textColourOffId, dim);
    setColour (TextButton::textColourOnId, bg);
    setColour (TooltipWindow::backgroundColourId, panel.brighter (0.1f));
    setColour (TooltipWindow::textColourId, cream);
    setColour (TooltipWindow::outlineColourId, panelEdge);
}

void VocalLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                  float startAngle, float endAngle, Slider& slider)
{
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (2.0f);
    const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float stroke = jlimit (2.0f, 3.5f, radius * 0.13f);
    const float arcR = radius - stroke * 0.5f;
    const float alpha = slider.isEnabled() ? 1.0f : 0.35f;

    Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (meterBg);
    g.strokePath (track, PathStrokeType (stroke, PathStrokeType::curved, PathStrokeType::rounded));

    // bipolar params (range straddles 0) draw from the centre
    const auto range = slider.getRange();
    const bool bipolar = range.getStart() < 0.0 && range.getEnd() > 0.0;
    const float from = bipolar ? startAngle + (float) slider.valueToProportionOfLength (0.0) * (endAngle - startAngle)
                               : startAngle;
    if (std::abs (angle - from) > 0.001f)
    {
        Path value;
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, jmin (from, angle), jmax (from, angle), true);
        g.setColour (accent.withAlpha (alpha));
        g.strokePath (value, PathStrokeType (stroke, PathStrokeType::curved, PathStrokeType::rounded));
    }

    const float bodyR = radius * 0.70f;
    g.setGradientFill (ColourGradient (Colour (0xff3a454d), centre.x, centre.y - bodyR,
                                       Colour (0xff1a1f23), centre.x, centre.y + bodyR, false));
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
    g.setColour (panelEdge.brighter (0.2f));
    g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

    Path pointer;
    const float pw = jmax (2.0f, bodyR * 0.16f);
    pointer.addRoundedRectangle (-pw * 0.5f, -bodyR + 2.5f, pw, bodyR * 0.55f, pw * 0.5f);
    g.setColour (cream.withAlpha (alpha));
    g.fillPath (pointer, AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

void VocalLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const float corner = jmin (5.0f, r.getHeight() * 0.3f);
    const bool on = b.getToggleState();
    g.setColour ((on ? accent : meterBg).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
    g.fillRoundedRectangle (r, corner);
    g.setColour (highlighted || down ? accent : panelEdge.brighter (0.3f));
    g.drawRoundedRectangle (r, corner, 1.0f);
}

Font VocalLook::getTextButtonFont (TextButton&, int h)  { return FontOptions (jmin (12.5f, (float) h * 0.58f), Font::bold); }
Font VocalLook::getComboBoxFont (ComboBox& c)           { return FontOptions (jmin (12.5f, (float) c.getHeight() * 0.6f)); }
Font VocalLook::getPopupMenuFont()                      { return FontOptions (13.5f); }

// Compact combo box: small arrow so short names ("24 dB", "Parallel") fit in a knob slot.
void VocalLook::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    const auto r = Rectangle<int> (0, 0, w, h).toFloat().reduced (0.5f);
    g.setColour (box.findColour (ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (box.hasKeyboardFocus (true) || box.isMouseOver (true) ? accent : box.findColour (ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);

    const float ax = (float) w - 8.0f, ay = (float) h * 0.5f;
    Path arrow;
    arrow.startNewSubPath (ax - 3.0f, ay - 1.5f);
    arrow.lineTo (ax, ay + 1.5f);
    arrow.lineTo (ax + 3.0f, ay - 1.5f);
    g.setColour (accent.withAlpha (box.isEnabled() ? 1.0f : 0.4f));
    g.strokePath (arrow, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded));
}

void VocalLook::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (2, 1, box.getWidth() - 14, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setMinimumHorizontalScale (0.75f);
    label.setBorderSize (BorderSize<int> (0, 2, 0, 0));
}

Label* VocalLook::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (FontOptions (11.0f));
    return l;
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
    g.setFont (FontOptions (9.5f, Font::bold));
    g.drawFittedText (title, r.removeFromTop (kLabelH), Justification::centred, 1, 0.7f);

    auto readout = r.removeFromBottom (kValueH);
    g.setColour (VocalLook::cream);
    g.setFont (FontOptions (10.5f));
    g.drawText (shown > 0.05f ? "-" + String (shown, 1) : String ("0.0"), readout, Justification::centred);

    auto bar = r.withSizeKeepingCentre (10, r.getHeight() - 6).toFloat();
    g.setColour (VocalLook::meterBg);
    g.fillRoundedRectangle (bar, 2.5f);

    g.setColour (VocalLook::panelEdge.brighter (0.2f));
    const float step = scale > 12.0f ? 6.0f : 3.0f;
    for (float db = step; db < scale; db += step)
    {
        const float yy = bar.getY() + bar.getHeight() * db / scale;
        g.drawHorizontalLine ((int) yy, bar.getX() - 3.0f, bar.getX());
        g.drawHorizontalLine ((int) yy, bar.getRight(), bar.getRight() + 3.0f);
    }

    // reduction grows downward from the top
    g.setColour (VocalLook::accent);
    g.fillRoundedRectangle (bar.withHeight (bar.getHeight() * shown / scale), 2.5f);

    if (peakHold > 0.05f)
    {
        const float yy = bar.getY() + bar.getHeight() * peakHold / scale;
        g.setColour (VocalLook::cream);
        g.fillRect (bar.getX(), yy - 1.0f, bar.getWidth(), 2.0f);
    }
}

//==============================================================================
void StatusView::set (const String& t, float p, bool l)
{
    if (t == text && std::abs (p - progress) < 0.002f && l == listening) return;
    text = t; progress = p; listening = l;
    repaint();
}

void StatusView::paint (Graphics& g)
{
    auto r = getLocalBounds();
    if (listening)
    {
        auto bar = r.removeFromBottom (4).toFloat();
        g.setColour (VocalLook::meterBg);
        g.fillRoundedRectangle (bar, 2.0f);
        g.setColour (VocalLook::accent);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * jlimit (0.0f, 1.0f, progress)), 2.0f);
        r.removeFromBottom (1);
    }
    g.setColour (listening ? VocalLook::cream : VocalLook::dim);
    g.setFont (FontOptions (11.0f));
    g.drawFittedText (text, r, Justification::centredLeft, 2, 0.9f);
}

//==============================================================================
VocalStripEditor::VocalStripEditor (VocalStripProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      gateMeter ("GATE", p.dsp.gateGrDb, 24.0f), comp1Meter ("COMP 1", p.dsp.comp1GrDb, 12.0f),
      deEssMeter ("DE-ESS", p.dsp.deEssGrDb, 12.0f), comp2Meter ("COMP 2", p.dsp.comp2GrDb, 12.0f),
      duckMeter ("DUCK", p.dsp.duckGrDb, 18.0f)
{
    setLookAndFeel (&look);
    addAndMakeVisible (canvas);

    const String parallelTip ("Parallel compression: 100% = fully compressed, lower blends in the uncompressed vocal.");

    // ---- Input, gate, compressors, EQ, de-esser -------------------------------
    addKnob ("input", "INPUT", "Set so the vocal peaks around -10 to -6 dBFS.");
    addKnob ("hpf", "HPF");
    addChoice ("hpfslope", "SLOPE", { "12 dB", "24 dB" }, 54, "High-pass slope, dB per octave.");
    addPower ("gateon", "Switch the gate on or off.");
    addKnob ("gatethr", "THRESH");
    addKnob ("gaterange", "RANGE", "How far the gate turns down the gaps (not a full mute by default).");
    addKnob ("gatehold", "HOLD");
    addKnob ("gaterel", "RELEASE");
    for (auto* c : { "c1", "c2" })
    {
        const String pre (c);
        addKnob (pre + "thr", "THRESH");
        addKnob (pre + "ratio", "RATIO");
        addKnob (pre + "att", "ATTACK");
        addKnob (pre + "rel", "RELEASE");
        addKnob (pre + "gain", "GAIN");
        addKnob (pre + "mix", "MIX", parallelTip);
    }
    addKnob ("body", "BODY", "Low shelf.");
    addKnob ("bodyfreq", "FREQ");
    addKnob ("lmid", "LOW-MID", "Usually a small cut for mud / boxiness.");
    addKnob ("lmidfreq", "FREQ");
    addKnob ("lmidq", "Q");
    addKnob ("mid", "MID", "Nasal / honky area.");
    addKnob ("midfreq", "FREQ");
    addKnob ("midq", "Q");
    addKnob ("pres", "PRESENCE", "Intelligibility and forwardness.");
    addKnob ("presfreq", "FREQ");
    addKnob ("presq", "Q");
    addKnob ("air", "AIR", "High shelf.");
    addKnob ("airfreq", "FREQ");
    addKnob ("dsfreq", "FREQ");
    addKnob ("dsthr", "THRESH", "Sibilance above this level is turned down. Use LISTEN to hear what the de-esser reacts to.");
    addKnob ("dsrange", "RANGE");
    addChoice ("dsmode", "MODE", { "Split", "Wide" }, 54, "Split turns down only the band above Freq. Wide turns down the whole vocal.");
    addToggle ("dslisten", "LISTEN", "Hear only the band the de-esser is listening to (effects are muted). Turn off when done!");

    // ---- Exciter, doubler, output ------------------------------------------------
    addPower ("excon", "Switch the exciter on or off.");
    addKnob ("excfreq", "TUNE", "New harmonics are added above this frequency.");
    addKnob ("excamt", "AMOUNT", "How much sparkle. A little goes a long way on vocals.");
    addPower ("dblon", "Switch the doubler on or off. Turns the mono vocal into a stereo double.");
    addKnob ("dbltime", "TIME", "How far the doubles lag the lead. Shorter is tighter.");
    addKnob ("dbldetune", "DETUNE", "Peak pitch drift of the doubles, in cents.");
    addKnob ("dblwidth", "WIDTH", "0% = doubles in the centre, 100% = hard left and right.");
    addKnob ("dblmix", "LEVEL", "Level of the doubles under the lead.");
    addKnob ("output", "OUTPUT");
    addToggle ("monocheck", "MONO", "Fold the output to mono to check the doubler and effects. Turn off when done!");

    // ---- Delay, slapback, reverb, routing ------------------------------------------
    {
        StringArray notes;
        for (int i = 0; i < vsdsp::kNumDelayNotes; ++i) notes.add (vsdsp::delayNoteName (i));
        addPower ("dlyon", "Switch the delay on or off.");
        addChoice ("dlynote", "SYNC", notes, 54, "Note value at the host tempo, or Free to use the Time knob.");
    }
    addKnob ("dlytime", "TIME", "Delay time when Sync is Free.");
    addKnob ("dlyfb", "FEEDBK", "How many repeats.");
    addToggle ("dlyping", "P-PONG", "Ping-pong: the repeats bounce left, right, left...");
    addKnob ("dlymod", "MOD", "Slow pitch wobble on the repeats (tape-like).");
    addKnob ("dlylocut", "LO CUT", "Thins every repeat so the echoes stay out of the way of the vocal.");
    addKnob ("dlyhicut", "HI CUT", "Darkens every repeat.");
    addKnob ("dlylevel", "LEVEL");
    addPower ("slapon", "Switch the slapback on or off.");
    addKnob ("slaptime", "TIME", "80-140 ms is the classic slap.");
    addKnob ("slaplevel", "LEVEL");
    addPower ("revon", "Switch the reverb on or off.");
    addChoice ("revtype", "TYPE", { "Plate", "Room", "Hall" }, 54, "Reverb type.");
    addKnob ("revdecay", "DECAY");
    addKnob ("revpre", "PRE-DLY", "Gap before the reverb starts; keeps the words clear.");
    addKnob ("revtone", "TONE", "Damping: lower is darker.");
    addKnob ("revlevel", "LEVEL");
    addChoice ("fxroute", "ROUTING", { "Parallel", "Series" }, 54,
               "Parallel: delay, slap and reverb each hear the vocal. Series: the reverb hears the echoes too.");
    addKnob ("fxblend", "DLY>REV", "Series only: how much of what the reverb hears is the echoes (100% = only the echoes).");
    addKnob ("duck", "DUCK", "Turns the effects down while you sing so they bloom in the gaps.");

    delayInfo.setFont (FontOptions (10.5f));
    delayInfo.setColour (Label::textColourId, VocalLook::dim);
    delayInfo.setJustificationType (Justification::centredRight);
    canvas.addAndMakeVisible (delayInfo);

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
        canvas.addAndMakeVisible (b);
    }
    micAttachment = std::make_unique<ParameterAttachment> (*micParam, [this] (float v) { showMic (roundToInt (v)); });
    micAttachment->sendInitialUpdate();

    corrLabel.setText ("CORRECTION", dontSendNotification);
    corrLabel.setFont (FontOptions (10.5f, Font::bold));
    corrLabel.setJustificationType (Justification::centredRight);
    canvas.addAndMakeVisible (corrLabel);
    corrSlider.setSliderStyle (Slider::LinearHorizontal);
    corrSlider.setTextBoxStyle (Slider::TextBoxRight, false, 42, 18);
    corrSlider.setColour (Slider::trackColourId, VocalLook::accent);
    corrSlider.setColour (Slider::backgroundColourId, VocalLook::meterBg);
    corrSlider.setColour (Slider::thumbColourId, VocalLook::cream);
    corrSlider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    corrSlider.setColour (Slider::textBoxTextColourId, VocalLook::cream);
    corrSlider.setTooltip ("How much of the mic correction curve is applied.");
    canvas.addAndMakeVisible (corrSlider);
    corrAttachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "miccorr", corrSlider);
    corrSlider.setDoubleClickReturnValue (true, 1.0);

    const char* voiceNames[] = { "MALE", "FEMALE" };
    for (int i = 0; i < 2; ++i)
    {
        auto& b = voiceButtons[(size_t) i];
        b.setButtonText (voiceNames[i]);
        b.setTooltip ("Load the starting HPF, EQ, de-esser and compressor settings for this voice.");
        b.onClick = [this, i] { proc.applySetup (i, proc.getStyle()); refreshSetupButtons(); };
        canvas.addAndMakeVisible (b);
    }
    const char* styleNames[] = { "ROCK", "COUNTRY", "FOLK" };
    for (int i = 0; i < 3; ++i)
    {
        auto& b = styleButtons[(size_t) i];
        b.setButtonText (styleNames[i]);
        b.setTooltip ("Load the starting EQ, de-esser and compressor settings for this style (effects are not changed).");
        b.onClick = [this, i] { proc.applySetup (proc.getVoice(), i); refreshSetupButtons(); };
        canvas.addAndMakeVisible (b);
    }
    learnButton.setTooltip ("Press LEARN, then play about 15 seconds of the vocal (gaps between phrases help). "
                            "Learn starts from the Voice / Style setup and sets Input, HPF, gate, EQ moves, "
                            "de-esser and both compressor thresholds to suit the take. The effects are not changed. "
                            "If no Voice is chosen, Learn picks it from the pitch. Press again to stop.");
    learnButton.onClick = [this]
    {
        if (proc.getLearnStatus() == VocalStripProcessor::LearnStatus::Listening) proc.cancelLearn();
        else proc.startLearn();
        refreshSetupButtons();
    };
    canvas.addAndMakeVisible (learnButton);

    undoButton.setTooltip ("Put every setting back to how it was before the last Voice / Style click or Learn.");
    undoButton.onClick = [this] { proc.undo(); refreshSetupButtons(); };
    canvas.addAndMakeVisible (undoButton);

    whyButton.setTooltip ("Show what Learn measured and why it chose each setting.");
    whyButton.onClick = [this] { showLearnReport(); };
    canvas.addAndMakeVisible (whyButton);

    canvas.addAndMakeVisible (status);

    // ---- Presets -------------------------------------------------------------------
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.setTooltip ("Factory presets: Voice x Style, with matching slapback / delay / reverb.");
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0) { proc.setCurrentProgram (idx); refreshSetupButtons(); }
    };
    canvas.addAndMakeVisible (presetBox);
    presetLabel.setText ("PRESET", dontSendNotification);
    presetLabel.setFont (FontOptions (10.5f, Font::bold));
    presetLabel.setJustificationType (Justification::centredRight);
    canvas.addAndMakeVisible (presetLabel);

    for (auto* m : { &gateMeter, &comp1Meter, &deEssMeter, &comp2Meter, &duckMeter })
        canvas.addAndMakeVisible (*m);

    refreshSetupButtons();
    layout();

    // Resizable, keeping the proportions; the size is remembered in the session.
    const double scale = jlimit (0.6, 1.6, (double) proc.apvts.state.getProperty ("uiScale", 1.0));
    setResizable (true, true);
    setResizeLimits (roundToInt (kDesignW * 0.6), roundToInt (kDesignH * 0.6),
                     roundToInt (kDesignW * 1.6), roundToInt (kDesignH * 1.6));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) kDesignW / (double) kDesignH);
    setSize (roundToInt (kDesignW * scale), roundToInt (kDesignH * scale));
    startTimerHz (30);
}

VocalStripEditor::~VocalStripEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void VocalStripEditor::styleSectionLabel (Label& l, const String& text)
{
    l.setText (text, dontSendNotification);
    l.setFont (FontOptions (11.0f, Font::bold));
    l.setColour (Label::textColourId, VocalLook::accent);
    canvas.addAndMakeVisible (l);
}

VocalStripEditor::Knob& VocalStripEditor::addKnob (const String& paramId, const String& text, const String& tip)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (Slider::TextBoxBelow, false, kSlotW + 8, kValueH);
    k->slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    k->slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    k->slider.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    k->slider.setColour (Slider::textBoxTextColourId, VocalLook::cream);
    if (tip.isNotEmpty()) k->slider.setTooltip (tip);
    canvas.addAndMakeVisible (k->slider);

    k->attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, k->slider);
    if (auto* param = proc.apvts.getParameter (paramId))
        k->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

    k->label.setText (text, dontSendNotification);
    k->label.setJustificationType (Justification::centred);
    k->label.setFont (FontOptions (9.5f, Font::bold));
    k->label.setMinimumHorizontalScale (0.7f);
    canvas.addAndMakeVisible (k->label);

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
    wd->label.setFont (FontOptions (9.5f, Font::bold));
    canvas.addAndMakeVisible (wd->label);
    wd->comp = &c; wd->w = w; wd->h = h;
    canvas.addAndMakeVisible (c);
    widgets[id] = std::move (wd);
}

TextButton& VocalStripEditor::addToggle (const String& paramId, const String& text, const String& tip)
{
    auto b = std::make_unique<TextButton> (text);
    b->setClickingTogglesState (true);
    b->setTooltip (tip);
    buttonAtts.push_back (std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, paramId, *b));
    addWidget (paramId, "", *b, 52, 22);
    buttons.push_back (std::move (b));
    return *buttons.back();
}

ComboBox& VocalStripEditor::addChoice (const String& paramId, const String& label, const StringArray& items,
                                       int w, const String& tip)
{
    auto c = std::make_unique<ComboBox>();
    c->addItemList (items, 1);
    c->setJustificationType (Justification::centred);
    c->setTooltip (tip);
    comboAtts.push_back (std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, paramId, *c));
    addWidget (paramId, label, *c, w, 22);
    combos.push_back (std::move (c));
    return *combos.back();
}

TextButton& VocalStripEditor::addPower (const String& paramId, const String& tip)
{
    auto b = std::make_unique<TextButton> ("ON");
    b->setClickingTogglesState (true);
    b->setTooltip (tip);
    buttonAtts.push_back (std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, paramId, *b));
    canvas.addAndMakeVisible (*b);
    powerById[paramId] = b.get();
    buttons.push_back (std::move (b));
    return *buttons.back();
}

void VocalStripEditor::showMic (int index)
{
    for (int i = 0; i < vsdsp::kNumMics; ++i)
        micButtons[(size_t) i].setToggleState (i == index, dontSendNotification);
    corrSlider.setEnabled (index != 0);
}

void VocalStripEditor::refreshSetupButtons()
{
    using LS = VocalStripProcessor::LearnStatus;
    const auto ls = proc.getLearnStatus();
    const bool listening = ls == LS::Listening, busy = listening || ls == LS::Analysing;

    const int v = proc.getVoice(), s = proc.getStyle();
    for (int i = 0; i < 2; ++i) { voiceButtons[(size_t) i].setToggleState (i == v, dontSendNotification); voiceButtons[(size_t) i].setEnabled (! busy); }
    for (int i = 0; i < 3; ++i) { styleButtons[(size_t) i].setToggleState (i == s, dontSendNotification); styleButtons[(size_t) i].setEnabled (! busy); }
    undoButton.setEnabled (proc.canUndo() && ! busy);
    learnButton.setButtonText (listening ? "STOP" : "LEARN");
    learnButton.setToggleState (busy, dontSendNotification);
    learnButton.setEnabled (ls != LS::Analysing);
    whyButton.setEnabled (proc.getLearnDetail().isNotEmpty() && ! busy);

    String text = proc.getLearnMessage();
    if (ls == LS::Idle && text.isEmpty())
        text = (v < 0 || s < 0)
            ? "Click a Voice and a Style for a starting setup, then LEARN to fit it to your take."
            : "Loaded " + String (vsdsp::voiceName ((vsdsp::Voice) v)) + " / " + vsdsp::styleName ((vsdsp::Style) s)
                  + ". Press LEARN and play the vocal to fit the setup to the take.";
    status.set (text, proc.getLearnProgress(), listening);
}

void VocalStripEditor::showLearnReport()
{
    auto report = proc.getLearnDetail().trimEnd();
    if (report.isEmpty()) return;

    auto box = std::make_unique<TextEditor>();
    box->setMultiLine (true, true);
    box->setReadOnly (true);
    box->setCaretVisible (false);
    box->setScrollbarsShown (true);
    box->setFont (FontOptions (13.0f));
    box->setColour (TextEditor::backgroundColourId, VocalLook::panel);
    box->setColour (TextEditor::textColourId, VocalLook::cream);
    box->setColour (TextEditor::outlineColourId, Colours::transparentBlack);
    box->setColour (TextEditor::focusedOutlineColourId, Colours::transparentBlack);
    box->setText ("What Learn heard, and what it set:\n\n" + report.replace ("\n", "\n\n"), false);
    box->setSize (720, 430);
    CallOutBox::launchAsynchronously (std::move (box), getLocalArea (&canvas, whyButton.getBounds()), this);
}

// Controls in a switched-off section stay usable but are drawn faded.
void VocalStripEditor::dimIds (std::initializer_list<const char*> ids, bool active)
{
    const float a = active ? 1.0f : 0.4f;
    for (auto* id : ids)
    {
        if (auto it = byId.find (id); it != byId.end())
        { it->second->slider.setAlpha (a); it->second->label.setAlpha (a); }
        else if (auto w = widgets.find (id); w != widgets.end())
        { w->second->comp->setAlpha (a); w->second->label.setAlpha (a); }
    }
}

void VocalStripEditor::timerCallback()
{
    for (auto* m : { &gateMeter, &comp1Meter, &deEssMeter, &comp2Meter, &duckMeter })
        m->tick();

    auto on = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load() > 0.5f; };
    dimIds ({ "gatethr", "gaterange", "gatehold", "gaterel" }, on ("gateon"));
    dimIds ({ "excfreq", "excamt" }, on ("excon"));
    dimIds ({ "dbltime", "dbldetune", "dblwidth", "dblmix" }, on ("dblon"));
    dimIds ({ "dlynote", "dlytime", "dlyfb", "dlyping", "dlymod", "dlylocut", "dlyhicut", "dlylevel" }, on ("dlyon"));
    dimIds ({ "slaptime", "slaplevel" }, on ("slapon"));
    dimIds ({ "revtype", "revdecay", "revpre", "revtone", "revlevel" }, on ("revon"));

    const int note = roundToInt (proc.apvts.getRawParameterValue ("dlynote")->load());
    byId["dlytime"]->slider.setEnabled (note == 0);
    byId["fxblend"]->slider.setEnabled (on ("fxroute"));

    const double bpm = proc.hostBpm.load();
    const double ms = vsdsp::delayTimeMs (note, bpm, proc.apvts.getRawParameterValue ("dlytime")->load());
    const String info = note == 0 ? String (roundToInt (ms)) + " ms"
                                  : String (bpm, 1) + " BPM  " + String (roundToInt (ms)) + " ms";
    if (delayInfo.getText() != info) delayInfo.setText (info, dontSendNotification);

    refreshSetupButtons();

    const int id = proc.getCurrentProgram() + 1;
    if (presetBox.getSelectedId() != id)
        presetBox.setSelectedId (id, dontSendNotification);
}

//==============================================================================
void VocalStripEditor::paintCanvas (Graphics& g)
{
    g.fillAll (VocalLook::bg);

    g.setColour (VocalLook::cream);
    g.setFont (FontOptions (19.0f, Font::bold));
    g.drawText ("VOCAL STRIP", kMargin + 2, 6, 200, 24, Justification::centredLeft);
    g.setColour (VocalLook::dim);
    g.setFont (FontOptions (11.0f));
    g.drawText (CharPointer_UTF8 ("HPF \xe2\x86\x92 Gate \xe2\x86\x92 Comp 1 \xe2\x86\x92 EQ \xe2\x86\x92 De-ess \xe2\x86\x92 Comp 2"
                                  " \xe2\x86\x92 Exciter \xe2\x86\x92 Doubler  +  Delay / Slap / Reverb"),
                kMargin + 2, 28, 600, 14, Justification::centredLeft);

    g.setColour (VocalLook::accent);
    g.fillRect (kMargin, 47, kDesignW - 2 * kMargin, 1);

    for (auto& s : sections)
    {
        auto r = s.area.toFloat();
        g.setColour (VocalLook::panel);
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (VocalLook::panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);

        g.setColour (VocalLook::accent);
        g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText (s.title, s.area.withHeight (kTitleH).withTrimmedLeft (10), Justification::centredLeft);
    }
}

void VocalStripEditor::placeSlot (const String& id, Rectangle<int> slot)
{
    if (auto it = widgets.find (id); it != widgets.end())
    {
        auto& wd = *it->second;
        wd.label.setBounds (slot.removeFromTop (kLabelH));
        const auto knobArea = slot.removeFromTop (kKnobH);
        wd.comp->setBounds (knobArea.withSizeKeepingCentre (jmin (wd.w, slot.getWidth() - 2), wd.h));
    }
    else if (auto k = byId.find (id); k != byId.end())
    {
        k->second->label.setBounds (slot.removeFromTop (kLabelH));
        k->second->slider.setBounds (slot.expanded (4, 0));
    }
    else
        jassertfalse;
}

// Lays out one row of sections. Every slot is kSlotW wide; the spare width of
// the row is shared between the sections (in proportion to their size) so each
// row fills the editor, with the controls centred in their section.
void VocalStripEditor::layoutRow (int y, const std::vector<Spec>& specs)
{
    const int avail = kDesignW - 2 * kMargin - kGap * ((int) specs.size() - 1);
    std::vector<int> natural;
    int total = 0;
    for (auto& s : specs)
    {
        const int w = 2 * kPad + kSlotW * (int) s.ids.size() + (s.meter ? kMeterW : 0);
        natural.push_back (w);
        total += w;
    }
    jassert (total <= avail);
    const int spare = jmax (0, avail - total);

    int x = kMargin, given = 0;
    for (size_t i = 0; i < specs.size(); ++i)
    {
        const auto& s = specs[i];
        int extra = (int) ((double) spare * natural[i] / jmax (1, total));
        if (i + 1 == specs.size()) extra = spare - given;   // last one takes the rounding
        given += extra;
        const Rectangle<int> area (x, y, natural[i] + extra, kRowH);
        x += area.getWidth() + kGap;
        sections.push_back ({ s.title, area });

        if (s.power != nullptr)
            s.power->setBounds (area.getRight() - 8 - 38, area.getY() + 4, 38, 15);
        if (s.title == "DELAY")
            delayInfo.setBounds (area.getRight() - 8 - 38 - 140, area.getY() + 3, 134, 17);

        auto inner = area.withTrimmedTop (kTitleH).withHeight (kSlotH).reduced (kPad, 0);
        inner = inner.withSizeKeepingCentre (kSlotW * (int) s.ids.size() + (s.meter ? kMeterW : 0), kSlotH);
        for (auto& id : s.ids)
            placeSlot (id, inner.removeFromLeft (kSlotW));
        if (s.meter != nullptr)
            s.meter->setBounds (inner.removeFromLeft (kMeterW));
    }
}

void VocalStripEditor::layout()
{
    sections.clear();
    canvas.setBounds (0, 0, kDesignW, kDesignH);

    presetBox.setBounds (kDesignW - kMargin - 220, 12, 220, 24);
    presetLabel.setBounds (presetBox.getX() - 70, 12, 64, 24);

    // ---- Setup panel ----
    {
        const Rectangle<int> area (kMargin, 56, kDesignW - 2 * kMargin, 64);
        sections.push_back ({ "", area });
        auto r = area.reduced (10, 0);

        auto top = r.removeFromTop (34).withTrimmedTop (8).withTrimmedBottom (2);
        micLabel.setBounds (top.removeFromLeft (46));
        for (auto& b : micButtons)
            b.setBounds (top.removeFromLeft (96).reduced (2, 0));
        corrSlider.setBounds (top.removeFromRight (180));
        corrLabel.setBounds (top.removeFromRight (90));

        auto bottom = r.removeFromTop (26).withTrimmedBottom (2);
        voiceLabel.setBounds (bottom.removeFromLeft (46));
        for (auto& b : voiceButtons)
            b.setBounds (bottom.removeFromLeft (80).reduced (2, 0));
        bottom.removeFromLeft (14);
        styleLabel.setBounds (bottom.removeFromLeft (48));
        for (auto& b : styleButtons)
            b.setBounds (bottom.removeFromLeft (84).reduced (2, 0));
        bottom.removeFromLeft (12);
        learnButton.setBounds (bottom.removeFromLeft (76).reduced (2, 0));
        undoButton.setBounds (bottom.removeFromLeft (64).reduced (2, 0));
        whyButton.setBounds (bottom.removeFromRight (56).reduced (2, 0));
        status.setBounds (bottom.withTrimmedLeft (8).withTrimmedRight (6).expanded (0, 2));
    }

    const int row1 = 128, row2 = row1 + kRowH + kGap, row3 = row2 + kRowH + kGap, row4 = row3 + kRowH + kGap;
    jassert (row4 + kRowH + 12 == kDesignH);

    layoutRow (row1, {
        { "INPUT & HIGH-PASS", { "input", "hpf", "hpfslope" } },
        { "GATE", { "gatethr", "gaterange", "gatehold", "gaterel" }, &gateMeter, powerById["gateon"] },
        { CharPointer_UTF8 ("COMP 1 \xc2\xb7 PEAK"), { "c1thr", "c1ratio", "c1att", "c1rel", "c1gain", "c1mix" }, &comp1Meter } });

    layoutRow (row2, {
        { "EQ", { "body", "bodyfreq", "lmid", "lmidfreq", "lmidq", "mid", "midfreq", "midq",
                  "pres", "presfreq", "presq", "air", "airfreq" } },
        { "DE-ESSER", { "dsfreq", "dsthr", "dsrange", "dsmode", "dslisten" }, &deEssMeter } });

    layoutRow (row3, {
        { CharPointer_UTF8 ("COMP 2 \xc2\xb7 LEVEL"), { "c2thr", "c2ratio", "c2att", "c2rel", "c2gain", "c2mix" }, &comp2Meter },
        { "EXCITER", { "excfreq", "excamt" }, nullptr, powerById["excon"] },
        { "DOUBLER", { "dbltime", "dbldetune", "dblwidth", "dblmix" }, nullptr, powerById["dblon"] },
        { "OUTPUT", { "output", "monocheck" } } });

    layoutRow (row4, {
        { "DELAY", { "dlynote", "dlytime", "dlyfb", "dlyping", "dlymod", "dlylocut", "dlyhicut", "dlylevel" },
          nullptr, powerById["dlyon"] },
        { "SLAPBACK", { "slaptime", "slaplevel" }, nullptr, powerById["slapon"] },
        { "REVERB", { "revtype", "revdecay", "revpre", "revtone", "revlevel" }, nullptr, powerById["revon"] },
        { "FX ROUTING", { "fxroute", "fxblend", "duck" }, &duckMeter } });
}

void VocalStripEditor::resized()
{
    const float scale = (float) getWidth() / (float) kDesignW;
    canvas.setTransform (AffineTransform::scale (scale));
    proc.apvts.state.setProperty ("uiScale", scale, nullptr);
}
