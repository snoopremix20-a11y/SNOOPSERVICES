cmake_minimum_required(VERSION 3.22)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(SNOOPMASTER VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    add_compile_options(/utf-8)
endif()

if(JUCE_DIR_LOCAL)
    add_subdirectory(${JUCE_DIR_LOCAL} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.18-security
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(SnoopMaster
    PRODUCT_NAME "SNOOPSERVICES MASTER"
    COMPANY_NAME "SnoopServices"
    PLUGIN_MANUFACTURER_CODE Snop
    PLUGIN_CODE Snms
    FORMATS VST3
    VST3_CATEGORIES Fx
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

set(SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp)
set(DEFINES JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_MODAL_LOOPS_PERMITTED=1)

target_sources(SnoopMaster PRIVATE ${SOURCES})
target_compile_definitions(SnoopMaster PUBLIC ${DEFINES})
target_link_libraries(SnoopMaster
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

option(SNOOP_TESTS "Compilar las pruebas" ON)
if(SNOOP_TESTS)
    juce_add_console_app(MasterTests)
    target_sources(MasterTests PRIVATE Tests/Smoke.cpp ${SOURCES})
    target_compile_definitions(MasterTests PRIVATE ${DEFINES})
    target_link_libraries(MasterTests PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
