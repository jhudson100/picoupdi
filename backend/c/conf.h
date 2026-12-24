// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.


#pragma once


#define F_CPU 100'000'000ULL
#define SYSTEM_CLOCK_MHZ 100
#define BACKEND_VERSION 0x2658

//UART for serial debug console
//use definitions from CMakeLists.txt
#ifndef SERIAL_DEBUG_UART
    #error define SERIAL_DEBUG_UART in CMakeLists.txt
#endif
#define SERIAL_DEBUG_TRANSMIT_GPIO PICO_DEFAULT_UART_TX_PIN
#define SERIAL_DEBUG_RECV_GPIO PICO_DEFAULT_UART_RX_PIN

//GPIO for programming pin
//15=bottom left
#define UPDI_GPIO_NUMBER 15

//UART for serial monitor
//(relays serial data from one place to another)
//DATA_IN = GPIO 5 = pin 7
//DATA_OUT = 16=bottom right
//17=one up from bottom right
#define SERIAL_MONITOR_UART uart0
#define SERIAL_MONITOR_UART_IRQ UART0_IRQ
#define SERIAL_MONITOR_DATA_OUT 0
#define SERIAL_MONITOR_DATA_IN 1

//default bit rate for serial monitor
#define SERIAL_MONITOR_BIT_RATE 115200

//for updi communication, not pico <-> host
//Conservative default; can adjust higher as needed.
#define DEFAULT_BIT_RATE 38400

//small delay between bytes; AVR stops
//responding if we send bytes back to back
#define DEFAULT_BACK_TO_BACK_DELAY 100

//waveform output GPIO. 16=bottom right
#define WAVE_GPIO 16