#if 0
#pragma once
#include <stdio.h>

#define printf UNIMPLEMENTED_PRINTF
#define getc mygetc
#define putc myputc
#define gets UNIMPLEMENTED_GETS
#define puts myputs
#define fgets myfgets
#define fputs myfputs
#define fread myfread
#define fwrite myfwrite
#define fflush myfflush

void mygetc(void* p);
void myputc(int c, void* p);
void myputs(const char* s, void* p);
void myfgets(char* s, int size, void* p);
int myfread(void* p, int size, int nmemb, void* x);
int myfwrite(void* p, int size, int nmemb, void* x);
int myfflush(void* p);
#endif