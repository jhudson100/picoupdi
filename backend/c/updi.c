#include "conf.h"
#include "updi.h"
#include "util.h"
#include "report.h"
#include "pico/stdlib.h"
#include "pio.h"
#include "report.h"
#include "pico/status_led.h"

// static unsigned bitRate = DEFAULT_BIT_RATE;
// unsigned gpioNumber = GPIO_NUMBER;
unsigned backToBackDelay = DEFAULT_BACK_TO_BACK_DELAY;


void sendBreak(){
    DEBUG("sendBreak()");

    //send break to remote. Datasheet recommends we
    //pull line low for 25 msec and do it twice.

    pioPut12(0xffffffff); //initiate break condition
    delay_ms(25);   //hold line in break for 25ms
    pioPut12(0);  //value is irrelevant
    delay_ms(1);    //wait 1ms for break to clear
    pioPut12(0xffffffff);
    delay_ms(25);   //hold line in break for 25ms
    pioPut12(0);  //value is irrelevant
    delay_ms(25);  //wait until break has cleared
    pioNewTransaction();    //clear receive buffers
    return;
}

static const unsigned parities[16] = {
    0,1,1,0, 1,0,0,1, 1,0,0,1, 0,1,1,0
};

static
void sendByte(uint8_t b){
    //send data + parity to pio;
    //pio will handle start and stop bits
    DEBUGU8("sendByte",b);

    sleep_us(backToBackDelay);

    uint32_t s = b;
    uint32_t par = parities[b&0xf] ^ parities[(b>>4)&0xf];
    s |= par << 8;
    pioPut(s);
}

static inline
void sendSync(){
    //Send a sync byte
    DEBUG("sync");
    pioNewTransaction();
    sendByte(0x55);
}

//milliseconds: Even at 10kbps, we should get a byte back in
// <1ms
uint16_t updiReceiveTimeout=50;

void setReceiveTimeout(uint16_t msec){
    updiReceiveTimeout = msec;
}


//if ptr is null: Raise error
//if ptr is not null: Store error information to destination and return -1
static inline
uint8_t recvByte(){

    // DEBUG("recvByte()");

    status_led_set_state(true);
    uint32_t sdata;

    if(!pioGet(&sdata,updiReceiveTimeout)){
        status_led_set_state(false);
        DEBUG("===========RECEIVE TIMEOUT===============");
        //See if we can retrieve an error condition from the AVR
        sendBreak();

        //LDCS 2: Status B register
        sendSync();
        sendByte( 0b1000'0000 | 1 );
        if(!pioGet(&sdata,updiReceiveTimeout)){
            TimeoutError("Timeout on receive, no status",0xff);
        } else {
            DEBUGU8("UPDI reports error status",sdata);
            //sdata will have start, parity, and stop bits
            //mask start and stop bits
            sdata >>= 1;        //remove start bit
            sdata &= 0xff;      //mask parity and stop bits
            TimeoutError("Timeout on receive, status",sdata);
        }
    }

    status_led_set_state(false);


    //sdata also has start bit
    unsigned start  = sdata & 0b000000000001;
    unsigned v      = sdata & 0b000111111110;
    unsigned parity = sdata & 0b001000000000;
    unsigned stop1 =  sdata & 0b010000000000;
    unsigned stop2 =  sdata & 0b100000000000;
    v >>= 1;
    parity >>= 9;
    stop1 >>= 10;
    stop2 >>= 11;

    unsigned expectedParity = parities[v&0xf] ^ parities[(v>>4)&0xf];

    if( start != 0 ){
        InternalError("Bad start bit",start);
    }

    if(stop1 != 1 || stop2 != 1){
        FrameError("Bad stop bits", v,parity, stop1,stop2);
    }

    if(expectedParity != parity){
        ParityError("Parity error", v,parity,stop1,stop2);
    }

    DEBUGU8("Received",v);
    return v;
}


static inline
bool waitAck(){
    uint8_t b;
    b = recvByte();
    if( b != 0x40){
        ProtocolError("Expected ACK",b);
    }
    DEBUG("ACK ok (0x40)");
    return true;
}

uint32_t LD(PointerType ptrType, DataSize dataSize){

    DEBUG("LD");

    sendSync();
    uint8_t cmd = 0b0010'0000 | (ptrType<<2) | dataSize;
    sendByte(cmd);
    uint32_t v = 0;
    for(uint8_t i=0;i<=dataSize;++i){
        uint32_t tmp = recvByte();
        tmp <<= (i*8);
        v |= tmp;
    }

    return v;
}


void ST(PointerType ptrType, DataSize dataSize, uint32_t data){

    //Store to memory location.
    //If data is two or three bytes, send lsByte first
    //~ DEBUG("ST");

    sendSync();
    uint8_t cmd = 0b0110'0000 | (ptrType<<2) | (dataSize) ;
    //~ DEBUGU8("cmd",cmd);
    sendByte(cmd);

    //dataSize is 00 (for one byte), 01 (for two bytes), or 10 (for three bytes)
    //Thus, we add one for the loop count
    for(uint8_t i=0;i<=dataSize;++i){
        //~ DEBUGU8("data",data&0xff);
        sendByte( data & 0xff );
        data >>= 8;
    }
    //~ DEBUG("STack?");
    waitAck();
    //~ DEBUG("ST!");

}


uint8_t LDCS(uint8_t addr){
    //load (read) control/status register

    sendSync();
    sendByte( 0b1000'0000 | addr );
    uint8_t d = recvByte();

    return d;
}

void STCS(uint8_t addr,uint8_t data){
    //store (write) control/status register

    sendSync();
    sendByte( 0b1100'0000 | addr );
    sendByte(data);

    //~ setInput();
}

void REPEAT_1(uint8_t count){
    //NOTE: Actual repeat value is count+1
    //(so repeat of 256 is denoted by count==255)

    sendSync();
    sendByte(0b1010'0000 | SIZE_BYTE);
    sendByte( count );

}

bool enableUpdi(unsigned gpioNumber,unsigned bitRate, unsigned updiTimeout){
    //initialize updi system for communication
    setReceiveTimeout(updiTimeout);

    #warning make a define for this number PIO0 to correspond to T state machine
    gpio_set_function(gpioNumber,GPIO_FUNC_PIO0);
    gpio_set_pulls(gpioNumber,false,false);  //pull up only; Microchip says not to use pull downs at all
    gpio_set_input_enabled(gpioNumber,true);
    #warning check these
    gpio_set_slew_rate(gpioNumber,GPIO_SLEW_RATE_FAST);
    gpio_set_drive_strength(gpioNumber,GPIO_DRIVE_STRENGTH_12MA);


    #warning debugging also remove debugging code from pio program
    gpio_set_function(DEBUG_GPIO_NUMBER,GPIO_FUNC_PIO1);
    gpio_set_pulls(DEBUG_GPIO_NUMBER,false,false); 
    gpio_set_input_enabled(DEBUG_GPIO_NUMBER,true);

    //FAST/12MA works to about 200bps
    //SLOW/4MA works to 200bps too
    gpio_set_slew_rate(DEBUG_GPIO_NUMBER,GPIO_SLEW_RATE_SLOW);
    gpio_set_drive_strength(DEBUG_GPIO_NUMBER,GPIO_DRIVE_STRENGTH_4MA);


    DEBUG("INITPIO");
    initPio(gpioNumber,bitRate);

    //set line low
    //must be low >200ns and <1us, but
    //AVR's don't seem to mind if it's held low longer.
    pioPut12(0xffffffff);
    delay_us(1);    //hold line low to enable updi
    //release line; UPDI holds it low until it's ready
    //for communication; this is always <200us
    pioPut12(0);       //value is ignored; this is just to release the break
    
    //must send sync character within 14000us = 14ms
    //must not send before 200us
    delay_us(500);  //avr requires us to wait at least 200us

    pioNewTransaction();

    //parity=0
    pioPut(0x055);

    delay_ms(1); //probably not needed, but just make sure everything is stable

    DEBUG("Sending break at end of init");
    //send break in case AVR was stuck before
    sendBreak();

    pioNewTransaction();

    return true;
 
}


void ST_REPEAT(uint8_t* data, uint8_t lengthMinusOne){
    //lengthMinusOne=the length of the block minus one
    //  ex: If the block is 256 bytes, lengthMinusOne is 255.

    //if updi's pointer has not been initialized,
    //the caller must call:
    //   ST(PTR_ITSELF, SIZE_WORD, addr )
    //before calling this function. addr is the
    //destination address for the transfer. Since this
    //function uses ST(PTR_DEREF_POSTINC) to start the
    //transfer, sendBlock() may be called repeatedly
    //without updating ptr in the meantime.

    //~ DEBUGU8("ST_REPEAT",lengthMinusOne);



    if( lengthMinusOne > 0 ){
        //~ DEBUG("REPEAT_1");
        REPEAT_1(lengthMinusOne);
    }

    //~ DEBUGU8("*(ptr++)",*data);
    ST(PTR_DEREF_POSTINC, SIZE_BYTE, *data++ );

    //if length is 1, lengthMinusOne is zero and this loop never executes.
    //if length is 2, lengthMinusOne is 1 and this loop executes once.
    //etc.
    while(lengthMinusOne > 0 ){
        //~ DEBUGU8("data",*data);
        sendByte(*data++);
        lengthMinusOne--;
        //response from UPDI.
        //recvByte checks parity and stop bits
        uint8_t v = recvByte();
        //~ DEBUGU8("ack",v);
        if( v != 0x40 )
            ProtocolError("Send block ack",v);
    }
    //~ DEBUG("ST_REPEAT done");


}

void LD_REPEAT(uint8_t* data, uint8_t lengthMinusOne){

    //receive data and stream to stdout.
    //Size = lengthMinusOne + 1
    // (ex: For a count of 256, set lengthMinusOne to 255).

    //if updi's pointer has not been initialized,
    //the caller must call:
    //   ST(PTR_ITSELF, SIZE_WORD, addr )
    //before calling this function. addr is the
    //source address for the transfer. Since this
    //function uses LD(PTR_DEREF_POSTINC) to start the
    //transfer, this function may be called repeatedly
    //without updating ptr in the meantime.
    // We do byte receives here since there are no ack's;
    // it's not expected that doing word receives would
    // improve the speed significantly.



    if(lengthMinusOne > 0 )
        REPEAT_1(lengthMinusOne);

    sendSync();

    //LD command, no ack
    sendByte(0b0010'0000 | (PTR_DEREF_POSTINC<<2) | SIZE_BYTE );
    *data++ = recvByte();
    //if count is 1, lengthMinusOne is zero and the loop does not execute.
    //if count is 2, lengthMinusOne is 1 and the loop executes once
    while(lengthMinusOne > 0 ){
        *data++ = recvByte();
        lengthMinusOne--;
    }



}


uint16_t LD_REPEAT_VERIFY(uint8_t* data, uint8_t lengthMinusOne, uint8_t* badValue){
    //like LD_REPEAT but instead of copying data
    //into the 'data' pointer, verify the contents match.
    //Return the index of the first mismatch or length
    //(i.e., lengthMinusOne+1) if it all matches

    //lengthMinusOne is the number of bytes to verify minus one
    // (ex: For a count of 256, set lengthMinusOne to 255).

    //This assumes ST(PTR_ITSELF, ... ) has already been called.



    if(lengthMinusOne > 0 )
        REPEAT_1(lengthMinusOne);

    uint16_t idx=0;
    uint16_t badIndex=lengthMinusOne+1;
    bool ok=false;

    sendSync();

    //LD command, *(ptr++), byte size
    sendByte(0b0010'0100 );

    uint8_t v = recvByte();
    if( *data != v ){
        ok=false;
        *badValue = v;
    } else {
        data++;
        idx++;
    }

    //we can't do an early exit since
    //the remote will send all the data we requested.

    //if count is 1, lengthMinusOne is zero and the loop does not execute.
    //if count is 2, lengthMinusOne is 1 and the loop executes once
    while(lengthMinusOne > 0 ){
        v = recvByte();

        if(ok && *data != v ){
            ok=false;
            *badValue=v;
            badIndex=idx;
        }
        data++;
        idx++;
        lengthMinusOne--;
    }



    return badIndex;
}


void KEY(const uint8_t key[8]){


    sendSync();
    sendByte( 0b1110'0000 );
    for(uint8_t i=0;i<8;++i){
        //~ DEBUGU8("KEY",key[i]);
        sendByte(key[i]);
    }


}

void SIB(uint8_t sib[16]){


    sendSync();
    sendByte( 0b1110'0101 );
    for(uint8_t i=0;i<16;++i){
        sib[i] = recvByte();
    }


}

void STS(uint32_t addr, uint8_t value){

    sendSync();
    //~ if( addr < 256 ){
        //~ DEBUG("BYTE ADDR");
        //~ sendByte(0b0100'0000);
        //~ sendByte(addr&0xff);
        //~ waitAck();
        //~ sendByte(value);
        //~ waitAck();
    //~ } else
    if( addr <= 0xffff ){
        //~ DEBUG("WORD ADDR");
        sendByte(0b0100'0100);
        sendByte(addr&0xff);
        sendByte((addr>>8)&0xff);
        //~ DEBUG("WAITACK");
        waitAck();
        //~ DEBUG("SENDVAL");
        sendByte(value);
        //~ DEBUG("WAITACK");
        waitAck();
        //~ DEBUG("DONE");
    } else {
        //~ DEBUG("LONG ADDR");
        sendByte(0b0100'1000);
        sendByte(addr&0xff);
        sendByte((addr>>8)&0xff);
        sendByte((addr>>16)&0xff);
        waitAck();
        sendByte(value);
        waitAck();
    }

}

uint8_t LDS(uint32_t addr){

    sendSync();
    //~ if( addr < 256 ){
        //~ sendByte(0b0000'0000);
        //~ sendByte(addr&0xff);
        //~ return recvByte();
    //~ } else
    if( addr <= 0xffff ){
        //~ DEBUG("LDS");
        sendByte(0b0000'0100);
        sendByte(addr&0xff);
        sendByte((addr>>8)&0xff);
        return recvByte();
    } else {
        sendByte(0b0000'1000);
        sendByte(addr&0xff);
        sendByte((addr>>8)&0xff);
        sendByte((addr>>16)&0xff);
        return recvByte();
    }


}

// BOOL updiSetBitRate(uint32_t bitRate_){
//     bitRate = bitRate_;
//     if( pioInitialized() )
//         initPio(gpioNumber, bitRate);
//     return TRUE;
// }

void updiSetBackToBackDelay(unsigned microseconds){
    backToBackDelay = microseconds;
}

//this will have no effect if called after pio initialized
// bool updiSetGPIO(unsigned gpioNumber_){
//     //don't enable pullup: UPDI target has
//     //its own 20k pullup, and we should
//     //not have a second one
//     if( pioInitialized() )
//         return false;
//     gpioNumber = gpioNumber_;
//     return true;
// }
