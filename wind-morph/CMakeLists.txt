cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")

project(WindMorph VERSION 5.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(WM_BUILD_TESTS "Build the headless tests" ON)

# JUCE is fetched at configure time. To build offline, point it at a local
# checkout: -DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.9
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

set(WM_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND WM_FORMATS AU)
endif()

# Every version of the plugin is built from the same sources; WM_VARIANT selects
# which one (see Source/PluginConfig.h). Each has its own plugin code and bundle
# id, so a host lists them as separate plugins and old projects keep working.
function(wm_add_plugin target product_name plugin_code bundle_id variant)
    juce_add_plugin(${target}
        PRODUCT_NAME              "${product_name}"
        COMPANY_NAME              "Wind Morph"
        BUNDLE_ID                 "${bundle_id}"
        PLUGIN_MANUFACTURER_CODE  Wmph
        PLUGIN_CODE               ${plugin_code}
        FORMATS                   ${WM_FORMATS}
        IS_SYNTH                  TRUE
        NEEDS_MIDI_INPUT          TRUE
        NEEDS_MIDI_OUTPUT         FALSE
        IS_MIDI_EFFECT            FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        VST3_CATEGORIES           Instrument Synth
        AU_MAIN_TYPE              kAudioUnitType_MusicDevice
        COPY_PLUGIN_AFTER_BUILD   FALSE)

    target_sources(${target} PRIVATE
        Source/WindModel.cpp
        Source/Instruments.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)

    target_compile_definitions(${target} PUBLIC
        WM_VARIANT=${variant}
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

    if(WM_BUILD_TESTS)
        # Sound, morphing, patches, state and the editor, without a host.
        juce_add_console_app(${target}RenderTest)
        target_sources(${target}RenderTest PRIVATE Tests/RenderTest.cpp)
        target_include_directories(${target}RenderTest PRIVATE Source)
        target_link_libraries(${target}RenderTest PRIVATE
            ${target}
            juce::juce_audio_utils)

        # Loads the built .vst3 through JUCE's VST3 host, the way a DAW would.
        juce_add_console_app(${target}HostCheck)
        target_sources(${target}HostCheck PRIVATE Tests/HostCheck.cpp)
        target_compile_definitions(${target}HostCheck PRIVATE
            JUCE_PLUGINHOST_VST3=1
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0)
        target_link_libraries(${target}HostCheck PRIVATE
            juce::juce_audio_utils
            juce::juce_recommended_config_flags)
        add_dependencies(${target}HostCheck ${target}_VST3)
    endif()
endfunction()

wm_add_plugin(WindMorph  "Wind Morph"   Wmp1 "com.windmorph.plugin"  0)
wm_add_plugin(WindMorph2 "Wind Morph 2" Wmp2 "com.windmorph.plugin2" 1)
wm_add_plugin(WindMorph3 "Wind Morph 3" Wmp3 "com.windmorph.plugin3" 2)
wm_add_plugin(WindMorph4 "Wind Morph 4" Wmp4 "com.windmorph.plugin4" 3)
wm_add_plugin(WindMorph5 "Wind Morph 5" Wmp5 "com.windmorph.plugin5" 4)
