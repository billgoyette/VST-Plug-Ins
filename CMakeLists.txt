cmake_minimum_required(VERSION 3.22)

project(VSTPlugIns VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Build with the static MSVC runtime so the .vst3 doesn't need a VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE is downloaded at configure time (pinned version), so nothing has to be
# installed or committed. To use a local copy instead:  -DJUCE_DIR=path/to/JUCE
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

# One folder per plug-in. Add new ones here.
add_subdirectory(plugins/AcousticConditioner)
add_subdirectory(plugins/CrossDelay)
add_subdirectory(plugins/FourLineDelay)
add_subdirectory(plugins/TwelveMachineDelay)
add_subdirectory(plugins/EchoBank)
add_subdirectory(plugins/VocalStrip)
add_subdirectory(plugins/HarmonyPrep)

# CI loads every built plug-in with this small host (cmake -DBUILD_PLUGIN_CHECK=ON).
option(BUILD_PLUGIN_CHECK "Build the PluginCheck test host" OFF)
if(BUILD_PLUGIN_CHECK)
    add_subdirectory(tools/PluginCheck)
endif()
