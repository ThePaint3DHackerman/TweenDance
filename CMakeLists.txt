cmake_minimum_required(VERSION 3.22)
project(TweenDance VERSION 1.2.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.8
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(TweenDance
    COMPANY_NAME                "TweenPose"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    PLUGIN_MANUFACTURER_CODE    TwPs
    PLUGIN_CODE                 TwDn
    FORMATS                     VST3 Standalone
    PRODUCT_NAME                "TweenDance"
    NEEDS_WEB_BROWSER           TRUE
    NEEDS_WEBVIEW2              TRUE
)

juce_add_binary_data(TweenDanceAssets
    SOURCES
        ui/index.html
        ui/three.js
        ui/GLTFLoader.js
        ui/TestbiBasic.glb
)

target_sources(TweenDance
    PRIVATE
        Source/PluginProcessor.h
        Source/PluginProcessor.cpp
        Source/PluginEditor.h
        Source/PluginEditor.cpp
)

target_compile_definitions(TweenDance
    PUBLIC
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        $<$<BOOL:${WIN32}>:JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1>
)

target_link_libraries(TweenDance
    PRIVATE
        TweenDanceAssets
        juce::juce_audio_utils
        juce::juce_gui_extra
        $<$<BOOL:${WIN32}>:dwmapi>
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
