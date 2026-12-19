cmake_minimum_required(VERSION 3.22)

project(VelvetFuzz VERSION 0.1.0)

include(FetchContent)

# JUCE is fetched automatically during configuration; no local JUCE install needed.
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_binary_data(VelvetFuzzAssets
    SOURCES
        Assets/velvet_fuzz_panel.png
)

juce_add_plugin(VelvetFuzz
    COMPANY_NAME "Velvet Audio"
    BUNDLE_ID "com.velvetaudio.velvetfuzz"
    PLUGIN_MANUFACTURER_CODE Vltf
    PLUGIN_CODE Vfz1
    FORMATS VST3 Standalone
    PRODUCT_NAME "Velvet Fuzz"
    DESCRIPTION "Vintage-inspired fuzz and distortion for guitar"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

juce_generate_juce_header(VelvetFuzz)

target_sources(VelvetFuzz PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
)

target_compile_features(VelvetFuzz PRIVATE cxx_std_17)

target_compile_definitions(VelvetFuzz PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(VelvetFuzz PRIVATE
    VelvetFuzzAssets
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
