cmake_minimum_required(VERSION 3.22)
project(SevenOpto VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(SevenOpto
    PRODUCT_NAME "7OPTO"
    COMPANY_NAME "7AM"
    PLUGIN_MANUFACTURER_CODE Svam
    PLUGIN_CODE Svop
    FORMATS VST3
    VST3_CATEGORIES Fx Dynamics)

juce_add_binary_data(SevenOptoAssets SOURCES Assets/background.png Assets/in_on.png Assets/out_off.png)
target_sources(SevenOpto PRIVATE Source/Plugin.cpp Source/Editor.cpp)
target_compile_definitions(SevenOpto PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(SevenOpto
    PRIVATE SevenOptoAssets juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
