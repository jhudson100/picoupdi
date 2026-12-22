// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.


#pragma once


#define F_CPU 100'000'000ULL
#define SYSTEM_CLOCK_MHZ 100
#define BACKEND_VERSION 0x2658

//UART for serial debug console
#define SERIAL_DEBUG_UART uart0
#define SERIAL_DEBUG_TRANSMIT_GPIO 0
#define SERIAL_DEBUG_RECV_GPIO 1

//GPIO for programming pin
//0=top left
//15=bottom left
#define GPIO_NUMBER 15

//debug GPIO
// #define DEBUG_GPIO_NUMBER 2

//UART for serial monitor
//16=bottom right
//17=one up from bottom right
#define SERIAL_MONITOR_UART uart1
#define SERIAL_MONITOR_UART_IRQ UART1_IRQ
#define SERIAL_MONITOR_DATA_IN 5
#define SERIAL_MONITOR_DATA_OUT 4

//default bit rate for serial monitor
#define SERIAL_MONITOR_BIT_RATE 115200

//for updi communication, not pico <-> host
//Conservative default; can adjust higher as needed.
#define DEFAULT_BIT_RATE 38400

//small delay between bytes; AVR stops
//responding if we send bytes back to back
//50us works sporadically
//100us seems to be reliable
#define DEFAULT_BACK_TO_BACK_DELAY 100

//PWM GPIO
#define PWM_GPIO 14