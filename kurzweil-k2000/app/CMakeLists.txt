# KURZWEIL K2000, an unofficial emulator: the standalone app, the VST3 and, on macOS, the Audio Unit. JUCE is not in the repository: configure with
# -DFETCHCONTENT_SOURCE_DIR_JUCE=<a JUCE 8.0.16-security folder>, else it is downloaded into the build folder.
enable_language(C)
include(FetchContent)
FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE GIT_TAG 8.0.16-security
  GIT_SHALLOW TRUE GIT_CONFIG core.longpaths=true)
FetchContent_MakeAvailable(juce)

# Fixed for good: a DAW finds the plugin of a saved project by these.
juce_add_plugin(K2000Unofficial
  PRODUCT_NAME "KURZWEIL K2000"
  VERSION 2.0.1
  BUNDLE_ID org.k2000unofficial.emulator
  COMPANY_NAME "K2000 Unofficial Emulator Project"
  DESCRIPTION "Unofficial emulator of the Kurzweil K2000. Not made or endorsed by Kurzweil."
  COMPANY_COPYRIGHT "Based on K2000 Reborn, Copyright (C) 2026 Anthony C. Bartman. AGPL-3.0."
  PLUGIN_MANUFACTURER_CODE K2un
  PLUGIN_CODE K2uo
  FORMATS Standalone VST3 AU  # JUCE leaves out the AU where there is none
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT TRUE
  ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.png")

file(GLOB K2_FONT_FILES CONFIGURE_DEPENDS resources/fonts/*.otf resources/fonts/*.ttf)
juce_add_binary_data(k2_fonts HEADER_NAME Fonts.h NAMESPACE Fonts SOURCES ${K2_FONT_FILES})
juce_add_binary_data(k2_artwork HEADER_NAME Artwork.h NAMESPACE Artwork SOURCES resources/art/panel.jpg resources/art/parts.png)
set_target_properties(k2_fonts k2_artwork PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(K2_APP_SOURCES source/Processor.cpp source/Drives.cpp source/Panel.cpp source/Settings.cpp source/RomFolder.cpp
  source/Cells.cpp source/Pages.cpp source/Librarian.cpp source/Art.cpp)
set(K2_APP_DEFS K2_VERSION="2.0.1" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_sources(K2000Unofficial PRIVATE ${K2_APP_SOURCES})
target_compile_definitions(K2000Unofficial PUBLIC ${K2_APP_DEFS})
target_link_libraries(K2000Unofficial PRIVATE k2_app k2_fonts k2_artwork juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags $<$<CXX_COMPILER_ID:MSVC>:juce::juce_recommended_warning_flags>)

# Steinberg's ASIO SDK (its GPLv3 option), for the standalone app on Windows; without the folder the app has no ASIO.
set(K2_ASIO_SDK_DIR "" CACHE PATH "Steinberg ASIO SDK (the folder with common/asio.h)")
if(WIN32 AND EXISTS "${K2_ASIO_SDK_DIR}/common/asio.h")
  target_compile_definitions(K2000Unofficial PUBLIC JUCE_ASIO=1)
  target_include_directories(K2000Unofficial PRIVATE "${K2_ASIO_SDK_DIR}/common")
endif()

# Names, checks and sorts ROM dumps from the command line.
juce_add_console_app(k2rom PRODUCT_NAME "k2rom" VERSION 2.0.1)
target_sources(k2rom PRIVATE source/k2rom.cpp source/RomFolder.cpp)
target_compile_definitions(k2rom PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(k2rom PRIVATE k2_app juce::juce_core PUBLIC juce::juce_recommended_config_flags)

# Checks without a window; app_vst3_loads loads the built VST3 through JUCE's plugin host, app_au_loads the installed Audio Unit.
juce_add_console_app(k2_app_tests PRODUCT_NAME "k2_app_tests" VERSION 2.0.1 PLUGINHOST_AU TRUE)
target_sources(k2_app_tests PRIVATE tests/app_tests.cpp ${K2_APP_SOURCES})
target_include_directories(k2_app_tests PRIVATE source ../tests)
target_compile_definitions(k2_app_tests PRIVATE ${K2_APP_DEFS} JUCE_PLUGINHOST_VST3=1 JucePlugin_Name="KURZWEIL K2000"
  K2_ROM_DIR="${K2_ROM_DIR}" K2_DOCS_DIR="${CMAKE_SOURCE_DIR}/docs" _CRT_SECURE_NO_WARNINGS
  K2_VST3_PATH="$<GENEX_EVAL:$<TARGET_PROPERTY:K2000Unofficial_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")
add_dependencies(k2_app_tests K2000Unofficial_VST3)
target_link_libraries(k2_app_tests PRIVATE k2_app k2_fonts k2_artwork juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags $<$<CXX_COMPILER_ID:MSVC>:juce::juce_recommended_warning_flags>)
add_test(NAME k2_app_tests COMMAND k2_app_tests)
