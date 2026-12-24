// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.

#pragma once

#include "util.h"

bool __attribute__((warn_unused_result)) pioInit();
bool __attribute__((warn_unused_result)) startUpdiPio(unsigned gpioNumber_, unsigned bitRate) ;
bool __attribute__((warn_unused_result)) pioPut12(uint32_t v);
bool __attribute__((warn_unused_result)) pioPut(uint32_t v);
bool __attribute__((warn_unused_result)) pioGet(uint32_t* value, unsigned timeoutMS);
bool __attribute__((warn_unused_result)) pioNewTransaction();
bool __attribute__((warn_unused_result)) startWaveformPio(unsigned freq, unsigned* actualFreq);
