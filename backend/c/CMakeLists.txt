# Copyright (c) 2026 J Hudson
# See the LICENSE file for more information.


cmake_minimum_required(VERSION 3.13)

add_compile_options(
    -I ${CMAKE_SOURCE_DIR}/clib
)

add_link_options(-nostdlib)

include(/usr/local/pico-sdk/pico_sdk_init.cmake)

project(picoupdi)

#set(PICO_CLIB picolibc)

pico_sdk_init()

add_executable(picoupdi
    main.c
    report.c
    scratchspace.c
    updi.c
    util.c
    pio.c
    usb.c
    usb_descriptors.c
    commands.c
    clib/stdio.c
    clib/sys/cdefs.c
    clib/string.c
)

#pico_set_float_implementation(picoupdi none)
#pico_set_double_implementation(picoupdi none)


target_link_libraries( picoupdi PRIVATE
    pico_platform
    pico_stdlib
    hardware_pio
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

#use uart 1 for serial debug console
target_compile_definitions( picoupdi PRIVATE
    SERIAL_DEBUG_UART=uart1
    PICO_DEFAULT_UART=1
    PICO_DEFAULT_UART_TX_PIN=8
    PICO_DEFAULT_UART_RX_PIN=9
)

if( PICO_BOARD STREQUAL "pico" )
    message( STATUS  "Compile for Pico")

    target_compile_definitions(picoupdi PRIVATE 
        IS_PICO=1
        IS_PICO_W=0
    )

    target_link_libraries( picoupdi PRIVATE
        pico_status_led
    )

elseif( PICO_BOARD STREQUAL "pico_w" )

    message( STATUS  "Compile for Pico W")
    
    target_link_libraries(picoupdi PRIVATE 
        pico_status_led
        pico_cyw43_arch_none
    )
    
    target_compile_definitions(picoupdi PRIVATE 
        IS_PICO=0
        IS_PICO_W=1
    )
else()
    message(FATAL_ERROR "No PICO_BOARD symbol defined")
endif()

target_compile_options( picoupdi PRIVATE
    -Wall
)

#disable check for division by zero
#target_compile_definitions( picoupdi PRIVATE
#    PICO_DIVIDER_CALL_IDIV0=0
#    PICO_DIVIDER_CALL_LDIV0=0
#)

#generate pio files
pico_generate_pio_header(picoupdi ${CMAKE_CURRENT_LIST_DIR}/sendReceive.pio)

#1=enable serial over usb and picotool
pico_enable_stdio_usb(picoupdi 0)

#1=enable serial over uart pins
pico_enable_stdio_uart(picoupdi 0)

#this creates the map, bin, hex, and uf2 files
pico_add_extra_outputs(picoupdi)
