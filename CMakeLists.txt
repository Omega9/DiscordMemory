cmake_minimum_required(VERSION 3.22)

# Pinned JUCE release. Override with -DJUCE_VERSION=<tag>.
set(JUCE_VERSION "9.0.6" CACHE STRING "JUCE git tag to fetch")

project(DiscordMemory VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- JUCE -------------------------------------------------------------------
include(FetchContent)

# A local checkout wins; otherwise FetchContent both downloads and adds JUCE,
# so add_subdirectory must not be called a second time (duplicate targets).
if (DEFINED JUCE_DIR)
  if (NOT EXISTS "${JUCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "JUCE not found at '${JUCE_DIR}'.")
  endif()
  message(STATUS "Using local JUCE at ${JUCE_DIR}")
  add_subdirectory("${JUCE_DIR}" JUCE)
else()
  message(STATUS "Fetching JUCE ${JUCE_VERSION}")
  FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        ${JUCE_VERSION}
    GIT_SHALLOW    TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

# --- Plugin -----------------------------------------------------------------
# MIDI effect: audio passes through untouched, the MIDI stream is rewritten.
juce_add_plugin(DiscordMemory
  COMPANY_NAME "Omega9"
  PLUGIN_MANUFACTURER_CODE MtlT
  PLUGIN_CODE DMem
  FORMATS VST3 Standalone
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT TRUE
  IS_MIDI_EFFECT TRUE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD TRUE
  PRODUCT_NAME "Discord Memory")

target_sources(DiscordMemory PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp
  Source/PluginProcessor.h
  Source/PluginEditor.h
  Source/LookAndFeel.h)

target_compile_definitions(DiscordMemory PRIVATE
  JucePlugin_Name="Discord Memory"
  JucePlugin_Desc="Chord memory MIDI effect"
  JucePlugin_VersionString="${PROJECT_VERSION}"
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0
  JUCE_REPORT_APP_USAGE=0)

target_link_libraries(DiscordMemory PRIVATE
  juce::juce_audio_utils
  PUBLIC
  juce::juce_recommended_config_flags
  juce::juce_recommended_lto_flags
  juce::juce_recommended_warning_flags)
