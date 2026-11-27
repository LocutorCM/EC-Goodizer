cmake_minimum_required(VERSION 3.22)
project(ECGoodizer VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ECGoodizer
    COMPANY_NAME "EC Audio"
    BUNDLE_ID "com.ecaudio.goodizer"
    PLUGIN_MANUFACTURER_CODE ECAU
    PLUGIN_CODE EcGd
    FORMATS AU VST3
    PRODUCT_NAME "EC Goodizer"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
)

target_sources(ECGoodizer PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
)

# Generate JuceHeader.h for source files that include it.
juce_generate_juce_header(ECGoodizer)
target_compile_definitions(ECGoodizer PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(ECGoodizer PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_lto_flags
           juce::juce_recommended_warning_flags
)
