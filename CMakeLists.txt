cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version")

project(WindMorph VERSION 1.0.0 LANGUAGES C CXX)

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

juce_add_plugin(WindMorph
    PRODUCT_NAME              "Wind Morph"
    COMPANY_NAME              "Wind Morph"
    BUNDLE_ID                 "com.windmorph.plugin"
    PLUGIN_MANUFACTURER_CODE  Wmph
    PLUGIN_CODE               Wmp1
    FORMATS                   ${WM_FORMATS}
    IS_SYNTH                  TRUE
    NEEDS_MIDI_INPUT          TRUE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES           Instrument Synth
    AU_MAIN_TYPE              kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD   FALSE)

target_sources(WindMorph PRIVATE
    Source/WindModel.cpp
    Source/Instruments.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(WindMorph PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(WindMorph
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

if(WM_BUILD_TESTS)
    # Sound, morphing, patches, state and the editor, without a host.
    juce_add_console_app(WindMorphRenderTest)
    target_sources(WindMorphRenderTest PRIVATE Tests/RenderTest.cpp)
    target_include_directories(WindMorphRenderTest PRIVATE Source)
    target_link_libraries(WindMorphRenderTest PRIVATE
        WindMorph
        juce::juce_audio_utils)

    # Loads the built .vst3 through JUCE's VST3 host, the way a DAW would.
    juce_add_console_app(WindMorphHostCheck)
    target_sources(WindMorphHostCheck PRIVATE Tests/HostCheck.cpp)
    target_compile_definitions(WindMorphHostCheck PRIVATE
        JUCE_PLUGINHOST_VST3=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(WindMorphHostCheck PRIVATE
        juce::juce_audio_utils
        juce::juce_recommended_config_flags)
    add_dependencies(WindMorphHostCheck WindMorph_VST3)
endif()
