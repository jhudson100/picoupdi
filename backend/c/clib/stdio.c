// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.

#include "stdio.h"
#include "conf.h"
#include "stdint.h"

FILE* stdout = 0;
FILE* stderr = 0;

static OutputCallback callback;

void stdioRegisterOutputCallback(OutputCallback f){
    callback=f;
}

int fputs(const char* s, FILE* stream){
    if(callback){
        while(*s){  
            callback(*s++);
        }
    }
    return 0;
}

size_t fwrite(const void* p, size_t size, size_t count, FILE* stream){
    if(callback){
        char* c = (char*) p;
        for(unsigned i=0;i<count;++i){
            for(unsigned j=0;j<size;++j){
                callback(*c);
                c++;
            }
        }
    }
    return count;
}

int fputc(int c, FILE* stream){
    if( callback )
        callback((char)c);
    return (char)c;
}

void fflush(FILE* stream){
    return;
}

#define STB_SPRINTF_IMPLEMENTATION
#define STB_SPRINTF_NOFLOAT
#define STB_SPRINTF_MIN 32
#include "ext/stb_sprintf.h"

char* vcallback(const char* buf, void* p, int len){
    const char* bo = buf;
    if(callback){
        while(len>0){
            callback(*buf++);
            len--;
        }
    }
    return (char*) bo;
}

int vfprintf(FILE* fp, const char* fmt, va_list ap){
    static char vbuff[STB_SPRINTF_MIN];
    return stbsp_vsprintfcb(vcallback, 0, vbuff, fmt, ap);
}
