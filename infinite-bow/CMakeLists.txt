cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")

project(InfiniteBow VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(IB_BUILD_TESTS "Build the headless render test and the VST3 host check" ON)

# JUCE is fetched at configure time. To build offline, point at a local checkout:
#   -DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.9
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

set(IB_FORMATS VST3 Standalone)

# One plugin, numbered 1.x.x, that updates in place: never change its name, plugin
# code or bundle id. A change to the sound is a new sound version (see
# Source/PluginConfig.h), so old projects keep the sound they were made with.
function(ib_add_plugin target product_name plugin_code bundle_id variant)
    juce_add_plugin(${target}
        PRODUCT_NAME              "${product_name}"
        COMPANY_NAME              "Infinite Bow"
        BUNDLE_ID                 "${bundle_id}"
        PLUGIN_MANUFACTURER_CODE  Ifbw
        PLUGIN_CODE               ${plugin_code}
        FORMATS                   ${IB_FORMATS}
        IS_SYNTH                  FALSE
        NEEDS_MIDI_INPUT          FALSE
        NEEDS_MIDI_OUTPUT         FALSE
        IS_MIDI_EFFECT            FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        VST3_CATEGORIES           Fx
        COPY_PLUGIN_AFTER_BUILD   FALSE)

    target_sources(${target} PRIVATE
        Source/PitchTracker.cpp
        Source/BowEngine.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)

    target_compile_definitions(${target} PUBLIC
        IB_VARIANT=${variant}
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

    target_link_libraries(${target}
        PRIVATE
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    if(IB_BUILD_TESTS)
        juce_add_console_app(${target}RenderTest)
        target_sources(${target}RenderTest PRIVATE Tests/RenderTest.cpp)
        target_include_directories(${target}RenderTest PRIVATE Source)
        target_link_libraries(${target}RenderTest PRIVATE
            ${target}
            juce::juce_audio_utils)
    endif()
endfunction()

ib_add_plugin(InfiniteBow "Infinite Bow" Ibw1 "com.infinitebow.plugin" 0)

if(IB_BUILD_TESTS)
    # Loads a built .vst3 through JUCE's VST3 host, the way a DAW would.
    juce_add_console_app(InfiniteBowHostCheck)
    target_sources(InfiniteBowHostCheck PRIVATE Tests/HostCheck.cpp)
    target_compile_definitions(InfiniteBowHostCheck PRIVATE
        JUCE_PLUGINHOST_VST3=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(InfiniteBowHostCheck PRIVATE
        juce::juce_audio_utils
        juce::juce_recommended_config_flags)
    add_dependencies(InfiniteBowHostCheck InfiniteBow_VST3)

    # Moves an earlier build's saved projects into this one and compares the sound, sample for sample.
    juce_add_console_app(InfiniteBowCompatCheck)
    target_sources(InfiniteBowCompatCheck PRIVATE Tests/CompatCheck.cpp)
    target_compile_definitions(InfiniteBowCompatCheck PRIVATE
        JUCE_PLUGINHOST_VST3=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(InfiniteBowCompatCheck PRIVATE
        juce::juce_audio_utils
        juce::juce_recommended_config_flags)
endif()
