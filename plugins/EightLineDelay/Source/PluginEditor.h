#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

//==============================================================================
class LineLook : public juce::LookAndFeel_V4
{
public:
    LineLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;

    static const juce::Colour bg, panel, panelEdge, accent, accent2, cream, dim, well;
};

//==============================================================================
// Echo pattern of the current settings: left channel above the centre line,
// right channel below, beat grid from the host tempo.
class PatternView : public juce::Component
{
public:
    void setData (std::vector<float> l, std::vector<float> r, double windowMs, double bpm, double patternMs);
    void paint (juce::Graphics&) override;
private:
    std::vector<float> envL, envR;
    double winMs = 1000.0, bpm = 120.0, patMs = 0.0;
};

//==============================================================================
class BandTab : public juce::Button
{
public:
    BandTab() : juce::Button ("band") {}
    int index = 0;
    bool selected = false, isOn = false;
    juce::String summary;
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

//==============================================================================
class EightLineEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EightLineEditor (EightLineProcessor&);
    ~EightLineEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void selectBand (int b);
    void refreshTabs();
    void refreshPattern (bool force);

    struct Knob
    {
        juce::Slider slider;
        juce::Label  label;
    };
    void setupKnob (Knob&, const juce::String& text);
    void placeKnob (Knob&, juce::Rectangle<int> slot);
    void setupCombo (juce::ComboBox&, juce::Label&, const juce::String& text, const juce::StringArray& items);

    EightLineProcessor& proc;
    LineLook look;
    int selected = 0;

    PatternView pattern;
    std::array<BandTab, eld::kBands> tabs;

    // band editor
    juce::TextButton onButton { "ON" }, phaseButton { "REVERSE" };
    juce::ComboBox inputBox, lineBox, waveBox;
    juce::Label onLabel, inputLabel, lineLabel, phaseLabel, waveLabel, lineNote;
    Knob time, lcf, hcf, fb, tap, speed, depth, pan, level;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::vector<std::unique_ptr<SA>> sliderAtt;
    std::vector<std::unique_ptr<BA>> buttonAtt;
    std::vector<std::unique_ptr<CA>> comboAtt;

    // globals
    juce::TextButton syncButton { "TEMPO SYNC" };
    juce::ComboBox lengthBox, presetBox;
    juce::Label lengthLabel, patternLabel, presetLabel, tempoLabel;
    Knob effect, direct;
    std::unique_ptr<BA> syncAtt;
    std::unique_ptr<CA> lengthAtt;
    std::unique_ptr<SA> effectAtt, directAtt;

    struct Section { juce::String title; juce::Rectangle<int> area; };
    std::vector<Section> sections;
    juce::Rectangle<int> editArea;

    double lastSignature = -1.0;
    int patternCountdown = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EightLineEditor)
};
