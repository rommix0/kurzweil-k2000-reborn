# K2000 Reborn: the standalone app, the VST3 and, on macOS, the Audio Unit. JUCE is not in the repository: configure with
# -DFETCHCONTENT_SOURCE_DIR_JUCE=<a JUCE 8.0.16-security folder>, else it is downloaded into the build folder.
enable_language(C)
include(FetchContent)
FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE GIT_TAG 8.0.16-security
  GIT_SHALLOW TRUE GIT_CONFIG core.longpaths=true)
FetchContent_MakeAvailable(juce)

# Fixed for good: a DAW finds the plugin of a saved project by these.
juce_add_plugin(K2000Reborn
  PRODUCT_NAME "K2000 Reborn"
  VERSION 1.4.0
  BUNDLE_ID com.k2000reborn.k2000reborn
  COMPANY_NAME "Anthony C. Bartman"
  COMPANY_COPYRIGHT "Copyright (C) 2026 Anthony C. Bartman. Licensed under AGPL-3.0."
  PLUGIN_MANUFACTURER_CODE K2re
  PLUGIN_CODE K2rb
  FORMATS Standalone VST3 AU  # JUCE leaves out the AU where there is none
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT TRUE
  PLUGINHOST_AU TRUE  # for app_au_loads: the checks use this same compiled code
  ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.png")

juce_add_binary_data(k2_fonts HEADER_NAME Fonts.h NAMESPACE Fonts SOURCES resources/fonts/NimbusSansNarrow-Regular.otf
  resources/fonts/NimbusSansNarrow-Oblique.otf resources/fonts/NimbusSansNarrow-BoldOblique.otf
  ../logo/k2000_reborn_panel.svg)  # the name on the panel: Lettering::logo
set_target_properties(k2_fonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(K2_APP_SOURCES source/Processor.cpp source/Drives.cpp source/Panel.cpp source/RackSkins.cpp source/Patches.cpp source/ProgramEdit.cpp source/MidiLearn.cpp source/Settings.cpp
  source/Browser.cpp source/Editor.cpp source/Card.cpp source/FlatButton.cpp)
set(K2_APP_DEFS K2_VERSION="1.4.0" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_PLUGINHOST_VST3=1)  # for app_vst3_loads
target_sources(K2000Reborn PRIVATE ${K2_APP_SOURCES})
target_compile_definitions(K2000Reborn PUBLIC ${K2_APP_DEFS})
target_link_libraries(K2000Reborn PRIVATE k2_app k2_fonts juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags $<$<CXX_COMPILER_ID:MSVC>:juce::juce_recommended_warning_flags>)

# Steinberg's ASIO SDK (its GPLv3 option), for the standalone app on Windows; without the folder the app has no ASIO.
set(K2_ASIO_SDK_DIR "" CACHE PATH "Steinberg ASIO SDK (the folder with common/asio.h)")
if(WIN32 AND EXISTS "${K2_ASIO_SDK_DIR}/common/asio.h")
  target_compile_definitions(K2000Reborn PUBLIC JUCE_ASIO=1)
  target_include_directories(K2000Reborn PRIVATE "${K2_ASIO_SDK_DIR}/common")
endif()

# Checks without a window; app_vst3_loads loads the built VST3 through JUCE's plugin host, app_au_loads the installed Audio Unit.
# They link the plugin's shared code, as JUCE's own wrappers do, so JUCE and the app's files are compiled once.
add_executable(k2_app_tests tests/app_tests.cpp)
target_include_directories(k2_app_tests PRIVATE $<TARGET_PROPERTY:K2000Reborn,INCLUDE_DIRECTORIES> source ../tests)
target_compile_definitions(k2_app_tests PRIVATE K2_ROM_DIR="${K2_ROM_DIR}" K2_DOCS_DIR="${CMAKE_SOURCE_DIR}/docs" _CRT_SECURE_NO_WARNINGS
  K2_VST3_PATH="$<GENEX_EVAL:$<TARGET_PROPERTY:K2000Reborn_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")
add_dependencies(k2_app_tests K2000Reborn_VST3)
target_link_libraries(k2_app_tests PRIVATE K2000Reborn k2_app k2_fonts)
set_target_properties(k2_app_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/k2_app_tests_artefacts)  # where it was
add_test(NAME k2_app_tests COMMAND k2_app_tests)
