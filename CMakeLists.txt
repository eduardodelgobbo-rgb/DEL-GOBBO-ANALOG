cmake_minimum_required(VERSION 3.22)

# Deben definirse antes de project()
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.11" CACHE STRING "macOS minimo")
set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "Arquitecturas de macOS")

project(DelGobboAnalog VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Windows: runtime estatico, no hace falta instalar el redistribuible de Visual C++
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.17-security
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(DelGobboAnalog
    PRODUCT_NAME               "Del Gobbo Analog"
    COMPANY_NAME               "Del Gobbo"
    BUNDLE_ID                  com.delgobbo.analog
    PLUGIN_MANUFACTURER_CODE   Dgbb
    PLUGIN_CODE                Dga1
    FORMATS                    VST3 AU          # AU solo se genera en macOS (para DP 9)
    VST3_CATEGORIES            Fx Distortion
    AU_MAIN_TYPE               kAudioUnitType_Effect
    IS_SYNTH                   FALSE
    NEEDS_MIDI_INPUT           FALSE
    NEEDS_MIDI_OUTPUT          FALSE
    COPY_PLUGIN_AFTER_BUILD    FALSE)

target_sources(DelGobboAnalog PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(DelGobboAnalog PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(DelGobboAnalog
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

enable_testing()
add_executable(dsp_tests Tests/dsp_tests.cpp)
add_test(NAME dsp COMMAND dsp_tests)
