#pragma once


#define F_CPU 100'000'000ULL
#define SYSTEM_CLOCK_MHZ 100
#define BACKEND_VERSION 0x2658

//GPIO for programming pin
//0=top left
#define GPIO_NUMBER 0

//UART for serial monitor
//16=bottom right
//17=one up from bottom right
#define SERIAL_MONITOR_UART uart0
#define SERIAL_MONITOR_UART_IRQ UART0_IRQ
#define SERIAL_MONITOR_DATA_IN 17
#define SERIAL_MONITOR_DATA_OUT 16

//default bit rate for serial monitor
#define SERIAL_MONITOR_BIT_RATE 115200

//for updi communication, not pico <-> host
//Conservative default; can adjust higher as needed.
#define DEFAULT_BIT_RATE 56800

//small delay between bytes; AVR stops
//responding if we send bytes back to back
//50us works sporadically
//100us seems to be reliable
#define DEFAULT_BACK_TO_BACK_DELAY 100

//PWM GPIO. 15=bottom left corner. Section 4.5.2 gives
//channel 
#define PWM_GPIO 15