# DROHNE: the plugin (VST3, AU on the Mac) and the standalone app, with JUCE 8.
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
# JUCE comes from GitHub (or -DDRO_JUCE_DIR=/path/to/JUCE).
cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()
# Windows: build the MSVC runtime into the plugin (no MSVCP140.dll needed). Must be set before project(),
# and MSVC is not known yet there, so check WIN32. Otherwise hosts with an older runtime DLL fail to scan it.
if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# the version: the release's own number (VERSION), also the one the DAW shows in the plugin's info
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" PLUGIN_VERSION LIMIT_COUNT 1)
string(STRIP "${PLUGIN_VERSION}" PLUGIN_VERSION)
project(DROHNE VERSION ${PLUGIN_VERSION} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(DRO_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
if(DRO_JUCE_DIR)
    add_subdirectory(${DRO_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

set(DRO_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND DRO_FORMATS AU)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND DRO_FORMATS LV2)
endif()

juce_add_plugin(Drohne
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/res/icon.png"    # the app icon (tools/icon/make_icon.py in swtd-common)
    PRODUCT_NAME "DROHNE"
    COMPANY_NAME "swtdr34mz"
    BUNDLE_ID "com.swtdr34mz.drohne"
    LV2URI "https://github.com/swtdr34mz-afk/DROHNE"
    PLUGIN_MANUFACTURER_CODE Swtd
    PLUGIN_CODE Drhn
    FORMATS ${DRO_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    MICROPHONE_PERMISSION_ENABLED FALSE
    # the standalone's Audio/MIDI settings have a "Bluetooth MIDI" button; without this text macOS kills the app
    BLUETOOTH_PERMISSION_ENABLED TRUE
    BLUETOOTH_PERMISSION_TEXT "DROHNE uses Bluetooth to connect Bluetooth MIDI keyboards and controllers.")

juce_add_binary_data(DroData SOURCES
    fonts/FiraSans-SemiBold.ttf
    fonts/FiraSans-Bold.ttf
    fonts/FiraSans-ExtraBold.ttf
    fonts/AnonymousPro-Bold.ttf
    res/swtdr34mz-tag.png
    res/panel.jpg
    res/tubeglow.png
    res/meshglow.png
    res/btn_on.png
    res/btn_off.png)

target_sources(Drohne PRIVATE
    swtd-remote/SwtdRemote.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/ui/Look.cpp
    src/ui/Art.cpp
    dsp/engine.cpp
    dsp/fx.cpp
    dsp/params.cpp
    dsp/presets.cpp)

target_include_directories(Drohne PRIVATE dsp src swtd-remote src/ui)

target_compile_definitions(Drohne PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(Drohne
    PRIVATE
        DroData
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# a picture of the editor, without a window (tools/snapshot.cpp): -DDROHNE_SNAPSHOT=ON
option(DROHNE_SNAPSHOT "build DrohneShot, the editor's picture" OFF)
if(DROHNE_SNAPSHOT)
    juce_add_console_app(DrohneShot PRODUCT_NAME "DrohneShot")
    target_sources(DrohneShot PRIVATE tools/snapshot.cpp swtd-remote/SwtdRemote.cpp src/PluginProcessor.cpp src/PluginEditor.cpp
        src/ui/Look.cpp src/ui/Art.cpp dsp/engine.cpp dsp/fx.cpp dsp/params.cpp dsp/presets.cpp)
    target_include_directories(DrohneShot PRIVATE dsp src swtd-remote src/ui)
    target_compile_definitions(DrohneShot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1
        JucePlugin_Build_Standalone=0)
    target_link_libraries(DrohneShot PRIVATE DroData juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
