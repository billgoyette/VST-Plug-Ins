#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

//==============================================================================
class VocalLook : public juce::LookAndFeel_V4
{
public:
    VocalLook();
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
    ReductionMeter (juce::String name, std::atomic<float>& source, float fullScaleDb)
        : title (std::move (name)), src (source), scale (fullScaleDb) {}
    void tick();
    void paint (juce::Graphics&) override;

private:
    juce::String title;
    std::atomic<float>& src;
    float scale = 12.0f, shown = 0.0f, peakHold = 0.0f;
    int holdCounter = 0;
};

//==============================================================================
class VocalStripEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VocalStripEditor (VocalStripProcessor&);
    ~VocalStripEditor() override;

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

    // A non-knob control placed in a knob slot (combo box or toggle button).
    struct Widget
    {
        juce::Label label;
        juce::Component* comp = nullptr;
        int w = 70, h = 26;
    };

    Knob& addKnob (const juce::String& paramId, const juce::String& text);
    void addWidget (const juce::String& id, const juce::String& text, juce::Component& c, int w, int h);
    void placeKnob (Knob&, juce::Rectangle<int> slot);
    void styleSectionLabel (juce::Label&, const juce::String& text);
    void showMic (int index);
    void refreshSetupButtons();

    VocalStripProcessor& proc;
    VocalLook look;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::map<juce::String, Knob*> byId;
    std::map<juce::String, std::unique_ptr<Widget>> widgets;

    // Setup panel
    juce::Label micLabel, corrLabel, voiceLabel, styleLabel, setupInfo;
    std::array<juce::TextButton, vsdsp::kNumMics> micButtons;
    std::unique_ptr<juce::ParameterAttachment> micAttachment;
    juce::Slider corrSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> corrAttachment;
    std::array<juce::TextButton, 2> voiceButtons;
    std::array<juce::TextButton, 3> styleButtons;
    juce::TextButton undoButton { "UNDO" };

    // Non-knob controls
    juce::ComboBox hpfSlope, dsMode;
    juce::TextButton gateOn { "GATE" }, dsListen { "LISTEN" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> hpfSlopeAtt, dsModeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> gateOnAtt, dsListenAtt;

    juce::ComboBox presetBox;
    juce::Label presetLabel, laterNote;

    ReductionMeter gateMeter, comp1Meter, deEssMeter, comp2Meter;
    juce::TooltipWindow tooltips { this, 400 };

    struct Section { juce::String title; juce::Rectangle<int> area; };
    std::vector<Section> sections;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalStripEditor)
};
