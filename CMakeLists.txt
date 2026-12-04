cmake_minimum_required(VERSION 3.22)

project(Ethereal VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

if (MSVC)
    # Static runtime -> no VC++ redistributable needed on the user's machine
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(ETHEREAL_BUILD_APP     "Build the Ethereal desktop application"          ON)
option(ETHEREAL_BUILD_PLUGINS "Build the Ethereal effects as VST3 plug-ins"      ON)
set(ETHEREAL_JUCE_DIR      "" CACHE PATH "Optional path to a local JUCE checkout (otherwise downloaded)")
set(ETHEREAL_ASIO_SDK_DIR  "" CACHE PATH "Optional path to the Steinberg ASIO SDK (enables ASIO driver support on Windows)")

# ---------------------------------------------------------------- JUCE
if (ETHEREAL_JUCE_DIR)
    add_subdirectory(${ETHEREAL_JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.9
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------- compiler hygiene (our targets only)
if (MSVC)
    # Read every source file as UTF-8 regardless of the build machine's code page,
    # and allow large object files (big DSP/UI translation units).
    add_compile_options(/utf-8 /bigobj)
endif()

# ---------------------------------------------------------------- 3rd party (vendored)
add_subdirectory(third_party)

# ---------------------------------------------------------------- shared sources
set(ETHEREAL_DSP_SOURCES
    Source/DSP/EffectBase.cpp
    Source/DSP/EffectFactory.cpp
    Source/DSP/Effects_Dynamics.cpp
    Source/DSP/Effects_Filters.cpp
    Source/DSP/Effects_Space.cpp
    Source/DSP/Effects_Pitch.cpp
    Source/DSP/Effects_Colour.cpp
    Source/DSP/Loudness.cpp)

set(ETHEREAL_UI_COMMON_SOURCES
    Source/Common/EtherealLookAndFeel.cpp
    Source/Common/Logo.cpp
    Source/Common/EffectEditor.cpp
    Source/Common/EffectPresets.cpp)

juce_add_binary_data(EtherealAssets
    HEADER_NAME EtherealAssets.h
    NAMESPACE EtherealAssets
    SOURCES
        branding/ethereal_icon_1024.png
        branding/ethereal_logo_dark.png)

# ---------------------------------------------------------------- app
if (ETHEREAL_BUILD_APP)
    # App-only assets (kept out of EtherealAssets so the VST3s don't carry them)
    juce_add_binary_data(EtherealAppAssets
        HEADER_NAME EtherealAppAssets.h
        NAMESPACE EtherealAppAssets
        SOURCES
            branding/ethereal_startup.wav)

    juce_add_gui_app(Ethereal
        PRODUCT_NAME "Ethereal"
        COMPANY_NAME "Ethereal Audio"
        BUNDLE_ID "com.etherealaudio.ethereal"
        VERSION ${PROJECT_VERSION}
        ICON_BIG   ${CMAKE_CURRENT_SOURCE_DIR}/branding/ethereal_icon_1024.png
        ICON_SMALL ${CMAKE_CURRENT_SOURCE_DIR}/branding/ethereal_icon_1024.png
        DOCUMENT_EXTENSIONS ethereal
        MICROPHONE_PERMISSION_ENABLED TRUE
        MICROPHONE_PERMISSION_TEXT "Ethereal needs microphone access to record your voice.")

    target_sources(Ethereal PRIVATE
        ${ETHEREAL_DSP_SOURCES}
        ${ETHEREAL_UI_COMMON_SOURCES}
        Source/DSP/NoiseReduction.cpp
        Source/App/Main.cpp
        Source/App/StartupSound.cpp
        Source/App/UI/SplashScreen.cpp
        Source/App/Project.cpp
        Source/App/EffectChain.cpp
        Source/App/AudioEngine.cpp
        Source/App/PluginHost.cpp
        Source/App/Processing.cpp
        Source/App/Exporter.cpp
        Source/App/ChainPresets.cpp
        Source/App/UI/MainComponent.cpp
        Source/App/UI/Icons.cpp
        Source/App/UI/TransportBar.cpp
        Source/App/UI/Timeline.cpp
        Source/App/UI/TrackHeader.cpp
        Source/App/UI/FxRack.cpp
        Source/App/UI/MasterPanel.cpp
        Source/App/UI/Dialogs.cpp)

    target_include_directories(Ethereal PRIVATE Source)

    target_compile_definitions(Ethereal PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:Ethereal,JUCE_PRODUCT_NAME>"
        JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:Ethereal,JUCE_VERSION>"
        JUCE_PLUGINHOST_VST3=1
        JUCE_PLUGINHOST_AU=0
        JUCE_USE_FLAC=1
        JUCE_USE_OGGVORBIS=1
        JUCE_USE_MP3AUDIOFORMAT=1
        JUCE_WASAPI=1
        JUCE_DIRECTSOUND=1
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_MODAL_LOOPS_PERMITTED=1)

    if (ETHEREAL_ASIO_SDK_DIR AND EXISTS "${ETHEREAL_ASIO_SDK_DIR}/common/iasiodrv.h")
        message(STATUS "Ethereal: ASIO support enabled (${ETHEREAL_ASIO_SDK_DIR})")
        target_include_directories(Ethereal PRIVATE "${ETHEREAL_ASIO_SDK_DIR}/common")
        target_compile_definitions(Ethereal PRIVATE JUCE_ASIO=1)
    endif()

    target_link_libraries(Ethereal
        PRIVATE
            EtherealAssets
            EtherealAppAssets
            ethereal_rnnoise
            ethereal_shine
            juce::juce_audio_utils
            juce::juce_audio_devices
            juce::juce_audio_formats
            juce::juce_audio_processors
            juce::juce_dsp
            juce::juce_gui_extra
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endif()

# ---------------------------------------------------------------- VST3 plug-ins
if (ETHEREAL_BUILD_PLUGINS)
    include(cmake/EtherealPlugins.cmake)
endif()

# ---------------------------------------------------------------- tests (headless DSP checks)
option(ETHEREAL_BUILD_TESTS "Build headless DSP tests" OFF)
if (ETHEREAL_BUILD_TESTS)
    juce_add_console_app(EtherealTests PRODUCT_NAME "EtherealTests")
    target_sources(EtherealTests PRIVATE ${ETHEREAL_DSP_SOURCES} Source/DSP/NoiseReduction.cpp tests/DspTests.cpp)
    target_include_directories(EtherealTests PRIVATE Source)
    target_compile_definitions(EtherealTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(EtherealTests PRIVATE ethereal_rnnoise juce::juce_audio_basics juce::juce_dsp juce::juce_data_structures
                          PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
