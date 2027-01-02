cmake_minimum_required(VERSION 3.22)
project(P5Rev3 VERSION 1.3.1 LANGUAGES C CXX)

option(P5_BUILD_PLUGIN "Build the VST3 and the standalone application (needs JUCE)" ON)
option(P5_BUILD_TESTS "Build the test programs" ON)
option(P5_JUCE_AS_IS "Leave a fault of JUCE in, to show what the correction is for. Not for use" OFF)
set(P5_JUCE_DIR "" CACHE PATH "A local JUCE 9.0.4 checkout; fetched from GitHub when empty")
set(P5_PRODUCT "Prophet-5")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_library(p5engine STATIC
    engine/Analog.cpp engine/Board.cpp engine/Cem3320.cpp engine/Engine.cpp engine/Roms.cpp
    third_party/z80/z80.c)
target_include_directories(p5engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
if(MSVC)
    target_compile_options(p5engine PRIVATE /W4 $<$<CONFIG:Release>:/O2>)
    set_source_files_properties(third_party/z80/z80.c PROPERTIES COMPILE_OPTIONS "/W0")
else()
    target_compile_options(p5engine PRIVATE -Wall -Wextra $<$<CONFIG:Release>:-O3>)
endif()

if(P5_BUILD_TESTS)
    enable_testing()
    add_executable(filter_trace tests/spice/filter_trace.cpp)
    target_link_libraries(filter_trace PRIVATE p5engine)
    foreach(t dsp_tests firmware_tests p5render ab_render)
        add_executable(${t} tests/${t}.cpp)
        target_link_libraries(${t} PRIVATE p5engine)
    endforeach()
    add_test(NAME dsp COMMAND dsp_tests)
    # Give the folder with the ROM files in P5_ROMS; without them this test is skipped.
    add_test(NAME firmware COMMAND firmware_tests)
    set_tests_properties(firmware PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 1200)
endif()

if(P5_BUILD_PLUGIN)
    if(P5_JUCE_DIR)
        add_subdirectory(${P5_JUCE_DIR} juce EXCLUDE_FROM_ALL)
    else()
        include(FetchContent)
        FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.4 GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(JUCE)
    endif()
    # JUCE 9.0.4 waits for ever when a window is closed while IDXGIOutput::WaitForVBlank fails. See cmake/JuceVBlank.cmake.
    if(NOT P5_JUCE_AS_IS)
        include(cmake/JuceVBlank.cmake)
        p5_correct_juce_vblank()
    endif()

    juce_add_plugin(P5
        COMPANY_NAME "Independent Audio Research"
        BUNDLE_ID "audio.independent.p5rev3"
        PLUGIN_MANUFACTURER_CODE InAR
        PLUGIN_CODE P5r3
        PRODUCT_NAME "${P5_PRODUCT}"
        DESCRIPTION "Prophet-5 Rev 3.0 hardware emulation, running the original firmware"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        COPY_PLUGIN_AFTER_BUILD FALSE
        FORMATS VST3 Standalone
        VST3_CATEGORIES Instrument Synth)
    juce_add_binary_data(P5Assets HEADER_NAME P5Assets.h NAMESPACE P5Assets SOURCES
        assets/P5PanelWide.ttf assets/P5PanelNarrow.ttf assets/UncialAntiqua.ttf assets/walnut.jpg)
    target_sources(P5 PRIVATE plugin/Processor.cpp plugin/Library.cpp plugin/PresetStore.cpp plugin/ProgramFile.cpp plugin/Importer.cpp plugin/PresetBrowser.cpp plugin/Editor.cpp plugin/PanelArt.cpp plugin/RomLibrary.cpp)
    target_compile_definitions(P5 PUBLIC
        P5_PRODUCT="${P5_PRODUCT}"
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_REPORT_APP_USAGE=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_ASIO=1 JUCE_WASAPI=1 JUCE_DIRECTSOUND=1)
    target_link_libraries(P5 PRIVATE P5Assets p5engine juce::juce_audio_utils
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

    target_sources(P5_Standalone PRIVATE plugin/Standalone.cpp)
    target_compile_definitions(P5_Standalone PRIVATE JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)

    if(P5_BUILD_TESTS)
        add_executable(plugin_tests tests/plugin_tests.cpp)
        target_link_libraries(plugin_tests PRIVATE P5 p5engine juce::juce_audio_utils)
        target_include_directories(plugin_tests PRIVATE $<TARGET_PROPERTY:P5,INCLUDE_DIRECTORIES>)
        target_compile_definitions(plugin_tests PRIVATE $<TARGET_PROPERTY:P5,COMPILE_DEFINITIONS>)
        add_executable(bench tests/bench.cpp)
        target_link_libraries(bench PRIVATE P5 p5engine juce::juce_audio_utils)
        target_include_directories(bench PRIVATE $<TARGET_PROPERTY:P5,INCLUDE_DIRECTORIES>)
        target_compile_definitions(bench PRIVATE $<TARGET_PROPERTY:P5,COMPILE_DEFINITIONS>)
        juce_add_console_app(vst3_host PRODUCT_NAME vst3_host)
        target_sources(vst3_host PRIVATE tests/vst3_host.cpp)
        target_link_libraries(vst3_host PRIVATE p5engine juce::juce_audio_processors juce::juce_dsp juce::juce_recommended_config_flags)
        target_compile_definitions(vst3_host PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
        add_test(NAME plugin COMMAND plugin_tests)
        set_tests_properties(plugin PROPERTIES SKIP_RETURN_CODE 77)
    endif()
endif()
