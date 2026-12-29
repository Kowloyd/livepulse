cmake_minimum_required(VERSION 3.22)

# macOS: native on Apple Silicon and Intel. Must be set before project().
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")

# Windows: link the C++ runtime statically, so users need no Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(LIVE_PULSE VERSION 1.0.0 LANGUAGES C CXX)

# ---- Options ---------------------------------------------------------------------------------
set(LIVEPULSE_JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (empty: download JUCE)")
set(LIVEPULSE_COMPANY_NAME "Live Pulse Audio" CACHE STRING "Manufacturer name shown by hosts")
set(LIVEPULSE_COMPANY_ID "livepulse" CACHE STRING "Reverse-DNS part of the bundle identifier")
set(LIVEPULSE_MANUFACTURER_CODE "Lvpl" CACHE STRING "Four characters, at least one upper case. Never change after release")
option(LIVEPULSE_BUILD_TESTS "Build the automated tests" ON)
option(LIVEPULSE_COPY_AFTER_BUILD "Install the plugins into the user plug-in folders after building" OFF)
option(LIVEPULSE_AU_MIDI_CONTROLLED "macOS: also build an AU that Logic lists under MIDI-controlled effects" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

if(LIVEPULSE_JUCE_DIR)
    add_subdirectory("${LIVEPULSE_JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---- Framework-independent core ----------------------------------------------------------------
add_library(LivePulseCore STATIC
    Source/Parameters/ParameterDefs.cpp
    Source/DSP/PulseOscillator.cpp
    Source/DSP/PulseEnvelope.cpp
    Source/DSP/PulseEngine.cpp
    Source/DSP/StereoEngine.cpp
    Source/DSP/FilterEngine.cpp
    Source/Midi/MidiMappingManager.cpp
    Source/Core/ControlEngine.cpp
    Source/AudioFX/AudioFxDsp.cpp
    Source/MidiFX/MidiEventProcessor.cpp
    Source/MidiFX/MidiModulationGenerator.cpp
    Source/MidiFX/MidiFxDsp.cpp)
target_compile_features(LivePulseCore PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(LivePulseCore PRIVATE /W4)
    target_compile_definitions(LivePulseCore PUBLIC _USE_MATH_DEFINES NOMINMAX)
else()
    target_compile_options(LivePulseCore PRIVATE -Wall -Wextra)
endif()

juce_add_binary_data(LivePulseData SOURCES Resources/FactoryPresets.json)

# ---- Plug-in code shared by all targets ----------------------------------------------------------
set(LIVEPULSE_SHARED_SOURCES
    Source/Parameters/ParameterLayout.cpp
    Source/State/PluginStateManager.cpp
    Source/Presets/PresetManager.cpp
    Source/Core/LivePulseProcessorBase.cpp
    Source/GUI/LivePulseLookAndFeel.cpp
    Source/GUI/Controls.cpp
    Source/GUI/Visualizers.cpp
    Source/GUI/PresetBrowser.cpp
    Source/GUI/AdvancedPanel.cpp
    Source/GUI/LivePulseEditor.cpp)

function(livepulse_configure target)
    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0)
    if(UNIX AND NOT APPLE)
        # Optional X11 extensions: used when their headers are installed.
        find_package(X11 REQUIRED)
        foreach(pair "Xrandr=XRANDR" "Xinerama=XINERAMA" "Xcursor=XCURSOR" "Xi=XINPUT")
            string(REPLACE "=" ";" pair "${pair}")
            list(GET pair 0 ext)
            list(GET pair 1 macro)
            if(X11_${ext}_FOUND)
                target_compile_definitions(${target} PUBLIC JUCE_USE_${macro}=1)
            else()
                target_compile_definitions(${target} PUBLIC JUCE_USE_${macro}=0)
            endif()
        endforeach()
    endif()
    target_link_libraries(${target}
        PRIVATE LivePulseCore LivePulseData juce::juce_audio_processors juce::juce_gui_basics
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
endfunction()

if(APPLE)
    set(LIVEPULSE_FORMATS VST3 AU)
else()
    set(LIVEPULSE_FORMATS VST3)
endif()

set(LIVEPULSE_COMMON
    COMPANY_NAME "${LIVEPULSE_COMPANY_NAME}"
    PLUGIN_MANUFACTURER_CODE "${LIVEPULSE_MANUFACTURER_CODE}"
    IS_SYNTH FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${LIVEPULSE_COPY_AFTER_BUILD})

# ---- A. LIVE PULSE AUDIO FX ------------------------------------------------------------------------
# AU type 'aufx': a normal insert effect in Logic. VST3 hosts can also send it MIDI.
juce_add_plugin(LivePulseAudioFX ${LIVEPULSE_COMMON}
    PRODUCT_NAME "LIVE PULSE AUDIO FX"
    DESCRIPTION "Dynamic pulse, stereo and tone modulator"
    BUNDLE_ID "com.${LIVEPULSE_COMPANY_ID}.audiofx"
    PLUGIN_CODE LpAu
    FORMATS ${LIVEPULSE_FORMATS}
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Fx Modulation
    AU_MAIN_TYPE kAudioUnitType_Effect)
target_sources(LivePulseAudioFX PRIVATE ${LIVEPULSE_SHARED_SOURCES} Source/AudioFX/LivePulseAudioProcessor.cpp Source/AudioFX/AudioFxEntry.cpp)
livepulse_configure(LivePulseAudioFX)

# ---- A2. The same effect as AU type 'aumf' -----------------------------------------------------------
# Logic only delivers MIDI (note triggers, MIDI Learn) to audio effects of this type.
if(APPLE AND LIVEPULSE_AU_MIDI_CONTROLLED)
    juce_add_plugin(LivePulseAudioFXMidiControlled ${LIVEPULSE_COMMON}
        PRODUCT_NAME "LIVE PULSE AUDIO FX (MIDI)"
        DESCRIPTION "Dynamic pulse, stereo and tone modulator, MIDI-controlled"
        BUNDLE_ID "com.${LIVEPULSE_COMPANY_ID}.audiofxmidi"
        PLUGIN_CODE LpAm
        FORMATS AU
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        AU_MAIN_TYPE kAudioUnitType_MusicEffect)
    target_sources(LivePulseAudioFXMidiControlled PRIVATE ${LIVEPULSE_SHARED_SOURCES} Source/AudioFX/LivePulseAudioProcessor.cpp Source/AudioFX/AudioFxEntry.cpp)
    livepulse_configure(LivePulseAudioFXMidiControlled)
endif()

# ---- B. LIVE PULSE MIDI FX -----------------------------------------------------------------------------
# AU type 'aumi': Logic's MIDI FX slot. VST3 has no MIDI effect type; the Instrument category is the one
# that lets Live, Cubase and others load it on a MIDI track and route its MIDI output onwards.
juce_add_plugin(LivePulseMidiFX ${LIVEPULSE_COMMON}
    PRODUCT_NAME "LIVE PULSE MIDI FX"
    DESCRIPTION "Dynamic pulse and CC modulator for MIDI"
    BUNDLE_ID "com.${LIVEPULSE_COMPANY_ID}.midifx"
    PLUGIN_CODE LpMi
    FORMATS ${LIVEPULSE_FORMATS}
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT TRUE
    VST3_CATEGORIES Instrument Tools
    AU_MAIN_TYPE kAudioUnitType_MIDIProcessor)
target_sources(LivePulseMidiFX PRIVATE ${LIVEPULSE_SHARED_SOURCES} Source/MidiFX/LivePulseMidiProcessor.cpp Source/MidiFX/MidiFxEntry.cpp)
livepulse_configure(LivePulseMidiFX)

# ---- Tests ---------------------------------------------------------------------------------------------
if(LIVEPULSE_BUILD_TESTS)
    enable_testing()

    add_executable(LivePulseCoreTests Tests/CoreTests.cpp)
    target_link_libraries(LivePulseCoreTests PRIVATE LivePulseCore)
    add_test(NAME Core COMMAND LivePulseCoreTests)

    juce_add_console_app(LivePulsePluginTests PRODUCT_NAME "LivePulsePluginTests")
    target_sources(LivePulsePluginTests PRIVATE Tests/PluginTests.cpp ${LIVEPULSE_SHARED_SOURCES}
        Source/AudioFX/LivePulseAudioProcessor.cpp Source/MidiFX/LivePulseMidiProcessor.cpp)
    target_compile_definitions(LivePulsePluginTests PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    livepulse_configure(LivePulsePluginTests)
    add_dependencies(LivePulsePluginTests LivePulseAudioFX_VST3 LivePulseMidiFX_VST3)
    target_compile_definitions(LivePulsePluginTests PRIVATE
        LIVEPULSE_ARTEFACTS="${CMAKE_BINARY_DIR}")
    add_test(NAME Plugin COMMAND LivePulsePluginTests)
endif()
