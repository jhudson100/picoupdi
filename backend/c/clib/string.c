// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.

int strlen(const char* s){
    int size=0;
    while(*s){
        size++;
        s++;
    } 
    return size;
}
 
void memMoveEndToStart(void* dv, const void* sv, unsigned count){
    char* d = (char*) dv + count-1;
    char* s = (char*) sv + count-1;
    while(count>0){
        *d=*s;
        d--;
        s--;
        count--;
    }
}

void memMoveStartToEnd(void* dv, const void* sv, unsigned count){
    char* d = (char*) dv  ;
    char* s = (char*) sv  ;
    while(count>0){
        *d=*s;
        d++;
        s++;
        count--;
    }
}
void* memmove(void* dv, const void* sv, unsigned count){
    char* d = (char*) dv;
    char* s = (char*) sv;
    if( s == d ){
    } else if( s < d ){
        memMoveEndToStart(dv,sv,count);
    } else {
        //s>d
        memMoveStartToEnd(dv,sv,count);
    }
    return dv;
}

int strncmp(const char* s, const char* t, unsigned count){
    while(count > 0 ){
        if( *s == 0 && *t == 0 )
            return 0;
        if( *s == 0 && *t != 0 )
            return -1;
        if( *s != 0 && *t == 0 )
            return 1;
        if( *s < *t )
            return -1;
        if( *s > *t )
            return 1;
        s++;
        t++;
        count--;
    }
    return 0;
}