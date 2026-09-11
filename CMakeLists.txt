cmake_minimum_required(VERSION 3.22)
project(DrumGate VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

if (WIN32)
    set(JUCE_DEFAULT_PATH "C:/JUCE")
else()
    set(JUCE_DEFAULT_PATH "${CMAKE_CURRENT_SOURCE_DIR}/JUCE")
endif()
set(JUCE_PATH "${JUCE_DEFAULT_PATH}" CACHE PATH "Location of the JUCE SDK")
add_subdirectory("${JUCE_PATH}" JUCE)

if (APPLE)
    set(DRUMGATE_FORMATS AU VST3 Standalone)
else()
    set(DRUMGATE_FORMATS VST3 Standalone)
endif()

juce_add_plugin(DrumGate
    VERSION ${PROJECT_VERSION}
    COMPANY_NAME "Amanorsac Studio"
    COMPANY_WEBSITE "https://github.com/Amanorsac-Studio/DrumGate"
    BUNDLE_ID studio.amanorsac.afdgate
    PLUGIN_MANUFACTURER_CODE Amnr
    PLUGIN_CODE Afdg
    FORMATS ${DRUMGATE_FORMATS}
    PRODUCT_NAME "AFD Gate"
    DESCRIPTION "Amanorsac Frequency Dependent Gate"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    AU_SANDBOX_SAFE TRUE
    # macOS only; ignored elsewhere.
    # The hardened runtime is required for notarisation, and the audio-input
    # entitlement is required because the standalone opens a capture device.
    HARDENED_RUNTIME_ENABLED TRUE
    HARDENED_RUNTIME_OPTIONS "com.apple.security.device.audio-input"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "AFD Gate needs audio input so it can gate a live source."
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header(DrumGate)
juce_add_binary_data(BrandAssets SOURCES
    Assets/amanorsac-logo.png
    Assets/Inter.ttf
    Assets/JetBrainsMono.ttf)

target_sources(DrumGate PRIVATE Source/Plugin.cpp)
target_compile_definitions(DrumGate PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(DrumGate
    PRIVATE BrandAssets juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags)

# The standalone replaces JUCE's wrapper window, which carries an Options button
# and a muted-input banner that do not belong on a finished product.
target_sources(DrumGate PRIVATE Source/Standalone.cpp)
target_compile_definitions(DrumGate PUBLIC JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)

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
