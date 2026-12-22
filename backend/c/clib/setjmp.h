#pragma once
// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.


struct jmp_buf_{

};
typedef struct jmp_buf_ jmp_buf;
void longjmp(jmp_buf j, int);
int setjmp(jmp_buf j);