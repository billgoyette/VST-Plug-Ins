#include "PluginEditor.h"

using namespace juce;

const Colour FourLook::bg        { 0xff141719 };
const Colour FourLook::panel     { 0xff1e2326 };
const Colour FourLook::panelEdge { 0xff31393e };
const Colour FourLook::accentL   { 0xff6fd3c4 };  // left path
const Colour FourLook::accentR   { 0xffffa96b };  // right path
const Colour FourLook::cream     { 0xffe8eef0 };
const Colour FourLook::dim       { 0xff8c999f };
const Colour FourLook::well      { 0xff0e1113 };

//==============================================================================
FourLook::FourLook()
{
    setColour (Slider::textBoxTextColourId, cream);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Label::textColourId, dim);
    setColour (ComboBox::backgroundColourId, well);
    setColour (ComboBox::outlineColourId, panelEdge);
    setColour (ComboBox::textColourId, cream);
    setColour (ComboBox::arrowColourId, dim);
    setColour (PopupMenu::backgroundColourId, panel);
    setColour (PopupMenu::textColourId, cream);
    setColour (PopupMenu::highlightedBackgroundColourId, accentL.withAlpha (0.35f));
    setColour (PopupMenu::highlightedTextColourId, cream);
    setColour (TextButton::textColourOffId, dim);
    setColour (TextButton::textColourOnId, bg);
}

void FourLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                 float startAngle, float endAngle, Slider& slider)
{
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float arcR = radius - 2.0f;
    const auto colour = slider.findColour (Slider::rotarySliderFillColourId);

    Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (well);
    g.strokePath (track, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));
    if (pos > 0.001f)
    {
        Path value;
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
        g.setColour (colour);
        g.strokePath (value, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    const float bodyR = radius * 0.72f;
    g.setGradientFill (ColourGradient (Colour (0xff3a4247), centre.x, centre.y - bodyR,
                                       Colour (0xff171b1d), centre.x, centre.y + bodyR, false));
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
    g.setColour (panelEdge.brighter (0.2f));
    g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);
    Path pointer;
    pointer.addRoundedRectangle (-1.5f, -bodyR + 3.0f, 3.0f, bodyR * 0.55f, 1.5f);
    g.setColour (cream);
    g.fillPath (pointer, AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

void FourLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (b.getToggleState() ? cream : well);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (highlighted || down ? cream : panelEdge.brighter (0.3f));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

//==============================================================================
void PatternView::setData (std::vector<float> l, std::vector<float> r, double w, double b)
{
    envL = std::move (l); envR = std::move (r); winMs = w; bpm = b;
    repaint();
}

void PatternView::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (FourLook::well);
    g.fillRoundedRectangle (r, 6.0f);
    auto plot = r.reduced (10.0f, 8.0f).withTrimmedBottom (14.0f);
    const float mid = plot.getCentreY(), half = plot.getHeight() * 0.5f - 2.0f;

    const double beatMs = 60000.0 / bpm;
    const int nBeats = (int) (winMs / beatMs);
    g.setFont (FontOptions (10.0f));
    for (int k = 0; k <= nBeats; ++k)
    {
        const float x = plot.getX() + (float) (k * beatMs / winMs) * plot.getWidth();
        const bool bar = k % 4 == 0;
        g.setColour (FourLook::panelEdge.withAlpha (bar ? 1.0f : 0.55f));
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (FourLook::dim);
        g.drawText (bar ? "bar " + String (k / 4 + 1) : String (k % 4 + 1),
                    Rectangle<float> (x - 18.0f, plot.getBottom() + 1.0f, 36.0f, 12.0f), Justification::centred);
    }
    g.setColour (FourLook::panelEdge);
    g.drawHorizontalLine ((int) mid, plot.getX(), plot.getRight());

    float peak = 0.0f;
    for (float v : envL) peak = jmax (peak, v);
    for (float v : envR) peak = jmax (peak, v);
    auto drawEnv = [&] (const std::vector<float>& env, bool up, Colour c)
    {
        if (env.empty() || peak <= 1e-6f) return;
        g.setColour (c);
        const float colW = plot.getWidth() / (float) env.size();
        for (size_t i = 0; i < env.size(); ++i)
        {
            const float h = std::sqrt (env[i] / peak) * half;
            if (h < 0.6f) continue;
            g.fillRect (plot.getX() + (float) i * colW, up ? mid - h : mid, jmax (1.0f, colW), h);
        }
    };
    drawEnv (envL, true, FourLook::accentL);
    drawEnv (envR, false, FourLook::accentR);

    g.setFont (FontOptions (10.0f, Font::bold));
    g.setColour (FourLook::accentL);
    g.drawText ("LEFT", Rectangle<float> (plot.getX() + 4.0f, plot.getY(), 40.0f, 14.0f), Justification::centredLeft);
    g.setColour (FourLook::accentR);
    g.drawText ("RIGHT", Rectangle<float> (plot.getX() + 4.0f, plot.getBottom() - 14.0f, 40.0f, 14.0f), Justification::centredLeft);
}

//==============================================================================
FourLineEditor::FourLineEditor (FourLineProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (pattern);

    setupBlock (blocks[0], 0, "DELAY 1", FourLook::accentL);
    setupBlock (blocks[1], 1, "DELAY 2", FourLook::accentL);
    setupBlock (blocks[2], 2, "DELAY 1", FourLook::accentR);
    setupBlock (blocks[3], 3, "DELAY 2", FourLook::accentR);

    setupKnob (cross, "cross", "CROSS FEED", FourLook::cream);
    setupKnob (modDepth, "moddepth", "DEPTH", FourLook::cream);
    setupKnob (modRate, "modrate", "RATE", FourLook::cream);
    setupKnob (mix, "mix", "MIX", FourLook::cream);

    const char* typeNames[] = { "ANALOG", "DIGITAL", "TAPE" };
    auto* typeParam = proc.apvts.getParameter ("type");
    for (int i = 0; i < 3; ++i)
    {
        auto& b = typeButtons[(size_t) i];
        b.setButtonText (typeNames[i]);
        b.onClick = [this, i] { if (typeAtt) typeAtt->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    typeAtt = std::make_unique<ParameterAttachment> (*typeParam, [this] (float v)
    {
        static const char* info[] = {
            "Bucket-brigade style: each repeat darker and softer, with a slight wobble.",
            "Clean, full-range repeats.",
            "Warm saturation, softer top, wow & flutter, a little low-end bump." };
        const int idx = jlimit (0, 2, roundToInt (v));
        for (int i = 0; i < 3; ++i) typeButtons[(size_t) i].setToggleState (i == idx, dontSendNotification);
        typeInfo.setText (info[idx], dontSendNotification);
    });
    typeAtt->sendInitialUpdate();
    typeInfo.setFont (FontOptions (11.5f));
    typeInfo.setJustificationType (Justification::centred);
    addAndMakeVisible (typeInfo);

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0) { proc.setCurrentProgram (idx); refreshPattern (true); }
    };
    addAndMakeVisible (presetBox);
    presetLabel.setText ("PRESET", dontSendNotification);
    presetLabel.setFont (FontOptions (11.0f, Font::bold));
    presetLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (presetLabel);
    tempoLabel.setFont (FontOptions (11.0f, Font::bold));
    tempoLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (tempoLabel);

    setSize (980, 712);
    startTimerHz (20);
    timerCallback();
}

FourLineEditor::~FourLineEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void FourLineEditor::setupKnob (Knob& k, const String& paramId, const String& text, Colour colour)
{
    k.slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 72, 18);
    k.slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    k.slider.setColour (Slider::rotarySliderFillColourId, colour);
    k.slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    k.slider.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    k.slider.setColour (Slider::textBoxTextColourId, FourLook::cream);
    addAndMakeVisible (k.slider);
    k.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, k.slider);
    if (auto* param = proc.apvts.getParameter (paramId))
        k.slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    k.label.setText (text, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (FontOptions (11.0f, Font::bold));
    addAndMakeVisible (k.label);
}

void FourLineEditor::setupBlock (DelayBlock& b, int index, const String& title, Colour colour)
{
    b.title.setText (title, dontSendNotification);
    b.title.setFont (FontOptions (12.0f, Font::bold));
    b.title.setColour (Label::textColourId, colour);
    b.title.setJustificationType (Justification::centred);
    addAndMakeVisible (b.title);

    for (int i = 0; i < fld::kNumDivisions; ++i) b.division.addItem (fld::divisionName (i), i + 1);
    b.division.setJustificationType (Justification::centred);
    b.division.setColour (ComboBox::arrowColourId, colour);
    addAndMakeVisible (b.division);
    b.divAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (
        proc.apvts, FourLineProcessor::pid (index, "div"), b.division);

    b.readout.setJustificationType (Justification::centred);
    b.readout.setFont (FontOptions (11.5f));
    b.readout.setColour (Label::textColourId, FourLook::dim);
    addAndMakeVisible (b.readout);

    setupKnob (b.fb, FourLineProcessor::pid (index, "fb"), "FEEDBACK", colour);
    setupKnob (b.level, FourLineProcessor::pid (index, "level"), "LEVEL", colour);
}

void FourLineEditor::placeKnob (Knob& k, Rectangle<int> slot)
{
    k.label.setBounds (slot.removeFromTop (18));
    k.slider.setBounds (slot.reduced (2, 0));
}

void FourLineEditor::layoutBlock (DelayBlock& b, Rectangle<int> r)
{
    b.area = r;
    auto left = r.removeFromLeft (112);
    b.title.setBounds (left.removeFromTop (22));
    left.removeFromTop (8);
    b.division.setBounds (left.removeFromTop (28).reduced (4, 0));
    left.removeFromTop (6);
    b.readout.setBounds (left.removeFromTop (18));
    placeKnob (b.fb, r.removeFromLeft (78).withHeight (112));
    placeKnob (b.level, r.removeFromLeft (78).withHeight (112));
}

void FourLineEditor::refreshPattern (bool force)
{
    double sig = proc.hostBpm.load();
    int k = 1;
    for (auto* param : proc.getParameters())
        sig += (double) param->getValue() * (double) (k++ * 7919 % 1013 + 1);
    if (! force && std::abs (sig - lastSignature) < 1e-9) return;
    lastSignature = sig;
    std::vector<float> l, r;
    const double win = proc.renderPattern (l, r, jmax (64, pattern.getWidth() - 20));
    pattern.setData (std::move (l), std::move (r), win, proc.hostBpm.load());
}

void FourLineEditor::timerCallback()
{
    tempoLabel.setText ((proc.hostHasTempo.load() ? "HOST " : "NO HOST TEMPO, USING ")
                            + String (proc.hostBpm.load(), 1) + " BPM", dontSendNotification);
    const double bpm = proc.hostBpm.load();
    for (int i = 0; i < fld::kDelays; ++i)
    {
        const int div = roundToInt (proc.apvts.getRawParameterValue (FourLineProcessor::pid (i, "div"))->load());
        const double ms = fld::divisionBeats (div) * 60000.0 / bpm;
        blocks[(size_t) i].readout.setText ("= " + (ms >= 1000.0 ? String (ms / 1000.0, 2) + " s" : String (roundToInt (ms)) + " ms"),
                                            dontSendNotification);
    }
    if (--countdown <= 0) { countdown = 4; refreshPattern (false); }
    const int id = proc.getCurrentProgram() + 1;
    if (presetBox.getSelectedId() != id) presetBox.setSelectedId (id, dontSendNotification);
}

void FourLineEditor::paint (Graphics& g)
{
    g.fillAll (FourLook::bg);
    auto header = getLocalBounds().removeFromTop (58).reduced (20, 0);
    g.setColour (FourLook::cream);
    g.setFont (FontOptions (22.0f, Font::bold));
    g.drawText ("FOUR LINE DELAY", header.removeFromTop (36).withTrimmedTop (10), Justification::centredLeft);
    g.setColour (FourLook::dim);
    g.setFont (FontOptions (12.0f));
    g.drawText ("Two series delay paths with cross-feed, tempo-synced", header, Justification::topLeft);
    g.setColour (FourLook::cream.withAlpha (0.6f));
    g.fillRect (20, 60, getWidth() - 40, 1);

    for (auto& s : sections)
    {
        auto r = s.area.toFloat();
        g.setColour (FourLook::panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (FourLook::panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        g.setColour (s.colour);
        g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (s.title, s.area.withHeight (28).withTrimmedLeft (14), Justification::centredLeft);
    }

    // arrows: input -> delay 1 -> delay 2 -> out, for each path
    auto arrow = [&g] (Point<float> a, Point<float> b, Colour c)
    {
        g.setColour (c);
        Path p;
        p.addArrow (Line<float> (a, b), 2.0f, 10.0f, 9.0f);
        g.fillPath (p);
    };
    for (int side = 0; side < 2; ++side)
    {
        const auto c = side == 0 ? FourLook::accentL : FourLook::accentR;
        const auto& d1 = blocks[(size_t) (side * 2)].area;
        const auto& d2 = blocks[(size_t) (side * 2 + 1)].area;
        const float y = (float) d1.getY() + 50.0f;
        arrow ({ (float) d1.getRight() + 8.0f, y }, { (float) d2.getX() - 8.0f, y }, c);
        arrow ({ (float) d2.getRight() + 6.0f, y }, { (float) d2.getRight() + 38.0f, y }, c);
        g.setFont (FontOptions (10.0f, Font::bold));
        g.drawText ("OUT " + String (side == 0 ? "L" : "R"),
                    Rectangle<float> ((float) d2.getRight() + 4.0f, y + 6.0f, 40.0f, 14.0f), Justification::centred);
    }

    // cross-feed diagram: each side's first echo bleeds into the other side's second delay
    if (! crossArea.isEmpty())
    {
        auto c = crossArea.toFloat().reduced (24.0f, 0.0f);
        const float top = c.getY() + 40.0f, bot = c.getBottom() - 30.0f;
        g.setFont (FontOptions (11.0f, Font::bold));
        g.setColour (FourLook::accentL);
        g.drawText ("L1", Rectangle<float> (c.getX(), top - 8.0f, 30.0f, 16.0f), Justification::centredLeft);
        g.drawText ("L2", Rectangle<float> (c.getRight() - 30.0f, top - 8.0f, 30.0f, 16.0f), Justification::centredRight);
        g.setColour (FourLook::accentR);
        g.drawText ("R1", Rectangle<float> (c.getX(), bot - 8.0f, 30.0f, 16.0f), Justification::centredLeft);
        g.drawText ("R2", Rectangle<float> (c.getRight() - 30.0f, bot - 8.0f, 30.0f, 16.0f), Justification::centredRight);
        const float x1 = c.getX() + 30.0f, x2 = c.getRight() - 32.0f;
        arrow ({ x1, top }, { x2, top }, FourLook::accentL.withAlpha (0.8f));
        arrow ({ x1, bot }, { x2, bot }, FourLook::accentR.withAlpha (0.8f));
        const float amt = 0.25f + 0.75f * (float) proc.apvts.getRawParameterValue ("cross")->load();
        arrow ({ x1, top + 4.0f }, { x2, bot - 4.0f }, FourLook::accentL.withAlpha (amt * 0.9f));
        arrow ({ x1, bot - 4.0f }, { x2, top + 4.0f }, FourLook::accentR.withAlpha (amt * 0.9f));
    }
}

void FourLineEditor::resized()
{
    sections.clear();
    presetBox.setBounds (getWidth() - 300, 12, 280, 26);
    presetLabel.setBounds (getWidth() - 370, 12, 66, 26);
    tempoLabel.setBounds (getWidth() - 300, 38, 280, 18);

    pattern.setBounds (16, 72, getWidth() - 32, 140);

    const int pathW = 690, pathH = 150;
    Rectangle<int> left (16, 224, pathW, pathH), right (16, 386, pathW, pathH);
    sections.push_back ({ "LEFT PATH", left, FourLook::accentL });
    sections.push_back ({ "RIGHT PATH", right, FourLook::accentR });
    auto blockArea = [] (Rectangle<int> path, int which)
    {
        auto in = path.reduced (14, 0).withTrimmedTop (30);
        return Rectangle<int> (in.getX() + 6 + which * 318, in.getY(), 268, 112);
    };
    layoutBlock (blocks[0], blockArea (left, 0));
    layoutBlock (blocks[1], blockArea (left, 1));
    layoutBlock (blocks[2], blockArea (right, 0));
    layoutBlock (blocks[3], blockArea (right, 1));

    Rectangle<int> crossPanel (718, 224, getWidth() - 734, 312);
    sections.push_back ({ "CROSS FEED", crossPanel, FourLook::cream });
    auto cp = crossPanel.withTrimmedTop (28);
    crossArea = cp.removeFromTop (110);
    placeKnob (cross, cp.withSizeKeepingCentre (110, 140));

    const int y3 = 548, h3 = 150;
    Rectangle<int> typeP (16, y3, 340, h3), modP (368, y3, 300, h3), outP (680, y3, getWidth() - 696, h3);
    sections.push_back ({ "TYPE", typeP, FourLook::cream });
    sections.push_back ({ "MODULATION", modP, FourLook::cream });
    sections.push_back ({ "OUTPUT", outP, FourLook::cream });

    auto t = typeP.reduced (16, 0).withTrimmedTop (44);
    auto row = t.removeFromTop (34);
    const int bw = row.getWidth() / 3;
    for (auto& b : typeButtons) b.setBounds (row.removeFromLeft (bw).reduced (4, 0));
    t.removeFromTop (10);
    typeInfo.setBounds (t.removeFromTop (40));

    auto m = modP.reduced (14, 0).withTrimmedTop (30).withSizeKeepingCentre (170, 112);
    placeKnob (modDepth, m.removeFromLeft (85));
    placeKnob (modRate, m);
    placeKnob (mix, outP.reduced (14, 0).withTrimmedTop (30).withSizeKeepingCentre (90, 112));
}
