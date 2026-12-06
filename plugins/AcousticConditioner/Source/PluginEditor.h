#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

//==============================================================================
class ConditionerLook : public juce::LookAndFeel_V4
{
public:
    ConditionerLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;

    static const juce::Colour bg, panel, panelEdge, accent, cream, dim, meterBg;
};

//==============================================================================
class ReductionMeter : public juce::Component
{
public:
    ReductionMeter (juce::String name, std::atomic<float>& source) : title (std::move (name)), src (source) {}
    void tick();
    void paint (juce::Graphics&) override;

private:
    juce::String title;
    std::atomic<float>& src;
    float shown = 0.0f, peakHold = 0.0f;
    int holdCounter = 0;
};

//==============================================================================
class LearnStatusView : public juce::Component, public juce::SettableTooltipClient
{
public:
    void set (const juce::String& text, float progress, bool listening);
    void paint (juce::Graphics&) override;
private:
    juce::String message;
    float prog = 0.0f;
    bool active = false;
};

//==============================================================================
class AcousticConditionerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AcousticConditionerEditor (AcousticConditionerProcessor&);
    ~AcousticConditionerEditor() override;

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

    AcousticConditionerProcessor& proc;
    ConditionerLook look;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::map<juce::String, Knob*> byId;

    juce::TextButton polarity { "POLARITY" };
    juce::Label polarityLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> polarityAttachment;

    // Source selector strip
    std::array<juce::TextButton, 4> sourceButtons;
    juce::Label sourceLabel, sourceInfo, voicingLabel;
    juce::Slider voicingSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> voicingAttachment;
    std::unique_ptr<juce::ParameterAttachment> sourceAttachment;
    void showSource (int index);

    // Auto Learn
    juce::Label learnLabel;
    juce::ComboBox learnTarget;
    juce::TextButton learnButton { "LEARN" }, undoButton { "UNDO" };
    LearnStatusView learnStatus;
    juce::TooltipWindow tooltips { this, 400 };
    void updateLearnUi();

    juce::ComboBox satType;
    juce::Label satTypeLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> satTypeAttachment;

    juce::ComboBox presetBox;
    juce::Label presetLabel;

    ReductionMeter boomMeter, quackMeter, compMeter;

    struct Section { juce::String title; juce::Rectangle<int> area; };
    std::vector<Section> sections;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AcousticConditionerEditor)
};
