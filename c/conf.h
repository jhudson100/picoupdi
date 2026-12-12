#pragma once


#define F_CPU 100'000'000ULL
#define SYSTEM_CLOCK_MHZ 100
#define BACKEND_VERSION 0x2658

//0=top left
//15=bottom left
#define GPIO_NUMBER 0

//for updi communication, not pico <-> host
//Conservative default; can adjust higher as needed.
#define DEFAULT_BIT_RATE 38400

//small delay between bytes; AVR stops
//responding if we send them back to back
//10us works. Use conservative default.
#define DEFAULT_GUARD_TIME_US 100