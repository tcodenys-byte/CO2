cmake_minimum_required(VERSION 3.22)

project(CO2 VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    # static runtime so the .vst3 has no VC++ redistributable dependency
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(CO2_ENGINE_SOURCES
    Source/engine/Params.cpp
    Source/engine/Dsp.cpp
    Source/engine/Osc.cpp
    Source/engine/Filter.cpp
    Source/engine/Fx.cpp
    Source/engine/Engine.cpp)

# -DCO2_TESTS=ON builds tools/render_test (renders .syx patches to WAV, no JUCE)
option(CO2_TESTS "Build the engine render test" OFF)
if(CO2_TESTS)
    add_executable(render_test tools/render_test.cpp ${CO2_ENGINE_SOURCES})
    target_include_directories(render_test PRIVATE Source)
endif()

# --------------------------------------------------------------------- JUCE
set(CO2_JUCE_PATH "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(CO2_JUCE_PATH)
    add_subdirectory(${CO2_JUCE_PATH} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.10
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(juce)
endif()

option(CO2_STANDALONE "Also build a standalone app (testing)" OFF)
set(CO2_FORMATS VST3)
if(CO2_STANDALONE)
    list(APPEND CO2_FORMATS Standalone)
endif()

juce_add_plugin(CO2
    COMPANY_NAME                "byte"
    COMPANY_COPYRIGHT           "byte"
    BUNDLE_ID                   com.byte.co2
    PLUGIN_MANUFACTURER_CODE    Byte
    PLUGIN_CODE                 Co2b
    PRODUCT_NAME                "CO2"
    DESCRIPTION                 "8-voice experimental digital synthesizer"
    FORMATS                     ${CO2_FORMATS}
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES             Instrument Synth
    COPY_PLUGIN_AFTER_BUILD     FALSE)

target_sources(CO2 PRIVATE
    ${CO2_ENGINE_SOURCES}
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/ui/Controls.cpp
    Source/ui/Faceplate.cpp)

target_include_directories(CO2 PRIVATE Source)

target_compile_definitions(CO2 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(CO2
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
