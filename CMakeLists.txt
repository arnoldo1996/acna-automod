cmake_minimum_required(VERSION 3.22)

project(ACNA_AUTOMOD VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if (MSVC)
    add_compile_options(/utf-8)
endif()

if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.9
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------------------
# Host-independent core: parameters, generators, lane engine, plugin host.
# These files are compiled into both the plugin and the test executable.
# ---------------------------------------------------------------------------
set(AUTOMOD_SHARED_SOURCES
    Source/Core/Params.cpp
    Source/Core/PresetManager.cpp
    Source/Mod/Generator.cpp
    Source/Mod/LaneEngine.cpp
    Source/Host/PluginHost.cpp
    Source/Plugin/PluginProcessor.cpp
)

set(AUTOMOD_SHARED_HEADERS
    Source/AcnaUserPaths.h
    Source/Core/Constants.h
    Source/Core/ParamIDs.h
    Source/Core/Params.h
    Source/Core/PresetManager.h
    Source/Mod/Generator.h
    Source/Mod/LaneEngine.h
    Source/Host/PluginHost.h
    Source/Plugin/PluginProcessor.h
)

set(AUTOMOD_UI_SOURCES
    Source/Plugin/PluginEditor.cpp
    Source/UI/Theme.cpp
    Source/UI/Widgets.cpp
    Source/UI/LaneStrip.cpp
    Source/UI/BrowserPanel.cpp
    Source/UI/HostWindow.cpp
)

set(AUTOMOD_UI_HEADERS
    Source/Plugin/PluginEditor.h
    Source/UI/Theme.h
    Source/UI/Widgets.h
    Source/UI/LaneStrip.h
    Source/UI/BrowserPanel.h
    Source/UI/HostWindow.h
)

# ---------------------------------------------------------------------------
# Plugin
# ---------------------------------------------------------------------------
juce_add_plugin(ACNA_AUTOMOD
    COMPANY_NAME "ACNA Audio"
    BUNDLE_ID "audio.acna.automod"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Acna
    PLUGIN_CODE AcAm
    PRODUCT_NAME "ACNA AUTOMOD"
    DESCRIPTION "Generative automation engine and VST3 chain host"
    PLUGIN_CATEGORY "Instrument"
    VST3_CATEGORIES "Fx;Instrument"
    FORMATS VST3 Standalone
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    )

target_sources(ACNA_AUTOMOD PRIVATE
    ${AUTOMOD_SHARED_SOURCES}
    ${AUTOMOD_SHARED_HEADERS}
    ${AUTOMOD_UI_SOURCES}
    ${AUTOMOD_UI_HEADERS}
)

target_include_directories(ACNA_AUTOMOD PRIVATE Source)

target_compile_definitions(ACNA_AUTOMOD PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_VST=0
    JUCE_PLUGINHOST_LADSPA=0
)

if (APPLE)
    target_compile_definitions(ACNA_AUTOMOD PUBLIC JUCE_PLUGINHOST_AU=1)
endif()

target_link_libraries(ACNA_AUTOMOD
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_gui_extra
        juce::juce_cryptography
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

juce_generate_juce_header(ACNA_AUTOMOD)

# ---------------------------------------------------------------------------
# Unit / processor integration tests (console executable, no DAW required).
# ---------------------------------------------------------------------------
juce_add_console_app(AUTOMOD_TESTS PRODUCT_NAME "ACNA AUTOMOD Tests")

target_sources(AUTOMOD_TESTS PRIVATE
    ${AUTOMOD_SHARED_SOURCES}
    ${AUTOMOD_SHARED_HEADERS}
    ${AUTOMOD_UI_SOURCES}
    ${AUTOMOD_UI_HEADERS}
    Tests/TestMain.cpp
)

target_include_directories(AUTOMOD_TESTS PRIVATE Source)

target_compile_definitions(AUTOMOD_TESTS PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STANDALONE_APPLICATION=1
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_VST=0
)

target_link_libraries(AUTOMOD_TESTS
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_gui_extra
        juce::juce_cryptography
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
