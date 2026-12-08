cmake_minimum_required(VERSION 3.20)
project(sonyzn2 VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

include("${CMAKE_CURRENT_SOURCE_DIR}/external/psxrecomp/cmake/SharedCoreIntegration.cmake")

# Developer emitters reuse the exact pinned PSXRecomp implementation. The
# board only supplies its firmware profile and changes the executable names.
option(SONYZN2_BUILD_RECOMPILER "Build the ZN-2 native code generators" OFF)
if(SONYZN2_BUILD_RECOMPILER)
    set(PSXRECOMP_ENABLE_CHD OFF CACHE BOOL "ZN-2 uses ROM sets rather than CHD media")
    add_subdirectory(external/psxrecomp/recompiler recompiler)
    set_target_properties(psxrecomp-game PROPERTIES OUTPUT_NAME sonyzn2-recompiler)
    set_target_properties(psxrecomp-bios PROPERTIES OUTPUT_NAME sonyzn2-bios)
endif()

add_library(sonyzn2_devices STATIC src/cat702.c src/mcu.c src/rom_bus.c src/eeprom.c src/nvram.cpp src/board_state.c src/image_state.c)
add_library(sonyzn2::devices ALIAS sonyzn2_devices)
target_link_libraries(sonyzn2_devices PRIVATE recomp-persistence-core::core)
target_include_directories(sonyzn2_devices PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_include_directories(sonyzn2_devices PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/external/psxrecomp/runtime/include")
target_compile_features(sonyzn2_devices PRIVATE cxx_std_17)
add_library(sonyzn2_sound STATIC src/sound/dsp16a.cpp src/sound/qsound.cpp
    src/sound/sound_board.cpp src/sound/sound_api.cpp third_party/superzazu/z80.c)
add_library(sonyzn2::sound ALIAS sonyzn2_sound)
target_compile_features(sonyzn2_sound PRIVATE cxx_std_17)
target_include_directories(sonyzn2_sound PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_include_directories(sonyzn2_sound PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/external/psxrecomp/runtime/include")
add_library(sonyzn2_inputs STATIC src/inputs.cpp
    "${CMAKE_CURRENT_SOURCE_DIR}/external/psxrecomp/runtime/src/lobby_ws/rnet_sha1.c")
add_library(sonyzn2::inputs ALIAS sonyzn2_inputs)
target_compile_features(sonyzn2_inputs PRIVATE cxx_std_17)
target_compile_definitions(sonyzn2_inputs PRIVATE rnet_sha1=zn2_input_sha1)
target_include_directories(sonyzn2_inputs PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_include_directories(sonyzn2_inputs PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/external/psxrecomp/runtime/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/psxrecomp/runtime/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/psxrecomp/recompiler/lib/toml11")
target_link_libraries(sonyzn2_inputs PRIVATE sonyzn2::devices recomp-mod-core::core)

# The same disclosure is compiled into the device provider and shipped with
# builds. Original MCU firmware is unavailable; this is a protocol model.
configure_file(cmake/board-manifest.json.in sonyzn2-board.json @ONLY)

include(CTest)
if(BUILD_TESTING)
    find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
    add_executable(zn2_image_state_test tests/image_state.c)
    target_include_directories(zn2_image_state_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(zn2_image_state_test PRIVATE sonyzn2::devices)
    add_test(NAME zn2_image_state COMMAND zn2_image_state_test)
    add_executable(zn2_board_state_test tests/board_state.c
        "${CMAKE_CURRENT_SOURCE_DIR}/external/psxrecomp/runtime/src/psx_sio_wire.c")
    target_include_directories(zn2_board_state_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/external/psxrecomp/runtime/include")
    target_link_libraries(zn2_board_state_test PRIVATE sonyzn2::devices)
    add_test(NAME zn2_board_state COMMAND zn2_board_state_test)
    add_executable(zn2_eeprom_test tests/eeprom.c)
    target_link_libraries(zn2_eeprom_test PRIVATE sonyzn2::devices)
    add_test(NAME zn2_eeprom COMMAND zn2_eeprom_test)
    add_executable(zn2_nvram_test tests/nvram.cpp)
    target_compile_features(zn2_nvram_test PRIVATE cxx_std_17)
    target_link_libraries(zn2_nvram_test PRIVATE sonyzn2::devices)
    add_test(NAME zn2_nvram COMMAND zn2_nvram_test "${CMAKE_CURRENT_BINARY_DIR}/nvram-test-owned")
    add_executable(zn2_input_test tests/input.c)
    target_link_libraries(zn2_input_test PRIVATE sonyzn2::devices)
    add_test(NAME zn2_input COMMAND zn2_input_test)
    add_executable(zn2_serial_devices_test tests/serial_devices.c)
    target_link_libraries(zn2_serial_devices_test PRIVATE sonyzn2::devices)
    add_test(NAME zn2_serial_devices COMMAND zn2_serial_devices_test)
    add_executable(zn2_rom_bus_test tests/rom_bus.c)
    target_link_libraries(zn2_rom_bus_test PRIVATE sonyzn2::devices)
    add_test(NAME zn2_rom_bus COMMAND zn2_rom_bus_test)
    add_test(NAME zn2_rom_manifest
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/rom_manifest.py")
    set(_psx_runtime "${CMAKE_CURRENT_SOURCE_DIR}/external/psxrecomp/runtime")
    add_executable(zn2_replay_input_test tests/replay_input.c
        "${_psx_runtime}/src/replay_input_scope.c")
    target_include_directories(zn2_replay_input_test PRIVATE "${_psx_runtime}/include")
    target_compile_definitions(zn2_replay_input_test PRIVATE PSX_BOARD_EXTERNAL=1)
    add_test(NAME zn2_replay_input COMMAND zn2_replay_input_test)
    add_executable(zn2_system_snapshot_test "${_psx_runtime}/tests/test_mod_snapshot.c"
        "${_psx_runtime}/src/mod_snapshot.c")
    target_include_directories(zn2_system_snapshot_test PRIVATE "${_psx_runtime}/include")
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(zn2_system_snapshot_test PRIVATE -UNDEBUG)
    endif()
    add_test(NAME zn2_system_snapshot COMMAND zn2_system_snapshot_test)
    foreach(_profile ps1 zn2)
        add_executable(zn2_geometry_${_profile}_test tests/psx_geometry.c
            "${_psx_runtime}/src/gpu_sw_renderer.c"
            "${_psx_runtime}/src/gpu_vram_dirty.c"
            "${_psx_runtime}/src/psx_ram_geometry.c")
        target_include_directories(zn2_geometry_${_profile}_test PRIVATE "${_psx_runtime}/include")
        if(_profile STREQUAL "zn2")
            target_compile_definitions(zn2_geometry_${_profile}_test PRIVATE
                PSX_BOARD_EXTERNAL=1 PSX_BOARD_MAIN_RAM_BYTES=4194304u
                PSX_BOARD_VRAM_HEIGHT=1024 PSX_BOARD_CPU_HZ=50000000u)
        endif()
        if(NOT WIN32)
            target_link_libraries(zn2_geometry_${_profile}_test PRIVATE m)
        endif()
        add_test(NAME zn2_geometry_${_profile} COMMAND zn2_geometry_${_profile}_test)
    endforeach()
    if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
        add_executable(zn2_lle_restore_stack_test tests/lle_restore_stack.c
            "${_psx_runtime}/src/psx_fiber.c")
        target_include_directories(zn2_lle_restore_stack_test PRIVATE "${_psx_runtime}/include")
        target_compile_definitions(zn2_lle_restore_stack_test PRIVATE
            PSX_BOARD_EXTERNAL=1 PSX_BOARD_LLE_STATE_RESTORE=1
            PSX_ENABLE_BLOCK_CYCLES=1 PSX_NO_DEBUG_TOOLS=1)
        target_compile_options(zn2_lle_restore_stack_test PRIVATE -O2 -flto -ffunction-sections -fdata-sections)
        target_link_options(zn2_lle_restore_stack_test PRIVATE -flto -Wl,--gc-sections)
        add_test(NAME zn2_lle_restore_stack COMMAND zn2_lle_restore_stack_test)
        foreach(_profile ps1 zn2)
            add_executable(zn2_gpu_status_${_profile}_test
                "${_psx_runtime}/tests/test_gpu_interlace_status.c")
            target_include_directories(zn2_gpu_status_${_profile}_test PRIVATE "${_psx_runtime}/include")
            target_compile_definitions(zn2_gpu_status_${_profile}_test PRIVATE
                PSX_ENABLE_BLOCK_CYCLES=1 PSX_NO_DEBUG_TOOLS=1)
            if(_profile STREQUAL "zn2")
                target_compile_definitions(zn2_gpu_status_${_profile}_test PRIVATE
                    PSX_BOARD_EXTERNAL=1 PSX_BOARD_MAIN_RAM_BYTES=4194304u
                    PSX_BOARD_VRAM_HEIGHT=1024 PSX_BOARD_CPU_HZ=50000000u)
            endif()
            target_compile_options(zn2_gpu_status_${_profile}_test PRIVATE -O2 -fwhole-program)
            add_test(NAME zn2_gpu_status_${_profile} COMMAND zn2_gpu_status_${_profile}_test)
        endforeach()
    endif()
    add_executable(zn2_board_bus_test tests/psx_board.c "${_psx_runtime}/src/psx_board.c")
    target_include_directories(zn2_board_bus_test PRIVATE "${_psx_runtime}/include")
    target_compile_definitions(zn2_board_bus_test PRIVATE PSX_BOARD_EXTERNAL=1
        "PSX_BOARD_ID=\"SYNTHETIC\"")
    add_test(NAME zn2_board_bus COMMAND zn2_board_bus_test)
    add_executable(zn2_sio_wire_test tests/sio_wire.c "${_psx_runtime}/src/psx_sio_wire.c")
    target_include_directories(zn2_sio_wire_test PRIVATE "${_psx_runtime}/include")
    add_test(NAME zn2_sio_wire COMMAND zn2_sio_wire_test)
    # Reuse the production loader's existing section-GC fixture pattern.
    # Unsupported fixture linkers must not block portable runtime builds.
    if(NOT MSVC AND NOT APPLE AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    add_executable(zn2_inputs_test tests/inputs.cpp "${_psx_runtime}/src/mod_packages.cpp"
        "${_psx_runtime}/src/crc32.c" "${_psx_runtime}/src/psx_sha256.c")
    target_include_directories(zn2_inputs_test PRIVATE "${_psx_runtime}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/external/psxrecomp/recompiler/lib/toml11")
    target_link_libraries(zn2_inputs_test PRIVATE sonyzn2::inputs)
    target_compile_options(zn2_inputs_test PRIVATE -O2 -flto -ffunction-sections -fdata-sections)
    target_link_options(zn2_inputs_test PRIVATE -flto -Wl,--gc-sections)
    add_test(NAME zn2_native_inputs COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/inputs.py" "$<TARGET_FILE:zn2_inputs_test>")
    add_executable(zn2_board_code_test tests/psx_board_code.c
        "${_psx_runtime}/src/psx_board.c" "${_psx_runtime}/src/overlay_loader.c"
        "${_psx_runtime}/src/host_span_ring.c" "${_psx_runtime}/src/crc32.c")
    target_include_directories(zn2_board_code_test PRIVATE "${_psx_runtime}/include")
    target_compile_definitions(zn2_board_code_test PRIVATE PSX_BOARD_EXTERNAL=1
        PSX_BOARD_MAIN_RAM_BYTES=4194304u PSX_HAS_OVERLAY_DISPATCH PSX_NO_DEBUG_TOOLS
        "PSX_BOARD_ID=\"SYNTHETIC\"")
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(zn2_board_code_test PRIVATE -O2 -flto -ffunction-sections -fdata-sections)
        target_link_options(zn2_board_code_test PRIVATE -flto -Wl,--gc-sections)
    endif()
    add_test(NAME zn2_board_code COMMAND zn2_board_code_test)
    endif()
endif()
