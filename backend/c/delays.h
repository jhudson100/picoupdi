/*
#pragma once
//Automatically generated file; do not edit
#include "util.h"
typedef void (*BitDelayFunc)(void);
struct BitRate{
    uint32_t bitsPerSecond;
    BitDelayFunc bitTimeDelayFunc;
    BitDelayFunc quarterBitTimeDelayFunc;
};
static inline void delay3333333ns(){
    delay_ns(3333333);
}
static inline void delay833333ns(){
    delay_ns(833333);
}
static inline void delay208333ns(){
    delay_ns(208333);
}
static inline void delay416667ns(){
    delay_ns(416667);
}
static inline void delay104167ns(){
    delay_ns(104167);
}
static inline void delay52083ns(){
    delay_ns(52083);
}
static inline void delay26042ns(){
    delay_ns(26042);
}
static inline void delay69444ns(){
    delay_ns(69444);
}
static inline void delay17361ns(){
    delay_ns(17361);
}
static inline void delay13021ns(){
    delay_ns(13021);
}
static inline void delay6510ns(){
    delay_ns(6510);
}
static inline void delay4340ns(){
    delay_ns(4340);
}
static inline void delay15625ns(){
    delay_ns(15625);
}
static inline void delay3906ns(){
    delay_ns(3906);
}
static inline void delay13333ns(){
    delay_ns(13333);
}
static inline void delay3333ns(){
    delay_ns(3333);
}
static inline void delay8681ns(){
    delay_ns(8681);
}
static inline void delay2170ns(){
    delay_ns(2170);
}
static inline void delay1085ns(){
    delay_ns(1085);
}
static inline void delay543ns(){
    delay_ns(543);
}
static inline void delay2000ns(){
    delay_ns(2000);
}
static inline void delay500ns(){
    delay_ns(500);
}
static inline void delay1333ns(){
    delay_ns(1333);
}
static inline void delay333ns(){
    delay_ns(333);
}
static inline void delay271ns(){
    delay_ns(271);
}
struct BitRate bitRates[] = {
    { 300 , delay3333333ns, delay833333ns },
    { 1200 , delay833333ns, delay208333ns },
    { 2400 , delay416667ns, delay104167ns },
    { 4800 , delay208333ns, delay52083ns },
    { 9600 , delay104167ns, delay26042ns },
    { 14400 , delay69444ns, delay17361ns },
    { 19200 , delay52083ns, delay13021ns },
    { 38400 , delay26042ns, delay6510ns },
    { 57600 , delay17361ns, delay4340ns },
    { 64000 , delay15625ns, delay3906ns },
    { 75000 , delay13333ns, delay3333ns },
    { 115200 , delay8681ns, delay2170ns },
    { 230400 , delay4340ns, delay1085ns },
    { 460800 , delay2170ns, delay543ns },
    { 500000 , delay2000ns, delay500ns },
    { 750000 , delay1333ns, delay333ns },
    { 921600 , delay1085ns, delay271ns },
    {0,0,0}
};
*/