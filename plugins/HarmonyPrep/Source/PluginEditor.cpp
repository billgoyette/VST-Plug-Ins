#include "PluginEditor.h"

using namespace juce;

const Colour PrepLook::bg        { 0xff16161b };
const Colour PrepLook::panel     { 0xff1f1f27 };
const Colour PrepLook::panelEdge { 0xff33333f };
const Colour PrepLook::accent    { 0xffb59cf0 };
const Colour PrepLook::cream     { 0xffeceaf4 };
const Colour PrepLook::dim       { 0xff9693a8 };
const Colour PrepLook::well      { 0xff101015 };
const Colour PrepLook::red       { 0xffe0645c };

PrepLook::PrepLook()
{
    setColour (Slider::textBoxTextColourId, cream);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Label::textColourId, dim);
    setColour (ComboBox::backgroundColourId, panel);
    setColour (ComboBox::outlineColourId, panelEdge);
    setColour (ComboBox::textColourId, cream);
    setColour (ComboBox::arrowColourId, accent);
    setColour (PopupMenu::backgroundColourId, panel);
    setColour (PopupMenu::textColourId, cream);
    setColour (PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.35f));
    setColour (PopupMenu::highlightedTextColourId, cream);
    setColour (TextButton::textColourOffId, cream.withAlpha (0.85f));
    setColour (TextButton::textColourOnId, bg);
    setColour (ProgressBar::backgroundColourId, well);
    setColour (ProgressBar::foregroundColourId, accent);
    setColour (TooltipWindow::backgroundColourId, panel);
    setColour (TooltipWindow::textColourId, cream);
}

void PrepLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                 float startAngle, float endAngle, Slider& slider)
{
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float arcR = radius - 2.0f;

    Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (well);
    g.strokePath (track, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));

    const auto range = slider.getRange();
    const bool bipolar = range.getStart() < 0.0 && range.getEnd() > 0.0;
    const float from = bipolar ? startAngle + (float) slider.valueToProportionOfLength (0.0) * (endAngle - startAngle) : startAngle;
    if (std::abs (angle - from) > 0.001f)
    {
        Path v;
        v.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, jmin (from, angle), jmax (from, angle), true);
        g.setColour (accent.withAlpha (slider.isEnabled() ? 1.0f : 0.4f));
        g.strokePath (v, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    const float bodyR = radius * 0.72f;
    g.setGradientFill (ColourGradient (Colour (0xff403f4c), c.x, c.y - bodyR, Colour (0xff1b1b22), c.x, c.y + bodyR, false));
    g.fillEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2, bodyR * 2);
    g.setColour (panelEdge.brighter (0.2f));
    g.drawEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2, bodyR * 2, 1.0f);
    Path p;
    p.addRoundedRectangle (-1.5f, -bodyR + 3.0f, 3.0f, bodyR * 0.55f, 1.5f);
    g.setColour (cream.withAlpha (slider.isEnabled() ? 1.0f : 0.4f));
    g.fillPath (p, AffineTransform::rotation (angle).translated (c.x, c.y));
}

void PrepLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    const bool isCapture = b.getName() == "capture";
    const Colour onCol = isCapture ? red : accent;
    g.setColour (on ? onCol : (b.isEnabled() ? well : well.withAlpha (0.5f)));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour ((highlighted || down) && b.isEnabled() ? onCol : panelEdge.brighter (0.3f));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

//==============================================================================
void DragTile::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = isEnabled();
    g.setColour (on ? PrepLook::accent.withAlpha (isMouseOver() ? 0.30f : 0.18f) : PrepLook::well.withAlpha (0.5f));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (on ? PrepLook::accent : PrepLook::panelEdge.brighter (0.3f));
    const float dashes[] = { 4.0f, 3.0f };
    Path outline; outline.addRoundedRectangle (r, 5.0f);
    Path dashed; PathStrokeType (1.2f).createDashedStroke (dashed, outline, dashes, 2);
    g.fillPath (dashed);
    // grip dots
    auto grip = r.removeFromLeft (22).reduced (7.0f, 9.0f);
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 2; ++col)
            g.fillEllipse (grip.getX() + col * 5.0f, grip.getY() + row * (grip.getHeight() - 3.0f) / 2.0f, 3.0f, 3.0f);
    g.setColour (on ? PrepLook::cream : PrepLook::dim.withAlpha (0.6f));
    g.setFont (FontOptions (13.0f));
    g.drawText (dragging ? "DROP ON A TRACK" : "DRAG TO TRACK", r.withTrimmedRight (4), Justification::centred);
}

void DragTile::mouseDown (const MouseEvent&)
{
    if (isEnabled() && getFile) pending = getFile();   // write it now, so the drag starts instantly
    repaint();
}

void DragTile::mouseDrag (const MouseEvent& e)
{
    if (dragging || ! isEnabled() || e.getDistanceFromDragStart() < 6 || ! pending.existsAsFile()) return;
    dragging = true;
    repaint();
    const auto file = pending;
    DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this,
        [safe = Component::SafePointer<DragTile> (this)]
        {
            if (safe != nullptr) { safe->dragging = false; safe->pending = File(); safe->repaint(); }
        });
}

//==============================================================================
HarmonyPrepEditor::HarmonyPrepEditor (HarmonyPrepProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);

    // ---- Pitch
    addKnob ("transition", "TRANSITION", "How long the glides between harmony notes take. Shorter = tighter, longer = smoother.");
    addKnob ("vibrato", "VIBRATO", "How much of the lead's vibrato the harmony keeps.");
    addKnob ("drift", "DRIFT", "Slow random pitch wander, so the harmony doesn't sit perfectly parallel to the lead.");
    addKnob ("dips", "DIP CONTROL", "Consonant dips, scoops and falls deeper than this are reined in. Turn up to let more through.");
    addCombo ("snap", "NOTE SNAP", snapBox, 96, "Key: each note sits a whole number of semitones from the lead and stays in the key. "
                                               "Semitone: whole semitones only. Off: as measured.");
    // ---- Key
    addCombo ("keyroot", "KEY", keyBox, 86, "The song's key. Auto detects it from the lead.");
    addCombo ("scale", "SCALE", scaleBox, 150, "The song's scale (used with Note Snap: Key).");
    // ---- Timing
    addKnob ("looseness", "LOOSENESS", "How far the timing wanders from the lead.");
    addKnob ("push", "PUSH / LAY BACK", "Average timing offset. Positive sits behind the beat.");
    addKnob ("variation", "VARIATION", "Which random pattern of timing and drift. Use a different one on each harmony track.");
    newVariation.setTooltip ("Pick a new random variation.");
    newVariation.onClick = [this] { proc.newVariation(); };
    addAndMakeVisible (newVariation);
    // ---- Voice
    addCombo ("source", "SOURCE", sourceBox, 86, "Lead: the lead's clean tone. Own: the harmony's own tone.");
    addKnob ("formant", "FORMANT LIFT", "How much the vowel shape rises with the interval, as a real singer's does.");
    addKnob ("smoothing", "SMOOTHING", "Anti-swirl smoothing of the vowel shape and breath noise.");
    addKnob ("air", "AIR", "How much breathiness stays in the sung vowels. Higher sounds less robotic.");
    addKnob ("breath", "BREATH LEVEL", "Level of breaths and long 's'/'sh' sounds. Backing vocals sit back, so their breaths should too.");
    addKnob ("jitter", "JITTER", "Tiny fast pitch irregularity, like a real voice has.");
    addKnob ("shimmer", "SHIMMER", "Tiny fast level irregularity, like a real voice has.");
    addKnob ("blend", "ORIG BLEND", "Mixes some of the original harmony back in, time-shifted to match. Can hide residual buzz.");
    // ---- Output
    addKnob ("output", "OUTPUT", "Level of the prepped harmony (playback and export). No re-processing needed.");

    // ---- Workflow buttons
    captureBtn.setName ("capture");
    captureBtn.setClickingTogglesState (false);
    captureBtn.setTooltip ("Arm, then play the song: the harmony and the lead (sidechain) are recorded. Click again to stop.");
    captureBtn.onClick = [this] { proc.setCapture (! proc.isCaptureArmed()); };
    processBtn.setTooltip ("Rebuild the harmony with the current settings.");
    processBtn.onClick = [this] { proc.startProcessing(); };
    cancelBtn.onClick = [this] { proc.cancelProcessing(); };
    exportBtn.setTooltip ("Write the prepped harmony to a WAV file that starts at the beginning of the song (place it at bar 1).");
    exportBtn.onClick = [this] { doExport(); };
    clearBtn.setTooltip ("Forget the captured and prepped audio.");
    clearBtn.onClick = [this]
    {
        AlertWindow::showOkCancelBox (MessageBoxIconType::QuestionIcon, "Clear Harmony Prep?",
            "This removes the captured and prepped audio for this plug-in.", "Clear", "Keep", this,
            ModalCallbackFunction::create ([this] (int r) { if (r == 1) proc.clearAll(); }));
    };
    auto* mon = proc.apvts.getParameter ("monitor");
    monitorAtt = std::make_unique<ParameterAttachment> (*mon, [this] (float v)
    {
        originalBtn.setToggleState (v < 0.5f, dontSendNotification);
        preppedBtn.setToggleState (v >= 0.5f, dontSendNotification);
    });
    monitorAtt->sendInitialUpdate();
    originalBtn.setTooltip ("Hear the original harmony.");
    preppedBtn.setTooltip ("Hear the prepped harmony (while the song plays).");
    originalBtn.onClick = [this] { monitorAtt->setValueAsCompleteGesture (0.0f); };
    preppedBtn.onClick = [this] { monitorAtt->setValueAsCompleteGesture (1.0f); };
    dragTile.setTooltip ("Drag the prepped harmony onto a track (drop it at the very start of the song, bar 1). "
                         "Then open ReSing in ARA mode on that clip. The file is kept in Documents/Harmony Prep/Exports.");
    dragTile.getFile = [this]
    {
        String err;
        auto f = proc.fileForDrag (err);
        if (f == File())
            AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Couldn't prepare the file", err);
        return f;
    };
    dragTile.setRepaintsOnMouseActivity (true);
    addAndMakeVisible (dragTile);
    for (auto* b : { &captureBtn, &processBtn, &cancelBtn, &originalBtn, &preppedBtn, &exportBtn, &clearBtn })
        addAndMakeVisible (*b);

    statusLabel.setFont (FontOptions (13.0f));
    statusLabel.setColour (Label::textColourId, PrepLook::cream);
    addAndMakeVisible (statusLabel);
    keyLabel.setFont (FontOptions (13.0f, Font::bold));
    keyLabel.setColour (Label::textColourId, PrepLook::accent);
    keyLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (keyLabel);
    dirtyLabel.setFont (FontOptions (12.0f, Font::bold));
    dirtyLabel.setColour (Label::textColourId, Colour (0xfff0c060));
    dirtyLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (dirtyLabel);
    addAndMakeVisible (progressBar);

    // ---- Presets: picking one re-processes straight away (when something is captured)
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.setTooltip ("Harmony styles to try. Picking one processes again right away; your Key, Note Snap and Variation stay as they are.");
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx < 0) return;
        proc.setCurrentProgram (idx);
        if (proc.getCapturedSeconds() > 0.0 && proc.getStage() != HarmonyPrepProcessor::Stage::Processing
            && ! proc.isCaptureArmed())
            proc.startProcessing();
    };
    addAndMakeVisible (presetBox);
    presetLabel.setText ("PRESET", dontSendNotification);
    presetLabel.setFont (FontOptions (11.0f, Font::bold));
    presetLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (presetLabel);

    setSize (1060, 760);
    startTimerHz (20);
    timerCallback();
}

HarmonyPrepEditor::~HarmonyPrepEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

HarmonyPrepEditor::Knob& HarmonyPrepEditor::addKnob (const String& id, const String& text, const String& tip)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (Slider::TextBoxBelow, false, 84, 18);
    k->slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    k->slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    k->slider.setColour (Slider::textBoxTextColourId, PrepLook::cream);
    k->slider.setTooltip (tip);
    addAndMakeVisible (k->slider);
    k->attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->slider);
    if (auto* param = proc.apvts.getParameter (id))
        k->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    k->label.setText (text, dontSendNotification);
    k->label.setJustificationType (Justification::centred);
    k->label.setFont (FontOptions (11.0f, Font::bold));
    addAndMakeVisible (k->label);
    auto* raw = k.get();
    byId[id] = raw;
    knobs.push_back (std::move (k));
    return *raw;
}

void HarmonyPrepEditor::addCombo (const String& id, const String& text, ComboBox& box, int w, const String& tip)
{
    if (auto* p = dynamic_cast<AudioParameterChoice*> (proc.apvts.getParameter (id)))
        box.addItemList (p->choices, 1);
    box.setJustificationType (Justification::centred);
    box.setTooltip (tip);
    comboAtts.push_back (std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, box));
    auto wd = std::make_unique<Widget>();
    wd->label.setText (text, dontSendNotification);
    wd->label.setJustificationType (Justification::centred);
    wd->label.setFont (FontOptions (11.0f, Font::bold));
    addAndMakeVisible (wd->label);
    wd->comp = &box; wd->w = w; wd->h = 26;
    addAndMakeVisible (box);
    widgets[id] = std::move (wd);
}

void HarmonyPrepEditor::doExport()
{
    auto start = File::getSpecialLocation (File::userMusicDirectory).getChildFile (proc.suggestedExportName());
    chooser = std::make_unique<FileChooser> ("Export the prepped harmony", start, "*.wav");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles
                              | FileBrowserComponent::warnAboutOverwriting,
        [this] (const FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == File()) return;
            if (! f.hasFileExtension ("wav")) f = f.withFileExtension ("wav");
            String err;
            if (! proc.exportTo (f, err))
                AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Export failed", err);
            else
            {
                exportNote = "Exported " + f.getFileName() + ". It starts at the beginning of the song: place it at bar 1.";
                exportNoteTime = Time::getMillisecondCounter();
            }
        });
}

void HarmonyPrepEditor::timerCallback()
{
    using S = HarmonyPrepProcessor::Stage;
    const auto st = proc.getStage();
    const bool processing = st == S::Processing;

    captureBtn.setToggleState (proc.isCaptureArmed(), dontSendNotification);
    captureBtn.setButtonText (proc.isCaptureArmed() ? "STOP CAPTURE" : "CAPTURE");
    captureBtn.setEnabled (! processing);
    processBtn.setEnabled (! processing && proc.getCapturedSeconds() > 0.0);
    cancelBtn.setVisible (processing);
    progressBar.setVisible (processing);
    progressValue = proc.getProgress();
    exportBtn.setEnabled (! processing && proc.canExport());
    dragTile.setEnabled (! processing && proc.canExport());
    clearBtn.setEnabled (! processing);

    auto status = proc.getStatusText();
    if (exportNote.isNotEmpty() && Time::getMillisecondCounter() - exportNoteTime < 8000) status = exportNote;
    if (processing) status += "  " + String (roundToInt (proc.getProgress() * 100.0)) + "%";
    if (statusLabel.getText() != status) statusLabel.setText (status, dontSendNotification);
    const auto key = proc.getKeyText();
    keyLabel.setText (key.isNotEmpty() ? "KEY  " + key : String(), dontSendNotification);
    dirtyLabel.setText (proc.settingsChangedSinceRender() ? "Settings changed: press PROCESS" : String(), dontSendNotification);

    const int pid = proc.getCurrentProgram() + 1;
    if (presetBox.getSelectedId() != pid) presetBox.setSelectedId (pid, dontSendNotification);

    // input lamps
    shownLead = jmax (proc.leadLevel.exchange (0.0f), shownLead * 0.85f);
    shownHarm = jmax (proc.harmLevel.exchange (0.0f), shownHarm * 0.85f);
    repaint (leadLamp.expanded (2)); repaint (harmLamp.expanded (2));
}

void HarmonyPrepEditor::paint (Graphics& g)
{
    g.fillAll (PrepLook::bg);
    auto header = getLocalBounds().removeFromTop (58).reduced (20, 0);
    g.setColour (PrepLook::cream);
    g.setFont (FontOptions (22.0f, Font::bold));
    g.drawText ("HARMONY PREP", header.removeFromTop (36).withTrimmedTop (10), Justification::centredLeft);
    g.setColour (PrepLook::dim);
    g.setFont (FontOptions (12.0f));
    g.drawText ("Makes pitch-shifted Melodyne harmonies sound sung, ready for ReSing", header, Justification::topLeft);
    g.setColour (PrepLook::accent);
    g.fillRect (20, 60, getWidth() - 40, 1);

    for (auto& s : sections)
    {
        g.setColour (PrepLook::panel);
        g.fillRoundedRectangle (s.area.toFloat(), 8.0f);
        g.setColour (PrepLook::panelEdge);
        g.drawRoundedRectangle (s.area.toFloat().reduced (0.5f), 8.0f, 1.0f);
        if (s.title.isNotEmpty())
        {
            g.setColour (PrepLook::accent);
            g.setFont (FontOptions (12.0f, Font::bold));
            g.drawText (s.title, s.area.withHeight (28).withTrimmedLeft (14), Justification::centredLeft);
        }
    }

    auto lamp = [&g] (Rectangle<int> r, const String& name, float lvl, bool present)
    {
        const auto dot = r.removeFromLeft (14).withSizeKeepingCentre (10, 10).toFloat();
        const float a = present ? jlimit (0.0f, 1.0f, 0.25f + lvl * 4.0f) : 0.1f;
        g.setColour (present ? Colour (0xff7bd88f).withAlpha (a) : PrepLook::dim.withAlpha (0.3f));
        g.fillEllipse (dot);
        g.setColour (PrepLook::dim);
        g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText (name, r.withTrimmedLeft (4), Justification::centredLeft);
    };
    lamp (harmLamp, "HARMONY IN", shownHarm, true);
    lamp (leadLamp, proc.sidechainConnected.load() ? "LEAD (SIDECHAIN)" : "LEAD: NOT CONNECTED", shownLead, proc.sidechainConnected.load());
}

void HarmonyPrepEditor::resized()
{
    sections.clear();
    constexpr int slotH = 112, pad = 12;
    const int fullW = getWidth() - 32;

    {
        auto hr = Rectangle<int> (getWidth() - 400, 16, 380, 28);
        presetBox.setBounds (hr.removeFromRight (310));
        presetLabel.setBounds (hr.withTrimmedRight (8));
    }

    // ---- workflow panel
    {
        Rectangle<int> area (16, 72, fullW, 116);
        sections.push_back ({ {}, area });
        auto r = area.reduced (14, 12);
        auto row = r.removeFromTop (34);
        captureBtn.setBounds (row.removeFromLeft (140).reduced (2, 0));
        processBtn.setBounds (row.removeFromLeft (120).reduced (2, 0));
        cancelBtn.setBounds (row.removeFromLeft (96).reduced (2, 0));
        row.removeFromLeft (16);
        originalBtn.setBounds (row.removeFromLeft (100).reduced (2, 0));
        preppedBtn.setBounds (row.removeFromLeft (100).reduced (2, 0));
        clearBtn.setBounds (row.removeFromRight (80).reduced (2, 0));
        exportBtn.setBounds (row.removeFromRight (110).reduced (2, 0));
        dragTile.setBounds (row.removeFromRight (170).reduced (2, 0));
        r.removeFromTop (8);
        auto lamps = r.removeFromTop (20);
        harmLamp = lamps.removeFromLeft (130);
        leadLamp = lamps.removeFromLeft (200);
        keyLabel.setBounds (lamps.removeFromRight (260));
        dirtyLabel.setBounds (lamps);
        r.removeFromTop (6);
        auto bottom = r.removeFromTop (22);
        progressBar.setBounds (bottom.removeFromRight (260).reduced (0, 2));
        statusLabel.setBounds (bottom);
    }

    auto layoutRow = [&] (Rectangle<int> area, const String& title, std::initializer_list<const char*> ids)
    {
        sections.push_back ({ title, area });
        auto inner = area.reduced (pad, 0).withTrimmedTop (32).withHeight (slotH + 20);
        int total = 0;
        for (auto* id : ids) total += widgets.count (id) ? jmax (96, widgets[id]->w + 16) : 96;
        inner = inner.withSizeKeepingCentre (jmin (inner.getWidth(), total), inner.getHeight());
        for (auto* id : ids)
        {
            if (auto it = widgets.find (id); it != widgets.end())
            {
                auto slot = inner.removeFromLeft (jmax (96, it->second->w + 16));
                it->second->label.setBounds (slot.removeFromTop (18));
                it->second->comp->setBounds (slot.withSizeKeepingCentre (it->second->w, it->second->h).translated (0, -12));
            }
            else
            {
                auto slot = inner.removeFromLeft (96);
                auto& k = *byId[id];
                k.label.setBounds (slot.removeFromTop (18));
                k.slider.setBounds (slot.reduced (4, 0));
            }
        }
    };

    const int rowH = 172, y1 = 200, y2 = y1 + rowH + 12, y3 = y2 + rowH + 12;
    const int keyW = 300;
    layoutRow ({ 16, y1, fullW - keyW - 12, rowH }, "PITCH", { "transition", "vibrato", "drift", "dips", "snap" });
    layoutRow ({ 16 + fullW - keyW, y1, keyW, rowH }, "KEY", { "keyroot", "scale" });

    const int outW = 200;
    layoutRow ({ 16, y2, fullW - outW - 12, rowH }, "TIMING", { "looseness", "push", "variation" });
    {
        auto v = byId["variation"]->slider.getBounds();
        newVariation.setBounds (v.getRight() + 6, v.getCentreY() - 24, 56, 26);
    }
    layoutRow ({ 16 + fullW - outW, y2, outW, rowH }, "OUTPUT", { "output" });

    layoutRow ({ 16, y3, fullW, rowH }, "VOICE",
               { "source", "formant", "smoothing", "air", "breath", "jitter", "shimmer", "blend" });
}
