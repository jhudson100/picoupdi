// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.


#include "util.h"
#include <stdio.h>
#include "conf.h"
#include "pico/stdlib.h"
#include <stdint.h>
#include "report.h"

#if IS_PICO == 1
    #include "pico/status_led.h"        //pico only
#elif IS_PICO_W == 1
    #include "pico/cyw43_arch.h"
    #include "pico/status_led.h"        //pico only
#else
    #error
#endif


//this is defined in the cmakefile, but we add this
//to remove spurious ide warnings
#ifndef SERIAL_DEBUG_UART
#define SERIAL_DEBUG_UART uart1
#endif


static bool debugOutputEnabled=false;

void fatal(const char* msg){ 
    unsigned counter=0;
    while(1){
        if(counter == 0 ){
            fputs(msg,stderr);  
            responseStart(false);
            responseString("fatal",msg);
            responseEnd();
        }
        counter++;
        if( counter == 10 )
            counter=0;
        ledState(true);
        sleep_ms(100);
        ledState(false);
        sleep_ms(100);
    }
}
void ledInit(){
    #if IS_PICO_W == 1
        cyw43_arch_init();
        status_led_init_with_context(cyw43_arch_async_context());
    #else
        status_led_init();
    #endif
}

void ledState(bool on){
    dbgprintf("ledState %d",on);
    #if IS_PICO_W == 1
        status_led_set_state(on);
    #else
        status_led_set_state(on);
    #endif
    dbgprintf("did ledState %d",on);
    
}
    

void OUTPUTBASE10(unsigned v){
    if( v == 0 ){
        fputs("0",stdout);
        return;
    }
    char x[16];
    int i=0;
    while(v){
        x[i] = '0' + v%10;
        v /= 10;
        i++;
    }
    i--;
    while(i>=0){
        fputc(x[i],stdout);
        i--;
    }
}

static void debugPrefix(){
    unsigned ms = to_ms_since_boot(get_absolute_time());
    unsigned ipart = ms/1000;
    unsigned fpart = ms % 1000;
    fputs("DBG> [",stdout);
    OUTPUTBASE10(ipart);
    fputs(".",stdout);
    OUTPUTBASE10(fpart);
    fputs("] ",stdout);
}

void setDebuggingOutput(bool enabled){
    debugOutputEnabled=enabled;
    printf("setDebuggingOutput %d\n",enabled);
    dbgprintf("Debugging output enabled\n");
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
void DEBUGCHAR(const char* s, char c){
    if( !debugOutputEnabled)
        return;
    debugPrefix();
    debugOutputString(s);
    fputc(c,stdout);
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
 


bool unsignedToString(uint32_t value, char buff[], unsigned len){
    if( len < 1 )
        return false;
    if( len < 2 ){
        buff[0]=0;
        return false;
    }
    if( value == 0 ){
        buff[0]='0';
        buff[1]='\0';
        return true;
    }
    char* p = buff;
    char* end = buff + len;
    uint32_t divisor = 1'000'000'000;
    bool printed=0;
    while( divisor > 0 ){
        unsigned q = value / divisor;
        unsigned r = value % divisor;
        if( q != 0 || (q==0 && printed )){
            if( p >= end ){
                buff[0]=0;
                return false;
            }
            *p = '0' + q;
            p++;
            printed=true;
        }
        divisor /= 10;
        value = r;
    } //end while divisor > 0
    
    if( p >= end ){
        buff[0]=0;
        return false;
    }
    *p = '\0';
    return true;
}

bool intToString(int32_t value, char buff[], unsigned len)
{
    if( len < 1 )
        return false;
    if( len < 2 ){
        buff[0]=0;
        return false;
    }

    char* p = buff;
    if( value < 0 ){
        if( value == -2'147'483'648 ){
            if( len  < 12 ){
                buff[0]=0;
                return false;
            } else {
                copyString( buff, "-2147483648",len);
                return true;
            }
        } else {
            p[0]='-';
            p++;
            len--;
            value = -value;
        }
    }
    return unsignedToString(value, p, len );
}

bool copyString(char* dest, const char* src, unsigned maxlen)
{
    if(maxlen == 0 )
        return false ;

    while(true){
        if( maxlen == 1 ){
            //last byte available in dest; if not at end of src, indicate truncation
            *dest = 0;
            if( *src )
                return false;
            else
                return true;
        }
        *dest = *src;
        if(!*src){
            return true;
        }
        dest++;
        src++;
        maxlen--;
    }
}

bool stringsEqual(const char* s1, const char* s2){
    while(true){
        if(!*s1 && !*s2)
            return true;
        if(!*s1 )
            return false;
        if(!*s2 )
            return false;
        if( *s1 != *s2 )
            return false;
        s1++;
        s2++;
    }
}

uint32_t stringToUnsigned(const char* s){
    uint32_t v = 0;
    while(true){
        if( *s >= '0' && *s <= '9' ){
            v *= 10;
            v += *s - '0';
            s++;
        } else {
            return v;
        }
    }
}

bool isSpaceCharacter(char c){
    return (c==' ' || c == '\t' || c == '\n' || c == '\r');
}

void outputCallback(char c){
    static char prev=0;
    if( c == '\n' && prev != '\r'){
        char r = '\r';
        uart_write_blocking(SERIAL_DEBUG_UART, (uint8_t*) &r, 1);
    }
    uart_write_blocking(SERIAL_DEBUG_UART, (uint8_t*) &c, 1);
    prev=c;
}

void initSerialDebugConsole(){
    gpio_set_function(SERIAL_DEBUG_TRANSMIT_GPIO, GPIO_FUNC_UART);
    gpio_set_function(SERIAL_DEBUG_RECV_GPIO, GPIO_FUNC_UART);

    uart_init(SERIAL_DEBUG_UART,115200);
    uart_set_format(SERIAL_DEBUG_UART,8,1,UART_PARITY_NONE);

    uart_write_blocking(SERIAL_DEBUG_UART,(uint8_t*)"PICO ",5);
    uart_puts(SERIAL_DEBUG_UART, "UPDI ");
 
    stdioRegisterOutputCallback(outputCallback);
    fputs("DEBUG CONSOLE\n",stdout);
}
