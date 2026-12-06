#include "PluginEditor.h"

using namespace juce;

const Colour PedalLook::bg         { 0xff121416 };
const Colour PedalLook::chassis    { 0xff2b3036 };
const Colour PedalLook::edge       { 0xff444c54 };
const Colour PedalLook::accent     { 0xff7cc4ff };
const Colour PedalLook::cream      { 0xffeef2f5 };
const Colour PedalLook::dim        { 0xff9aa5ae };
const Colour PedalLook::screen     { 0xff0a1a12 };
const Colour PedalLook::screenText { 0xff7dffb0 };

namespace
{
const char* machineInfo (int m)
{
    static const char* info[tmd::kNumMachines] = {
        "Clean studio delay. Smear diffuses the repeats; Low Cut thins them.",
        "Two delays: A on the left, B on the right. B Time is a ratio of A; Routing = series or parallel.",
        "Rhythmic multi-tap patterns on a beat of Time. Spread pans the taps.",
        "Backwards repeats. Smooth softens each reversed slice; Spread widens.",
        "Pitch-shifted repeats that climb (or fall) with each regeneration.",
        "Repeats duck out of the way while you play and bloom when you stop.",
        "Auto volume swells on every note, feeding the delay. Dry Swell swells your dry signal too.",
        "Tremolo on the repeats only.",
        "A resonant filter swept by an LFO on the repeats. Center sets where it sweeps.",
        "Sample-rate and bit crush through a radio-style band limit, with optional vinyl noise.",
        "Tape echo: Age darkens, Bias saturates, wow and flutter wobble the pitch.",
        "Bucket-brigade analog: dark, soft repeats; Loss degrades each pass. Range single/double." };
    return info[jlimit (0, tmd::kNumMachines - 1, m)];
}
} // namespace

//==============================================================================
PedalLook::PedalLook()
{
    setColour (Slider::textBoxTextColourId, cream);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Label::textColourId, dim);
    setColour (ComboBox::backgroundColourId, bg);
    setColour (ComboBox::outlineColourId, edge);
    setColour (ComboBox::textColourId, cream);
    setColour (ComboBox::arrowColourId, accent);
    setColour (PopupMenu::backgroundColourId, chassis);
    setColour (PopupMenu::textColourId, cream);
    setColour (PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.35f));
    setColour (PopupMenu::highlightedTextColourId, cream);
    setColour (TextButton::textColourOffId, dim);
    setColour (TextButton::textColourOnId, bg);
}

void PedalLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                  float startAngle, float endAngle, Slider& slider)
{
    const auto b = Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    // scale ticks
    g.setColour (edge.brighter (0.3f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
        const Point<float> p1 (c.x + std::sin (a) * (radius - 1.0f), c.y - std::cos (a) * (radius - 1.0f));
        const Point<float> p2 (c.x + std::sin (a) * (radius - 5.0f), c.y - std::cos (a) * (radius - 5.0f));
        g.drawLine ({ p1, p2 }, 1.2f);
    }
    // knob cap
    const float kr = radius * 0.74f;
    g.setGradientFill (ColourGradient (Colour (0xff5a636c), c.x, c.y - kr, Colour (0xff1c2024), c.x, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.2f);
    Path pointer;
    pointer.addRoundedRectangle (-1.6f, -kr + 3.0f, 3.2f, kr * 0.6f, 1.6f);
    g.setColour (slider.isEnabled() ? accent : dim.withAlpha (0.5f));
    g.fillPath (pointer, AffineTransform::rotation (angle).translated (c.x, c.y));
}

void PedalLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool hi, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (b.getToggleState() ? accent : bg);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (hi || down ? accent : edge.brighter (0.2f));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

//==============================================================================
TwelveMachineEditor::TwelveMachineEditor (TwelveMachineProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);

    auto* mParam = proc.apvts.getParameter ("machine");
    for (int i = 0; i < tmd::kNumMachines; ++i)
    {
        auto& b = machineButtons[(size_t) i];
        b.setButtonText (String (tmd::machineName (i)).toUpperCase());
        b.onClick = [this, i] { if (machineAtt) machineAtt->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    machineAtt = std::make_unique<ParameterAttachment> (*mParam, [this] (float v) { updateForMachine (roundToInt (v)); });

    setupKnob (time, "time", "TIME");
    setupKnob (repeats, "repeats", "REPEATS");
    setupKnob (mix, "mix", "MIX");
    setupKnob (filter, "filter", "FILTER");
    setupKnob (grit, "grit", "GRIT");
    setupKnob (speed, "speed", "SPEED");
    setupKnob (depth, "depth", "DEPTH");
    setupKnob (p1, "p1", "PARAM 1");
    setupKnob (p2, "p2", "PARAM 2");

    // knob read-outs that depend on the machine
    p1.slider.textFromValueFunction = [this] (double v) { return machineValueText ("p1", v); };
    p2.slider.textFromValueFunction = [this] (double v) { return machineValueText ("p2", v); };
    speed.slider.textFromValueFunction = [this] (double v)
    {
        const double hz = shownMachine == tmd::Tape ? 0.2 + 2.8 * v : 0.1 * std::pow (80.0, v);
        return String (hz, 2) + " Hz";
    };

    syncButton.setClickingTogglesState (true);
    addAndMakeVisible (syncButton);
    syncAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "sync", syncButton);
    for (int i = 0; i < tmd::kNumDivisions; ++i) divisionBox.addItem (tmd::divisionName (i), i + 1);
    divisionBox.setJustificationType (Justification::centred);
    addAndMakeVisible (divisionBox);
    divAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "division", divisionBox);

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.onChange = [this] { const int idx = presetBox.getSelectedId() - 1; if (idx >= 0) proc.setCurrentProgram (idx); };
    addAndMakeVisible (presetBox);
    presetLabel.setText ("PRESET", dontSendNotification);
    presetLabel.setFont (FontOptions (11.0f, Font::bold));
    presetLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (presetLabel);

    setSize (920, 590);
    machineAtt->sendInitialUpdate();
    startTimerHz (20);
    timerCallback();
}

TwelveMachineEditor::~TwelveMachineEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void TwelveMachineEditor::setupKnob (Knob& k, const char* paramId, const String& text)
{
    k.slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 90, 18);
    k.slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    k.slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    addAndMakeVisible (k.slider);
    k.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, k.slider);
    if (auto* param = proc.apvts.getParameter (paramId))
        k.slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    k.label.setText (text, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (FontOptions (11.5f, Font::bold));
    k.label.setColour (Label::textColourId, PedalLook::cream);
    addAndMakeVisible (k.label);
}

void TwelveMachineEditor::placeKnob (Knob& k, Rectangle<int> slot)
{
    k.label.setBounds (slot.removeFromTop (20));
    k.slider.setBounds (slot.reduced (6, 0));
}

String TwelveMachineEditor::machineValueText (const char* which, double v) const
{
    using namespace tmd;
    const bool isP1 = String (which) == "p1";
    const int m = shownMachine;
    auto pct = [v] { return String (roundToInt (v * 100.0)) + "%"; };
    if (isP1)
    {
        switch (m)
        {
            case Dual:    return "B = " + String (roundToInt ((0.25 + 1.75 * v) * 100.0)) + "% A";
            case Pattern: return patternName (jlimit (0, kNumPatterns - 1, (int) (v * kNumPatterns)));
            case Ice:     { const int st = iceInterval (jlimit (0, kNumIntervals - 1, (int) (v * kNumIntervals)));
                            return (st > 0 ? "+" : "") + String (st) + " semis"; }
            case Swell:   return String (0.04 + 2.0 * v * v, 2) + " s";
            case Trem:    return String (0.5 * std::pow (24.0, v), 1) + " Hz";
            case Tape:    return v >= 0.5 ? "Fast" : "Normal";
            case Bucket:  return v >= 0.5 ? "Double" : "Single";
            default:      return pct();
        }
    }
    switch (m)
    {
        case Dual:   return v < 0.5 ? "Series" : "Parallel";
        case Duck:   return String (roundToInt ((0.05 + 1.2 * v) * 1000.0)) + " ms";
        case Filter: { static const char* w[] = { "Sine", "Triangle", "Square", "Ramp" }; return w[jlimit (0, 3, (int) (v * 4.0))]; }
        default:     return pct();
    }
}

void TwelveMachineEditor::updateForMachine (int m)
{
    shownMachine = jlimit (0, tmd::kNumMachines - 1, m);
    for (int i = 0; i < tmd::kNumMachines; ++i)
        machineButtons[(size_t) i].setToggleState (i == shownMachine, dontSendNotification);
    const auto lb = tmd::labelsFor (shownMachine);
    filter.label.setText (lb.filter, dontSendNotification);
    grit.label.setText (lb.grit, dontSendNotification);
    speed.label.setText (lb.speed, dontSendNotification);
    depth.label.setText (lb.depth, dontSendNotification);
    p1.label.setText (lb.p1, dontSendNotification);
    p2.label.setText (lb.p2, dontSendNotification);
    p1.slider.updateText();
    p2.slider.updateText();
    speed.slider.updateText();
    screenTitle = String (tmd::machineName (shownMachine)).toUpperCase();
    screenInfo = machineInfo (shownMachine);
    repaint();
}

void TwelveMachineEditor::timerCallback()
{
    const auto params = proc.buildParams();
    const bool synced = params.sync;
    divisionBox.setEnabled (synced);
    divisionBox.setAlpha (synced ? 1.0f : 0.4f);
    time.slider.setEnabled (! synced);

    const double ms = proc.dsp.effectiveMs (params);
    String t = ms >= 1000.0 ? String (ms / 1000.0, 2) + " s" : String (roundToInt (ms)) + " ms";
    if (synced) t = String (tmd::divisionName (params.division)) + "  =  " + t;
    t += "   @ " + String (proc.hostBpm.load(), 1) + " BPM" + (proc.hostHasTempo.load() ? "" : " (no host tempo)");
    if (t != screenTime) { screenTime = t; repaint (screenArea); }

    const int id = proc.getCurrentProgram() + 1;
    if (presetBox.getSelectedId() != id) presetBox.setSelectedId (id, dontSendNotification);
}

void TwelveMachineEditor::paint (Graphics& g)
{
    g.fillAll (PedalLook::bg);

    // pedal chassis
    auto body = getLocalBounds().reduced (10).toFloat();
    g.setGradientFill (ColourGradient (PedalLook::chassis.brighter (0.08f), 0, body.getY(), PedalLook::chassis.darker (0.25f), 0, body.getBottom(), false));
    g.fillRoundedRectangle (body, 14.0f);
    g.setColour (PedalLook::edge);
    g.drawRoundedRectangle (body.reduced (0.5f), 14.0f, 1.5f);

    auto header = getLocalBounds().reduced (30, 0).removeFromTop (64);
    g.setColour (PedalLook::cream);
    g.setFont (FontOptions (22.0f, Font::bold));
    g.drawText ("TWELVE MACHINE DELAY", header.removeFromTop (40).withTrimmedTop (14), Justification::centredLeft);
    g.setColour (PedalLook::dim);
    g.setFont (FontOptions (12.0f));
    g.drawText ("Twelve delay machines, one set of controls", header, Justification::topLeft);

    // screen
    auto s = screenArea.toFloat();
    g.setColour (PedalLook::screen);
    g.fillRoundedRectangle (s, 6.0f);
    g.setColour (PedalLook::edge.darker (0.3f));
    g.drawRoundedRectangle (s, 6.0f, 1.5f);
    auto sr = screenArea.reduced (14, 8);
    g.setColour (PedalLook::screenText);
    g.setFont (FontOptions (Font::getDefaultMonospacedFontName(), 20.0f, Font::bold));
    g.drawText (screenTitle, sr.removeFromTop (26), Justification::centredLeft);
    g.setFont (FontOptions (Font::getDefaultMonospacedFontName(), 15.0f, Font::plain));
    g.drawText (screenTime, screenArea.reduced (14, 8).removeFromTop (26), Justification::centredRight);
    g.setColour (PedalLook::screenText.withAlpha (0.75f));
    g.setFont (FontOptions (12.5f));
    g.drawFittedText (screenInfo, sr, Justification::centredLeft, 2);

    // divider between knob rows
    g.setColour (PedalLook::edge.withAlpha (0.6f));
    g.drawHorizontalLine (knobArea.getY() + 172, (float) knobArea.getX() + 10.0f, (float) knobArea.getRight() - 10.0f);
}

void TwelveMachineEditor::resized()
{
    presetBox.setBounds (getWidth() - 320, 24, 280, 26);
    presetLabel.setBounds (getWidth() - 390, 24, 66, 26);

    selectorArea = { 30, 78, getWidth() - 60, 80 };
    auto sel = selectorArea;
    const int bw = sel.getWidth() / 6;
    for (int row = 0; row < 2; ++row)
    {
        auto r = sel.removeFromTop (40);
        for (int c = 0; c < 6; ++c)
            machineButtons[(size_t) (row * 6 + c)].setBounds (r.removeFromLeft (bw).reduced (3, 3));
    }

    screenArea = { 30, 168, getWidth() - 60, 74 };

    knobArea = { 30, 252, getWidth() - 60, 320 };
    auto top = knobArea.withHeight (172);
    auto bottom = knobArea.withTrimmedTop (172);
    const int w = top.getWidth() / 5;

    // top row: TIME (+ sync), REPEATS, MIX, P1, P2
    auto timeSlot = top.removeFromLeft (w);
    placeKnob (time, timeSlot.removeFromTop (130));
    auto syncRow = timeSlot.withHeight (30).reduced (4, 0);
    syncButton.setBounds (syncRow.removeFromLeft (64));
    divisionBox.setBounds (syncRow.reduced (4, 0));
    placeKnob (repeats, top.removeFromLeft (w).withHeight (130));
    placeKnob (mix, top.removeFromLeft (w).withHeight (130));
    placeKnob (p1, top.removeFromLeft (w).withHeight (130));
    placeKnob (p2, top.withHeight (130));

    // bottom row: FILTER, GRIT, SPEED, DEPTH (centred)
    auto b = bottom.withSizeKeepingCentre (w * 4, bottom.getHeight()).withTrimmedTop (8);
    for (auto* k : { &filter, &grit, &speed, &depth })
        placeKnob (*k, b.removeFromLeft (w).withHeight (130));
}
