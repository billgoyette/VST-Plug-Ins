juce_add_plugin(VocalStrip
    COMPANY_NAME             "Bill Goyette"
    PLUGIN_MANUFACTURER_CODE Bgoy
    PLUGIN_CODE              VcSt
    PRODUCT_NAME             "Vocal Strip"
    VERSION                  1.2.0
    FORMATS                  VST3
    IS_SYNTH                 FALSE
    NEEDS_MIDI_INPUT         FALSE
    NEEDS_MIDI_OUTPUT        FALSE
    IS_MIDI_EFFECT           FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD  FALSE        # CI can't write to Program Files
    VST3_CATEGORIES          Fx Dynamics EQ)

target_sources(VocalStrip PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(VocalStrip PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(VocalStrip
    PRIVATE
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
