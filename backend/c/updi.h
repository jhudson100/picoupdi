// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.


#pragma once

#include "util.h"

typedef enum DataSize_ {
    SIZE_BYTE = 0b00,
    SIZE_WORD = 0b01,
    SIZE_3BYTE = 0b10        //3 bytes
} DataSize;

typedef enum PointerType_ {
    PTR_DEREF_POSTINC = 0b01,
    PTR_ITSELF = 0b10
} PointerType;

extern uint16_t updiReceiveTimeout;
// bool updiSetGPIO(unsigned gpioNumber);
bool sendBreak() __attribute__((warn_unused_result));
bool ST(PointerType ptrType, DataSize dataSize, uint32_t data) __attribute__((warn_unused_result));
bool LD(PointerType ptrType, DataSize dataSize, uint32_t* data) __attribute__((warn_unused_result));
bool LDCS(uint8_t addr, uint8_t* v) __attribute__((warn_unused_result));
bool STCS(uint8_t addr,uint8_t data) __attribute__((warn_unused_result));
bool enableUpdi(unsigned gpioNumber, unsigned bitRate, unsigned updiTimeout, unsigned delayMicroseconds) __attribute__((warn_unused_result));
bool ST_REPEAT(uint8_t* data, uint8_t lengthMinusOne) __attribute__((warn_unused_result));
bool LD_REPEAT(uint8_t* data, uint8_t lengthMinusOne) __attribute__((warn_unused_result));
bool LD_REPEAT_VERIFY(uint8_t* data, uint8_t lengthMinusOne, uint8_t* badValue, uint16_t* badIndex) __attribute__((warn_unused_result));
bool STS(uint32_t addr, uint8_t value)__attribute__((warn_unused_result));
bool LDS(uint32_t addr, uint8_t* value) __attribute__((warn_unused_result));
bool KEY(const uint8_t key[8])__attribute__((warn_unused_result));
bool SIB(uint8_t sib[16])__attribute__((warn_unused_result));
void setReceiveTimeout(uint16_t msec);
void updiSetBackToBackDelay(unsigned microseconds);
