cmake_minimum_required(VERSION 3.20)
project(sonyzn2 VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(sonyzn2_devices STATIC src/cat702.c src/mcu.c)
add_library(sonyzn2::devices ALIAS sonyzn2_devices)
target_include_directories(sonyzn2_devices PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

# The same disclosure is compiled into the device provider and shipped with
# builds. Original MCU firmware is unavailable; this is a protocol model.
configure_file(cmake/board-manifest.json.in sonyzn2-board.json @ONLY)

include(CTest)
if(BUILD_TESTING)
    add_executable(zn2_serial_devices_test tests/serial_devices.c)
    target_link_libraries(zn2_serial_devices_test PRIVATE sonyzn2::devices)
    add_test(NAME zn2_serial_devices COMMAND zn2_serial_devices_test)
endif()
