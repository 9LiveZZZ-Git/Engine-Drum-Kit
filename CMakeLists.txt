# EngineDrumKit - Thermodynamic Engine Drum Synthesizer
# WebView-based UI with Three.js 3D engine visualization
# Cross-platform: Windows (VST3), macOS (VST3/AU), Linux (VST3/LV2)

# ============================================
# PLATFORM-SPECIFIC CONFIGURATION
# ============================================
if(WIN32)
    set(PLUGIN_FORMATS VST3 Standalone)
    set(NEEDS_WEBVIEW2 TRUE)
    set(NEEDS_WEB_BROWSER FALSE)
    set(WEBVIEW_BACKEND "WebView2")
elseif(APPLE)
    set(PLUGIN_FORMATS VST3 AU Standalone)
    set(NEEDS_WEBVIEW2 FALSE)
    set(NEEDS_WEB_BROWSER FALSE)
    set(WEBVIEW_BACKEND "WKWebView")
    set(AU_MAIN_TYPE kAudioUnitType_MusicDevice)
elseif(UNIX)
    set(PLUGIN_FORMATS VST3 LV2 Standalone)
    set(NEEDS_WEBVIEW2 FALSE)
    set(NEEDS_WEB_BROWSER TRUE)
    set(WEBVIEW_BACKEND "WebKitGTK")
    set(LV2_URI "https://github.com/noizefield/audio-plugin-coder/EngineDrumKit")
else()
    message(FATAL_ERROR "Unsupported platform")
endif()

message(STATUS "EngineDrumKit: Building for ${PLUGIN_FORMATS}")
message(STATUS "EngineDrumKit: WebView backend: ${WEBVIEW_BACKEND}")

# ============================================
# BINARY DATA (Web UI Resources)
# ============================================
juce_add_binary_data(EngineDrumKit_WebUI
    SOURCES
        Source/UI/public/index.html
        Source/UI/public/js/juce/index.js
        Source/UI/public/js/juce/check_native_interop.js
)

# ============================================
# PLUGIN DEFINITION
# ============================================
juce_add_plugin(EngineDrumKit
    COMPANY_NAME "EngineDrumKit"
    PLUGIN_MANUFACTURER_CODE Edkp
    PLUGIN_CODE Edk1
    FORMATS ${PLUGIN_FORMATS}
    PRODUCT_NAME "Engine Drum Kit"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    NEEDS_WEBVIEW2 ${NEEDS_WEBVIEW2}
    NEEDS_WEB_BROWSER ${NEEDS_WEB_BROWSER}
    VST3_CATEGORIES Instrument Drum Synth
    AU_MAIN_TYPE ${AU_MAIN_TYPE}
    LV2URI ${LV2_URI}
)

# ============================================
# SOURCE FILES
# ============================================
target_sources(EngineDrumKit
    PRIVATE
        # Core
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp

        # DSP
        Source/DSP/DrumVoice.cpp
        Source/DSP/DrumSynthesiser.cpp
        Source/DSP/PadBus.cpp
        Source/DSP/SynthEngine.cpp

        # Engines
        Source/DSP/Engines/PistonEngine.cpp
        Source/DSP/Engines/RotaryEngine.cpp
        Source/DSP/Engines/TurbineEngine.cpp
        Source/DSP/Engines/StirlingEngine.cpp

        # Effects
        Source/DSP/Effects/MasterEffects.cpp
        Source/DSP/Effects/Bitcrusher.cpp

        # Presets
        Source/Presets/PresetManager.cpp
)

# ============================================
# INCLUDE DIRECTORIES
# ============================================
target_include_directories(EngineDrumKit
    PRIVATE
        Source
)

# ============================================
# LINK LIBRARIES
# ============================================
target_link_libraries(EngineDrumKit
    PRIVATE
        EngineDrumKit_WebUI
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_audio_plugin_client
        juce::juce_audio_processors
        juce::juce_audio_utils
        juce::juce_core
        juce::juce_data_structures
        juce::juce_dsp
        juce::juce_events
        juce::juce_graphics
        juce::juce_gui_basics
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# ============================================
# COMPILE DEFINITIONS (Platform-Specific)
# ============================================

# Base definitions for all platforms
target_compile_definitions(EngineDrumKit
    PUBLIC
        JUCE_WEB_BROWSER=1
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        _USE_MATH_DEFINES=1
)

# Windows-specific definitions
if(WIN32)
    target_compile_definitions(EngineDrumKit
        PUBLIC
            JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
    )
endif()

# macOS-specific definitions
if(APPLE)
    target_compile_definitions(EngineDrumKit
        PUBLIC
            JUCE_USE_CURL=0
    )
endif()

# Linux-specific definitions
if(UNIX AND NOT APPLE)
    target_compile_definitions(EngineDrumKit
        PUBLIC
            JUCE_USE_CURL=0
            JUCE_JACK=1
    )
endif()
