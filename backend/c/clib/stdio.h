// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.

#pragma once

#include <stdarg.h>

struct FILE_;
typedef struct FILE_ FILE;

extern FILE* stdout;
extern FILE* stderr;

typedef void (*OutputCallback)(char c);

void stdioRegisterOutputCallback(OutputCallback f);
int fputs(const char* s, FILE* p);
int fputc(int x, FILE* p);
int puts(const char* x);
void fflush(FILE* p);
int vfprintf(FILE* fp, const char* fmt, va_list ap);
int snprintf(char* buf, unsigned size, const char* fmt, ... );
int printf(const char* buf, ...);
int putchar(int s);
int vprintf(const char* fmt, va_list ap);
int sprintf(char* dest, const char* fmt, ...);