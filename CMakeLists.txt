cmake_minimum_required(VERSION 3.22)
project(UNPEU VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)

option(UNPEU_BUILD_PLUGIN "Build the plugin" ON)
option(UNPEU_BUILD_RENDER "Build the headless screenshot / test renderer" OFF)

if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(UNPEU_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp)

if(UNPEU_BUILD_PLUGIN)
    juce_add_plugin(UNPEU
        COMPANY_NAME "UnPeu"
        BUNDLE_ID "com.unpeu.clipper"
        PLUGIN_MANUFACTURER_CODE Upeu
        PLUGIN_CODE Upcl
        FORMATS AU VST3 Standalone
        PRODUCT_NAME "UN PEU"
        AU_MAIN_TYPE kAudioUnitType_Effect
        VST3_CATEGORIES Fx Distortion Dynamics
        IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(UNPEU PRIVATE ${UNPEU_SOURCES})
    target_compile_definitions(UNPEU PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(UNPEU PRIVATE juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
endif()

if(UNPEU_BUILD_RENDER)
    juce_add_console_app(UnPeuRender PRODUCT_NAME "UnPeuRender")
    target_sources(UnPeuRender PRIVATE ${UNPEU_SOURCES} Source/Render.cpp)
    target_compile_definitions(UnPeuRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 UNPEU_RENDER=1
        JucePlugin_Name="UN PEU" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0 JucePlugin_ProducesMidiOutput=0
        JucePlugin_IsMidiEffect=0 JucePlugin_EditorRequiresKeyboardFocus=0)
    target_link_libraries(UnPeuRender PRIVATE juce::juce_audio_processors juce::juce_audio_formats juce::juce_gui_basics juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
endif()
