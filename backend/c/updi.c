// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.

#include "conf.h"
#include "updi.h"
#include "util.h"
#include "report.h"
#include "pico/stdlib.h"
#include "pio.h"
#include "report.h"
#include "pico/status_led.h"
#include "try.h"

// static unsigned bitRate = DEFAULT_BIT_RATE;
// unsigned gpioNumber = GPIO_NUMBER;
unsigned backToBackDelay = DEFAULT_BACK_TO_BACK_DELAY;


bool __attribute__((warn_unused_result)) sendBreak() {
    DEBUG("sendBreak()");

    //send break to remote. Datasheet recommends we
    //pull line low for 25 msec and do it twice.

    TRY(pioPut12(0xffffffff)); //initiate break condition
    delay_ms(25);   //hold line in break for 25ms
    TRY(pioPut12(0));  //value is irrelevant
    delay_ms(1);    //wait 1ms for break to clear
    TRY(pioPut12(0xffffffff));
    delay_ms(25);   //hold line in break for 25ms
    TRY(pioPut12(0));  //value is irrelevant
    delay_ms(25);  //wait until break has cleared
    TRY(pioNewTransaction());    //clear receive buffers
    return true;
}

static const unsigned parities[16] = {
    0,1,1,0, 1,0,0,1, 1,0,0,1, 0,1,1,0
};

static __attribute__((warn_unused_result))
bool sendByte(uint8_t b)  {
    //send data + parity to pio;
    //pio will handle start and stop bits
    DEBUGU8("sendByte",b);

    sleep_us(backToBackDelay);

    uint32_t s = b;
    uint32_t par = parities[b&0xf] ^ parities[(b>>4)&0xf];
    s |= par << 8;
    TRY(pioPut(s));
    return true;
}

static __attribute__((warn_unused_result))
bool sendSync(){
    //Send a sync byte
    DEBUG("sync");
    TRY(pioNewTransaction());
    TRY(sendByte(0x55));
    return true;
}

//milliseconds: Even at 10kbps, we should get a byte back in
// <1ms
uint16_t updiReceiveTimeout=50;

void setReceiveTimeout(uint16_t msec){
    updiReceiveTimeout = msec;
}


//if ptr is null: Raise error
//if ptr is not null: Store error information to destination and return -1
static __attribute__((warn_unused_result)) 
bool recvByte(uint8_t* ch) {

    DEBUG("recvByte()");

    status_led_set_state(true);
    uint32_t sdata;

    if(!pioGet(&sdata,updiReceiveTimeout)){
        status_led_set_state(false);
        if( sdata == 0xffffffff ){
            DEBUG("===========RECEIVE TIMEOUT===============");
            //See if we can retrieve an error condition from the AVR
            TRY(sendBreak());

            //LDCS 2: Status B register
            TRY(sendSync());
            TRY(sendByte( 0b1000'0000 | 1 ));
            if(!pioGet(&sdata,updiReceiveTimeout)){
                if( sdata == 0xffffffff ){
                    TimeoutError("Timeout on receive, no status",0xff);
                    return false;
                } else {
                    FrameError("Frame error when getting error status",sdata);
                }
            } else {
                DEBUGU8("UPDI reports error status",sdata);
                //sdata will have start, parity, and stop bits
                //mask start and stop bits
                sdata >>= 1;        //remove start bit
                sdata &= 0xff;      //mask parity and stop bits
                TimeoutError("Timeout on receive, status",sdata);
                return false;
            }
        } else {
            FrameError("Frame error on receive",sdata);
            return false;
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
        return false;
    }

    if(stop1 != 1 || stop2 != 1){
        //this should have been caught by pioGet()?
        FrameError("Bad stop bits", v );
        return false;
    }

    if(expectedParity != parity){
        ParityError("Parity error", v,parity,stop1,stop2);
        return false;
    }

    DEBUGU8("Received",v);
    *ch=v;
    return true;
}


static  __attribute__((warn_unused_result))
bool waitAck() {
    uint8_t b;
    TRY(recvByte(&b));
    if( b != 0x40){
        ProtocolError("Expected ACK",b);
        return false;
    }
    DEBUG("ACK ok (0x40)");
    return true;
}


bool __attribute__((warn_unused_result))
LD(PointerType ptrType, DataSize dataSize, uint32_t* v)  {

    DEBUG("LD");

    TRY(sendSync());
    uint8_t cmd = 0b0010'0000 | (ptrType<<2) | dataSize;
    TRY(sendByte(cmd));
    *v = 0;
    for(uint8_t i=0;i<=dataSize;++i){
        uint8_t tmp8;
        uint32_t tmp;
        TRY(recvByte(&tmp8));
        tmp=tmp8;
        tmp <<= (i*8);
        *v |= tmp;
    }

    return true;
}


bool __attribute__((warn_unused_result))
ST(PointerType ptrType, DataSize dataSize, uint32_t data) {

    dbgprintf("ST(%d %d 0x%x)",ptrType,dataSize,data);

    //Store to memory location.
    //If data is two or three bytes, send lsByte first
    TRY(sendSync());
    uint8_t cmd = 0b0110'0000 | (ptrType<<2) | (dataSize) ;
    TRY(sendByte(cmd));

    //dataSize is 00 (for one byte), 01 (for two bytes), or 10 (for three bytes)
    //Thus, we add one for the loop count
    for(uint8_t i=0;i<=dataSize;++i){
        TRY(sendByte( data & 0xff ));
        data >>= 8;
    }
    TRY(waitAck());
    return true;

}


bool __attribute__((warn_unused_result))
LDCS(uint8_t addr, uint8_t* d)  {
    //load (read) control/status register

    TRY(sendSync());
    TRY(sendByte( 0b1000'0000 | addr ));
    TRY(recvByte(d));
    return true;
}

bool __attribute__((warn_unused_result))
STCS(uint8_t addr,uint8_t data) {
    //store (write) control/status register

    TRY(sendSync());
    TRY(sendByte( 0b1100'0000 | addr ));
    TRY(sendByte(data));
    return true;
    //~ setInput();
}

bool __attribute__((warn_unused_result))
REPEAT_1(uint8_t count){
    //NOTE: Actual repeat value is count+1
    //(so repeat of 256 is denoted by count==255)

    TRY( sendSync());
    TRY( sendByte(0b1010'0000 | SIZE_BYTE));
    TRY( sendByte( count ));
    return true;

}

bool __attribute__((warn_unused_result))
enableUpdi(unsigned gpioNumber,unsigned bitRate, unsigned updiTimeout,unsigned delayMicroseconds){

    dbgprintf("enableUpdi: gpio=%d bitrate=%d timeout=%d delay=%d\n",
        gpioNumber,bitRate,updiTimeout,delayMicroseconds);

    updiSetBackToBackDelay(delayMicroseconds);

    //initialize updi system for communication
    setReceiveTimeout(updiTimeout);

    // #warning debugging also remove debugging code from pio program
    // gpio_set_function(DEBUG_GPIO_NUMBER,GPIO_FUNC_PIO1);
    // gpio_set_pulls(DEBUG_GPIO_NUMBER,false,false); 
    // gpio_set_input_enabled(DEBUG_GPIO_NUMBER,true);
    // gpio_set_slew_rate(DEBUG_GPIO_NUMBER,GPIO_SLEW_RATE_FAST);
    // gpio_set_drive_strength(DEBUG_GPIO_NUMBER,GPIO_DRIVE_STRENGTH_4MA);

    TRY(startUpdiPio(gpioNumber,bitRate));

    //set line low
    //must be low >200ns and <1us, but
    //AVR's don't seem to mind if it's held low longer.
    TRY(pioPut12(0xffffffff));
    delay_us(1);    //hold line low to enable updi
    //release line; UPDI holds it low until it's ready
    //for communication; this is always <200us
    TRY(pioPut12(0));       //value is ignored; this is just to release the break
    
    //must send sync character within 14000us = 14ms
    //must not send before 200us
    delay_us(500);  //avr requires us to wait at least 200us

    TRY(pioNewTransaction());

    //parity=0
    TRY(pioPut(0x055));

    delay_ms(1); //probably not needed, but just make sure everything is stable

    DEBUG("Sending break at end of init");
    //send break in case AVR was stuck before
    TRY(sendBreak());

    TRY(pioNewTransaction());

    return true;
 
}


bool __attribute__((warn_unused_result)) ST_REPEAT(uint8_t* data, uint8_t lengthMinusOne) {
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
        TRY(REPEAT_1(lengthMinusOne));
    }

    //~ DEBUGU8("*(ptr++)",*data);
    TRY(ST(PTR_DEREF_POSTINC, SIZE_BYTE, *data++ ));

    //if length is 1, lengthMinusOne is zero and this loop never executes.
    //if length is 2, lengthMinusOne is 1 and this loop executes once.
    //etc.
    while(lengthMinusOne > 0 ){
        //~ DEBUGU8("data",*data);
        TRY(sendByte(*data++));
        lengthMinusOne--;
        //response from UPDI.
        //recvByte checks parity and stop bits
        uint8_t v;
        TRY(recvByte(&v));
        //~ DEBUGU8("ack",v);
        if( v != 0x40 ){
            ProtocolError("Send block ack",v);
            return false;
        }
    }
    return true;
}

bool __attribute__((warn_unused_result))
LD_REPEAT(uint8_t* data, uint8_t lengthMinusOne) {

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
        TRY(REPEAT_1(lengthMinusOne));

    TRY(sendSync());

    //LD command, no ack
    TRY(sendByte(0b0010'0000 | (PTR_DEREF_POSTINC<<2) | SIZE_BYTE ));
    TRY(recvByte(data));
    data++;
    //if count is 1, lengthMinusOne is zero and the loop does not execute.
    //if count is 2, lengthMinusOne is 1 and the loop executes once
    while(lengthMinusOne > 0 ){
        TRY(recvByte(data));
        data++;
        lengthMinusOne--;
    }
    return true;
}


bool __attribute__((warn_unused_result)) 
LD_REPEAT_VERIFY(uint8_t* data, uint8_t lengthMinusOne, uint8_t* badValue, uint16_t* badIndex) {
    //like LD_REPEAT but instead of copying data
    //into the 'data' pointer, verify the contents match.
    //Return the index of the first mismatch or length
    //(i.e., lengthMinusOne+1) if it all matches. This is returned in badIndex.
    //Return false if communication error occurs, true
    //if communication was OK (but verification might still have failed).

    //lengthMinusOne is the number of bytes to verify minus one
    // (ex: For a count of 256, set lengthMinusOne to 255).

    //This assumes ST(PTR_ITSELF, ... ) has already been called.



    if(lengthMinusOne > 0 )
        TRY(REPEAT_1(lengthMinusOne));

    uint16_t idx=0;
    *badIndex=lengthMinusOne+1;
    bool ok=false;

    TRY(sendSync());

    //LD command, *(ptr++), byte size
    TRY(sendByte(0b0010'0100 ));

    uint8_t v;
    TRY(recvByte(&v));
    if( *data != v ){
        ok=false;
        *badValue = v;
    } else {
        data++;
        idx++;
    }

    //we can't do an early exit (unless there's a communication error) since
    //the remote will send all the data we requested.

    //if count is 1, lengthMinusOne is zero and the loop does not execute.
    //if count is 2, lengthMinusOne is 1 and the loop executes once
    while(lengthMinusOne > 0 ){
        TRY(recvByte(&v));

        if(ok && *data != v ){
            ok=false;
            *badValue=v;
            *badIndex=idx;
        }
        data++;
        idx++;
        lengthMinusOne--;
    }

    return true;
}


bool __attribute__((warn_unused_result)) KEY(const uint8_t key[8]) {
    TRY(sendSync());
    TRY(sendByte( 0b1110'0000 ));
    for(uint8_t i=0;i<8;++i){
        TRY(sendByte(key[i]));
    }
    return true;
}

bool __attribute__((warn_unused_result)) SIB(uint8_t sib[16]) {
    TRY(sendSync());
    TRY(sendByte( 0b1110'0101 ));
    for(uint8_t i=0;i<16;++i){
        TRY(recvByte(&(sib[i])));
    }
    return true;
}

bool __attribute__((warn_unused_result)) 
STS(uint32_t addr, uint8_t value) {

    dbgprintf("STS 0x%x , 0x%x", addr, value);

    TRY(sendSync());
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
        TRY(sendByte(0b0100'0100));
        TRY(sendByte(addr&0xff));
        TRY(sendByte((addr>>8)&0xff));
        TRY(waitAck());
        TRY(sendByte(value));
        TRY(waitAck());
    } else {
        TRY(sendByte(0b0100'1000));
        TRY(sendByte(addr&0xff));
        TRY(sendByte((addr>>8)&0xff));
        TRY(sendByte((addr>>16)&0xff));
        TRY(waitAck());
        TRY(sendByte(value));
        TRY(waitAck());
    }
    return true;
}

bool __attribute__((warn_unused_result))
LDS(uint32_t addr, uint8_t* v) {

    TRY(sendSync());
    //~ if( addr < 256 ){
        //~ sendByte(0b0000'0000);
        //~ sendByte(addr&0xff);
        //~ return recvByte();
    //~ } else
    if( addr <= 0xffff ){
        //~ DEBUG("LDS");
        TRY(sendByte(0b0000'0100));
        TRY(sendByte(addr&0xff));
        TRY(sendByte((addr>>8)&0xff));
        TRY(recvByte(v));
    } else {
        TRY(sendByte(0b0000'1000));
        TRY(sendByte(addr&0xff));
        TRY(sendByte((addr>>8)&0xff));
        TRY(sendByte((addr>>16)&0xff));
        TRY(recvByte(v));
    }
    return true;
}
 

void updiSetBackToBackDelay(unsigned microseconds){
    backToBackDelay = microseconds;
}
 
