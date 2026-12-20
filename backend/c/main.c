

//The backend to handle low-level communication

#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <setjmp.h>
#include <string.h>

#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "pico/status_led.h"
#include "hardware/pwm.h"

#include "report.h"
#include "scratchspace.h"
#include "conf.h"
#include "updi.h"
#include "pio.h"
#include "usb.h"
#include "tusb_config.h"


jmp_buf errorJumpBuffer;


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

    while( *p && isspace(*p) ){
        ++p;
        ++counter;
        #warning debug
        if( counter > MAX_LINE_LENGTH){
            DEBUG("PAST END IN nextToken()?");
        }
    }

    char* ret = p;

    while( *p && !isspace(*p) ){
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
 
//read line into p and terminate with null (newline
//is not stored). maxLength = total length of buffer,
//including null byte. If newline is not encountered
//before buffer is exhausted, return false.
bool readLine(char* p, unsigned maxLength){
    while(1){
        if( maxLength == 0 )
            return false;

        char c = readChar();

        if( c == '\r' || c == '\n' ){
            *p='\0';
            return true;
        } else {
            *p = c;
            p++;
            maxLength--;
        }
    }
}

void sendBlockOfDataBack( const uint8_t* block, uint16_t size ){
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
}

//Read size bytes (binary data) from stdin
//and then use REPEAT ST to store it.
//Note: This function uses the global variable 'scratchSpace'
//for temporary storage.
void do_st_repeat(uint16_t size){
    uint8_t* B = scratchSpace;
    uint16_t ctr=size;
    while(ctr>0){
        readData(B,1);
        B++;
        ctr--;
    }
    DEBUG("ST_REPEAT");
    ST_REPEAT(scratchSpace,size-1);
}


// void CMD_ST_RV(){
//     char* p = nextToken(0);
//     if(!p)
//         ProtocolError("No addr",0);
//     uint32_t addr = atol(p);
//     p = nextToken(0);
//     if(!p)
//         ProtocolError("No size",0);
//     uint16_t size = atol(p);
//     if( size == 0 || size > 256)
//         ProtocolError("Bad size",size);
//     p = nextToken(0);
//     if(!p)
//         ProtocolError("No flags",0);
//     uint8_t flags = atol(p);

//     bool verifyAfterWrite = (flags&1);

//     //100ms delay works here
//     //20ms delay works here
//     //10ms delay works here
//     //5ms delay works here
//     //2ms reliably results in the
//     //remote avr losing sync or throwing
//     //a bogus parity error
//     delay_ms(10);

//     DEBUGU16("ST PTR_ITSELF",addr);

//     if( addr <= 0xffff ){
//         ST(PTR_ITSELF, SIZE_WORD, addr );
//     } else {
//         ST(PTR_ITSELF, SIZE_3BYTE, addr );
//     }

//     uint8_t* B = scratchSpace;
//     uint16_t ctr=size;
//     while(ctr>0){
//         readData(B,1);
//         B++;
//         ctr--;
//     }
//     DEBUG("ST_REPEAT");
//     ST_REPEAT(scratchSpace,size-1);

//     if( verifyAfterWrite ){
//         DEBUG("ST PTR_ITSELF AGAIN");
//         if( addr <= 0xffff ){
//             ST(PTR_ITSELF, SIZE_WORD, addr  );
//         } else {
//             ST(PTR_ITSELF, SIZE_3BYTE, addr );
//         }
//         DEBUG("LD_REPEAT_VERIFY");
//         uint8_t badValue;
//         uint16_t idx = LD_REPEAT_VERIFY(scratchSpace,size-1,&badValue);
//         if( idx == size ){
//             success0();
//         } else {
//             VerificationError("Mismatch",idx,badValue,scratchSpace[idx]);
//         }
//     } else {
//         success0();
//     }
// }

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
    DEBUG("CONNECTUPDI");
    //CONNECT_UPDI gpio bitrate updiTimeoutMs sendDelay
    char* p = nextToken(0);
    if(!p)
        ProtocolError("No gpio",0);
    unsigned gpio = atol(p);
    p = nextToken(0);
    if(!p)
        ProtocolError("No bitrate",0);
    unsigned bitRate = atol(p);

    p = nextToken(0);
    if(!p)
        ProtocolError("No timeout",0);
    unsigned updiTimeout = atol(p);
    
    p = nextToken(0);
    if(!p)
        ProtocolError("No delay time",0);
    uint32_t delaymicroseconds = atol(p);

    updiSetBackToBackDelay(delaymicroseconds);

    DEBUG("ENABLEUPDI");
   
    if( enableUpdi(gpio,bitRate,updiTimeout) )
        success1("already_connected",0);
    else
        InternalError("Could not enable updi",0);
}

void CMD_BREAK(){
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


// void CMD_TIMEOUT(){
//     char* p = nextToken(0);
//     if(!p)
//         ProtocolError("No timeout",0);
//     uint16_t timeout = atol(p);
//     setReceiveTimeout(timeout);
//     success0();
// }

// void CMD_UPDISPEED(){
//     char* p = nextToken(0);
//     if(!p)
//         ProtocolError("No bit rate",0);
//     uint32_t rate= atol(p);
//     BOOL success = updiSetBitRate(rate);
//     if( success )
//         success0();
//     else{
//         outputStart(FALSE);
//         outputEnd();
//     }
// }
 
// void CMD_GPIO(){
//     char* p = nextToken(0);
//     if(!p)
//         ProtocolError("No gpio",0);
//     uint32_t gpio = atol(p);
//     if( updiSetGPIO(gpio) ){
//         success0();
//     } else {
//         ProtocolError("Could not set GPIO",0);
//     }
// }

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

void CMD_SERIAL(){
    //set speed of serial monitor
    //SERIAL baud
    char* p = nextToken(0);
    if(!p)
        ProtocolError("No baud rate",0);
    setSerialBaudRate(atol(p));
    success0();
}

void CMD_DEBUG(){
    //enable debug output
    //DEBUG 0
    //DEBUG 1
    char* p = nextToken(0);
    if(!p)
        ProtocolError("No flag",0);
    unsigned en = atol(p);
    setDebuggingOutput(en?true:false);
    success0();
}

void CMD_PWM(){
    //PWM freq
    //Frequency is in pwm cycles per second
    char* p = nextToken(0);
    if(!p)
        ProtocolError("No frequency",0);
    uint32_t freq = atol(p);

    unsigned slice = pwm_gpio_to_slice_num(PWM_GPIO);
    unsigned channel = pwm_gpio_to_channel(PWM_GPIO);

    if( freq == 0 ){
        //stop PWM
        pwm_config conf = pwm_get_default_config();
        pwm_init( slice, &conf, false );

    } else {
        gpio_set_function( PWM_GPIO, GPIO_FUNC_PWM );
        
        //f_pwm = clk_sys / (divider * (wrap+1) )
        //wrap is a 16 bit value, so max=65535 for a wrap of 65536
        //divider is 8:4 int:frac
        //We only consider integer dividers
        
        unsigned wrap,divider;
        bool ok=false;
        unsigned maxwrap=65535;
        while(maxwrap > 1 ){
            for(divider=1;divider<256;++divider){
                wrap = (unsigned)(0.5+( F_CPU / (freq * divider) - 1) );
                if(wrap >= 1 && wrap <= maxwrap){
                    ok=true;
                    break;
                }
            }
            maxwrap >>= 1;
        }
        if( !ok ){
            //could not find a match
            ProtocolError("Cannot match frequency",0);
        }
        
        pwm_config conf = pwm_get_default_config();

        //the TOP value: counter runs 0...TOP and then resets
        pwm_config_set_wrap(&conf, wrap);

        //input: counter compare: When counter >= compare, output 1.
        //otherwise, output 0. We want 50% duty cycle so always set
        //this to top/2
        pwm_set_chan_level(slice, channel, wrap/2 );

        pwm_config_set_clkdiv_int(&conf, divider);
        
        //start it
        pwm_init( slice, &conf, true );

        float actualFreq = F_CPU * 1.0f / ((wrap+1)*divider);
        //report error to two decimal places
        int error = (int)(10000 * (actualFreq-freq)/freq);

        success1s("deviation",error);
    }
}

void processLine()
{
    static char line[MAX_LINE_LENGTH];


    if(!readLine(line,MAX_LINE_LENGTH)){
        ProtocolError("Line is too long",0);
    }

    DEBUGSTR("GOT LINE:",line);

    char* action = nextToken(line);
    if(!action){
        ProtocolError("Bad action",0);
    }

    DEBUGSTR("Action is ",action);

    #define ELSEIF( tok )                                              \
        else if( 0 == strcmp( #tok, action ) ) { CMD_ ## tok (); }     \

    if( line[0] == '\0' || !action || action[0] == '\0' ){
        //empty; ignore
    }
    ELSEIF( ST_REPEAT )
    ELSEIF( LD_REPEAT )
    // ELSEIF( ST_RV )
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
    // ELSEIF( TIMEOUT )
    ELSEIF( SERIAL )
    ELSEIF( PWM )
    ELSEIF( DEBUG )
    // ELSEIF( UPDISPEED )
    // ELSEIF( GPIO )
    else {
        ProtocolError("Bad command",0);
    }
}

int main(){

    //set system clock to 100MHz
    //false=don't halt if we can't get there exactly
    set_sys_clock_khz(SYSTEM_CLOCK_MHZ*1000,false);
    stdio_init_all();

    status_led_init();

    status_led_set_state(1);
    delay_ms(250);  //bootup LED time
    status_led_set_state(0);


    fputs("PICO UPDI DEBUG CONSOLE\n",stdout);
    DEBUG("DEBUG MODE ACTIVE");

    initUSB();
    

    while(1){
        outputString("\r\n@@>");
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
