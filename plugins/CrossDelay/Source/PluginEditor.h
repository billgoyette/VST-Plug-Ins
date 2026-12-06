#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

//==============================================================================
class DelayLook : public juce::LookAndFeel_V4
{
public:
    DelayLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;

    static const juce::Colour bg, panel, panelEdge, accent, cream, dim, well;
};

//==============================================================================
// Little animated picture of the two lines feeding each other.
class LoopView : public juce::Component
{
public:
    void set (float fb, float cross, float loopGain, bool limited, float msA, float msB);
    void paint (juce::Graphics&) override;
private:
    float fb = 0, cross = 0, gain = 0, msA = 0, msB = 0;
    bool limited = false;
};

//==============================================================================
class CrossDelayEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CrossDelayEditor (CrossDelayProcessor&);
    ~CrossDelayEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider;
        juce::Label  label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    Knob& addKnob (const juce::String& paramId, const juce::String& text);
    void placeKnob (Knob&, juce::Rectangle<int> slot);

    struct DelayPanel
    {
        juce::TextButton sync { "SYNC" };
        juce::ComboBox division;
        juce::Label readout;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> divAttachment;
        Knob* time = nullptr;
        juce::String syncId;
    };
    void setupDelayPanel (DelayPanel&, const juce::String& suffix);
    void layoutDelayPanel (DelayPanel&, juce::Rectangle<int> inner);

    CrossDelayProcessor& proc;
    DelayLook look;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::map<juce::String, Knob*> byId;
    DelayPanel panelA, panelB;
    LoopView loopView;

    juce::ComboBox presetBox;
    juce::Label presetLabel, tempoLabel;

    struct Section { juce::String title; juce::Rectangle<int> area; };
    std::vector<Section> sections;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CrossDelayEditor)
};
