cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Version minimale de macOS")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Binaire universel" FORCE)
endif()

project(Ondes VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE : dossier local si fourni (-DJUCE_DIR=...), sinon téléchargé
if(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.6
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(ONDES_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND ONDES_FORMATS AU)
endif()

juce_add_plugin(Ondes
    COMPANY_NAME "Strangelove"
    COMPANY_WEBSITE ""
    BUNDLE_ID "com.strangelove.ondes"
    PLUGIN_MANUFACTURER_CODE Stlv
    PLUGIN_CODE Ondm
    PRODUCT_NAME "Ondes"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    FORMATS ${ONDES_FORMATS})

target_sources(Ondes PRIVATE
    Source/OndesEngine.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(Ondes PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

if(MSVC)
    target_compile_options(Ondes PRIVATE /utf-8)
endif()

target_link_libraries(Ondes
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

