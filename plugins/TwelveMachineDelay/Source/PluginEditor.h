#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

class PedalLook : public juce::LookAndFeel_V4
{
public:
    PedalLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    static const juce::Colour bg, chassis, edge, accent, cream, dim, screen, screenText;
};

class TwelveMachineEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TwelveMachineEditor (TwelveMachineProcessor&);
    ~TwelveMachineEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void updateForMachine (int m);

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    void setupKnob (Knob&, const char* paramId, const juce::String& text);
    void placeKnob (Knob&, juce::Rectangle<int> slot);
    juce::String machineValueText (const char* which, double v) const;

    TwelveMachineProcessor& proc;
    PedalLook look;
    int shownMachine = -1;

    std::array<juce::TextButton, tmd::kNumMachines> machineButtons;
    std::unique_ptr<juce::ParameterAttachment> machineAtt;

    Knob time, repeats, mix, filter, grit, speed, depth, p1, p2;
    juce::TextButton syncButton { "SYNC" };
    juce::ComboBox divisionBox, presetBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> divAtt;
    juce::Label presetLabel;

    juce::Rectangle<int> selectorArea, screenArea, knobArea;
    juce::String screenTitle, screenTime, screenInfo;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TwelveMachineEditor)
};
