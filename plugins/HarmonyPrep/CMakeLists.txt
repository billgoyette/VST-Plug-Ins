juce_add_plugin(HarmonyPrep
    COMPANY_NAME             "Bill Goyette"
    PLUGIN_MANUFACTURER_CODE Bgoy
    PLUGIN_CODE              HmPr
    PRODUCT_NAME             "Harmony Prep"
    VERSION                  1.0.0
    FORMATS                  VST3
    IS_SYNTH                 FALSE
    NEEDS_MIDI_INPUT         FALSE
    NEEDS_MIDI_OUTPUT        FALSE
    IS_MIDI_EFFECT           FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD  FALSE        # CI can't write to Program Files
    VST3_CATEGORIES          Fx Tools)

# WORLD vocoder (M. Morise, modified BSD licence: ThirdParty/World/LICENSE.txt)
set(WORLD_SOURCES
    ThirdParty/World/src/cheaptrick.cpp
    ThirdParty/World/src/common.cpp
    ThirdParty/World/src/d4c.cpp
    ThirdParty/World/src/dio.cpp
    ThirdParty/World/src/fft.cpp
    ThirdParty/World/src/harvest.cpp
    ThirdParty/World/src/matlabfunctions.cpp
    ThirdParty/World/src/stonemask.cpp
    ThirdParty/World/src/synthesis.cpp)
# third-party code: build it quietly
if(MSVC)
    set_source_files_properties(${WORLD_SOURCES} PROPERTIES COMPILE_OPTIONS "/W0")
else()
    set_source_files_properties(${WORLD_SOURCES} PROPERTIES COMPILE_OPTIONS "-w")
endif()

target_sources(HarmonyPrep PRIVATE
    Source/PrepCore.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    ${WORLD_SOURCES})

target_include_directories(HarmonyPrep PRIVATE ThirdParty/World/src)

# the core indexes std::vectors with int throughout
if(NOT MSVC)
    set_source_files_properties(Source/PrepCore.cpp PROPERTIES COMPILE_OPTIONS "-Wno-sign-conversion")
endif()

target_compile_definitions(HarmonyPrep PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(HarmonyPrep
    PRIVATE
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
