#pragma once

#include <stdio.h>
#include <stdint.h>
#include "pico/stdlib.h"
#include "usb.h"

void sleep(uint8_t msec);
void resetAVR();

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

#if 1
static const char* hx = "0123456789abcdef";
static void OUTU8(uint8_t v){
    outputString(" 0x");
    outputChar(hx[v>>4]);
    outputChar(hx[v&0xf]);
    if( v >= ' ' && v <= 126 ){
        outputString(" (");
        outputChar(v);
        outputString(")");
    }
}
static void OUTU16(uint16_t v1){
    outputString(" 0x");
    outputChar(hx[(v1>>12)&0xf]);
    outputChar(hx[(v1>>8)&0xf]);
    outputChar(hx[(v1>>4)&0xf]);
    outputChar(hx[v1&0xf]);
}
static void OUTU32(uint32_t v1){
    outputString(" 0x");
    outputChar(hx[(v1>>28)&0xf]);
    outputChar(hx[(v1>>24)&0xf]);
    outputChar(hx[(v1>>20)&0xf]);
    outputChar(hx[(v1>>16)&0xf]);
    outputChar(hx[(v1>>12)&0xf]);
    outputChar(hx[(v1>>8)&0xf]);
    outputChar(hx[(v1>>4)&0xf]);
    outputChar(hx[v1&0xf]);
}
static inline void DEBUG(const char* s){
    outputString("DBG>");
    outputString(s);
    outputChar('\n');
}
static inline void DEBUGU8(const char* s, uint8_t v){
    outputString("DBG>");
    outputString(s);
    OUTU8(v);
    outputChar('\n');
}
static inline void DEBUGU8U8(const char* s, uint8_t v, uint8_t v2){
    outputString("DBG>");
    outputString(s);
    OUTU8(v);
    outputChar(' ');
    OUTU8(v2);
    outputChar('\n');
}
static inline void DEBUGU16(const char* s, uint16_t v1){
    outputString("DBG>");
    outputString(s);
    OUTU16(v1);
    outputChar('\n');
}
static inline void DEBUGU32(const char* s, uint32_t v1){
    outputString("DBG>");
    outputString(s);
    OUTU32(v1);
    outputChar('\n');
}
static inline void DEBUGU32U32(const char* s, uint32_t v1,uint32_t v2){
    outputString("DBG>");
    outputString(s);
    OUTU32(v1);
    outputChar(' ');
    OUTU32(v2);
    outputChar('\n');
}
static inline void DEBUGU32U32U32(const char* s, uint32_t v1,uint32_t v2, uint32_t v3){
    outputString("DBG>");
    outputString(s);
    OUTU32(v1);
    outputChar(' ');
    OUTU32(v2);
    outputChar('\n');
}
#else
#define DEBUG(x)
#define DEBUGU8(x,y)
#define DEBUGU8U8(x,y,z)
#define DEBUGU16(x,y)
#define DEBUGU32(x,y)
#define DEBUGU32U32(x,y,z)
#endif
