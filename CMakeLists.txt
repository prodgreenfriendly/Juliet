cmake_minimum_required(VERSION 3.22)

project(Juliet VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Runtime estático en MSVC: el .vst3 no necesita el redistribuible de Visual C++.
cmake_policy(SET CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.18-security
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Juliet
    PRODUCT_NAME "Juliet"
    COMPANY_NAME "prodgreenfriendly"
    BUNDLE_ID com.prodgreenfriendly.juliet
    PLUGIN_MANUFACTURER_CODE Pgfr
    PLUGIN_CODE Jlt1
    FORMATS VST3
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Synth
    COPY_PLUGIN_AFTER_BUILD FALSE)

set(JULIET_SYNTH_SOURCES
    Source/Synth/Wavetable.cpp
    Source/Synth/Voice.cpp
    Source/Synth/SynthEngine.cpp)

target_sources(Juliet PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    ${JULIET_SYNTH_SOURCES})

target_compile_definitions(Juliet PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Juliet
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Prueba del motor de sonido (sin interfaz ni host).
juce_add_console_app(JulietTests)
target_sources(JulietTests PRIVATE Tests/SmokeTest.cpp ${JULIET_SYNTH_SOURCES})
target_compile_definitions(JulietTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(JulietTests
    PRIVATE
        juce::juce_audio_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
