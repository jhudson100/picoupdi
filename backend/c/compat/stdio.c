#include "stdio.h"
#include "conf.h"
#include "stdint.h"

FILE* stdout = 0;
FILE* stderr = 0;

static OutputCallback callback;

void registerOutputCallback(OutputCallback f){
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
                callback(c);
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