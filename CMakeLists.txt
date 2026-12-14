cmake_minimum_required(VERSION 3.22)
project(unexrock VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# Everything in Assets/ is embedded into the plugin (custom 128x128 sprites: girl_0.png.. zombie_0.png..)
file(GLOB ASSET_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Assets/*)
juce_add_binary_data(unexrock_assets SOURCES ${ASSET_FILES})
set_target_properties(unexrock_assets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

juce_add_plugin(unexrock
    COMPANY_NAME "prodbyunexx"
    PRODUCT_NAME "unexrock"
    PLUGIN_NAME "unexrock"
    DESCRIPTION "unexrock (@prodbyunexx) - nuclear 808"
    PLUGIN_MANUFACTURER_CODE Unex
    PLUGIN_CODE Uxrk
    FORMATS VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Instrument Synth
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(unexrock PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PixelArt.cpp)

target_compile_definitions(unexrock PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(unexrock
    PRIVATE
        unexrock_assets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
