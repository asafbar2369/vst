cmake_minimum_required(VERSION 3.20)
set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "The oldest macOS: the first one for Apple Silicon")
project(k2_reborn CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)  # the libraries go into the VST3

option(K2_SANITIZE "Instrument C/C++ targets with AddressSanitizer and UBSan (Linux GCC/Clang)" OFF)
if(K2_SANITIZE)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    message(FATAL_ERROR "K2_SANITIZE currently requires Linux with GCC or Clang")
  endif()
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined)
  add_link_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
endif()

if(MSVC)
  add_compile_options(/W4)
else()
  add_compile_options(-Wall -Wextra)
  add_compile_options(-ffp-contract=off)  # ARM has fused multiply-adds, which round differently: the sound is the same everywhere
endif()

set(K2_ROM_DIR "${CMAKE_SOURCE_DIR}/roms" CACHE PATH "ROM files, made by tools/get_roms.py")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

enable_testing()

add_library(ens_common INTERFACE)
target_include_directories(ens_common INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Motorola 68000 core, copied unchanged from TS Reborn.
add_library(ens_m68k STATIC src/m68k/m68k_decode.cpp src/m68k/m68k_cpu.cpp src/m68k/m68k_ea.cpp
  src/m68k/m68k_ops_data.cpp src/m68k/m68k_alu.cpp src/m68k/m68k_ops_arith.cpp
  src/m68k/m68k_ops_logic.cpp src/m68k/m68k_ops_flow.cpp src/m68k/m68k_dis.cpp)
target_link_libraries(ens_m68k PUBLIC ens_common)

# The sound chips.
add_library(k2_sound STATIC src/hobbes/microcode.cpp src/hobbes/hobbes.cpp src/hobbes/translate.cpp src/calvin/calvin.cpp)
target_link_libraries(k2_sound PUBLIC ens_common)

# The effects unit.
add_library(k2_fx STATIC src/fx/hd6303.cpp src/fx/fx_dsp.cpp src/fx/fx.cpp)
target_link_libraries(k2_fx PUBLIC ens_common)

# The K2000 around it.
add_library(k2_core STATIC src/k2/tmp68301.cpp src/k2/lcd.cpp src/k2/scanner.cpp src/k2/fdc.cpp src/k2/scsi.cpp
  src/k2/machine.cpp)
target_link_libraries(k2_core PUBLIC ens_m68k k2_sound k2_fx)

# From the machine to an audio callback.
# The K2000's objects (programs, keymaps, samples, effects), their .krz files and SysEx: from K2VAST and KurzFiler, see NOTICE.md.
add_library(k2_objects STATIC src/objects/krz.cpp src/objects/program.cpp src/objects/sysex.cpp src/objects/effect_edit.cpp
  src/objects/keymap_edit.cpp src/objects/audio_file.cpp src/objects/sample_edit.cpp)
target_include_directories(k2_objects PUBLIC src)
if(NOT MSVC)
  target_compile_options(k2_objects PRIVATE -Wno-misleading-indentation -Wno-parentheses -Wno-dangling-reference)
endif()

add_library(k2_app STATIC src/app/resampler.cpp src/app/engine.cpp src/app/first_start.cpp src/app/rom_id.cpp src/app/rom_scan.cpp src/app/image.cpp)
target_link_libraries(k2_app PUBLIC k2_core k2_objects)

# Tom Harte's per-instruction tests (.m68t reader and runner); the data itself is not in the repo.
add_library(ens_m68k_harte STATIC src/m68k/harte_format.cpp)
target_link_libraries(ens_m68k_harte PUBLIC ens_m68k)
set(ENS_M68K_TESTS_DIR "${CMAKE_SOURCE_DIR}/testdata/680x0/68000/m68t" CACHE PATH
  "Converted Tom Harte 68000 tests (tools/m68k_harte/convert_harte.py); m68k_suite skips when absent")
add_executable(m68k_harte tools/m68k_harte/main.cpp)
target_link_libraries(m68k_harte PRIVATE ens_m68k_harte)
target_compile_definitions(m68k_harte PRIVATE _CRT_SECURE_NO_WARNINGS)
add_test(NAME m68k_suite COMMAND m68k_harte ${ENS_M68K_TESTS_DIR})

add_executable(m68k_dis tools/m68k_dis/main.cpp)
target_link_libraries(m68k_dis PRIVATE ens_m68k)

add_executable(k2emu tools/k2emu/main.cpp)
target_link_libraries(k2emu PRIVATE k2_app)
target_include_directories(k2emu PRIVATE tests)
target_compile_definitions(k2emu PRIVATE _CRT_SECURE_NO_WARNINGS)

add_subdirectory(tests)

# Optional diagnostic, run on a quiet machine with privately installed firmware; not a CI deadline gate.
add_executable(k2bench tools/k2bench/main.cpp)
target_link_libraries(k2bench PRIVATE k2_app)
target_include_directories(k2bench PRIVATE tests)
target_compile_definitions(k2bench PRIVATE K2_ROM_DIR="${K2_ROM_DIR}" ENS_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data" _CRT_SECURE_NO_WARNINGS)

option(K2_BUILD_APP "The standalone app and the plugins (needs JUCE, see README.md)" OFF)
if(K2_BUILD_APP)
  add_subdirectory(app)
endif()
