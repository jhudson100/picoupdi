//The backend to handle low-level communication

#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <setjmp.h>
#include <string.h>

#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/pio.h"

#include "report.h"
#include "scratchspace.h"
#include "conf.h"
#include "updi.h"
#include "pio.txt.h"

jmp_buf errorJumpBuffer;

#define SYSTEM_CLOCK_MHZ 100
#define BACKEND_VERSION 0x2658
#define GPIO_NUMBER 0

BOOL connected=FALSE;


#define MAX_LINE_LENGTH 64



char* nextToken(char* toScan){
    static char empty[1] = {0};
    static char* p=empty;

    if( toScan ){
        p=toScan;
    }

    if(!p){
        p = empty;
    }

    while( *p && isspace(*p) )
        ++p;

    char* ret = p;

    while( *p && !isspace(*p) )
        ++p;

    if( *p == '\0' ){
        //at end of string
    } else {
        //not at end of string
        *p='\0';
        p++;
    }
    return ret;
}

//read line into p and terminate with null (newline
//is not stored). maxLength = total length of buffer,
//including null byte. If newline is not encountered
//before buffer is exhausted, return false.
BOOL readLine(char* p, unsigned maxLength){
    while(1){
        if( maxLength == 0 )
            return FALSE;
        char c = fgetc(stdin);

        if( c == '\r' || c == '\n' ){
            *p='\0';
            return TRUE;
        } else {
            *p = c;
            p++;
            maxLength--;
        }
    }
}

void sendBlockOfDataBack( const uint8_t* block, uint16_t size ){
    outputStart(TRUE);
    outputListStart("data");
    const uint8_t* B = block;
    while(size){
        outputListItem(*B);
        B++;
        size--;
    }
    outputListEnd();
    outputEnd();
}

//Read size bytes (binary data) from stdin
//and then use REPEAT ST to store it.
//Note: This function uses the global variable 'scratchSpace'
//for temporary storage.
void do_st_repeat(uint16_t size){
    uint8_t* B = scratchSpace;
    uint16_t ctr=size;
    while(ctr>0){
        uint8_t rv = fread(B,1,1,stdin);
        if( 1 != rv ){
            ProtocolError("fread",rv);
        }
        B++;
        ctr--;
    }
    DEBUG("ST_REPEAT");
    ST_REPEAT(scratchSpace,size-1);
}


void CMD_ST_RV(){
    char* p = nextToken(0);
    if(!p)
        ProtocolError("No addr",0);
    uint32_t addr = atol(p);
    p = nextToken(0);
    if(!p)
        ProtocolError("No size",0);
    uint16_t size = atol(p);
    if( size == 0 || size > 256)
        ProtocolError("Bad size",size);
    p = nextToken(0);
    if(!p)
        ProtocolError("No flags",0);
    uint8_t flags = atol(p);

    BOOL verifyAfterWrite = (flags&1);

    //100ms delay works here
    //20ms delay works here
    //10ms delay works here
    //5ms delay works here
    //2ms reliably results in the
    //remote avr losing sync or throwing
    //a bogus parity error
    delay_ms(10);

    DEBUGU16("ST PTR_ITSELF",addr);

    if( addr <= 0xffff ){
        ST(PTR_ITSELF, SIZE_WORD, addr );
    } else {
        ST(PTR_ITSELF, SIZE_3BYTE, addr );
    }

    uint8_t* B = scratchSpace;
    uint16_t ctr=size;
    while(ctr>0){
        uint8_t rv = fread(B,1,1,stdin);
        if( 1 != rv ){
            ProtocolError("fread",rv);
        }
        B++;
        ctr--;
    }
    DEBUG("ST_REPEAT");
    ST_REPEAT(scratchSpace,size-1);

    if( verifyAfterWrite ){
        DEBUG("ST PTR_ITSELF AGAIN");
        if( addr <= 0xffff ){
            ST(PTR_ITSELF, SIZE_WORD, addr  );
        } else {
            ST(PTR_ITSELF, SIZE_3BYTE, addr );
        }
        DEBUG("LD_REPEAT_VERIFY");
        uint8_t badValue;
        uint16_t idx = LD_REPEAT_VERIFY(scratchSpace,size-1,&badValue);
        if( idx == size ){
            success0();
        } else {
            VerificationError("Mismatch",idx,badValue,scratchSpace[idx]);
        }
    } else {
        success0();
    }
}

void CMD_LD(){
    char* p = nextToken(0);
    if(!p)
        ProtocolError("No size",0);
    uint8_t size = atoi(p);
    switch(size){
        case SIZE_BYTE:
        case SIZE_WORD:
        case SIZE_3BYTE:
            break;
        default:
            ProtocolError("Bad size",size);
    }
    p = nextToken(0);
    if(!p)
    ProtocolError("No target",0);
    uint8_t target = atoi(p);
    switch(target){
        case PTR_ITSELF:
        case PTR_DEREF_POSTINC:
            break;
        default:
            ProtocolError("Bad target",target);
    }
    uint32_t v = LD( size,target);
    success1("value",v);
}

void CMD_STS(){
    char* p = nextToken(0);
    if(!p)
        ProtocolError("No addr",0);
    uint32_t addr = atol(p);
    p = nextToken(0);
    if(!p)
        ProtocolError("No value",0);
    uint8_t value = atol(p);
    STS(addr,value);
    success0();
}

void CMD_ST_REPEAT(){
    char* p = nextToken(0);
    if(!p)
        ProtocolError("No size",0);
    uint16_t size = atol(p);
    if( size == 0 || size > 256)
        ProtocolError("Bad size",size);
    do_st_repeat(size);
    success0();
}

void CMD_STS_M(){
    char* p = nextToken(0);
    if(!p)
        ProtocolError("No count",0);
    uint8_t count = atoi(p);
    for(uint8_t i=0;i<count;++i){
        p = nextToken(0);
        if(!p)
            ProtocolError("No value",0);
        uint32_t addr = atol(p);
        p = nextToken(0);
        if(!p)
            ProtocolError("No value",0);
        uint8_t value = atol(p);
        STS(addr,value);
    }
    success0();
}

void CMD_VERSION(){
    success1("version",BACKEND_VERSION);
}

void CMD_CONNECT_UPDI(){
    if( connected ){
        success1("already_connected",1);
    } else {
        enableUpdi();
        connected=TRUE;
        success1("already_connected",0);
    }
}

void CMD_BREAK(){
    if( !connected){
        ProtocolError("Not connected",0);
    }
    sendBreak();
    success0();
}

void CMD_LDCS(){
    char* p = nextToken(0);
    if(!p)
        ProtocolError("No address",0);
    uint8_t v = LDCS(atol(p));
    success1("value",v);
}

void CMD_ST(){
    char* p = nextToken(0);
    if(!p)
        ProtocolError("No pointer type",0);
    unsigned pointerType = atol(p);
    switch(pointerType){
        case PTR_DEREF_POSTINC:
        case PTR_ITSELF:
            break;
        default:
            ProtocolError("Bad pointer type",pointerType);
    }
    p = nextToken(0);
    if(!p)
        ProtocolError("No data size",0);
    unsigned dataSize = atol(p);
    switch(dataSize){
        case SIZE_BYTE:
        case SIZE_WORD:
        case SIZE_3BYTE:
            break;
        default:
            ProtocolError("Bad data size",dataSize);
    }
    p = nextToken(0);
    if(!p)
        ProtocolError("No data",0);
    uint32_t data = atol(p);    //use atol, not atol
    ST(pointerType,dataSize,data);
    success0();
}

void CMD_STCS(){
    char* p = nextToken(0);
    if(!p)
        ProtocolError("No address",0);
    uint16_t addr = atol(p);
    p = nextToken(0);
    if(!p)
        ProtocolError("No value",0);
    uint8_t value = atol(p);
    STCS(addr,value);
    success0();
}

void CMD_LD_REPEAT(){
    char* p = nextToken(0);
    if(!p)
        ProtocolError("No size",0);
    uint16_t size = atol(p);
    if( size == 0 || size > 256)
        ProtocolError("Bad size",size);
    LD_REPEAT(scratchSpace,size-1);
    sendBlockOfDataBack( scratchSpace, size );
    //sendBlockOfDataBack already wrote success/failure
}

void CMD_KEY(){
    for(uint8_t i=0;i<8;++i){
        char* p = nextToken(0);
        if(!p)
            ProtocolError("Bad key",0);
        scratchSpace[i] = (uint8_t) atol(p);
    }
    KEY( scratchSpace );
    success0();
}

void CMD_SIB(){
    SIB(scratchSpace);
    sendBlockOfDataBack(scratchSpace,16);
    //sendBlockOfDataBack already wrote success/failure
}


void CMD_LDS(){
    char* p = nextToken(0);
    if(!p)
        ProtocolError("No addr",0);
    uint32_t addr = atol(p);
    success1( "value", LDS(addr) );
}


void CMD_TIMEOUT(){
    char* p = nextToken(0);
    if(!p)
        ProtocolError("No timeout",0);
    uint16_t timeout = atol(p);
    setReceiveTimeout(timeout);
    success0();
}

void CMD_UPDISPEED(){
    char* p = nextToken(0);
    if(!p)
        ProtocolError("No bit rate",0);
    uint32_t rate= atol(p);
    BOOL success = updiSetBitRate(rate);
    if( success )
        success0();
    else{
        outputStart(FALSE);
        outputEnd();
    }
}

void CMD_STS_W(){
    char* p = nextToken(0);
    if(!p)
        ProtocolError("No write count",0);
    uint8_t toWriteCount = atol(p);
    while(toWriteCount > 0 ){
        p = nextToken(0);
        if(!p)
            ProtocolError("No addr",0);
        uint16_t addr = atol(p);
        p = nextToken(0);
        if(!p)
            ProtocolError("No value",0);
        uint8_t val = atol(p);
        STS(addr,val);
        toWriteCount--;
    }
    p = nextToken(0);
    if(!p)
        ProtocolError("No poll addr",0);
    uint16_t toPollAddr = atol(p);
    p = nextToken(0);
    if(!p)
        ProtocolError("No mask",0);

    uint8_t pollMask = atol(p);
    absolute_time_t deadline = make_timeout_time_ms(updiReceiveTimeout);

    uint8_t pollValue = LDS(toPollAddr);
    while( pollValue & pollMask ){
        if( time_reached(deadline) ){
            TimeoutError("Polling", pollValue);
        }
        pollValue = LDS(toPollAddr);
    }
    success0();
}

void processLine()
{
    static char line[MAX_LINE_LENGTH];

    if(!readLine(line,MAX_LINE_LENGTH)){
        ProtocolError("Line is too long",0);
    }

    char* action = nextToken(line);
    if(!action){
        ProtocolError("Bad action",0);
    }

    #define ELSEIF( tok )                                              \
        else if( 0 == strcmp( #tok, action ) ) { CMD_ ## tok (); }     \

    if( line[0] == '\0' || !action || action[0] == '\0' ){
        //empty; ignore
    }
    ELSEIF( ST_REPEAT )
    ELSEIF( LD_REPEAT )
    ELSEIF( ST_RV )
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
    ELSEIF( TIMEOUT )
    ELSEIF( UPDISPEED )
    else {
        ProtocolError("Bad command",0);
    }
}

void initPio(unsigned gpioNumber_, unsigned bitRate){
    //if pioFreq is zero: Stop PIO
    static BOOL pioActive=FALSE;
    static const int T_STATE_MACHINE = 0;
    static const int R_STATE_MACHINE = 1;
    static int gpioNumber = -1;
    static PIO pioT = pio0;
    static PIO pioR = pio1;
    uint stateMachineT;
    uint stateMachineR;
    uint offsetT;
    uint offsetR;
    const pio_program_t* progT = &sendPio_program;
    const pio_program_t* progR = &recvPio_program;

    if( bitRate==0 ){
        if( !pioActive ){
            return;
        } else {
            pio_sm_set_enabled(pioT,stateMachineT,0);
            pio_sm_set_enabled(pioR,stateMachineR,0);
            pio_remove_program_and_unclaim_sm(progT,pioT,stateMachineT,offsetT);
            pio_remove_program_and_unclaim_sm(progR,pioR,stateMachineR,offsetR);
            gpioNumber = -1;
            return;
        }
    } else {
        if( pioActive ){
            initPio(gpioNumber,0);
        }

        gpioNumber = gpioNumber_;
        
        pio_claim_free_sm_and_add_program(
            progT, //in
            &pioT,  //out
            &stateMachineT, //out
            &offsetT    //out
        );
        pio_claim_free_sm_and_add_program(
            progR, //in
            &pioR,  //out
            &stateMachineR, //out
            &offsetR    //out
        );

        //This configures the pad for input and output
        //and associates output with pioT.
        pio_gpio_init(pioT,gpioNumber);
        //don't call gpio_init for pioR
        //since pio input does not use the gpio mux
        //and we don't want to switch output away
        //from the transmit pio
        
        pio_sm_config confT = sendPio_program_get_default_config(offsetT);
        pio_sm_config confR = recvPio_program_get_default_config(offsetR);
        
        //set clock divider
        //PIO program takes 16 PIO cycles per bit
        sm_config_set_clkdiv( &confT, 1000000.0f*SYSTEM_CLOCK_MHZ/(16.0f*bitRate));
        sm_config_set_clkdiv( &confR, 1000000.0f*SYSTEM_CLOCK_MHZ/(16.0f*bitRate));

        //associate pins with GPIO's
        sm_config_set_in_pins( &confT, gpioNumber );
        sm_config_set_set_pins( &confT, gpioNumber, 1 );
        sm_config_set_out_pins( &confT, gpioNumber, 1 );
        sm_config_set_in_pins( &confR, gpioNumber );

        //join the fifos
        sm_config_set_fifo_join(&confT, PIO_FIFO_JOIN_TX);
        sm_config_set_fifo_join(&confR, PIO_FIFO_JOIN_RX);

        //no need to set shift directions
        //since 'right-shift' is the default
        
        //apply conf
        pio_sm_init(pioT, stateMachineT, 0, &confT );
        pio_sm_init(pioR, stateMachineR, 0, &confR );

        //start the machines
        pio_sm_set_enabled(pioT,stateMachineT,0);
        pio_sm_set_enabled(pioR,stateMachineR,0);
    }
}

int main(){

    //set system clock to 100MHz
    set_sys_clock_khz(SYSTEM_CLOCK_MHZ*1000,0);

    stdio_init_all();

    //load PIO
    updiInit(GPIO_NUMBER);
    initPio(GPIO_NUMBER,125000);
    
    fputs("\r\nPICO UPDI BACKEND\r\n",stdout);
    fflush(0);

    while(1){
        fputs("\r\n@@>",stdout);
        fflush(0);
        resetError();
        int rv = setjmp(errorJumpBuffer);
        if( rv != 0 ){
            //we are here because of an error.
            reportError();
        } else {
            processLine();
        }
    }
    return 0;   //bogus
}
