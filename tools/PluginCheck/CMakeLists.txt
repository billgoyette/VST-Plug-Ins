# Small VST3 host used by CI to load each built plug-in the way a DAW does.
juce_add_console_app(PluginCheck PRODUCT_NAME "PluginCheck")
target_sources(PluginCheck PRIVATE main.cpp)
target_compile_definitions(PluginCheck PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1)
target_link_libraries(PluginCheck PRIVATE juce::juce_audio_processors juce::juce_gui_basics
                      PUBLIC juce::juce_recommended_config_flags)
