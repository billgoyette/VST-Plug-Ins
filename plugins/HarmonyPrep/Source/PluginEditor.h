#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

class PrepLook : public juce::LookAndFeel_V4
{
public:
    PrepLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;

    static const juce::Colour bg, panel, panelEdge, accent, cream, dim, well, red;
};

// "DRAG TO TRACK": drag the prepped harmony from here onto a DAW track.
class DragTile : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<juce::File()> getFile;   // writes / returns the WAV (may be invalid)
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { pending = juce::File(); repaint(); }
    void enablementChanged() override { repaint(); }
private:
    juce::File pending;
    bool dragging = false;
};

class HarmonyPrepEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit HarmonyPrepEditor (HarmonyPrepProcessor&);
    ~HarmonyPrepEditor() override;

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
    struct Widget
    {
        juce::Label label;
        juce::Component* comp = nullptr;
        int w = 80, h = 26;
    };

    Knob& addKnob (const juce::String& id, const juce::String& text, const juce::String& tip);
    void addCombo (const juce::String& id, const juce::String& text, juce::ComboBox& box, int w, const juce::String& tip);
    void doExport();

    HarmonyPrepProcessor& proc;
    PrepLook look;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::map<juce::String, Knob*> byId;
    std::map<juce::String, std::unique_ptr<Widget>> widgets;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAtts;

    juce::ComboBox snapBox, keyBox, scaleBox, sourceBox, presetBox;
    juce::Label presetLabel;
    juce::TextButton newVariation { "NEW" };

    juce::TextButton captureBtn { "CAPTURE" }, processBtn { "PROCESS" }, cancelBtn { "CANCEL" },
                     originalBtn { "ORIGINAL" }, preppedBtn { "PREPPED" }, exportBtn { "EXPORT..." }, clearBtn { "CLEAR" };
    std::unique_ptr<juce::ParameterAttachment> monitorAtt;
    DragTile dragTile;
    juce::Label statusLabel, keyLabel, dirtyLabel;
    double progressValue = 0.0;
    juce::ProgressBar progressBar { progressValue };
    std::unique_ptr<juce::FileChooser> chooser;
    float shownLead = 0.0f, shownHarm = 0.0f;
    juce::String exportNote;
    juce::uint32 exportNoteTime = 0;

    juce::TooltipWindow tooltips { this, 500 };

    struct Section { juce::String title; juce::Rectangle<int> area; };
    std::vector<Section> sections;
    juce::Rectangle<int> leadLamp, harmLamp;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HarmonyPrepEditor)
};
