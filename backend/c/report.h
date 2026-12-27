// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.

#pragma once

#include "util.h"

//routines for reporting success or failure

//Call these to report success
void success0(void);
void success1(const char* key, uint32_t value);
void success1s(const char* key, int32_t value);
void success2(const char* key1, uint32_t value1, const char* key2, uint32_t value2);

//these output the error message to the error stream.
void ParityError(const char* msg, uint8_t value, uint8_t parity, uint8_t firstStop, uint8_t secondStop);
void FrameError(const char* msg, uint32_t rawValue);
void ProtocolError(const char* msg, uint32_t value);
void TimeoutError(const char* msg, uint32_t value);
void VerificationError(const char* msg, uint32_t index, uint8_t value, uint8_t expected);
void InternalError(const char* msg, uint32_t value);

//begin json output; add the "ok" key/value pair
void responseStart(bool ok);

//end the json output
void responseEnd();

//output a string with the given key. Note: No escaping
//is done for characters in the string.
void responseString(const char* key, const char* value);


//these are useful for outputting a long hex string
void responseStringStart(const char* key);
void responseByteInHexString(uint8_t b);
void responseStringEnd();

//output an integer value
void responseInt(const char* key, uint32_t value);

//begin outputting a list of numbers
void responseListStart(const char* key);

//output another item in the list of numbers; outputListStart must
//have been called already.
void responseListItem(uint32_t value);
void responseListByteHex(uint8_t value);

//end the list of numbers
void responseListEnd();
