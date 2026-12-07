#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

class BankLook : public juce::LookAndFeel_V4
{
public:
    BankLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    static const juce::Colour bg, body, edge, accent, revAccent, cream, dim, screen, screenText;
};

class EchoBankEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EchoBankEditor (EchoBankProcessor&);
    ~EchoBankEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshModel (int model);

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    void setupKnob (Knob&, const char* id, const juce::String& text, juce::Colour colour);
    void placeKnob (Knob&, juce::Rectangle<int> slot);

    EchoBankProcessor& proc;
    BankLook look;
    int shownModel = -1, shownReverb = -1;
    bool lastSynced = false;
    double lastBpm = 0.0;

    juce::TextButton mk2Button { "MkII" }, legacyButton { "LEGACY" };
    std::array<juce::TextButton, 15> modelButtons;
    std::unique_ptr<juce::ParameterAttachment> modelAtt;

    Knob time, repeats, tweak, tweez, mix;
    juce::TextButton syncButton { "SYNC" };
    juce::ComboBox subdivBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> subdivAtt;

    juce::ComboBox reverbBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> reverbAtt;
    Knob rDecay, rTweak, rMix;
    std::array<juce::TextButton, 3> routeButtons;
    std::unique_ptr<juce::ParameterAttachment> routeAtt;
    juce::Label reverbLabel, routeLabel;

    juce::ComboBox presetBox;
    juce::Label presetLabel;

    juce::Rectangle<int> selectorArea, screenArea, delayArea, reverbArea;
    juce::String scrTitle, scrTime, scrKnobs, scrAbout;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EchoBankEditor)
};
