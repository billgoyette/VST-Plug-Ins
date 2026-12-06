#include "PluginEditor.h"

using namespace juce;

const Colour DelayLook::bg        { 0xff15181b };
const Colour DelayLook::panel     { 0xff1f2428 };
const Colour DelayLook::panelEdge { 0xff323a41 };
const Colour DelayLook::accent    { 0xff5ec8d8 };
const Colour DelayLook::cream     { 0xffe6edf0 };
const Colour DelayLook::dim       { 0xff8d9aa3 };
const Colour DelayLook::well      { 0xff0f1214 };

//==============================================================================
DelayLook::DelayLook()
{
    setColour (Slider::textBoxTextColourId, cream);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Label::textColourId, dim);
    setColour (ComboBox::backgroundColourId, well);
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

void DelayLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                  float startAngle, float endAngle, Slider& slider)
{
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float arcR = radius - 2.0f;

    Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (well);
    g.strokePath (track, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));

    if (pos > 0.001f)
    {
        Path value;
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
        g.setColour (accent.withAlpha (slider.isEnabled() ? 1.0f : 0.4f));
        g.strokePath (value, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    const float bodyR = radius * 0.72f;
    g.setGradientFill (ColourGradient (Colour (0xff3a434b), centre.x, centre.y - bodyR,
                                       Colour (0xff181c20), centre.x, centre.y + bodyR, false));
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
    g.setColour (panelEdge.brighter (0.2f));
    g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

    Path pointer;
    pointer.addRoundedRectangle (-1.5f, -bodyR + 3.0f, 3.0f, bodyR * 0.55f, 1.5f);
    g.setColour (cream);
    g.fillPath (pointer, AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

void DelayLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (b.getToggleState() ? accent : well);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (highlighted || down ? accent : panelEdge.brighter (0.3f));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

//==============================================================================
void LoopView::set (float f, float c, float lg, bool lim, float a, float b)
{
    if (std::abs (f - fb) < 1e-4f && std::abs (c - cross) < 1e-4f && std::abs (lg - gain) < 1e-4f
        && lim == limited && std::abs (a - msA) < 0.5f && std::abs (b - msB) < 0.5f) return;
    fb = f; cross = c; gain = lg; limited = lim; msA = a; msB = b;
    repaint();
}

void LoopView::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const float bw = 58.0f, bh = 30.0f;
    const Rectangle<float> boxA (r.getX() + 6.0f, r.getY() + 14.0f, bw, bh);
    const Rectangle<float> boxB (r.getRight() - bw - 6.0f, r.getY() + 14.0f, bw, bh);

    auto drawBox = [&] (Rectangle<float> bx, const String& name, float ms)
    {
        g.setColour (DelayLook::well);
        g.fillRoundedRectangle (bx, 5.0f);
        g.setColour (DelayLook::accent);
        g.drawRoundedRectangle (bx, 5.0f, 1.2f);
        g.setColour (DelayLook::cream);
        g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (name, bx.withTrimmedBottom (13), Justification::centred);
        g.setColour (DelayLook::dim);
        g.setFont (FontOptions (10.0f));
        g.drawText (ms >= 1000.0f ? String (ms / 1000.0f, 2) + " s" : String (roundToInt (ms)) + " ms",
                    bx.withTrimmedTop (15), Justification::centred);
    };

    // cross arrows between the boxes, thickness = cross gain
    const float crossW = 1.0f + cross * 6.0f;
    const float x1 = boxA.getRight() + 6.0f, x2 = boxB.getX() - 6.0f;
    g.setColour (DelayLook::accent.withAlpha (0.25f + 0.75f * jmin (1.0f, cross / 0.6f)));
    Path top, bottom;
    top.startNewSubPath (x1, boxA.getY() + 6.0f);
    top.quadraticTo ((x1 + x2) * 0.5f, boxA.getY() - 10.0f, x2, boxB.getY() + 6.0f);
    bottom.startNewSubPath (x2, boxB.getBottom() - 6.0f);
    bottom.quadraticTo ((x1 + x2) * 0.5f, boxB.getBottom() + 10.0f, x1, boxA.getBottom() - 6.0f);
    PathStrokeType st (crossW);
    g.strokePath (top, st);
    g.strokePath (bottom, st);
    // arrow heads
    auto head = [&] (Point<float> tip, float dir)
    {
        Path p;
        p.addTriangle (tip.x, tip.y, tip.x - dir * 8.0f, tip.y - 4.5f, tip.x - dir * 8.0f, tip.y + 4.5f);
        g.fillPath (p);
    };
    head ({ x2, boxB.getY() + 6.0f }, 1.0f);
    head ({ x1, boxA.getBottom() - 6.0f }, -1.0f);

    // own-feedback loops under each box, thickness = feedback
    g.setColour (DelayLook::cream.withAlpha (0.25f + 0.75f * jmin (1.0f, fb / 0.6f)));
    for (auto bx : { boxA, boxB })
    {
        Path loop;
        loop.addCentredArc (bx.getCentreX(), bx.getBottom() + 2.0f, bw * 0.32f, 12.0f, 0.0f,
                            MathConstants<float>::pi * 0.55f, MathConstants<float>::pi * 1.45f, true);
        g.strokePath (loop, PathStrokeType (1.0f + fb * 6.0f));
    }

    drawBox (boxA, "A", msA);
    drawBox (boxB, "B", msB);

    // loop gain readout
    auto txt = r.removeFromBottom (18.0f);
    g.setFont (FontOptions (11.0f, Font::bold));
    g.setColour (limited ? Colour (0xffffb454) : DelayLook::dim);
    g.drawText ("LOOP GAIN " + String (gain, 2) + (limited ? "  (LIMITED)" : ""), txt, Justification::centred);
}

//==============================================================================
CrossDelayEditor::CrossDelayEditor (CrossDelayProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);

    panelA.time = &addKnob ("msa", "TIME");
    panelB.time = &addKnob ("msb", "TIME");
    setupDelayPanel (panelA, "a");
    setupDelayPanel (panelB, "b");

    addKnob ("feedback", "FEEDBACK");
    addKnob ("cross", "CROSS");
    addKnob ("moddepth", "DEPTH");
    addKnob ("modrate", "RATE");
    addKnob ("dirt", "DIRT");
    addKnob ("damping", "DAMPING");
    addKnob ("width", "WIDTH");
    addKnob ("mix", "MIX");

    addAndMakeVisible (loopView);

    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0) proc.setCurrentProgram (idx);
    };
    addAndMakeVisible (presetBox);
    presetLabel.setText ("PRESET", dontSendNotification);
    presetLabel.setFont (FontOptions (11.0f, Font::bold));
    presetLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (presetLabel);

    tempoLabel.setFont (FontOptions (11.0f, Font::bold));
    tempoLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (tempoLabel);

    setSize (976, 452);
    startTimerHz (30);
    timerCallback();
}

CrossDelayEditor::~CrossDelayEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

CrossDelayEditor::Knob& CrossDelayEditor::addKnob (const String& paramId, const String& text)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (Slider::TextBoxBelow, false, 74, 18);
    k->slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    k->slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    k->slider.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    k->slider.setColour (Slider::textBoxTextColourId, DelayLook::cream);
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

void CrossDelayEditor::setupDelayPanel (DelayPanel& dp, const String& suffix)
{
    dp.syncId = "sync" + suffix;
    dp.sync.setClickingTogglesState (true);
    dp.sync.setButtonText ("TEMPO SYNC");
    addAndMakeVisible (dp.sync);
    dp.syncAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, dp.syncId, dp.sync);

    for (int i = 0; i < xdelay::kNumDivisions; ++i)
        dp.division.addItem (xdelay::divisionName (i), i + 1);
    dp.division.setJustificationType (Justification::centred);
    addAndMakeVisible (dp.division);
    dp.divAttachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "div" + suffix, dp.division);

    dp.readout.setJustificationType (Justification::centred);
    dp.readout.setFont (FontOptions (12.0f));
    dp.readout.setColour (Label::textColourId, DelayLook::cream);
    addAndMakeVisible (dp.readout);
}

void CrossDelayEditor::placeKnob (Knob& k, Rectangle<int> slot)
{
    k.label.setBounds (slot.removeFromTop (18));
    k.slider.setBounds (slot.reduced (2, 0));
}

void CrossDelayEditor::layoutDelayPanel (DelayPanel& dp, Rectangle<int> inner)
{
    auto left = inner.removeFromLeft (inner.getWidth() / 2);
    dp.sync.setBounds (left.removeFromTop (30).reduced (4, 0));
    left.removeFromTop (10);
    dp.division.setBounds (left.removeFromTop (28).reduced (4, 0));
    left.removeFromTop (8);
    dp.readout.setBounds (left.removeFromTop (20));
    placeKnob (*dp.time, inner.withSizeKeepingCentre (84, 110));
}

void CrossDelayEditor::timerCallback()
{
    const float bpm = proc.hostBpm.load();
    tempoLabel.setText ((proc.hostHasTempo.load() ? "HOST " : "NO HOST TEMPO, USING ")
                            + String (bpm, 1) + " BPM", dontSendNotification);

    const float curA = proc.dsp.currentMsA.load(), curB = proc.dsp.currentMsB.load();
    for (auto* dp : { &panelA, &panelB })
    {
        const bool synced = proc.apvts.getRawParameterValue (dp->syncId)->load() > 0.5f;
        dp->division.setEnabled (synced);
        dp->division.setAlpha (synced ? 1.0f : 0.35f);
        dp->time->slider.setEnabled (! synced);
        dp->time->slider.setAlpha (synced ? 0.35f : 1.0f);
        dp->time->label.setAlpha (synced ? 0.35f : 1.0f);
        const float ms = dp == &panelA ? curA : curB;
        dp->readout.setText ("= " + (ms >= 1000.0f ? String (ms / 1000.0f, 2) + " s" : String (ms, 1) + " ms"),
                             dontSendNotification);
    }

    loopView.set (proc.apvts.getRawParameterValue ("feedback")->load(),
                  proc.apvts.getRawParameterValue ("cross")->load(),
                  proc.dsp.loopGain.load(), proc.dsp.loopLimited.load(), curA, curB);

    const int id = proc.getCurrentProgram() + 1;
    if (presetBox.getSelectedId() != id) presetBox.setSelectedId (id, dontSendNotification);
}

void CrossDelayEditor::paint (Graphics& g)
{
    g.fillAll (DelayLook::bg);

    auto header = getLocalBounds().removeFromTop (58).reduced (20, 0);
    g.setColour (DelayLook::cream);
    g.setFont (FontOptions (22.0f, Font::bold));
    g.drawText ("CROSS DELAY", header.removeFromTop (36).withTrimmedTop (10), Justification::centredLeft);
    g.setColour (DelayLook::dim);
    g.setFont (FontOptions (12.0f));
    g.drawText ("Tempo-synced dual delay with cross-feedback", header, Justification::topLeft);

    g.setColour (DelayLook::accent);
    g.fillRect (20, 60, getWidth() - 40, 1);

    for (auto& s : sections)
    {
        auto r = s.area.toFloat();
        g.setColour (DelayLook::panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (DelayLook::panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        g.setColour (DelayLook::accent);
        g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (s.title, s.area.withHeight (28).withTrimmedLeft (14), Justification::centredLeft);
    }
}

void CrossDelayEditor::resized()
{
    sections.clear();

    presetBox.setBounds (getWidth() - 300, 12, 280, 26);
    presetLabel.setBounds (getWidth() - 370, 12, 66, 26);
    tempoLabel.setBounds (getWidth() - 300, 38, 280, 18);

    const int row1Y = 76, row2Y = 262, rowH = 174, colW = 280, gap = 12, x0 = 16;
    auto inner = [] (Rectangle<int> a) { return a.reduced (14, 0).withTrimmedTop (34).withTrimmedBottom (12); };

    Rectangle<int> a (x0, row1Y, colW, rowH), b (x0 + colW + gap, row1Y, colW, rowH),
                   c (x0 + 2 * (colW + gap), row1Y, colW + 80, rowH);
    sections.push_back ({ "DELAY A", a });
    sections.push_back ({ "DELAY B", b });
    sections.push_back ({ "FEEDBACK", c });
    layoutDelayPanel (panelA, inner (a));
    layoutDelayPanel (panelB, inner (b));

    auto fbArea = inner (c);
    auto knobsArea = fbArea.removeFromLeft (150);
    placeKnob (*byId["feedback"], knobsArea.removeFromLeft (75));
    placeKnob (*byId["cross"], knobsArea);
    loopView.setBounds (fbArea.reduced (0, 4));

    auto pair = [&] (Rectangle<int> area, const char* title, const char* k1, const char* k2)
    {
        sections.push_back ({ title, area });
        auto in = inner (area).withSizeKeepingCentre (180, 120);
        placeKnob (*byId[k1], in.removeFromLeft (90));
        placeKnob (*byId[k2], in);
    };
    pair ({ x0, row2Y, colW, rowH }, "MODULATION", "moddepth", "modrate");
    pair ({ x0 + colW + gap, row2Y, colW, rowH }, "TONE", "dirt", "damping");
    pair ({ x0 + 2 * (colW + gap), row2Y, colW + 80, rowH }, "OUTPUT", "width", "mix");
}
