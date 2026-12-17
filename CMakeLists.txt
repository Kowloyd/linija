cmake_minimum_required(VERSION 3.22)

# macOS: universal binary (native Apple Silicon arm64 + Intel x86_64). Must be set before project().
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")

project(LINIJA VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
option(LINIJA_BUILD_TESTS "Build the DSP audit and integration tests" OFF)

# JUCE: use ./JUCE if present, otherwise fetch the pinned release
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

#==============================================================================
# Plugin
juce_add_plugin(LINIJA
    COMPANY_NAME "fiftyONE3"
    BUNDLE_ID "com.fiftyone3.linija"
    PLUGIN_MANUFACTURER_CODE F513
    PLUGIN_CODE Lnja
    PRODUCT_NAME "_LINIJA_"
    DESCRIPTION "Digital delay | Pitch and frequency shifter"
    VERSION ${PROJECT_VERSION}
    FORMATS VST3 AU Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Delay Pitch Shift
    AU_MAIN_TYPE kAudioUnitType_MusicEffect)   # effect that receives MIDI (Logic: Audio FX slot, MIDI learn works)

juce_add_binary_data(LinijaData SOURCES
    Resources/Logo.png
    Resources/Montserrat-ExtraBold.ttf
    Resources/Montserrat-SemiBold.ttf
    Resources/Montserrat-Regular.ttf)

target_sources(LINIJA PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(LINIJA PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(LINIJA
    PRIVATE
        LinijaData
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

#==============================================================================
# Tests (cmake -DLINIJA_BUILD_TESTS=ON, then: ctest -C Release --output-on-failure)
if(LINIJA_BUILD_TESTS)
    enable_testing()

    # 1. DSP audit: pure C++, measures delay accuracy, pitch / frequency shift accuracy, filters, CPU at 44.1-192 kHz
    add_executable(linija_dsp_audit tests/dsp_audit.cpp)
    target_include_directories(linija_dsp_audit PRIVATE Source)
    add_test(NAME dsp_audit COMMAND linija_dsp_audit)

    # 2. Integration tests: the real processor + editor (presets, MIDI learn, sync, GUI controls, real-time safety)
    juce_add_console_app(linija_integration_tests PRODUCT_NAME "linija_integration_tests")
    target_sources(linija_integration_tests PRIVATE
        tests/integration.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)
    target_include_directories(linija_integration_tests PRIVATE Source)
    target_compile_definitions(linija_integration_tests PRIVATE
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(linija_integration_tests PRIVATE
        LinijaData
        juce::juce_audio_processors
        juce::juce_gui_basics
        juce::juce_recommended_config_flags)
    add_test(NAME integration COMMAND linija_integration_tests)
endif()
