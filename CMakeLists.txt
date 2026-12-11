cmake_minimum_required(VERSION 3.22)

project(DiscordMemory VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- SurgeUI carries JUCE -----------------------------------------------------
# The shared UI library is the single owner of JUCE: it either uses a local
# checkout (JUCE_DIR) or fetches the pinned tag. The plugin must NOT add JUCE
# again, otherwise juceaide and every module target are defined twice.
set(SURGEUI_DIR "/home/omega9/GIT/SurgeUI" CACHE PATH "Shared SurgeUI checkout")
if (NOT EXISTS "${SURGEUI_DIR}/CMakeLists.txt")
  message(FATAL_ERROR "SurgeUI not found at '${SURGEUI_DIR}'.")
endif()
if (NOT DEFINED JUCE_DIR)
  set(JUCE_DIR "/home/omega9/src/JUCE" CACHE PATH "JUCE checkout used by SurgeUI")
endif()
if (NOT EXISTS "${JUCE_DIR}/CMakeLists.txt")
  message(FATAL_ERROR "JUCE not found at '${JUCE_DIR}'.")
endif()
message(STATUS "JUCE and SurgeUI come from ${SURGEUI_DIR} (JUCE: ${JUCE_DIR})")
# The demo app inside SurgeUI is not part of the plugin build.
set(SURGEUI_BUILD_DEMO OFF CACHE BOOL "Skip the SurgeUI demo app" FORCE)
add_subdirectory("${SURGEUI_DIR}" SurgeUI EXCLUDE_FROM_ALL)

# The library compiles its own translation units, so JucePlugin_VersionString
# from this project's target never reached them and About said "development
# build". Defining it on the library target gives the card the real number.
target_compile_definitions(SurgeUI PUBLIC JucePlugin_VersionString="${PROJECT_VERSION}")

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
  Source/ThemeCompat.h)

# Themes live in the library checkout, but the app looks for <exe>/themes.
# Without this the standalone finds no theme folder and falls back to the one
# palette compiled into the binary.
add_custom_command(TARGET DiscordMemory_Standalone POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          "${SURGEUI_DIR}/themes"
          "$<TARGET_FILE_DIR:DiscordMemory_Standalone>/themes"
  COMMENT "Copying SurgeUI themes next to the standalone")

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
  SurgeUI
  PUBLIC
  juce::juce_recommended_config_flags
  juce::juce_recommended_lto_flags
  juce::juce_recommended_warning_flags)
