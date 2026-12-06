#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

//==============================================================================
class FourLook : public juce::LookAndFeel_V4
{
public:
    FourLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;

    static const juce::Colour bg, panel, panelEdge, accentL, accentR, cream, dim, well;
};

//==============================================================================
class PatternView : public juce::Component
{
public:
    void setData (std::vector<float> l, std::vector<float> r, double windowMs, double bpm);
    void paint (juce::Graphics&) override;
private:
    std::vector<float> envL, envR;
    double winMs = 1000.0, bpm = 120.0;
};

//==============================================================================
class FourLineEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FourLineEditor (FourLineProcessor&);
    ~FourLineEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPattern (bool force);

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    void setupKnob (Knob&, const juce::String& paramId, const juce::String& text, juce::Colour colour);
    void placeKnob (Knob&, juce::Rectangle<int> slot);

    struct DelayBlock
    {
        juce::Label title, readout;
        juce::ComboBox division;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> divAtt;
        Knob fb, level;
        juce::Rectangle<int> area;
    };
    void setupBlock (DelayBlock&, int index, const juce::String& title, juce::Colour colour);
    void layoutBlock (DelayBlock&, juce::Rectangle<int> r);

    FourLineProcessor& proc;
    FourLook look;
    PatternView pattern;
    std::array<DelayBlock, fld::kDelays> blocks;
    Knob cross, modDepth, modRate, mix;

    std::array<juce::TextButton, 3> typeButtons;
    std::unique_ptr<juce::ParameterAttachment> typeAtt;
    juce::Label typeInfo;

    juce::ComboBox presetBox;
    juce::Label presetLabel, tempoLabel;

    struct Section { juce::String title; juce::Rectangle<int> area; juce::Colour colour; };
    std::vector<Section> sections;
    juce::Rectangle<int> crossArea;

    double lastSignature = -1.0;
    int countdown = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FourLineEditor)
};
