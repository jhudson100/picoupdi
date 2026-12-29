// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.


#pragma once

#include <stdio.h>
#include <stdint.h>
#include "pico/stdlib.h"
#include "usb.h"

void ledInit();
void ledState(bool on);
// void resetAVR();
void fatal(const char* msg);

static
inline unsigned min(unsigned a, unsigned b){
    return (a<b) ? a : b;
}

//assumes 100MHz system clock rate
//each cycle = 10ns
static inline void delay_ns(unsigned ns){
    busy_wait_at_least_cycles(ns/10);
}

static inline void delay_us(unsigned us){
    busy_wait_us(us);
}

static inline void delay_ms(unsigned ms){
    busy_wait_us(ms*1000);
}

void dbgprintf(const char* fmt, ...);
void debugOutputString(const char* x);
void debugOutputChar(char c);
void DEBUG(const char* s);
void DEBUGU8(const char* s, uint8_t v);
void DEBUGSTR(const char* s, const char* v);
void DEBUGU8U8(const char* s, uint8_t v, uint8_t v2);
void DEBUGU16(const char* s, uint16_t v1);
void DEBUGU32(const char* s, uint32_t v1);
void DEBUGU32U32(const char* s, uint32_t v1,uint32_t v2);
void DEBUGU32U32U32(const char* s, uint32_t v1,uint32_t v2, uint32_t v3);
void setDebuggingOutput(bool enable);


bool intToString(int32_t value, char buff[], unsigned len);
bool unsignedToString(uint32_t value, char buff[], unsigned len);
bool copyString(char* dest, const char* src, unsigned maxlen);
bool stringsEqual(const char* s1, const char* s2);
uint32_t stringToUnsigned(const char* s);
bool isSpaceCharacter(char c);
void initSerialDebugConsole();