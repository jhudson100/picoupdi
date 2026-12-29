// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.


#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
// #include <setjmp.h>
#include <string.h>

#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/pwm.h"

#include "report.h"
#include "scratchspace.h"
#include "conf.h"
#include "updi.h"
#include "try.h"
#include "pio.h"

// jmp_buf errorJumpBuffer;


#define MAX_LINE_LENGTH 64



char* nextToken(char* toScan){
    static char empty[1] = {0};
    static char* p=empty;
    unsigned counter = 0;

    if( toScan ){
        p=toScan;
    }

    if(!p){
        p = empty;
    }

    while( *p && isSpaceCharacter(*p) ){
        ++p;
        ++counter;
        if( counter > MAX_LINE_LENGTH){
            DEBUG("PAST END IN nextToken()?");
        }
    }

    char* ret = p;

    while( *p && !isSpaceCharacter(*p) ){
        ++p;
        ++counter;
        if( counter > MAX_LINE_LENGTH ){
            DEBUG("PAST END 2 IN nextToken()?");
        }
    }

    if( *p == '\0' ){
        //at end of string
    } else {
        //not at end of string
        *p='\0';
        p++;
    }
    // DEBUGSTR("nextToken(): Token=",ret);
    // DEBUGSTR("nextToken(): rest=",p);
    return ret;
}
  
bool sendBlockOfDataBack( const uint8_t* block, uint16_t size ){
    responseStart(true);
    responseStringStart("data");
    const uint8_t* B = block;
    while(size){
        responseByteInHexString(*B);
        B++;
        size--;
    }
    responseStringEnd();
    responseEnd();
    return true;
}

//Read size bytes (binary data) from stdin
//and then use REPEAT ST to store it.
//Note: This function uses the global variable 'scratchSpace'
//for temporary storage.
bool do_st_repeat(uint16_t size){
    uint8_t* B = scratchSpace;
    uint16_t ctr=size;
    while(ctr>0){
        readData(B,1);
        B++;
        ctr--;
    }
    return ST_REPEAT(scratchSpace,size-1);
}

 

void CMD_LD(){
    char* p = nextToken(0);
    if(!p){
        ProtocolError("No size",0);
        return;
    }
    uint8_t size = stringToUnsigned(p);
    switch(size){
        case SIZE_BYTE:
        case SIZE_WORD:
        case SIZE_3BYTE:
            break;
        default:
            ProtocolError("Bad size",size);
            return;
    }
    p = nextToken(0);
    if(!p){
        ProtocolError("No target",0);
        return;
    }
    uint8_t target = stringToUnsigned(p);
    switch(target){
        case PTR_ITSELF:
        case PTR_DEREF_POSTINC:
            break;
        default:
            ProtocolError("Bad target",target);
            return;
    }
    uint32_t v;
    if(! LD( size,target, &v) )
        return;
    success1("value",v);
}

void CMD_STS(){
    dbgprintf("-------------------------STS\n");
    char* p = nextToken(0);
    if(!p){
        ProtocolError("No addr",0);
        return;
    }
    uint32_t addr = stringToUnsigned(p);
    p = nextToken(0);
    if(!p){
        ProtocolError("No value",0);
        return;
    }
    uint8_t value = stringToUnsigned(p);

    if(!STS(addr,value))
        return;
    success0();
}

void CMD_ST_REPEAT(){
    char* p = nextToken(0);
    if(!p){
        ProtocolError("No size",0);
        return;
    }
    uint16_t size = stringToUnsigned(p);
    if( size == 0 || size > 256){
        ProtocolError("Bad size",size);
        return;
    }
    if(! do_st_repeat(size) )
        return;
    success0();
}

void CMD_STS_M(){
    char* p = nextToken(0);
    if(!p){
        ProtocolError("No count",0);
        return;
    }
    uint8_t count = stringToUnsigned(p);
    for(uint8_t i=0;i<count;++i){
        p = nextToken(0);
        if(!p){
            ProtocolError("No value",0);
            return;
        }
        uint32_t addr = stringToUnsigned(p);
        p = nextToken(0);
        if(!p){
            ProtocolError("No value",0);
            return;
        }
        uint8_t value = stringToUnsigned(p);
        if(!STS(addr,value))
            return;
    }
    success0();
}

void CMD_VERSION(){
    success1("version",BACKEND_VERSION);
}

void CMD_CONNECT_UPDI(){
    DEBUG("CONNECT_UPDI");
    //CONNECT_UPDI gpio bitrate updiTimeoutMs sendDelay
    char* p = nextToken(0);
    if(!p){
        ProtocolError("No gpio",0);
        return;
    }
    unsigned gpio = stringToUnsigned(p);
    p = nextToken(0);
    if(!p){
        ProtocolError("No bitrate",0);
        return;
    }
    unsigned bitRate = stringToUnsigned(p);

    p = nextToken(0);
    if(!p){
        ProtocolError("No timeout",0);
        return;
    }
    unsigned updiTimeout = stringToUnsigned(p);
    
    p = nextToken(0);
    if(!p){
        ProtocolError("No delay time",0);
        return;
    }
    uint32_t delaymicroseconds = stringToUnsigned(p);

    if( enableUpdi(gpio,bitRate,updiTimeout,delaymicroseconds) )
        success1("already_connected",0);
    else{
        //error was already reported
        return;
    }
}

bool CMD_BREAK(){
    TRY(sendBreak());
    success0();
    return true;
}

bool CMD_LDCS(){
    char* p = nextToken(0);
    if(!p){
        ProtocolError("No address",0);
        return false;
    }
    uint8_t v;
    TRY(LDCS(stringToUnsigned(p),&v));
    success1("value",v);
    return true;
}

bool CMD_ST(){
    char* p = nextToken(0);
    if(!p){
        ProtocolError("No pointer type",0);
        return false;
    }
    unsigned pointerType = stringToUnsigned(p);
    switch(pointerType){
        case PTR_DEREF_POSTINC:
        case PTR_ITSELF:
            break;
        default:
            ProtocolError("Bad pointer type",pointerType);
            return false;
    }
    p = nextToken(0);
    if(!p){
        ProtocolError("No data size",0);
        return false;
    }
    unsigned dataSize = stringToUnsigned(p);
    switch(dataSize){
        case SIZE_BYTE:
        case SIZE_WORD:
        case SIZE_3BYTE:
            break;
        default:
            ProtocolError("Bad data size",dataSize);
            return false;
    }
    p = nextToken(0);
    if(!p){
        ProtocolError("No data",0);
        return false;
    }
    uint32_t data = stringToUnsigned(p);    //use stringToUnsigned, not stringToUnsigned
    TRY(ST(pointerType,dataSize,data));
    success0();
    return true;
}

bool CMD_STCS(){
    char* p = nextToken(0);
    if(!p){
        ProtocolError("No address",0);
        return false;
    }
    uint16_t addr = stringToUnsigned(p);
    p = nextToken(0);
    if(!p){
        ProtocolError("No value",0);
        return false;
    }
    uint8_t value = stringToUnsigned(p);
    TRY(STCS(addr,value));
    success0();
    return true;
}

bool CMD_LD_REPEAT(){
    char* p = nextToken(0);
    if(!p){
        ProtocolError("No size",0);
        return false;
    }
    uint16_t size = stringToUnsigned(p);
    if( size == 0 || size > 256){
        ProtocolError("Bad size",size);
        return false;
    }
    TRY(LD_REPEAT(scratchSpace,size-1));
    return sendBlockOfDataBack( scratchSpace, size );
    //sendBlockOfDataBack already wrote success/failure

}

bool CMD_KEY(){
    for(uint8_t i=0;i<8;++i){
        char* p = nextToken(0);
        if(!p){
            ProtocolError("Bad key",0);
            return false;
        }
        scratchSpace[i] = (uint8_t) stringToUnsigned(p);
    }
    TRY(KEY( scratchSpace ));
    success0();
    return true;
}

bool CMD_SIB(){
    TRY(SIB(scratchSpace));
    return sendBlockOfDataBack(scratchSpace,16);
    //sendBlockOfDataBack already wrote success/failure
}


bool CMD_LDS(){
    char* p = nextToken(0);
    if(!p){
        ProtocolError("No addr",0);
        return false;
    }
    uint32_t addr = stringToUnsigned(p);
    uint8_t v;
    TRY(LDS(addr,&v));
    dbgprintf("LDS(0x%x) gives back: 0x%x = %d\n",addr,v,v);
    success1( "value", v);
    return true;
}

 
bool CMD_STS_W(){
    char* p = nextToken(0);
    if(!p){
        ProtocolError("No write count",0);
        return false;
    }
    uint8_t toWriteCount = stringToUnsigned(p);
    while(toWriteCount > 0 ){
        p = nextToken(0);
        if(!p){
            ProtocolError("No addr",0);
            return false;
        }
        uint16_t addr = stringToUnsigned(p);
        p = nextToken(0);
        if(!p){
            ProtocolError("No value",0);
            return false;
        }
        uint8_t val = stringToUnsigned(p);
        TRY(STS(addr,val));
        toWriteCount--;
    }
    p = nextToken(0);
    if(!p){
        ProtocolError("No poll addr",0);
        return false;
    }
    uint16_t toPollAddr = stringToUnsigned(p);
    p = nextToken(0);
    if(!p){
        ProtocolError("No mask",0);
        return false;
    }

    uint8_t pollMask = stringToUnsigned(p);
    absolute_time_t deadline = make_timeout_time_ms(updiReceiveTimeout);

    uint8_t pollValue;
    TRY(LDS(toPollAddr,&pollValue));
    while( pollValue & pollMask ){
        if( time_reached(deadline) ){
            TimeoutError("Polling", pollValue);
            return false;
        }
        TRY(LDS(toPollAddr,&pollValue));
    }
    success0();
    return true;
}

// void CMD_SERIAL(){
//     //set speed of serial monitor
//     //SERIAL baud
//     char* p = nextToken(0);
//     if(!p){
//         ProtocolError("No baud rate",0);
//         return;
//     }
//     setSerialBaudRate(stringToUnsigned(p));
//     success0();
//     return;
// }

void CMD_DEBUG(){
    //enable debug output
    //DEBUG 0
    //DEBUG 1
    char* p = nextToken(0);
    if(!p){
        ProtocolError("No flag",0);
        return;
    }
    unsigned en = stringToUnsigned(p);
    setDebuggingOutput(en?true:false);
    success0();
    return;
}

bool CMD_WAVE(){
    //Frequency is in cycles per second
    char* p = nextToken(0);
    if(!p){
        ProtocolError("No frequency",0);
        return false;
    }
    unsigned freq = stringToUnsigned(p);
    unsigned afreq;
    if( !startWaveformPio(freq,&afreq) ){
        ProtocolError("Could not start waveform",0);
        return false;
    } else {
        success1("actual",afreq);
        return true;
    }
}

void processLine(char* line)
{
    char* action = nextToken(line);
    if(!action){
        dbgprintf("Bad action\n");
        ProtocolError("Bad action",0);
        return;
    }

    dbgprintf("Action: %s\n",action);

    #define ELSEIF( tok )                                              \
        else if( stringsEqual( #tok, action ) ) { CMD_ ## tok (); }     \

    if( line[0] == '\0' || !action || action[0] == '\0' ){
        //empty; ignore
    }
    ELSEIF( ST_REPEAT )
    ELSEIF( LD_REPEAT )
    ELSEIF( LDS )
    ELSEIF( STS )
    ELSEIF( STS_M )
    ELSEIF( STS_W )
    ELSEIF( LDCS )
    ELSEIF( STCS )
    ELSEIF( LD )
    ELSEIF( ST )
    ELSEIF( VERSION )
    ELSEIF( CONNECT_UPDI )
    ELSEIF( BREAK )
    ELSEIF( KEY )
    ELSEIF( SIB )
    //ELSEIF( SERIAL )
    ELSEIF( WAVE )
    ELSEIF( DEBUG )
    else {
        ProtocolError("Bad command",0);
        return;
    }
    dbgprintf("Command processed\n");
}

void outputPrompt(){
    outputString("\r\n@@>");
}

void commandLoop(){

    fputs("Entering command loop\n",stdout);

    ledState(1);
    delay_ms(250);  //bootup LED time
    ledState(0);


    while(1){
        outputPrompt();

        static char line[MAX_LINE_LENGTH+1];
        unsigned lineIndex=0;
        //polling loop
        char prevc=0;
        char c=0;
        while(1){
            if( pollUpdiChar(&c)){
                // dbgprintf("Got char: %d = %c\n",c,c);
                if( prevc == '\r' && c == '\n' ){
                    //treat \r\n as just \r: Ignore the \n
                    //entirely. We already dealt with the \r.
                    prevc=0;
                    continue;
                } else{
                    prevc=c;
                }

                if( c == '\r' || c=='\n'){
                    if( lineIndex >= MAX_LINE_LENGTH ){
                        ProtocolError("Line is too long",lineIndex);
                    } else {
                        line[lineIndex] = '\0';
                        processLine(line);
                    }
                    lineIndex=0;
                    dbgprintf("Outputting prompt\n");
                    outputPrompt();
                } else {
                    if( lineIndex >= MAX_LINE_LENGTH ){
                        ProtocolError("Line is too long",lineIndex);
                    } else {
                        line[lineIndex] = c;
                        lineIndex++;
                    }
                }
            }

            uint32_t baud,stopb,parity,datab;
            if(getUpdatedUartParameters(&baud,&stopb,&parity,&datab)){
                dbgprintf("Updating uart parameters: %d %d %d %d\n",
                    baud,datab,stopb,parity);
                //can't call these in interrupt context, so
                //we must do them here
                uart_set_fifo_enabled(SERIAL_MONITOR_UART, false);
                uart_set_irqs_enabled(SERIAL_MONITOR_UART, false,false);
                uart_set_baudrate(SERIAL_MONITOR_UART, baud);
                uart_set_format(SERIAL_MONITOR_UART, datab, stopb, parity ); 
                uart_set_fifo_enabled(SERIAL_MONITOR_UART, true);
                uart_set_irqs_enabled(SERIAL_MONITOR_UART, true, true);
                dbgprintf("uart updated\n");
            }
        } //end periodic task loop

    }
}