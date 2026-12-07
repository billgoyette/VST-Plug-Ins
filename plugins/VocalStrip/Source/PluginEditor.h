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
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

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
// Learn / setup status line: text (two lines max) and a progress bar while listening.
class StatusView : public juce::Component
{
public:
    void set (const juce::String& text, float progress, bool listening);
    void paint (juce::Graphics&) override;

private:
    juce::String text;
    float progress = 0.0f;
    bool listening = false;
};

//==============================================================================
// Everything is laid out at a fixed design size inside `canvas`, which is
// scaled to the editor's size, so the window can be dragged bigger or smaller
// (the corner handle) and keeps its proportions. The size is saved with the
// session.
class VocalStripEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VocalStripEditor (VocalStripProcessor&);
    ~VocalStripEditor() override;

    void resized() override;

    static constexpr int kDesignW = 1180, kDesignH = 564;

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
        int w = 70, h = 22;
    };

    struct Section
    {
        juce::String title;
        juce::Rectangle<int> area;
    };

    // A section in a row: its title, the slot ids, an optional meter and power switch.
    struct Spec
    {
        juce::String title;
        std::vector<juce::String> ids;
        ReductionMeter* meter = nullptr;
        juce::Button* power = nullptr;
    };

    class Canvas : public juce::Component
    {
    public:
        explicit Canvas (VocalStripEditor& e) : ed (e) {}
        void paint (juce::Graphics& g) override { ed.paintCanvas (g); }
    private:
        VocalStripEditor& ed;
    };

    void paintCanvas (juce::Graphics&);
    void layout();
    void layoutRow (int y, const std::vector<Spec>& specs);

    Knob& addKnob (const juce::String& paramId, const juce::String& text, const juce::String& tip = {});
    void addWidget (const juce::String& id, const juce::String& text, juce::Component& c, int w, int h);
    juce::TextButton& addToggle (const juce::String& paramId, const juce::String& text, const juce::String& tip);
    juce::ComboBox& addChoice (const juce::String& paramId, const juce::String& label, const juce::StringArray& items,
                               int w, const juce::String& tip);
    juce::TextButton& addPower (const juce::String& paramId, const juce::String& tip);
    void placeSlot (const juce::String& id, juce::Rectangle<int> slot);
    void styleSectionLabel (juce::Label&, const juce::String& text);
    void showMic (int index);
    void refreshSetupButtons();
    void showLearnReport();
    void dimIds (std::initializer_list<const char*> ids, bool active);

    VocalStripProcessor& proc;
    VocalLook look;
    Canvas canvas { *this };

    std::vector<std::unique_ptr<Knob>> knobs;
    std::map<juce::String, Knob*> byId;
    std::map<juce::String, std::unique_ptr<Widget>> widgets;
    std::vector<std::unique_ptr<juce::TextButton>> buttons;
    std::vector<std::unique_ptr<juce::ComboBox>> combos;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAtts;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAtts;
    std::map<juce::String, juce::Button*> powerById;

    // Setup panel
    juce::Label micLabel, corrLabel, voiceLabel, styleLabel;
    StatusView status;
    juce::TextButton learnButton { "LEARN" }, whyButton { "WHY?" };
    std::array<juce::TextButton, vsdsp::kNumMics> micButtons;
    std::unique_ptr<juce::ParameterAttachment> micAttachment;
    juce::Slider corrSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> corrAttachment;
    std::array<juce::TextButton, 2> voiceButtons;
    std::array<juce::TextButton, 3> styleButtons;
    juce::TextButton undoButton { "UNDO" };

    juce::ComboBox presetBox;
    juce::Label presetLabel, delayInfo;

    ReductionMeter gateMeter, comp1Meter, deEssMeter, comp2Meter, duckMeter;
    juce::TooltipWindow tooltips { this, 400 };

    std::vector<Section> sections;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalStripEditor)
};
