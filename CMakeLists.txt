cmake_minimum_required(VERSION 3.22)
project(ALJMusic VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                     GIT_TAG 8.0.8 GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ALJVocalHarmonizer
    PRODUCT_NAME "ALJ Music Vocal Harmonizer"
    COMPANY_NAME "ALJ Music"
    PLUGIN_MANUFACTURER_CODE Aljm
    PLUGIN_CODE Aljh
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx
    MICROPHONE_PERMISSION_ENABLED TRUE)

target_sources(ALJVocalHarmonizer PRIVATE
    Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/CustomLookAndFeel.cpp)
target_compile_definitions(ALJVocalHarmonizer PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
if(MSVC)
    target_compile_options(ALJVocalHarmonizer PUBLIC /utf-8)
endif()
target_link_libraries(ALJVocalHarmonizer
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
