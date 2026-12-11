cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
project(EazyTune VERSION 1.4.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Formatos: VST3 siempre; AU en macOS; AAX (Pro Tools) si se indica el AAX SDK:
#   cmake ... -DEAZYTUNE_AAX_SDK=/ruta/al/aax-sdk
set(EAZYTUNE_FORMATS VST3)
if(APPLE)
    list(APPEND EAZYTUNE_FORMATS AU)
endif()
if(EAZYTUNE_AAX_SDK)
    if(EXISTS "${EAZYTUNE_AAX_SDK}/Interfaces/AAX.h")
        juce_set_aax_sdk_path("${EAZYTUNE_AAX_SDK}")
        list(APPEND EAZYTUNE_FORMATS AAX)
        message(STATUS "Eazy Tune: AAX enabled (${EAZYTUNE_AAX_SDK})")
    else()
        message(FATAL_ERROR "EAZYTUNE_AAX_SDK does not point to an AAX SDK: ${EAZYTUNE_AAX_SDK}")
    endif()
endif()

juce_add_plugin(EazyTune
    COMPANY_NAME "Eazy Audio"
    BUNDLE_ID "com.eazyaudio.eazytune"
    PLUGIN_MANUFACTURER_CODE Ezau
    PLUGIN_CODE Eztu
    FORMATS ${EAZYTUNE_FORMATS}
    PRODUCT_NAME "Eazy Tune"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx "Pitch Shift"
    AAX_IDENTIFIER com.eazyaudio.eazytune
    AAX_CATEGORY AAX_ePlugInCategory_PitchShift
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_AUTO_MANIFEST FALSE)

set(EAZYTUNE_SOURCES Source/PitchCorrector.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/EazyLookAndFeel.cpp)
target_sources(EazyTune PRIVATE ${EAZYTUNE_SOURCES})
target_include_directories(EazyTune PRIVATE Source)

# Versión de prueba de 14 días: cmake -DEAZY_TRIAL=ON. EAZY_BUY_URL = página de compra que abre el botón.
option(EAZY_TRIAL "Build the 14-day trial edition" OFF)
set(EAZY_BUY_URL "https://payhip.com" CACHE STRING "Store page opened by the trial's BUY button")
if(EAZY_TRIAL)
    target_compile_definitions(EazyTune PUBLIC EAZY_TRIAL=1 EAZY_BUY_URL="${EAZY_BUY_URL}")
    add_compile_definitions(EAZY_TRIAL=1 EAZY_BUY_URL="${EAZY_BUY_URL}")
endif()
target_compile_definitions(EazyTune PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(EazyTune
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

option(EAZYTUNE_BUILD_TESTS "Build DSP test" OFF)
if(EAZYTUNE_BUILD_TESTS)
    juce_add_console_app(CorrectorTest PRODUCT_NAME "CorrectorTest")
    target_sources(CorrectorTest PRIVATE tests/CorrectorTest.cpp Source/PitchCorrector.cpp)
    target_include_directories(CorrectorTest PRIVATE Source)
    target_compile_definitions(CorrectorTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(CorrectorTest PRIVATE juce::juce_dsp juce::juce_recommended_config_flags)

    juce_add_console_app(FileProbe PRODUCT_NAME "FileProbe")
    target_sources(FileProbe PRIVATE tests/FileProbe.cpp Source/PitchCorrector.cpp)
    target_include_directories(FileProbe PRIVATE Source)
    target_compile_definitions(FileProbe PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(FileProbe PRIVATE juce::juce_audio_formats juce::juce_dsp juce::juce_recommended_config_flags)

    juce_add_console_app(MidBench PRODUCT_NAME "MidBench")
    target_sources(MidBench PRIVATE tests/MidBench.cpp Source/PitchCorrector.cpp)
    target_include_directories(MidBench PRIVATE Source)
    target_compile_definitions(MidBench PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(MidBench PRIVATE juce::juce_audio_formats juce::juce_dsp juce::juce_recommended_config_flags)
endif()

option(EAZYTUNE_BUILD_SNAPSHOT "Build UI snapshot tool" OFF)
if(EAZYTUNE_BUILD_SNAPSHOT)
    juce_add_console_app(Snapshot PRODUCT_NAME "Snapshot")
    target_sources(Snapshot PRIVATE tests/Snapshot.cpp ${EAZYTUNE_SOURCES})
    target_include_directories(Snapshot PRIVATE Source)
    target_compile_definitions(Snapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Eazy Tune" JucePlugin_VersionString="1.4.0")
    target_link_libraries(Snapshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)

    juce_add_console_app(Demo PRODUCT_NAME "Demo")
    target_sources(Demo PRIVATE tests/Demo.cpp ${EAZYTUNE_SOURCES})
    target_include_directories(Demo PRIVATE Source)
    target_compile_definitions(Demo PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Eazy Tune" JucePlugin_VersionString="1.4.0")
    target_link_libraries(Demo PRIVATE juce::juce_audio_formats juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
