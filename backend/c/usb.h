// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.


#pragma once

void initUSB();
// void setSerialBaudRate(unsigned baud);
void outputChar(char c);
void outputString(const char* s);
bool pollUpdiChar(char* c);
void readData(void* p, unsigned count);
bool getUpdatedUartParameters(uint32_t* baud_, uint32_t* stopb_, uint32_t* par_, uint32_t* data_);
