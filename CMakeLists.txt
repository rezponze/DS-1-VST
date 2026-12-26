cmake_minimum_required(VERSION 3.22)
project(TangerineDS VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)

add_subdirectory(libs/JUCE)

juce_add_plugin(TangerineDS
    COMPANY_NAME "DIY Audio"
    BUNDLE_ID "com.diyaudio.tangerineds"
    PLUGIN_MANUFACTURER_CODE Diya
    PLUGIN_CODE Tds1
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "Tangerine DS"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Distortion
    AU_MAIN_TYPE kAudioUnitType_Effect)

# Optional photo skin: drop an 840x1500 image at Resources/pedal.jpg and re-run
# cmake. Without it the editor draws its own skin.
add_library(TangerineDSSkin INTERFACE)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Resources/pedal.jpg")
    juce_add_binary_data(TangerineDSAssets SOURCES Resources/pedal.jpg)
    target_link_libraries(TangerineDSSkin INTERFACE TangerineDSAssets)
    target_compile_definitions(TangerineDSSkin INTERFACE TANGERINE_PHOTO_SKIN=1)
endif()

target_sources(TangerineDS PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(TangerineDS PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(TangerineDS
    PRIVATE
        TangerineDSSkin
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Optional: renders the editor to PNGs (cmake -DBUILD_SKIN_SNAPSHOT=ON)
option(BUILD_SKIN_SNAPSHOT "Build the editor snapshot tool" OFF)
if(BUILD_SKIN_SNAPSHOT)
    juce_add_console_app(SkinSnapshot PRODUCT_NAME "SkinSnapshot")
    target_sources(SkinSnapshot PRIVATE tools/SkinSnapshot.cpp
        Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_compile_definitions(SkinSnapshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="Tangerine DS")
    target_link_libraries(SkinSnapshot PRIVATE
        TangerineDSSkin juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()
