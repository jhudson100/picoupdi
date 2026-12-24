// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.

#pragma once
int strlen(const char* s);
void* memset(void* d, int c, unsigned count);
void* memcpy(void* d, const void* s, unsigned count);
void* memmove(void* d, const void* s, unsigned count);
int memcmp(const void* p, const void* q, unsigned count);
int strncmp(const char* s, const char* t, unsigned count);