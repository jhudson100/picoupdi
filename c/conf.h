#pragma once


#define F_CPU 100'000'000ULL
#define SYSTEM_CLOCK_MHZ 100
#define BACKEND_VERSION 0x2658

//0=top left
//15=bottom left
#define GPIO_NUMBER 0

//for updi communication, not pico <-> host
#define DEFAULT_BIT_RATE 38400