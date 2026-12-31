cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
endif()

# Windows: static C++ runtime, so that the plug-in loads without the Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(Hondo VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# --- Options ------------------------------------------------------------------
set(HONDO_COMPANY_NAME      "VD Audio"                     CACHE STRING "Manufacturer shown by the DAW")
set(HONDO_MANUFACTURER_CODE "VdAu"                         CACHE STRING "Four-character manufacturer code")
set(HONDO_BUNDLE_ID         "com.vdaudio.hondo"    CACHE STRING "Bundle identifier")
set(HONDO_JUCE_PATH         ""                             CACHE PATH   "Local JUCE 9 checkout (downloaded when empty)")
set(HONDO_SIGNING_IDENTITY  "-"                            CACHE STRING "macOS signing identity (- = ad hoc)")
option(HONDO_BUILD_TESTS    "Build the DSP tests and the VST3 test host" ON)
option(HONDO_INSTALL_PLUGIN "Copy the VST3 to the user plug-in folder after building" OFF)

# --- JUCE ---------------------------------------------------------------------
if(HONDO_JUCE_PATH)
    add_subdirectory("${HONDO_JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        9.0.7
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# --- DSP: plain C++, no framework ---------------------------------------------
add_library(hondo_dsp STATIC
    Source/DSP/BassEngine.cpp         Source/DSP/BassEngine.h
    Source/DSP/DspMath.h
    Source/DSP/FrequencyProcessor.h
    Source/DSP/HarmonicGenerator.cpp  Source/DSP/HarmonicGenerator.h
    Source/DSP/MeterBus.h
    Source/DSP/OutputLimiter.cpp      Source/DSP/OutputLimiter.h
    Source/DSP/QuadratureNetwork.h
    Source/DSP/StateVariableFilter.h)
set_target_properties(hondo_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON CXX_VISIBILITY_PRESET hidden)

if(MSVC)
    target_compile_options(hondo_dsp PRIVATE /W4 /utf-8)
else()
    target_compile_options(hondo_dsp PRIVATE -Wall -Wextra -Wconversion -Wshadow)
endif()

# --- Plug-in ------------------------------------------------------------------
if(APPLE)
    set(HONDO_JUCE_COPIES OFF) # copied below, once the bundle has its final signature
else()
    set(HONDO_JUCE_COPIES ${HONDO_INSTALL_PLUGIN})
endif()

if(APPLE)
    set(HONDO_FORMATS VST3 AU)
else()
    set(HONDO_FORMATS VST3)
endif()

juce_add_plugin(Hondo
    PRODUCT_NAME              "Hondo"
    COMPANY_NAME              "${HONDO_COMPANY_NAME}"
    BUNDLE_ID                 "${HONDO_BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE  "${HONDO_MANUFACTURER_CODE}"
    PLUGIN_CODE               Hndo
    FORMATS                   ${HONDO_FORMATS}
    VST3_CATEGORIES           Fx Distortion EQ
    AU_MAIN_TYPE              kAudioUnitType_Effect
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD   ${HONDO_JUCE_COPIES})

target_sources(Hondo PRIVATE
    Source/PluginEditor.cpp                 Source/PluginEditor.h
    Source/PluginProcessor.cpp              Source/PluginProcessor.h
    Source/GUI/CustomLookAndFeel.cpp        Source/GUI/CustomLookAndFeel.h
    Source/GUI/HarmonicDisplay.cpp          Source/GUI/HarmonicDisplay.h
    Source/GUI/KnobComponent.cpp            Source/GUI/KnobComponent.h
    Source/GUI/MeterComponent.cpp           Source/GUI/MeterComponent.h
    Source/GUI/PresetBar.cpp                Source/GUI/PresetBar.h
    Source/Parameters/PluginParameters.cpp  Source/Parameters/PluginParameters.h
    Source/Presets/PresetManager.cpp        Source/Presets/PresetManager.h)

juce_add_binary_data(hondo_assets NAMESPACE Assets SOURCES
    Resources/Fonts/BarlowSemiCondensed-Regular.ttf
    Resources/Fonts/BarlowSemiCondensed-Medium.ttf
    Resources/Fonts/BarlowSemiCondensed-SemiBold.ttf)
set_target_properties(hondo_assets PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_compile_definitions(Hondo PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Hondo
    PRIVATE hondo_dsp hondo_assets juce::juce_audio_processors juce::juce_gui_basics
    PUBLIC  juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

get_target_property(HONDO_VST3_PATH Hondo_VST3 JUCE_PLUGIN_ARTEFACT_FILE)

if(APPLE)
    # JUCE writes moduleinfo.json after signing, which breaks the seal.
    add_custom_command(TARGET Hondo_VST3 POST_BUILD
        COMMAND codesign --force --timestamp=none --sign "${HONDO_SIGNING_IDENTITY}" "${HONDO_VST3_PATH}"
        VERBATIM)

    # JUCE leaves the AU with the linker's signature only, which does not seal the bundle.
    get_target_property(HONDO_AU_PATH Hondo_AU JUCE_PLUGIN_ARTEFACT_FILE)
    add_custom_command(TARGET Hondo_AU POST_BUILD
        COMMAND codesign --force --timestamp=none --sign "${HONDO_SIGNING_IDENTITY}" "${HONDO_AU_PATH}"
        VERBATIM)

    if(HONDO_INSTALL_PLUGIN)
        add_custom_command(TARGET Hondo_VST3 POST_BUILD
            COMMAND ditto "${HONDO_VST3_PATH}" "$ENV{HOME}/Library/Audio/Plug-Ins/VST3/Hondo.vst3" VERBATIM)
        add_custom_command(TARGET Hondo_AU POST_BUILD
            COMMAND ditto "${HONDO_AU_PATH}" "$ENV{HOME}/Library/Audio/Plug-Ins/Components/Hondo.component" VERBATIM)
    endif()
endif()

# --- Tests --------------------------------------------------------------------
if(HONDO_BUILD_TESTS)
    enable_testing()

    add_executable(hondo_dsp_tests Tests/DspTests.cpp)
    target_link_libraries(hondo_dsp_tests PRIVATE hondo_dsp)
    add_test(NAME dsp COMMAND hondo_dsp_tests)

    juce_add_console_app(hondo_host PRODUCT_NAME "hondo_host")
    target_sources(hondo_host PRIVATE Tests/HostTool.cpp)
    target_compile_definitions(hondo_host PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(hondo_host PRIVATE
        juce::juce_audio_processors juce::juce_audio_formats juce::juce_gui_basics
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    add_dependencies(hondo_host Hondo_VST3)

    # Renders the real editor, fed with real audio, to a PNG.
    juce_add_console_app(hondo_snapshot PRODUCT_NAME "hondo_snapshot")
    target_sources(hondo_snapshot PRIVATE Tests/SnapshotTool.cpp)
    target_link_libraries(hondo_snapshot PRIVATE Hondo hondo_dsp hondo_assets juce::juce_audio_formats)

    # Drives the editor with synthetic input: gestures, presets, recall.
    juce_add_console_app(hondo_ui_tests PRODUCT_NAME "hondo_ui_tests")
    target_sources(hondo_ui_tests PRIVATE Tests/UiTests.cpp)
    target_link_libraries(hondo_ui_tests PRIVATE Hondo hondo_dsp hondo_assets juce::juce_audio_formats)
    add_test(NAME ui COMMAND hondo_ui_tests)

    add_test(NAME host COMMAND hondo_host check "${HONDO_VST3_PATH}")
endif()
