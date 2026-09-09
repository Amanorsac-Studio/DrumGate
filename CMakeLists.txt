cmake_minimum_required(VERSION 3.22)
project(DrumGate VERSION 1.2.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(JUCE_PATH "C:/JUCE" CACHE PATH "Location of the JUCE SDK")
add_subdirectory("${JUCE_PATH}" JUCE)

juce_add_plugin(DrumGate
    VERSION ${PROJECT_VERSION}
    COMPANY_NAME "Amanorsac Studio"
    BUNDLE_ID studio.amanorsac.drumgate
    PLUGIN_MANUFACTURER_CODE Amnr
    PLUGIN_CODE Dg01
    FORMATS VST3 Standalone
    PRODUCT_NAME "Amanorsac Drum Gate"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header(DrumGate)
juce_add_binary_data(BrandAssets SOURCES
    Assets/amanorsac-logo.png
    Assets/Inter.ttf
    Assets/JetBrainsMono.ttf)

target_sources(DrumGate PRIVATE Source/Plugin.cpp Source/Standalone.cpp)
target_compile_definitions(DrumGate PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
target_link_libraries(DrumGate
    PRIVATE BrandAssets juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags)

enable_testing()

# Headless DSP tests: no JUCE dependency, so they build and run anywhere.
add_executable(GateTests Tests/GateTests.cpp)
add_test(NAME GateDSP COMMAND GateTests)

# In-process integration test: renders audio, drives the editor, writes docs/interface.png.
juce_add_console_app(GateValidation PRODUCT_NAME "Gate Validation")
juce_generate_juce_header(GateValidation)
target_sources(GateValidation PRIVATE Tests/Host.cpp)
target_include_directories(GateValidation PRIVATE "${CMAKE_BINARY_DIR}/DrumGate_artefacts/JuceLibraryCode")
target_compile_definitions(GateValidation PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(GateValidation PRIVATE BrandAssets juce::juce_audio_utils)
add_test(NAME GateIntegration COMMAND GateValidation "${CMAKE_CURRENT_SOURCE_DIR}/docs/interface.png")
