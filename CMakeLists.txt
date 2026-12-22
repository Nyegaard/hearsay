cmake_minimum_required(VERSION 3.22)
project(Hearsay VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(PLUGIN_FORMATS VST3 AU Standalone)
else()
    set(PLUGIN_FORMATS VST3 Standalone)
endif()

juce_add_plugin(Hearsay
    COMPANY_NAME "Hearsay"
    PRODUCT_NAME "Hearsay"
    PLUGIN_MANUFACTURER_CODE Hrsy
    PLUGIN_CODE Hsay
    FORMATS ${PLUGIN_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    BUNDLE_ID io.github.nyegaard.hearsay
    VST3_CATEGORIES Instrument Synth)

set(HEARSAY_SOURCES Source/Engine.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Scene.cpp Source/Panels.cpp Source/Look.cpp)
target_sources(Hearsay PRIVATE ${HEARSAY_SOURCES})
target_compile_definitions(Hearsay PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Hearsay
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# The village and its sound, without a window: checks both, and writes what it sounds like
juce_add_console_app(LifeTest PRODUCT_NAME "LifeTest")
target_sources(LifeTest PRIVATE Tools/LifeTest.cpp Source/Engine.cpp)
target_compile_definitions(LifeTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(LifeTest
    PRIVATE juce::juce_audio_basics juce::juce_audio_formats
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# The whole plugin with a pretend host and mouse: checks it and saves pictures of the window
juce_add_console_app(ShotTest PRODUCT_NAME "ShotTest")
target_sources(ShotTest PRIVATE Tools/ShotTest.cpp ${HEARSAY_SOURCES})
target_compile_definitions(ShotTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="Hearsay" JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(ShotTest
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
