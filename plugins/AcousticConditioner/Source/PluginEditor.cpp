#include "PluginEditor.h"

using namespace juce;

const Colour ConditionerLook::bg        { 0xff1b1815 };
const Colour ConditionerLook::panel     { 0xff27211c };
const Colour ConditionerLook::panelEdge { 0xff3d332a };
const Colour ConditionerLook::accent    { 0xffe0a458 };
const Colour ConditionerLook::cream     { 0xffefe6d8 };
const Colour ConditionerLook::dim       { 0xffa39784 };
const Colour ConditionerLook::meterBg   { 0xff14110f };

//==============================================================================
ConditionerLook::ConditionerLook()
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

void ConditionerLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, Slider& slider)
{
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float arcR = radius - 2.0f;

    // track
    Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (meterBg);
    g.strokePath (track, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));

    // value arc: bipolar params (range straddles 0) draw from the centre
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

    // knob body
    const float bodyR = radius * 0.72f;
    g.setGradientFill (ColourGradient (Colour (0xff4a3f35), centre.x, centre.y - bodyR,
                                       Colour (0xff221d19), centre.x, centre.y + bodyR, false));
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
    g.setColour (panelEdge.brighter (0.2f));
    g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

    // pointer
    Path pointer;
    pointer.addRoundedRectangle (-1.5f, -bodyR + 3.0f, 3.0f, bodyR * 0.55f, 1.5f);
    g.setColour (cream);
    g.fillPath (pointer, AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

void ConditionerLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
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
    const float v = jlimit (0.0f, 12.0f, src.load());
    shown = v > shown ? v : shown + (v - shown) * 0.25f;       // fast up, eased down
    if (v >= peakHold) { peakHold = v; holdCounter = 45; }
    else if (--holdCounter <= 0) peakHold = jmax (0.0f, peakHold - 0.2f);
    repaint();
}

void ReductionMeter::paint (Graphics& g)
{
    auto r = getLocalBounds();
    g.setColour (ConditionerLook::dim);
    g.setFont (FontOptions (10.5f, Font::bold));
    g.drawFittedText (title, r.removeFromTop (16), Justification::centred, 1, 0.8f);

    auto readout = r.removeFromBottom (16);
    g.setColour (ConditionerLook::cream);
    g.setFont (FontOptions (11.0f));
    g.drawText (shown > 0.05f ? "-" + String (shown, 1) + " dB" : String ("0.0 dB"), readout, Justification::centred);

    auto bar = r.withSizeKeepingCentre (14, r.getHeight() - 6).toFloat();
    g.setColour (ConditionerLook::meterBg);
    g.fillRoundedRectangle (bar, 3.0f);

    // scale ticks every 3 dB
    g.setColour (ConditionerLook::panelEdge.brighter (0.2f));
    for (int db = 3; db < 12; db += 3)
    {
        const float yy = bar.getY() + bar.getHeight() * (float) db / 12.0f;
        g.drawHorizontalLine ((int) yy, bar.getX() - 4.0f, bar.getX());
        g.drawHorizontalLine ((int) yy, bar.getRight(), bar.getRight() + 4.0f);
    }

    // reduction grows downward from the top
    const float h = bar.getHeight() * shown / 12.0f;
    g.setColour (ConditionerLook::accent);
    g.fillRoundedRectangle (bar.withHeight (h), 3.0f);

    if (peakHold > 0.05f)
    {
        const float yy = bar.getY() + bar.getHeight() * peakHold / 12.0f;
        g.setColour (ConditionerLook::cream);
        g.fillRect (bar.getX(), yy - 1.0f, bar.getWidth(), 2.0f);
    }
}

//==============================================================================
void LearnStatusView::set (const String& text, float progress, bool listening)
{
    if (text == message && std::abs (progress - prog) < 0.002f && listening == active) return;
    message = text; prog = progress; active = listening;
    repaint();
}

void LearnStatusView::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (ConditionerLook::meterBg);
    g.fillRoundedRectangle (r, 4.0f);
    if (active)
    {
        g.setColour (ConditionerLook::accent.withAlpha (0.45f));
        g.fillRoundedRectangle (r.withWidth (r.getWidth() * jlimit (0.0f, 1.0f, prog)), 4.0f);
    }
    g.setColour (ConditionerLook::cream);
    g.setFont (FontOptions (11.5f));
    g.drawFittedText (message, getLocalBounds().reduced (8, 0), Justification::centredLeft, 1, 0.85f);
}

//==============================================================================
AcousticConditionerEditor::AcousticConditionerEditor (AcousticConditionerProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      boomMeter ("BOOM", p.dsp.boomCutDb), quackMeter ("QUACK", p.dsp.quackCutDb), compMeter ("COMP", p.dsp.compGrDb)
{
    setLookAndFeel (&look);

    addKnob ("input", "INPUT");
    addKnob ("lowcut", "LOW CUT");
    addKnob ("hicut", "HI CUT");
    addKnob ("notchfreq", "NOTCH");
    addKnob ("notchdepth", "DEPTH");
    addKnob ("notchq", "WIDTH");
    addKnob ("boomfreq", "BOOM FREQ");
    addKnob ("boomamt", "BOOM TAMER");
    addKnob ("quackfreq", "QUACK FREQ");
    addKnob ("quackamt", "QUACK TAMER");
    addKnob ("bass", "BASS");
    addKnob ("lowmid", "LOW-MID");
    addKnob ("mid", "MID");
    addKnob ("midfreq", "MID FREQ");
    addKnob ("midq", "MID Q");
    addKnob ("presence", "PRESENCE");
    addKnob ("treble", "TREBLE");
    addKnob ("air", "AIR");
    addKnob ("satdrive", "DRIVE");
    addKnob ("excfreq", "TUNE");
    addKnob ("exctreble", "TREBLE");
    addKnob ("excbass", "BASS");
    addKnob ("comp", "COMP");
    addKnob ("blend", "BLEND");
    addKnob ("output", "OUTPUT");

    polarity.setClickingTogglesState (true);
    polarity.setButtonText (CharPointer_UTF8 ("\xc3\x98  INVERT"));
    addAndMakeVisible (polarity);
    polarityAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "invert", polarity);
    polarityLabel.setText ("POLARITY", dontSendNotification);
    polarityLabel.setJustificationType (Justification::centred);
    polarityLabel.setFont (FontOptions (11.0f, Font::bold));
    addAndMakeVisible (polarityLabel);

    // ---- Source strip -------------------------------------------------------
    const char* sourceNames[] = { "NEUTRAL", "PIEZO DI", "MAGNETIC DI", "CONDENSER MIC" };
    auto* sourceParam = proc.apvts.getParameter ("source");
    for (int i = 0; i < 4; ++i)
    {
        auto& b = sourceButtons[(size_t) i];
        b.setButtonText (sourceNames[i]);
        b.setClickingTogglesState (false);
        b.onClick = [this, i]
        {
            if (sourceAttachment) sourceAttachment->setValueAsCompleteGesture ((float) i);
        };
        addAndMakeVisible (b);
    }
    sourceAttachment = std::make_unique<ParameterAttachment> (*sourceParam,
        [this] (float v) { showSource (roundToInt (v)); });
    sourceAttachment->sendInitialUpdate();

    sourceLabel.setText ("SOURCE", dontSendNotification);
    sourceLabel.setFont (FontOptions (12.0f, Font::bold));
    sourceLabel.setColour (Label::textColourId, ConditionerLook::accent);
    addAndMakeVisible (sourceLabel);
    sourceInfo.setFont (FontOptions (12.0f));
    sourceInfo.setColour (Label::textColourId, ConditionerLook::dim);
    addAndMakeVisible (sourceInfo);

    voicingLabel.setText ("VOICING", dontSendNotification);
    voicingLabel.setFont (FontOptions (11.0f, Font::bold));
    voicingLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (voicingLabel);
    voicingSlider.setSliderStyle (Slider::LinearHorizontal);
    voicingSlider.setTextBoxStyle (Slider::TextBoxRight, false, 48, 20);
    voicingSlider.setColour (Slider::trackColourId, ConditionerLook::accent);
    voicingSlider.setColour (Slider::backgroundColourId, ConditionerLook::meterBg);
    voicingSlider.setColour (Slider::thumbColourId, ConditionerLook::cream);
    voicingSlider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    voicingSlider.setColour (Slider::textBoxTextColourId, ConditionerLook::cream);
    addAndMakeVisible (voicingSlider);
    voicingAttachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "voicing", voicingSlider);
    voicingSlider.setDoubleClickReturnValue (true, 1.0);

    // ---- Auto Learn ------------------------------------------------------------
    learnLabel.setText ("AUTO LEARN", dontSendNotification);
    learnLabel.setFont (FontOptions (12.0f, Font::bold));
    learnLabel.setColour (Label::textColourId, ConditionerLook::accent);
    addAndMakeVisible (learnLabel);

    learnTarget.addItem ("Band Mix", 1);
    learnTarget.addItem ("Sparse / Solo", 2);
    learnTarget.setSelectedId (proc.getLearnTarget() + 1, dontSendNotification);
    learnTarget.setTooltip ("Target sound for Learn: Band Mix = leaner lows to sit with bass and drums; "
                            "Sparse / Solo = fuller, for guitar-and-vocal or solo arrangements.");
    learnTarget.onChange = [this] { proc.setLearnTarget (learnTarget.getSelectedId() - 1); };
    addAndMakeVisible (learnTarget);

    learnButton.setTooltip ("Press, then play the guitar track. After about 12 seconds of playing, Learn sets "
                            "the notch, tamers, EQ, input level and compressor.");
    learnButton.onClick = [this]
    {
        if (proc.getLearnStatus() == AcousticConditionerProcessor::LearnStatus::Listening) proc.cancelLearn();
        else proc.startLearn();
        updateLearnUi();
    };
    addAndMakeVisible (learnButton);

    undoButton.setTooltip ("Put every setting back to how it was before the last Learn.");
    undoButton.onClick = [this] { proc.undoLearn(); updateLearnUi(); };
    addAndMakeVisible (undoButton);
    addAndMakeVisible (learnStatus);

    satType.addItemList ({ "Tape", "Tube" }, 1);
    satType.setJustificationType (Justification::centred);
    addAndMakeVisible (satType);
    satTypeAttachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "sattype", satType);
    satTypeLabel.setText ("CHARACTER", dontSendNotification);
    satTypeLabel.setJustificationType (Justification::centred);
    satTypeLabel.setFont (FontOptions (11.0f, Font::bold));
    addAndMakeVisible (satTypeLabel);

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

    addAndMakeVisible (boomMeter);
    addAndMakeVisible (quackMeter);
    addAndMakeVisible (compMeter);

    setSize (1010, 780);
    startTimerHz (30);
}

AcousticConditionerEditor::~AcousticConditionerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

AcousticConditionerEditor::Knob& AcousticConditionerEditor::addKnob (const String& paramId, const String& text)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (Slider::TextBoxBelow, false, 74, 18);
    k->slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    k->slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    k->slider.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    k->slider.setColour (Slider::textBoxTextColourId, ConditionerLook::cream);
    addAndMakeVisible (k->slider);

    k->attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, k->slider);

    // double-click returns to the parameter's default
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

void AcousticConditionerEditor::showSource (int index)
{
    static const char* info[] = {
        "No correction: a plain channel strip.",
        "Piezo: adds body, softens quack and zing.",
        "Magnetic: trims boom and honk, adds attack and sparkle.",
        "Condenser 12\" @ 12th: clears rumble and mud, eases edge, adds air." };
    for (int i = 0; i < 4; ++i)
        sourceButtons[(size_t) i].setToggleState (i == index, dontSendNotification);
    if (isPositiveAndBelow (index, 4))
        sourceInfo.setText (info[index], dontSendNotification);
    voicingSlider.setEnabled (index != 0);
}

void AcousticConditionerEditor::placeKnob (Knob& k, Rectangle<int> slot)
{
    k.label.setBounds (slot.removeFromTop (18));
    k.slider.setBounds (slot.reduced (2, 0));
}

void AcousticConditionerEditor::timerCallback()
{
    updateLearnUi();
    boomMeter.tick();
    quackMeter.tick();
    compMeter.tick();

    // keep the preset box in step if the host changes program
    const int id = proc.getCurrentProgram() + 1;
    if (presetBox.getSelectedId() != id)
        presetBox.setSelectedId (id, dontSendNotification);
}

void AcousticConditionerEditor::updateLearnUi()
{
    const bool listening = proc.getLearnStatus() == AcousticConditionerProcessor::LearnStatus::Listening;
    learnButton.setButtonText (listening ? "STOP" : "LEARN");
    learnButton.setToggleState (listening, dontSendNotification);
    undoButton.setEnabled (proc.canUndoLearn() && ! listening);
    learnTarget.setEnabled (! listening);
    learnStatus.set (proc.getLearnMessage(), proc.getLearnProgress(), listening);
    const auto detail = proc.getLearnDetail();
    learnStatus.setTooltip (detail.isNotEmpty() ? detail.trimEnd() : String ("Learn results appear here."));
}

void AcousticConditionerEditor::paint (Graphics& g)
{
    g.fillAll (ConditionerLook::bg);

    // header
    auto header = getLocalBounds().removeFromTop (58).reduced (20, 0);
    g.setColour (ConditionerLook::cream);
    g.setFont (FontOptions (22.0f, Font::bold));
    g.drawText ("ACOUSTIC CONDITIONER", header.removeFromTop (36).withTrimmedTop (10), Justification::centredLeft);
    g.setColour (ConditionerLook::dim);
    g.setFont (FontOptions (12.0f));
    g.drawText ("Tone shaping to sit a DI or mic'd acoustic guitar in the mix", header, Justification::topLeft);

    g.setColour (ConditionerLook::accent);
    g.fillRect (20, 60, getWidth() - 40, 1);

    for (auto& s : sections)
    {
        auto r = s.area.toFloat();
        g.setColour (ConditionerLook::panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (ConditionerLook::panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);

        g.setColour (ConditionerLook::accent);
        g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (s.title, s.area.withHeight (28).withTrimmedLeft (14), Justification::centredLeft);
    }
}

void AcousticConditionerEditor::resized()
{
    sections.clear();

    auto headerRight = Rectangle<int> (getWidth() - 320, 16, 300, 28);
    presetBox.setBounds (headerRight.removeFromRight (240));
    presetLabel.setBounds (headerRight);

    constexpr int slotW = 76, slotH = 120, pad = 12;

    auto layoutRow = [&] (Rectangle<int> area, const String& title, std::initializer_list<const char*> ids,
                          int extraRight) -> Rectangle<int>
    {
        sections.push_back ({ title, area });
        auto inner = area.reduced (pad, 0).withTrimmedTop (34).withHeight (slotH);
        auto extra = inner.removeFromRight (extraRight);
        // spread knobs a little if the panel has room, then centre the group
        const int n = (int) ids.size();
        const int w = jmin (96, jmax (slotW, inner.getWidth() / jmax (1, n)));
        inner = inner.withSizeKeepingCentre (w * n, inner.getHeight());
        for (auto* id : ids)
        {
            auto slot = inner.removeFromLeft (w);
            if (String (id) == "polarity")
            {
                polarityLabel.setBounds (slot.removeFromTop (18));
                polarity.setBounds (slot.withSizeKeepingCentre (68, 28).translated (0, -10));
            }
            else if (String (id) == "sattype")
            {
                satTypeLabel.setBounds (slot.removeFromTop (18));
                satType.setBounds (slot.withSizeKeepingCentre (70, 26).translated (0, -10));
            }
            else
                placeKnob (*byId[id], slot);
        }
        return extra;
    };

    // Source panel + Auto Learn panel under the header
    {
        Rectangle<int> src (16, 74, 600, 80);
        sections.push_back ({ "", src });
        auto r = src.reduced (14, 0);
        auto top = r.removeFromTop (38).withTrimmedTop (10);
        sourceLabel.setBounds (top.removeFromLeft (60));
        for (auto& b : sourceButtons)
            b.setBounds (top.removeFromLeft (128).reduced (3, 0));
        auto bottom = r.removeFromTop (30).withTrimmedTop (4);
        voicingSlider.setBounds (bottom.removeFromRight (150));
        voicingLabel.setBounds (bottom.removeFromRight (58));
        sourceInfo.setBounds (bottom.withTrimmedLeft (57));

        Rectangle<int> lrn (628, 74, 366, 80);
        sections.push_back ({ "", lrn });
        auto l = lrn.reduced (14, 0);
        auto ltop = l.removeFromTop (38).withTrimmedTop (10);
        learnLabel.setBounds (ltop.removeFromLeft (86));
        learnTarget.setBounds (ltop.removeFromLeft (110).reduced (2, 0));
        learnButton.setBounds (ltop.removeFromLeft (74).reduced (3, 0));
        undoButton.setBounds (ltop.reduced (3, 0));
        learnStatus.setBounds (l.removeFromTop (30).withTrimmedTop (5).withTrimmedBottom (1));
    }

    const int row1Y = 166, row2Y = 370, row3Y = 574, rowH = 192;

    layoutRow ({ 16, row1Y, 556, rowH }, "INPUT & CLEAN-UP",
               { "input", "polarity", "lowcut", "hicut", "notchfreq", "notchdepth", "notchq" }, 0);

    auto tamerMeters = layoutRow ({ 584, row1Y, 410, rowH }, "TAMERS",
                                  { "boomfreq", "boomamt", "quackfreq", "quackamt" }, 82);
    tamerMeters = tamerMeters.withHeight (rowH - 46);
    boomMeter.setBounds (tamerMeters.removeFromLeft (41));
    quackMeter.setBounds (tamerMeters.removeFromLeft (41));

    layoutRow ({ 16, row2Y, 978, rowH }, "EQ",
               { "bass", "lowmid", "mid", "midfreq", "midq", "presence", "treble", "air" }, 0);

    layoutRow ({ 16, row3Y, 230, rowH }, "SATURATION", { "satdrive", "sattype" }, 0);
    layoutRow ({ 258, row3Y, 320, rowH }, "EXCITER", { "excfreq", "exctreble", "excbass" }, 0);

    auto compArea = layoutRow ({ 590, row3Y, 404, rowH }, "DYNAMICS & OUTPUT",
                               { "comp", "blend", "output" }, 70);
    compMeter.setBounds (compArea.withHeight (rowH - 46).withSizeKeepingCentre (40, rowH - 46));
}
