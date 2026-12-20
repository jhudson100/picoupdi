#include "util.h"
#include <stdio.h>
#include "conf.h"
#include "pico/stdlib.h"
#include "pico/status_led.h"


static bool debugOutputEnabled=false;

static void debugPrefix(){
    unsigned ms = to_ms_since_boot(get_absolute_time());
    dbgprintf("DBG> [%.2f] ",ms/1000.0);
    debugOutputString("DBG>");
}

void setDebuggingOutput(bool enabled){
    debugOutputEnabled=enabled;
    if(enabled)
        DEBUG("Debugging output enabled");
}

void dbgprintf(const char* fmt, ...){
    if( !debugOutputEnabled)
        return;
    va_list vl;
    va_start(vl,fmt);
    vfprintf(stderr,fmt,vl);
    va_end(vl);
}
static const char* hx = "0123456789abcdef";
void debugOutputString(const char* x){
    if( !debugOutputEnabled)
        return;
    fputs(x,stderr);
    fflush(0);
}
void debugOutputChar(char c){
    if( !debugOutputEnabled)
        return;
    fputc(c,stderr);
    fflush(0);
}
void OUTU8(uint8_t v){
    if( !debugOutputEnabled)
        return;
    debugOutputString(" 0x");
    debugOutputChar(hx[v>>4]);
    debugOutputChar(hx[v&0xf]);
    if( v >= ' ' && v <= 126 ){
        debugOutputString(" (");
        debugOutputChar(v);
        debugOutputString(")");
    }
}
void OUTU16(uint16_t v1){
    if( !debugOutputEnabled)
        return;
    debugOutputString(" 0x");
    debugOutputChar(hx[(v1>>12)&0xf]);
    debugOutputChar(hx[(v1>>8)&0xf]);
    debugOutputChar(hx[(v1>>4)&0xf]);
    debugOutputChar(hx[v1&0xf]);
}
void OUTU32(uint32_t v1){
    if( !debugOutputEnabled)
        return;
    debugOutputString(" 0x");
    debugOutputChar(hx[(v1>>28)&0xf]);
    debugOutputChar(hx[(v1>>24)&0xf]);
    debugOutputChar(hx[(v1>>20)&0xf]);
    debugOutputChar(hx[(v1>>16)&0xf]);
    debugOutputChar(hx[(v1>>12)&0xf]);
    debugOutputChar(hx[(v1>>8)&0xf]);
    debugOutputChar(hx[(v1>>4)&0xf]);
    debugOutputChar(hx[v1&0xf]);
}
void DEBUG(const char* s){
    if( !debugOutputEnabled)
        return;
    debugPrefix();
    debugOutputString(s);
    debugOutputChar('\n');
}
void DEBUGU8(const char* s, uint8_t v){
    if( !debugOutputEnabled)
        return;
    debugPrefix();
    debugOutputString(s);
    OUTU8(v);
    debugOutputChar('\n');
}
void DEBUGSTR(const char* s, const char* v){
    if( !debugOutputEnabled)
        return;
    debugPrefix();
    debugOutputString(s);
    debugOutputString(v);
    debugOutputChar('\n');
}
void DEBUGU8U8(const char* s, uint8_t v, uint8_t v2){
    if( !debugOutputEnabled)
        return;
    debugPrefix();
    debugOutputString(s);
    OUTU8(v);
    debugOutputChar(' ');
    OUTU8(v2);
    debugOutputChar('\n');
}
void DEBUGU16(const char* s, uint16_t v1){
    if( !debugOutputEnabled)
        return;
    debugPrefix();
    debugOutputString(s);
    OUTU16(v1);
    debugOutputChar('\n');
}
void DEBUGU32(const char* s, uint32_t v1){
    if( !debugOutputEnabled)
        return;
    debugPrefix();
    debugOutputString(s);
    OUTU32(v1);
    debugOutputChar('\n');
}
void DEBUGU32U32(const char* s, uint32_t v1,uint32_t v2){
    if( !debugOutputEnabled)
        return;
    debugPrefix();
    debugOutputString(s);
    OUTU32(v1);
    debugOutputChar(' ');
    OUTU32(v2);
    debugOutputChar('\n');
}
void DEBUGU32U32U32(const char* s, uint32_t v1,uint32_t v2, uint32_t v3){
    if( !debugOutputEnabled)
        return;
    debugPrefix();
    debugOutputString(s);
    OUTU32(v1);
    debugOutputChar(' ');
    OUTU32(v2);
    outputChar('\n');
}
 