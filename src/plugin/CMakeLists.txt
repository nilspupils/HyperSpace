# HyperSpace Reverb — JUCE VST3 wrapper. Links the portable hyperspace_dsp core; no DSP here.

set(_hs_formats VST3)
if(HYPERSPACE_BUILD_STANDALONE)
    list(APPEND _hs_formats Standalone)
endif()

juce_add_plugin(HyperSpaceReverb
    COMPANY_NAME "HyperSpace Dev"                 # placeholder manufacturer, see DECISIONS.md
    COMPANY_WEBSITE ""
    BUNDLE_ID "dev.hyperspace.reverb"
    PRODUCT_NAME "HyperSpace Reverb"
    VERSION ${PROJECT_VERSION}
    PLUGIN_MANUFACTURER_CODE Hspd                 # stable, never change
    PLUGIN_CODE Hsrv                              # stable, never change
    FORMATS ${_hs_formats}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE                 # never install globally as part of the build
    VST3_CATEGORIES Fx Reverb
    DESCRIPTION "Experimental 1D-4D hypercube FDN reverb")

target_sources(HyperSpaceReverb PRIVATE
    PluginProcessor.cpp
    PluginEditor.cpp
    TopologyView.cpp)

# Optional X11 extension headers: disable the matching JUCE feature only if the header is
# missing (headless CI containers). JUCE loads the X libraries dynamically at run time.
include(CheckIncludeFileCXX)
set(_hs_x11_defs "")
foreach(pair "JUCE_USE_XRANDR|X11/extensions/Xrandr.h"
             "JUCE_USE_XINERAMA|X11/extensions/Xinerama.h"
             "JUCE_USE_XCURSOR|X11/Xcursor/Xcursor.h"
             "JUCE_USE_XINPUT|X11/extensions/XInput2.h")
    string(REPLACE "|" ";" _p "${pair}")
    list(GET _p 0 _flag)
    list(GET _p 1 _hdr)
    if(UNIX AND NOT APPLE)
        string(MAKE_C_IDENTIFIER "HS_HAVE_${_hdr}" _var)
        check_include_file_cxx("${_hdr}" ${_var})
        if(NOT ${_var})
            list(APPEND _hs_x11_defs "${_flag}=0")
            message(STATUS "HyperSpace: ${_hdr} not found -> ${_flag}=0")
        endif()
    endif()
endforeach()

target_compile_definitions(HyperSpaceReverb PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_ALSA=0
    JUCE_JACK=0
    HYPERSPACE_BUILD_ID="${HYPERSPACE_BUILD_ID}"
    ${_hs_x11_defs})

target_link_libraries(HyperSpaceReverb
    PRIVATE
        hyperspace_dsp
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Host-level test: loads the built VST3 through JUCE's plugin hosting code (no DAW needed).
if(HYPERSPACE_BUILD_TESTS)
    juce_add_console_app(hyperspace_plugin_hosttest PRODUCT_NAME "hyperspace_plugin_hosttest")
    target_sources(hyperspace_plugin_hosttest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/plugin_host_test.cpp)
    target_compile_definitions(hyperspace_plugin_hosttest PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0 ${_hs_x11_defs})
    target_link_libraries(hyperspace_plugin_hosttest PRIVATE
        hyperspace_dsp juce::juce_audio_processors juce::juce_gui_basics
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
    add_dependencies(hyperspace_plugin_hosttest HyperSpaceReverb_VST3)
    add_test(NAME P01_vst3_host COMMAND hyperspace_plugin_hosttest
             "$<GENEX_EVAL:$<TARGET_PROPERTY:HyperSpaceReverb_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")
    set_tests_properties(P01_vst3_host PROPERTIES TIMEOUT 600)
endif()
