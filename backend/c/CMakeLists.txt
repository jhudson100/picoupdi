cmake_minimum_required(VERSION 3.13)
include($ENV{PICO_SDK_PATH}/pico_sdk_init.cmake)
project(picoupdi)


#set(PICO_CLIB none)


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
)
 
target_link_libraries(
    picoupdi
    pico_stdlib
    hardware_pio
    pico_status_led
    tinyusb_device
    pico_async_context_threadsafe_background
    pico_unique_id
    hardware_irq
    hardware_pwm
    hardware_dma
)

#ensure tinyusb can find our config files
target_include_directories(
    picoupdi
    PRIVATE ${CMAKE_CURRENT_LIST_DIR}
)

#generate pio files
pico_generate_pio_header(picoupdi ${CMAKE_CURRENT_LIST_DIR}/sendReceive.pio)

#1=enable serial over usb and picotool
pico_enable_stdio_usb(picoupdi 0)

#1=enable serial over uart pins
pico_enable_stdio_uart(picoupdi 0)

#this creates the map, bin, hex, and uf2 files
pico_add_extra_outputs(picoupdi)
