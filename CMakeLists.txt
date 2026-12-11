cmake_minimum_required(VERSION 3.22)

project(DiscordMemory VERSION 1.2.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- SurgeUI carries JUCE -----------------------------------------------------
# The shared UI library is the single owner of JUCE: it either uses a local
# checkout (JUCE_DIR) or fetches the pinned tag. The plugin must NOT add JUCE
# again, otherwise juceaide and every module target are defined twice.
# The library is a git submodule, so a fresh clone and CI find it without a
# local path. A sibling checkout next to this project still works for
# development, and -DSURGEUI_DIR overrides both.
if (NOT DEFINED SURGEUI_DIR)
  if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/external/SurgeUI/CMakeLists.txt")
    set(SURGEUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/SurgeUI")
  elseif (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../SurgeUI/CMakeLists.txt")
    set(SURGEUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../SurgeUI")
  else()
    message(FATAL_ERROR
      "SurgeUI not found.\n"
      "Run 'git submodule update --init --recursive', place the checkout next "
      "to this project, or pass -DSURGEUI_DIR=<path>.")
  endif()
endif()
set(SURGEUI_DIR "${SURGEUI_DIR}" CACHE PATH "Shared SurgeUI checkout" FORCE)

# JUCE is owned by SurgeUI: use a local checkout when it exists, otherwise let
# SurgeUI fetch its pinned tag (that is what happens on a CI runner).
if (NOT DEFINED JUCE_DIR)
  if (EXISTS "/home/omega9/src/JUCE/CMakeLists.txt")
    set(JUCE_DIR "/home/omega9/src/JUCE" CACHE PATH "JUCE checkout used by SurgeUI")
  endif()
elseif (NOT EXISTS "${JUCE_DIR}/CMakeLists.txt")
  message(STATUS "JUCE_DIR '${JUCE_DIR}' has no sources; SurgeUI will fetch JUCE")
  unset(JUCE_DIR CACHE)
endif()
message(STATUS "SurgeUI: ${SURGEUI_DIR} (JUCE: ${JUCE_DIR})")
# The demo app inside SurgeUI is not part of the plugin build.
set(SURGEUI_BUILD_DEMO OFF CACHE BOOL "Skip the SurgeUI demo app" FORCE)
add_subdirectory("${SURGEUI_DIR}" SurgeUI EXCLUDE_FROM_ALL)

# --- Offline processor tests -----------------------------------------------
# MIDI-layer only: build the AudioProcessor, feed MidiBuffers through
# processBlock and assert on the output. No GUI, no DAW. Defined after the
# plugin target so the dependency exists.
add_executable (DiscordMemoryTests tests/ProcessorTest.cpp)
target_link_libraries (DiscordMemoryTests PRIVATE DiscordMemory juce::juce_audio_basics juce::juce_audio_processors)
target_compile_definitions (DiscordMemoryTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)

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
  # Off on purpose: on this machine ~/.vst3/"Discord Memory.vst3" is a symlink
  # to the build output, so the host always sees the newest build. The copy step
  # would replace that link with a stale copy after every build.
  COPY_PLUGIN_AFTER_BUILD FALSE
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
#
# A macOS bundle is different: files in Contents/MacOS are treated as nested
# code, and an unsigned theme.json there fails CodeSign. So on Apple the themes
# go to Contents/Resources/themes, which ThemeManager also searches.
if(APPLE)
  set(DISCORDMEMORY_THEME_DEST
      "$<TARGET_BUNDLE_CONTENT_DIR:DiscordMemory_Standalone>/Resources/themes")
else()
  set(DISCORDMEMORY_THEME_DEST
      "$<TARGET_FILE_DIR:DiscordMemory_Standalone>/themes")
endif()

add_custom_command(TARGET DiscordMemory_Standalone POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          "${SURGEUI_DIR}/themes"
          "${DISCORDMEMORY_THEME_DEST}"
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
