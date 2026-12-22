// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.


#pragma once

void initUSB();
void setSerialBaudRate(unsigned baud);
void outputChar(char c);
void outputString(const char* s);
char readChar();
void readData(void* p, unsigned count);