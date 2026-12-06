juce_add_plugin(TwelveMachineDelay
    COMPANY_NAME             "Bill Goyette"
    PLUGIN_MANUFACTURER_CODE Bgoy
    PLUGIN_CODE              T12d
    PRODUCT_NAME             "Twelve Machine Delay"
    VERSION                  1.0.0
    FORMATS                  VST3
    IS_SYNTH                 FALSE
    NEEDS_MIDI_INPUT         FALSE
    NEEDS_MIDI_OUTPUT        FALSE
    IS_MIDI_EFFECT           FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD  FALSE        # CI can't write to Program Files
    VST3_CATEGORIES          Fx Delay)

target_sources(TwelveMachineDelay PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(TwelveMachineDelay PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(TwelveMachineDelay
    PRIVATE
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
