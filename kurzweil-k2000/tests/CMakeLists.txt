add_executable(k2_tests main.cpp
  test_m68k_cpu.cpp test_m68k_harte_format.cpp test_m68k_alu.cpp test_m68k_irq.cpp test_m68k_dis.cpp
  test_tmp68301.cpp test_lcd.cpp test_scanner.cpp test_microcode.cpp test_hobbes.cpp test_translate.cpp test_calvin.cpp test_hd6303.cpp test_fx.cpp test_fx_words.cpp test_machine.cpp test_firmware.cpp test_sound.cpp test_app.cpp test_engine.cpp test_rom_scan.cpp test_disk.cpp test_scsi.cpp test_vast.cpp)
target_link_libraries(k2_tests PRIVATE ens_m68k_harte k2_app)
target_compile_definitions(k2_tests PRIVATE ENS_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
  K2_ROM_DIR="${K2_ROM_DIR}" _CRT_SECURE_NO_WARNINGS)
add_test(NAME k2_tests COMMAND k2_tests)

add_executable(k2_rt_tests rt_main.cpp)
target_link_libraries(k2_rt_tests PRIVATE k2_app)
target_compile_definitions(k2_rt_tests PRIVATE K2_ROM_DIR="${K2_ROM_DIR}" _CRT_SECURE_NO_WARNINGS)
add_test(NAME k2_rt_tests COMMAND k2_rt_tests)
