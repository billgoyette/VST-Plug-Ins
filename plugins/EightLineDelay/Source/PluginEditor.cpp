#include "PluginEditor.h"

using namespace juce;

const Colour LineLook::bg        { 0xff17151c };
const Colour LineLook::panel     { 0xff221f29 };
const Colour LineLook::panelEdge { 0xff38323f };
const Colour LineLook::accent    { 0xffb48cff };  // left / main
const Colour LineLook::accent2   { 0xffffb86b };  // right
const Colour LineLook::cream     { 0xffece6f2 };
const Colour LineLook::dim       { 0xff978fa3 };
const Colour LineLook::well      { 0xff110f15 };

//==============================================================================
LineLook::LineLook()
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

void LineLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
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

    const auto range = slider.getRange();
    const bool bipolar = range.getStart() < 0.0 && range.getEnd() > 0.0;
    const float from = bipolar ? startAngle + (float) slider.valueToProportionOfLength (0.0) * (endAngle - startAngle)
                               : startAngle;
    if (std::abs (angle - from) > 0.001f)
    {
        Path value;
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, jmin (from, angle), jmax (from, angle), true);
        g.setColour (accent.withAlpha (slider.isEnabled() ? 1.0f : 0.3f));
        g.strokePath (value, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    const float bodyR = radius * 0.72f;
    g.setGradientFill (ColourGradient (Colour (0xff403849), centre.x, centre.y - bodyR,
                                       Colour (0xff1a171f), centre.x, centre.y + bodyR, false));
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
    g.setColour (panelEdge.brighter (0.2f));
    g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

    Path pointer;
    pointer.addRoundedRectangle (-1.5f, -bodyR + 3.0f, 3.0f, bodyR * 0.55f, 1.5f);
    g.setColour (cream.withAlpha (slider.isEnabled() ? 1.0f : 0.35f));
    g.fillPath (pointer, AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

void LineLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (b.getToggleState() ? accent : well);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (highlighted || down ? accent : panelEdge.brighter (0.3f));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

//==============================================================================
void PatternView::setData (std::vector<float> l, std::vector<float> r, double w, double b, double p)
{
    envL = std::move (l); envR = std::move (r); winMs = w; bpm = b; patMs = p;
    repaint();
}

void PatternView::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (LineLook::well);
    g.fillRoundedRectangle (r, 6.0f);

    auto plot = r.reduced (10.0f, 8.0f).withTrimmedBottom (14.0f);
    const float mid = plot.getCentreY();
    const float half = plot.getHeight() * 0.5f - 2.0f;

    // beat grid
    if (bpm > 0)
    {
        const double beatMs = 60000.0 / bpm;
        const int nBeats = (int) (winMs / beatMs);
        g.setFont (FontOptions (10.0f));
        for (int k = 0; k <= nBeats; ++k)
        {
            const float x = plot.getX() + (float) (k * beatMs / winMs) * plot.getWidth();
            const bool bar = k % 4 == 0;
            g.setColour (LineLook::panelEdge.withAlpha (bar ? 1.0f : 0.55f));
            g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
            if (bar || nBeats <= 16)
            {
                g.setColour (LineLook::dim);
                g.drawText (bar ? String (k / 4 + 1) : String ("."), Rectangle<float> (x - 10.0f, plot.getBottom() + 1.0f, 20.0f, 12.0f),
                            Justification::centred);
            }
        }
    }
    g.setColour (LineLook::panelEdge);
    g.drawHorizontalLine ((int) mid, plot.getX(), plot.getRight());

    // pattern-length marker
    if (patMs > 0 && patMs < winMs)
    {
        const float x = plot.getX() + (float) (patMs / winMs) * plot.getWidth();
        g.setColour (LineLook::cream.withAlpha (0.25f));
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
    }

    auto drawEnv = [&] (const std::vector<float>& env, bool up, Colour c)
    {
        if (env.empty()) return;
        float peak = 0.0f;
        for (float v : envL) peak = jmax (peak, v);
        for (float v : envR) peak = jmax (peak, v);
        if (peak <= 1e-6f) return;
        g.setColour (c);
        const float colW = plot.getWidth() / (float) env.size();
        for (size_t i = 0; i < env.size(); ++i)
        {
            // sqrt scale so quieter repeats stay visible
            const float h = std::sqrt (env[i] / peak) * half;
            if (h < 0.6f) continue;
            const float x = plot.getX() + (float) i * colW;
            g.fillRect (x, up ? mid - h : mid, jmax (1.0f, colW), h);
        }
    };
    drawEnv (envL, true, LineLook::accent);
    drawEnv (envR, false, LineLook::accent2);

    g.setFont (FontOptions (10.0f, Font::bold));
    g.setColour (LineLook::accent);
    g.drawText ("L", plot.withWidth (14.0f).withHeight (14.0f), Justification::centredLeft);
    g.setColour (LineLook::accent2);
    g.drawText ("R", Rectangle<float> (plot.getX(), plot.getBottom() - 14.0f, 14.0f, 14.0f), Justification::centredLeft);
    g.setColour (LineLook::dim);
    g.drawText (winMs >= 1000 ? String (winMs / 1000.0, 2) + " s" : String (roundToInt (winMs)) + " ms",
                Rectangle<float> (plot.getRight() - 60.0f, plot.getY(), 60.0f, 14.0f), Justification::centredRight);
}

//==============================================================================
void BandTab::paintButton (Graphics& g, bool highlighted, bool)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (selected ? LineLook::panel.brighter (0.15f) : LineLook::well);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (selected ? LineLook::accent : (highlighted ? LineLook::dim : LineLook::panelEdge));
    g.drawRoundedRectangle (r, 6.0f, selected ? 1.6f : 1.0f);

    auto t = r.reduced (8.0f, 4.0f);
    auto top = t.removeFromTop (18.0f);
    g.setColour (isOn ? LineLook::accent : LineLook::panelEdge);
    g.fillEllipse (top.getX(), top.getCentreY() - 4.0f, 8.0f, 8.0f);
    g.setColour (isOn ? LineLook::cream : LineLook::dim);
    g.setFont (FontOptions (12.0f, Font::bold));
    g.drawText ("BAND " + String (index + 1), top.withTrimmedLeft (14.0f), Justification::centredLeft);
    g.setColour (LineLook::dim);
    g.setFont (FontOptions (10.5f));
    g.drawFittedText (isOn ? summary : String ("off"), t.toNearestInt(), Justification::centredLeft, 1, 0.8f);
}

//==============================================================================
EightLineEditor::EightLineEditor (EightLineProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);

    addAndMakeVisible (pattern);
    for (int i = 0; i < eld::kBands; ++i)
    {
        auto& t = tabs[(size_t) i];
        t.index = i;
        t.onClick = [this, i] { selectBand (i); };
        addAndMakeVisible (t);
    }

    onButton.setClickingTogglesState (true);
    phaseButton.setClickingTogglesState (true);
    addAndMakeVisible (onButton);
    addAndMakeVisible (phaseButton);

    StringArray inputs { "IN" }, lines { "Own line" };
    for (int i = 1; i <= eld::kBands; ++i) { inputs.add ("Band " + String (i)); lines.add ("Line " + String (i)); }
    setupCombo (inputBox, inputLabel, "INPUT", inputs);
    setupCombo (lineBox, lineLabel, "LINE", lines);
    setupCombo (waveBox, waveLabel, "MOD WAVE", { "Sine", "Triangle", "Saw Up", "Saw Down" });
    for (auto* l : { &onLabel, &phaseLabel })
    {
        l->setJustificationType (Justification::centred);
        l->setFont (FontOptions (11.0f, Font::bold));
        addAndMakeVisible (*l);
    }
    onLabel.setText ("SWITCH", dontSendNotification);
    phaseLabel.setText ("PHASE", dontSendNotification);
    lineNote.setFont (FontOptions (11.5f));
    lineNote.setColour (Label::textColourId, LineLook::accent2);
    addAndMakeVisible (lineNote);

    setupKnob (time, "TIME");      setupKnob (lcf, "LOW CUT");   setupKnob (hcf, "HIGH CUT");
    setupKnob (fb, "FEEDBACK");    setupKnob (tap, "TAP");       setupKnob (speed, "SPEED");
    setupKnob (depth, "DEPTH");    setupKnob (pan, "PAN");       setupKnob (level, "LEVEL");

    // globals
    syncButton.setClickingTogglesState (true);
    addAndMakeVisible (syncButton);
    syncAtt = std::make_unique<BA> (proc.apvts, "sync", syncButton);
    StringArray lengths;
    for (int i = 0; i < eld::kNumLengths; ++i) lengths.add (eld::lengthName (i));
    setupCombo (lengthBox, lengthLabel, "PATTERN LENGTH", lengths);
    lengthAtt = std::make_unique<CA> (proc.apvts, "length", lengthBox);
    patternLabel.setFont (FontOptions (11.5f));
    patternLabel.setColour (Label::textColourId, LineLook::cream);
    patternLabel.setJustificationType (Justification::centred);
    addAndMakeVisible (patternLabel);
    setupKnob (effect, "EFFECT LEVEL");
    setupKnob (direct, "DIRECT LEVEL");
    effectAtt = std::make_unique<SA> (proc.apvts, "effect", effect.slider);
    directAtt = std::make_unique<SA> (proc.apvts, "direct", direct.slider);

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

    setSize (1000, 600);
    selectBand (0);
    startTimerHz (20);
    timerCallback();
}

EightLineEditor::~EightLineEditor()
{
    stopTimer();
    sliderAtt.clear(); buttonAtt.clear(); comboAtt.clear();
    setLookAndFeel (nullptr);
}

void EightLineEditor::setupKnob (Knob& k, const String& text)
{
    k.slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 72, 18);
    k.slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    k.slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    k.slider.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    k.slider.setColour (Slider::textBoxTextColourId, LineLook::cream);
    addAndMakeVisible (k.slider);
    k.label.setText (text, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (FontOptions (11.0f, Font::bold));
    addAndMakeVisible (k.label);
}

void EightLineEditor::setupCombo (ComboBox& box, Label& label, const String& text, const StringArray& items)
{
    box.addItemList (items, 1);
    box.setJustificationType (Justification::centred);
    addAndMakeVisible (box);
    label.setText (text, dontSendNotification);
    label.setJustificationType (Justification::centred);
    label.setFont (FontOptions (11.0f, Font::bold));
    addAndMakeVisible (label);
}

void EightLineEditor::placeKnob (Knob& k, Rectangle<int> slot)
{
    k.label.setBounds (slot.removeFromTop (18));
    k.slider.setBounds (slot.reduced (2, 0));
}

void EightLineEditor::selectBand (int b)
{
    selected = jlimit (0, eld::kBands - 1, b);
    sliderAtt.clear(); buttonAtt.clear(); comboAtt.clear();

    auto& ap = proc.apvts;
    auto id = [b = selected] (const char* n) { return EightLineProcessor::pid (b, n); };
    buttonAtt.push_back (std::make_unique<BA> (ap, id ("on"), onButton));
    buttonAtt.push_back (std::make_unique<BA> (ap, id ("phase"), phaseButton));
    comboAtt.push_back (std::make_unique<CA> (ap, id ("in"), inputBox));
    comboAtt.push_back (std::make_unique<CA> (ap, id ("group"), lineBox));
    comboAtt.push_back (std::make_unique<CA> (ap, id ("wave"), waveBox));
    const std::pair<Knob*, const char*> ks[] = { { &time, "time" }, { &lcf, "lcf" }, { &hcf, "hcf" }, { &fb, "fb" },
                                                 { &tap, "tap" }, { &speed, "speed" }, { &depth, "depth" },
                                                 { &pan, "pan" }, { &level, "level" } };
    for (auto& [k, n] : ks)
    {
        sliderAtt.push_back (std::make_unique<SA> (ap, id (n), k->slider));
        if (auto* param = ap.getParameter (id (n)))
            k->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    }
    for (auto& t : tabs) t.selected = t.index == selected;
    refreshTabs();
    repaint();
}

void EightLineEditor::refreshTabs()
{
    const auto p = proc.buildParams();
    for (int b = 0; b < eld::kBands; ++b)
    {
        auto& t = tabs[(size_t) b];
        const auto& d = p.b[(size_t) b];
        String s;
        if (d.head >= 0) s = "L" + String (d.head + 1) + " tap " + String (d.tap, 1) + "%";
        else
        {
            const float ms = d.timeMs;
            s = (ms >= 1000.0f ? String (ms / 1000.0f, 2) + " s" : String (roundToInt (ms)) + " ms");
            if (d.tap < 99.95f) s += " @" + String (d.tap, 1) + "%";
        }
        if (d.input > 0) s = "<- B" + String (d.input) + "  " + s;
        if (t.isOn != d.on || t.summary != s) { t.isOn = d.on; t.summary = s; t.repaint(); }
    }

    // band editor: line-owned controls only apply to a line's head
    const auto& d = p.b[(size_t) selected];
    const bool isTap = d.head >= 0;
    for (auto* k : { &time, &lcf, &hcf, &fb })
    {
        k->slider.setEnabled (! isTap);
        k->label.setAlpha (isTap ? 0.4f : 1.0f);
    }
    inputBox.setEnabled (! isTap);
    lineNote.setText (isTap ? "Tap on line " + String (d.head + 1) + ": time, input, filters and feedback come from band "
                                  + String (d.head + 1) + "."
                            : String(), dontSendNotification);
}

void EightLineEditor::refreshPattern (bool force)
{
    // cheap signature of everything that shapes the pattern
    double sig = proc.hostBpm.load();
    int k = 1;
    for (auto* param : proc.getParameters())
        sig += (double) param->getValue() * (double) (k++ * 7919 % 1013 + 1);
    if (! force && std::abs (sig - lastSignature) < 1e-9) return;
    lastSignature = sig;

    std::vector<float> l, r;
    const int cols = jmax (64, pattern.getWidth() - 20);
    const double win = proc.renderPattern (l, r, cols);
    pattern.setData (std::move (l), std::move (r), win, proc.hostBpm.load(), proc.lastPreviewPatternMs);
}

void EightLineEditor::timerCallback()
{
    tempoLabel.setText ((proc.hostHasTempo.load() ? "HOST " : "NO HOST TEMPO, USING ")
                            + String (proc.hostBpm.load(), 1) + " BPM", dontSendNotification);
    refreshTabs();

    const auto pat = proc.dsp.patternMs.load();
    const bool synced = proc.apvts.getRawParameterValue ("sync")->load() > 0.5f;
    lengthBox.setEnabled (synced);
    patternLabel.setText ((synced ? "Longest line locked to " : "Longest line ")
                              + (pat >= 1000.0f ? String (pat / 1000.0f, 2) + " s" : String (roundToInt (pat)) + " ms"),
                          dontSendNotification);

    if (--patternCountdown <= 0) { patternCountdown = 4; refreshPattern (false); }

    const int id = proc.getCurrentProgram() + 1;
    if (presetBox.getSelectedId() != id) presetBox.setSelectedId (id, dontSendNotification);
}

void EightLineEditor::paint (Graphics& g)
{
    g.fillAll (LineLook::bg);

    auto header = getLocalBounds().removeFromTop (58).reduced (20, 0);
    g.setColour (LineLook::cream);
    g.setFont (FontOptions (22.0f, Font::bold));
    g.drawText ("EIGHT LINE DELAY", header.removeFromTop (36).withTrimmedTop (10), Justification::centredLeft);
    g.setColour (LineLook::dim);
    g.setFont (FontOptions (12.0f));
    g.drawText ("Eight-band multi-tap delay: grouped, series and parallel lines", header, Justification::topLeft);
    g.setColour (LineLook::accent);
    g.fillRect (20, 60, getWidth() - 40, 1);

    for (auto& s : sections)
    {
        auto r = s.area.toFloat();
        g.setColour (LineLook::panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (LineLook::panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        g.setColour (LineLook::accent);
        g.setFont (FontOptions (12.0f, Font::bold));
        const String title = s.title == "BAND" ? "BAND " + String (selected + 1) : s.title;
        g.drawText (title, s.area.withHeight (28).withTrimmedLeft (14), Justification::centredLeft);
    }
}

void EightLineEditor::resized()
{
    sections.clear();
    presetBox.setBounds (getWidth() - 300, 12, 280, 26);
    presetLabel.setBounds (getWidth() - 370, 12, 66, 26);
    tempoLabel.setBounds (getWidth() - 300, 38, 280, 18);

    pattern.setBounds (16, 72, getWidth() - 32, 150);

    auto tabRow = Rectangle<int> (16, 230, getWidth() - 32, 52);
    const int tw = tabRow.getWidth() / eld::kBands;
    for (auto& t : tabs) t.setBounds (tabRow.removeFromLeft (tw));

    editArea = { 16, 292, 716, 292 };
    sections.push_back ({ "BAND", editArea });
    auto e = editArea.reduced (14, 0).withTrimmedTop (32);

    auto topRow = e.removeFromTop (52);
    auto col = [&topRow] (int w) { return topRow.removeFromLeft (w).reduced (4, 0); };
    auto place = [] (Rectangle<int> c, Label& l, Component& comp)
    {
        l.setBounds (c.removeFromTop (18));
        comp.setBounds (c.withHeight (28));
    };
    place (col (90), onLabel, onButton);
    place (col (120), inputLabel, inputBox);
    place (col (130), lineLabel, lineBox);
    place (col (100), phaseLabel, phaseButton);
    place (col (130), waveLabel, waveBox);

    lineNote.setBounds (e.removeFromTop (20));
    e.removeFromTop (6);
    auto knobs = e.removeFromTop (122);
    const int kw = knobs.getWidth() / 9;
    for (auto* k : { &time, &lcf, &hcf, &fb, &tap, &speed, &depth, &pan, &level })
        placeKnob (*k, knobs.removeFromLeft (kw));

    Rectangle<int> glob (744, 292, getWidth() - 760, 292);
    sections.push_back ({ "PATTERN & LEVELS", glob });
    auto gl = glob.reduced (14, 0).withTrimmedTop (36);
    syncButton.setBounds (gl.removeFromTop (30).reduced (20, 0));
    gl.removeFromTop (6);
    lengthLabel.setBounds (gl.removeFromTop (18));
    lengthBox.setBounds (gl.removeFromTop (28).reduced (20, 0));
    patternLabel.setBounds (gl.removeFromTop (24));
    gl.removeFromTop (4);
    auto lv = gl.removeFromTop (122);
    placeKnob (effect, lv.removeFromLeft (lv.getWidth() / 2));
    placeKnob (direct, lv);
}
