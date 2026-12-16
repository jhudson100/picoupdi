#pragma once

#include "util.h"

void initPio(unsigned gpioNumber_, unsigned bitRate);
void pioPut(uint32_t v, bool discardReceiveQueue);
BOOL pioGet(uint32_t* value, unsigned timeoutMS);
void pioEmptyReceiveQueue();
bool pioInitialized();
