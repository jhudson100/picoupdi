#pragma once

void initPio(unsigned gpioNumber_, unsigned bitRate);
void pioPut(uint32_t v);
BOOL pioGet(uint32_t* value, unsigned timeoutMS);
