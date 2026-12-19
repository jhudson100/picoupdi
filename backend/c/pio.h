#pragma once

#include "util.h"

void initPio(unsigned gpioNumber_, unsigned bitRate);
void pioPut12(uint32_t v);
void pioPut(uint32_t v);
bool pioGet(uint32_t* value, unsigned timeoutMS);
bool pioEmptyReceiveQueue();
bool pioInitialized();