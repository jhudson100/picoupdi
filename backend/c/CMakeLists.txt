cmake_minimum_required(VERSION 3.13)

add_compile_options(
        -isystem ${CMAKE_SOURCE_DIR}/compat 
        -I ${CMAKE_SOURCE_DIR}/compat
)

add_link_options(-nostdlib)

include($ENV{PICO_SDK_PATH}/pico_sdk_init.cmake)

project(picoupdi)

#set(PICO_CLIB picolibc)

pico_sdk_init()

add_executable(picoupdi
    main.c
    report.c
    scratchspace.c
    serial.c
    updi.c
    util.c
    pio.c
    usb.c
    usb_descriptors.c
    commands.c
    compat/stdio.c
    compat/sys/cdefs.c
)

pico_set_float_implementation(picoupdi none)
pico_set_double_implementation(picoupdi none)

#target_compile_options( picoupdi PRIVATE
#    -nostdinc
#)

#target_link_options( picoupdi PRIVATE
#    -nostdlib
#)

target_link_libraries(
    picoupdi
    pico_platform
    pico_stdlib
    hardware_pio
    pico_status_led
    tinyusb_device
    pico_async_context_threadsafe_background
    pico_unique_id
    hardware_irq
    hardware_pwm
    hardware_dma
    pico_stdio
    pico_base
    pico_printf
    pico_stdio_uart
)

#ensure tinyusb can find our config files
target_include_directories(
    picoupdi
    PRIVATE ${CMAKE_CURRENT_LIST_DIR}
)

#target_compile_options( picoupdi PRIVATE
#    -include compat/sys/finline.h
#)

#generate pio files
pico_generate_pio_header(picoupdi ${CMAKE_CURRENT_LIST_DIR}/sendReceive.pio)

#1=enable serial over usb and picotool
pico_enable_stdio_usb(picoupdi 0)

#1=enable serial over uart pins
pico_enable_stdio_uart(picoupdi 1)

#this creates the map, bin, hex, and uf2 files
pico_add_extra_outputs(picoupdi)
