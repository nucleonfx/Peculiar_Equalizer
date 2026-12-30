cmake_minimum_required(VERSION 3.22)

# universal binary on macOS (must be set before project())
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

project(PeculiarEqualizer VERSION 1.0.0 LANGUAGES C CXX)     # C is needed by JUCE

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)                   # a debug build is far too slow to play through
endif()
option(PLUG_AVX2 "Use AVX2 and FMA on Intel and AMD processors (2013 and later)" ON)
option(PLUG_BUILD_PLUGIN "Build the plugin (needs JUCE)" ON)
option(PLUG_BUILD_TOOLS "Build the headless editor renderer and the plugin check" OFF)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    # standard conforming templates and lambdas
    add_compile_options(/utf-8 /permissive- /Zc:lambda /Zc:__cplusplus)
    if(PLUG_AVX2)
        add_compile_options(/arch:AVX2)
    endif()
elseif(PLUG_AVX2 AND NOT APPLE AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
    add_compile_options(-mavx2 -mfma)               # macOS: NEON on Apple silicon, plain SSE2 on Intel
endif()

enable_testing()
add_executable(engine_test tests/engine_test.cpp)
add_test(NAME engine_test COMMAND engine_test)

if(NOT PLUG_BUILD_PLUGIN)
    return()
endif()

set(JUCE_PATH "" CACHE PATH "Local JUCE checkout; downloaded if empty")
if(JUCE_PATH)
    add_subdirectory("${JUCE_PATH}" juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.18-security
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_binary_data(PlugData SOURCES Resources/fonts/PanelText.ttf Resources/fonts/PanelName.ttf Resources/fonts/PanelModel.ttf)
set_target_properties(PlugData PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(PLUG_FORMATS VST3)
if(APPLE)
    list(APPEND PLUG_FORMATS AU)
endif()

juce_add_plugin(PeculiarEqualizer
    COMPANY_NAME "Nucleon FX"
    BUNDLE_ID "com.nucleonfx.peculiarequalizer"              # this and the two codes must never change: DAW projects depend on them
    PLUGIN_MANUFACTURER_CODE Nufx
    PLUGIN_CODE Peq4
    PRODUCT_NAME "Peculiar Equalizer"
    FORMATS ${PLUG_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx EQ
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)

set(PLUG_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Relief.cpp)
target_sources(PeculiarEqualizer PRIVATE ${PLUG_SOURCES})
target_compile_definitions(PeculiarEqualizer PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(PeculiarEqualizer
    PRIVATE PlugData juce::juce_audio_processors
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
if(APPLE)
    target_link_options(PeculiarEqualizer PRIVATE -Wl,-dead_strip -Wl,-x)     # leaves unused library code and local symbols out
endif()

if(PLUG_BUILD_TOOLS)                              # developer tools, see docs/start.md
    foreach(tool render_editor)
        juce_add_console_app(${tool})
        target_sources(${tool} PRIVATE tools/juce/${tool}.cpp ${PLUG_SOURCES})
        target_compile_definitions(${tool} PRIVATE
            JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
            JucePlugin_VersionString="${PROJECT_VERSION}")
        target_link_libraries(${tool} PRIVATE PlugData juce::juce_audio_processors juce::juce_recommended_config_flags)
    endforeach()
endif()
