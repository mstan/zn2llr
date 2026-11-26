include_guard(GLOBAL)
get_filename_component(SONYZN2_SOURCE_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
if(NOT DEFINED PSXRECOMP_ROOT)
    set(PSXRECOMP_ROOT "${SONYZN2_SOURCE_ROOT}/external/psxrecomp")
endif()
include("${PSXRECOMP_ROOT}/runtime/runtime.cmake")
psxrecomp_register_board(NAME CAPCOM_ZN2 MAIN_RAM_BYTES 4194304
    VRAM_HEIGHT 1024 CPU_HZ 50000000
    SOURCES "${SONYZN2_SOURCE_ROOT}/src/psx_board_provider.c"
        "${PSXRECOMP_ROOT}/runtime/src/psx_sio_wire.c"
    CONTRACT_FILES
        "${SONYZN2_SOURCE_ROOT}/src/inputs.cpp"
        "${SONYZN2_SOURCE_ROOT}/include/zn2/inputs.h"
        "${SONYZN2_SOURCE_ROOT}/include/zn2/input.h"
        "${SONYZN2_SOURCE_ROOT}/src/board_state.h"
        "${SONYZN2_SOURCE_ROOT}/src/board_state.c"
        "${SONYZN2_SOURCE_ROOT}/src/image_state.h"
        "${SONYZN2_SOURCE_ROOT}/src/image_state.c"
        "${SONYZN2_SOURCE_ROOT}/include/zn2/eeprom.h"
        "${SONYZN2_SOURCE_ROOT}/src/eeprom.c"
        "${SONYZN2_SOURCE_ROOT}/include/zn2/nvram.h"
        "${SONYZN2_SOURCE_ROOT}/src/nvram.cpp"
        "${PSXRECOMP_ROOT}/runtime/include/psx_sio_wire.h"
        "${SONYZN2_SOURCE_ROOT}/include/zn2/cat702.h"
        "${SONYZN2_SOURCE_ROOT}/src/cat702.c"
        "${SONYZN2_SOURCE_ROOT}/include/zn2/mcu.h"
        "${SONYZN2_SOURCE_ROOT}/src/mcu.c"
        "${SONYZN2_SOURCE_ROOT}/include/zn2/rom_bus.h"
        "${SONYZN2_SOURCE_ROOT}/src/rom_bus.c"
    "${SONYZN2_SOURCE_ROOT}/include/zn2/sound.h"
    "${SONYZN2_SOURCE_ROOT}/src/sound/dsp16a.hpp"
    "${SONYZN2_SOURCE_ROOT}/src/sound/dsp16a.cpp"
    "${SONYZN2_SOURCE_ROOT}/src/sound/qsound.hpp"
    "${SONYZN2_SOURCE_ROOT}/src/sound/qsound.cpp"
    "${SONYZN2_SOURCE_ROOT}/src/sound/sound_board.hpp"
    "${SONYZN2_SOURCE_ROOT}/src/sound/sound_board.cpp"
    "${SONYZN2_SOURCE_ROOT}/src/sound/sound_api.cpp"
    "${SONYZN2_SOURCE_ROOT}/src/sound/state_io.hpp"
    "${SONYZN2_SOURCE_ROOT}/third_party/superzazu/z80.h"
    "${SONYZN2_SOURCE_ROOT}/third_party/superzazu/z80.c")
function(sonyzn2_add_runtime target)
    psxrecomp_add_runtime_target(${target} BOARD CAPCOM_ZN2 ${ARGN})
    target_link_libraries(${target} PRIVATE sonyzn2::devices sonyzn2::sound sonyzn2::inputs)
endfunction()
