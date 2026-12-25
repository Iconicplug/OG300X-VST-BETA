cmake_minimum_required(VERSION 3.22)

# Runtime estático en Windows: el .vst3 no depende de ninguna redistribuible de VC++
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" CACHE STRING "" FORCE)

# macOS: binario universal (Apple Silicon + Intel). 11.0 es el minimo valido para la parte arm64.
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
endif()

project(OG300X VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(OG_BUILD_TOOLS "Compila herramientas de desarrollo (render de preview + test del motor)" OFF)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.18-security
    GIT_SHALLOW    ON)
FetchContent_MakeAvailable(JUCE)

if(APPLE)
    set(OG_FORMATS VST3 AU Standalone)     # AU para Logic / GarageBand
else()
    set(OG_FORMATS VST3 Standalone)
endif()

juce_add_plugin(OG300X
    COMPANY_NAME               "ICONICO"
    COMPANY_WEBSITE            "https://github.com/ICONICO"
    PRODUCT_NAME               "OG-300X"
    DESCRIPTION                "OG-300X Analog Guitar Synthesizer"
    BUNDLE_ID                  com.iconico.og300x
    PLUGIN_MANUFACTURER_CODE   Icon
    PLUGIN_CODE                Og3x
    FORMATS                    ${OG_FORMATS}
    AU_MAIN_TYPE               kAudioUnitType_Effect
    VST3_CATEGORIES            Fx Synth
    IS_SYNTH                   FALSE
    NEEDS_MIDI_INPUT           FALSE
    NEEDS_MIDI_OUTPUT          FALSE
    IS_MIDI_EFFECT             FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD    FALSE)

target_sources(OG300X PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/CustomLookAndFeel.h
    Source/SynthEngine.cpp
    Source/SynthEngine.h
    Source/PresetManager.cpp
    Source/PresetManager.h)

juce_add_binary_data(OG300XAssets SOURCES Assets/logo.png)
set_target_properties(OG300XAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

target_compile_definitions(OG300X PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(OG300X
    PRIVATE
        OG300XAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

if(OG_BUILD_TOOLS)
    juce_add_console_app(OG300XPreview PRODUCT_NAME "OG300XPreview")
    target_sources(OG300XPreview PRIVATE tools/PreviewRender.cpp)
    target_include_directories(OG300XPreview PRIVATE Source)
    target_link_libraries(OG300XPreview PRIVATE OG300X juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    target_compile_definitions(OG300XPreview PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)

    juce_add_console_app(OG300XEngineTest PRODUCT_NAME "OG300XEngineTest")
    target_sources(OG300XEngineTest PRIVATE tools/EngineTest.cpp)
    target_include_directories(OG300XEngineTest PRIVATE Source)
    target_link_libraries(OG300XEngineTest PRIVATE OG300X juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    target_compile_definitions(OG300XEngineTest PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
endif()
