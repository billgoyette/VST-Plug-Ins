#include "PluginEditor.h"

using namespace juce;

const Colour BankLook::bg         { 0xff111315 };
const Colour BankLook::body       { 0xff24282c };
const Colour BankLook::edge       { 0xff3d444b };
const Colour BankLook::accent     { 0xffffb347 };   // delay
const Colour BankLook::revAccent  { 0xff8fb8ff };   // reverb
const Colour BankLook::cream      { 0xffeef0f2 };
const Colour BankLook::dim        { 0xff98a2ab };
const Colour BankLook::screen     { 0xff0c0f12 };
const Colour BankLook::screenText { 0xffffd28a };

BankLook::BankLook()
{
    setColour (Slider::textBoxTextColourId, cream);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Label::textColourId, dim);
    setColour (ComboBox::backgroundColourId, bg);
    setColour (ComboBox::outlineColourId, edge);
    setColour (ComboBox::textColourId, cream);
    setColour (ComboBox::arrowColourId, accent);
    setColour (PopupMenu::backgroundColourId, body);
    setColour (PopupMenu::textColourId, cream);
    setColour (PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.35f));
    setColour (PopupMenu::highlightedTextColourId, cream);
    setColour (TextButton::textColourOffId, dim);
    setColour (TextButton::textColourOnId, bg);
}

void BankLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                 float startAngle, float endAngle, Slider& slider)
{
    const auto b = Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const auto colour = slider.findColour (Slider::rotarySliderFillColourId);

    Path track;
    track.addCentredArc (c.x, c.y, radius - 2, radius - 2, 0, startAngle, endAngle, true);
    g.setColour (bg);
    g.strokePath (track, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));
    if (pos > 0.001f)
    {
        Path v;
        v.addCentredArc (c.x, c.y, radius - 2, radius - 2, 0, startAngle, angle, true);
        g.setColour (colour.withAlpha (slider.isEnabled() ? 1.0f : 0.35f));
        g.strokePath (v, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    const float kr = radius * 0.72f;
    g.setGradientFill (ColourGradient (Colour (0xff4c535a), c.x, c.y - kr, Colour (0xff191c1f), c.x, c.y + kr, false));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.0f);
    Path p;
    p.addRoundedRectangle (-1.5f, -kr + 3, 3.0f, kr * 0.55f, 1.5f);
    g.setColour (cream.withAlpha (slider.isEnabled() ? 1.0f : 0.4f));
    g.fillPath (p, AffineTransform::rotation (angle).translated (c.x, c.y));
}

void BankLook::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool hi, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const auto on = b.findColour (TextButton::buttonOnColourId);
    g.setColour (b.getToggleState() ? on : bg);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (hi || down ? on : edge.brighter (0.2f));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

//==============================================================================
EchoBankEditor::EchoBankEditor (EchoBankProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);

    auto* modelParam = proc.apvts.getParameter ("model");
    // use the value handed to the callback: the stored parameter may not be updated yet
    modelAtt = std::make_unique<ParameterAttachment> (*modelParam, [this] (float v) { refreshModel (roundToInt (v)); });
    auto setModel = [this] (int idx) { if (modelAtt) modelAtt->setValueAsCompleteGesture ((float) idx); };

    for (auto* b : { &mk2Button, &legacyButton })
    {
        b->setColour (TextButton::buttonOnColourId, BankLook::accent);
        addAndMakeVisible (*b);
    }
    mk2Button.onClick = [this, setModel] { if (shownModel >= 15) setModel (shownModel - 15); };
    legacyButton.onClick = [this, setModel] { if (shownModel >= 0 && shownModel < 15) setModel (shownModel + 15); };
    for (int i = 0; i < 15; ++i)
    {
        auto& b = modelButtons[(size_t) i];
        b.setColour (TextButton::buttonOnColourId, BankLook::accent);
        b.onClick = [this, i, setModel] { setModel ((shownModel >= 15 ? 15 : 0) + i); };
        addAndMakeVisible (b);
    }

    setupKnob (time, "time", "TIME", BankLook::accent);
    setupKnob (repeats, "repeats", "REPEATS", BankLook::accent);
    setupKnob (tweak, "tweak", "TWEAK", BankLook::accent);
    setupKnob (tweez, "tweez", "TWEEZ", BankLook::accent);
    setupKnob (mix, "mix", "MIX", BankLook::accent);
    tweak.slider.textFromValueFunction = [this] (double v)
    {
        auto params = proc.buildParams();
        params.model = shownModel;
        params.tweak = (float) v;
        const double second = (params.sync && ebk::hasSecondTime (shownModel)) ? proc.dsp.secondMs (params) : 0.0;
        return String (ebk::tweakText (shownModel, true, v, second));
    };
    tweez.slider.textFromValueFunction = [this] (double v) { return String (ebk::tweakText (shownModel, false, v, 0)); };

    syncButton.setClickingTogglesState (true);
    syncButton.setColour (TextButton::buttonOnColourId, BankLook::accent);
    addAndMakeVisible (syncButton);
    syncAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "sync", syncButton);
    for (int i = 0; i < ebk::kNumSubdivs; ++i) subdivBox.addItem (ebk::subdivName (i), i + 1);
    subdivBox.setJustificationType (Justification::centred);
    addAndMakeVisible (subdivBox);
    subdivAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "subdiv", subdivBox);

    // reverb
    for (int i = 0; i < ebk::kNumReverbs; ++i) reverbBox.addItem (ebk::reverbName (i), i + 1);
    reverbBox.setJustificationType (Justification::centred);
    reverbBox.setColour (ComboBox::arrowColourId, BankLook::revAccent);
    addAndMakeVisible (reverbBox);
    reverbAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "reverb", reverbBox);
    setupKnob (rDecay, "rdecay", "DECAY", BankLook::revAccent);
    setupKnob (rTweak, "rtweak", "PREDELAY", BankLook::revAccent);
    setupKnob (rMix, "rmix", "REVERB MIX", BankLook::revAccent);
    rTweak.slider.textFromValueFunction = [this] (double v) { return String (ebk::reverbTweakText (shownReverb, v)); };

    const char* routes[] = { "REVERB > DELAY", "PARALLEL", "DELAY > REVERB" };
    auto* routeParam = proc.apvts.getParameter ("routing");
    for (int i = 0; i < 3; ++i)
    {
        auto& b = routeButtons[(size_t) i];
        b.setButtonText (routes[i]);
        b.setColour (TextButton::buttonOnColourId, BankLook::revAccent);
        b.onClick = [this, i] { if (routeAtt) routeAtt->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    routeAtt = std::make_unique<ParameterAttachment> (*routeParam, [this] (float v)
    {
        for (int i = 0; i < 3; ++i) routeButtons[(size_t) i].setToggleState (i == roundToInt (v), dontSendNotification);
    });
    routeAtt->sendInitialUpdate();
    for (auto* l : { &reverbLabel, &routeLabel })
    {
        l->setFont (FontOptions (11.5f, Font::bold));
        l->setColour (Label::textColourId, BankLook::cream);
        l->setJustificationType (Justification::centred);
        addAndMakeVisible (*l);
    }
    reverbLabel.setText ("REVERB", dontSendNotification);
    routeLabel.setText ("ROUTING", dontSendNotification);

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.onChange = [this] { const int idx = presetBox.getSelectedId() - 1; if (idx >= 0) proc.setCurrentProgram (idx); };
    addAndMakeVisible (presetBox);
    presetLabel.setText ("PRESET", dontSendNotification);
    presetLabel.setFont (FontOptions (11.0f, Font::bold));
    presetLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (presetLabel);

    setSize (980, 720);
    refreshModel (roundToInt (proc.apvts.getRawParameterValue ("model")->load()));
    startTimerHz (20);
    timerCallback();
}

EchoBankEditor::~EchoBankEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void EchoBankEditor::setupKnob (Knob& k, const char* id, const String& text, Colour colour)
{
    k.slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 110, 18);
    k.slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    k.slider.setColour (Slider::rotarySliderFillColourId, colour);
    k.slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    addAndMakeVisible (k.slider);
    k.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.slider);
    if (auto* param = proc.apvts.getParameter (id))
        k.slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    k.label.setText (text, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (FontOptions (11.5f, Font::bold));
    k.label.setColour (Label::textColourId, BankLook::cream);
    addAndMakeVisible (k.label);
}

void EchoBankEditor::placeKnob (Knob& k, Rectangle<int> slot)
{
    k.label.setBounds (slot.removeFromTop (20));
    k.slider.setBounds (slot.reduced (8, 0));
}

void EchoBankEditor::refreshModel (int model)
{
    const int m = jlimit (0, ebk::kNumModels - 1, model);
    shownModel = m;
    const bool legacy = m >= 15;
    mk2Button.setToggleState (! legacy, dontSendNotification);
    legacyButton.setToggleState (legacy, dontSendNotification);
    for (int i = 0; i < 15; ++i)
    {
        auto& b = modelButtons[(size_t) i];
        b.setButtonText (String (ebk::modelInfo ((legacy ? 15 : 0) + i).name).toUpperCase());
        b.setToggleState ((legacy ? 15 : 0) + i == m, dontSendNotification);
    }
    const auto& info = ebk::modelInfo (m);
    tweak.label.setText (info.tweak, dontSendNotification);
    tweez.label.setText (info.tweez, dontSendNotification);
    tweak.slider.updateText();
    tweez.slider.updateText();
    scrTitle = String (legacy ? "LEGACY  " : "MkII  ") + String (info.name).toUpperCase();
    scrKnobs = String ("Tweak: ") + String (info.tweak).toLowerCase() + "    Tweez: " + String (info.tweez).toLowerCase();
    scrAbout = info.about;
    repaint();
}

void EchoBankEditor::timerCallback()
{
    const auto p = proc.buildParams();
    const bool synced = p.sync;
    subdivBox.setEnabled (synced);
    subdivBox.setAlpha (synced ? 1.0f : 0.4f);
    time.slider.setEnabled (! synced);

    // the second-time read-out depends on Sync and tempo too
    const bool secSync = synced && ebk::hasSecondTime (shownModel);
    const String twLabel = secSync ? (shownModel == ebk::CrissCross ? "B TIME (SYNC)" : "RIGHT TIME (SYNC)")
                                   : String (ebk::modelInfo (shownModel).tweak);
    if (tweak.label.getText() != twLabel) tweak.label.setText (twLabel, dontSendNotification);
    const double bpmNow = proc.hostBpm.load();
    if (synced != lastSynced || std::abs (bpmNow - lastBpm) > 0.01) { tweak.slider.updateText(); lastSynced = synced; lastBpm = bpmNow; }

    const double ms = proc.dsp.effectiveMs (p);
    String t = ms >= 1000 ? String (ms / 1000.0, 2) + " s" : String (ms, ms < 100 ? 1 : 0) + " ms";
    if (synced) t = String (ebk::subdivName (p.subdiv)) + " = " + t;
    t += "  @ " + String (proc.hostBpm.load(), 1) + " BPM";
    if (t != scrTime) { scrTime = t; repaint (screenArea); }

    const int rv = p.reverb;
    if (rv != shownReverb)
    {
        shownReverb = rv;
        rTweak.label.setText (ebk::reverbTweakName (rv), dontSendNotification);
        rTweak.slider.updateText();
        const bool on = rv != ebk::RevOff;
        for (auto* k : { &rDecay, &rTweak, &rMix }) k->slider.setEnabled (on);
        for (auto& b : routeButtons) b.setEnabled (on);
    }

    const int id = proc.getCurrentProgram() + 1;
    if (presetBox.getSelectedId() != id) presetBox.setSelectedId (id, dontSendNotification);
}

void EchoBankEditor::paint (Graphics& g)
{
    g.fillAll (BankLook::bg);
    auto bodyR = getLocalBounds().reduced (10).toFloat();
    g.setGradientFill (ColourGradient (BankLook::body.brighter (0.06f), 0, bodyR.getY(), BankLook::body.darker (0.2f), 0, bodyR.getBottom(), false));
    g.fillRoundedRectangle (bodyR, 14.0f);
    g.setColour (BankLook::edge);
    g.drawRoundedRectangle (bodyR.reduced (0.5f), 14.0f, 1.5f);

    auto header = getLocalBounds().reduced (30, 0).removeFromTop (64);
    g.setColour (BankLook::cream);
    g.setFont (FontOptions (22.0f, Font::bold));
    g.drawText ("ECHO BANK", header.removeFromTop (40).withTrimmedTop (14), Justification::centredLeft);
    g.setColour (BankLook::dim);
    g.setFont (FontOptions (12.0f));
    g.drawText ("30 delay models + 15 reverbs", header, Justification::topLeft);

    // screen
    g.setColour (BankLook::screen);
    g.fillRoundedRectangle (screenArea.toFloat(), 6.0f);
    g.setColour (BankLook::edge.darker (0.4f));
    g.drawRoundedRectangle (screenArea.toFloat(), 6.0f, 1.5f);
    auto s = screenArea.reduced (14, 8);
    auto top = s.removeFromTop (26);
    g.setColour (BankLook::screenText);
    g.setFont (FontOptions (Font::getDefaultMonospacedFontName(), 19.0f, Font::bold));
    g.drawText (scrTitle, top, Justification::centredLeft);
    g.setFont (FontOptions (Font::getDefaultMonospacedFontName(), 14.0f, Font::plain));
    g.drawText (scrTime, top, Justification::centredRight);
    g.setColour (BankLook::screenText.withAlpha (0.85f));
    g.setFont (FontOptions (12.5f));
    g.drawText (scrKnobs, s.removeFromTop (20), Justification::centredLeft);
    g.setColour (BankLook::screenText.withAlpha (0.65f));
    g.drawFittedText (scrAbout, s, Justification::centredLeft, 1);

    // section frames
    auto frame = [&g] (Rectangle<int> r, const String& title, Colour c)
    {
        g.setColour (BankLook::bg.withAlpha (0.35f));
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
        g.setColour (BankLook::edge);
        g.drawRoundedRectangle (r.toFloat(), 8.0f, 1.0f);
        g.setColour (c);
        g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (title, r.withHeight (26).withTrimmedLeft (12), Justification::centredLeft);
    };
    frame (delayArea, "DELAY", BankLook::accent);
    frame (reverbArea, "REVERB", BankLook::revAccent);
}

void EchoBankEditor::resized()
{
    presetBox.setBounds (getWidth() - 330, 24, 290, 26);
    presetLabel.setBounds (getWidth() - 400, 24, 66, 26);

    // bank buttons + 15 model buttons (3 rows of 5)
    selectorArea = { 30, 76, getWidth() - 60, 126 };
    auto sel = selectorArea;
    auto bankCol = sel.removeFromLeft (110);
    mk2Button.setBounds (bankCol.removeFromTop (60).reduced (3));
    legacyButton.setBounds (bankCol.removeFromTop (60).reduced (3));
    sel.removeFromLeft (10);
    const int bw = sel.getWidth() / 5;
    for (int row = 0; row < 3; ++row)
    {
        auto r = sel.removeFromTop (42);
        for (int c = 0; c < 5; ++c) modelButtons[(size_t) (row * 5 + c)].setBounds (r.removeFromLeft (bw).reduced (3));
    }

    screenArea = { 30, 210, getWidth() - 60, 86 };

    delayArea = { 30, 306, getWidth() - 60, 196 };
    auto d = delayArea.withTrimmedTop (28).reduced (8, 4);
    const int w = d.getWidth() / 5;
    auto timeSlot = d.removeFromLeft (w);
    placeKnob (time, timeSlot.removeFromTop (128));
    auto syncRow = timeSlot.withHeight (28).reduced (6, 0);
    syncButton.setBounds (syncRow.removeFromLeft (62));
    subdivBox.setBounds (syncRow.reduced (4, 0));
    for (auto* k : { &repeats, &tweak, &tweez, &mix })
        placeKnob (*k, d.removeFromLeft (w).withHeight (128));

    reverbArea = { 30, 512, getWidth() - 60, 190 };
    auto r = reverbArea.withTrimmedTop (28).reduced (8, 4);
    auto typeCol = r.removeFromLeft (w);
    reverbLabel.setBounds (typeCol.removeFromTop (20));
    reverbBox.setBounds (typeCol.removeFromTop (30).reduced (6, 0));
    placeKnob (rDecay, r.removeFromLeft (w).withHeight (128));
    placeKnob (rTweak, r.removeFromLeft (w).withHeight (128));
    placeKnob (rMix, r.removeFromLeft (w).withHeight (128));
    auto routeCol = r;
    routeLabel.setBounds (routeCol.removeFromTop (20));
    for (auto& b : routeButtons) b.setBounds (routeCol.removeFromTop (34).reduced (6, 3));
}
