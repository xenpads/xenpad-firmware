cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project(xenpad_one C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(xenpad_one
    src/main.c
    src/usb_descriptors.c
    src/gesture.c
    src/led.c
    src/ws2812.c
    src/settings.c
    src/flash_store.c
)

pico_generate_pio_header(xenpad_one ${CMAKE_CURRENT_LIST_DIR}/ws2812.pio)

target_include_directories(xenpad_one PRIVATE src)
target_link_libraries(xenpad_one PRIVATE
    pico_stdlib
    pico_unique_id
    pico_bootrom
    hardware_pio
    hardware_flash
    hardware_sync
    tinyusb_device
    tinyusb_board
)

target_compile_definitions(xenpad_one PRIVATE
    CFG_TUSB_CONFIG_FILE="tusb_config.h"
)

pico_add_extra_outputs(xenpad_one)