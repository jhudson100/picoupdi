#include "conf.h"
#include "updi.h"
#include "util.h"
#include "report.h"
#include "delays.h"
#include "pico/stdlib.h"
#include "pio.h"

static unsigned bitRate = DEFAULT_BIT_RATE;
unsigned gpioNumber = GPIO_NUMBER;
unsigned guardTime = DEFAULT_GUARD_TIME_US;


void sendBreak(){
    DEBUG("sendBreak()");

    //send break to remote. Datasheet recommends we
    //pull line low for 25 msec and do it twice.

    pioPut(0xffffffff,false);
    delay_ms(25);
    pioPut(0,false);  //value is irrelevant
    delay_ms(1);
    pioPut(0xffffffff,false);
    delay_ms(25);
    pioPut(0,false);  //value is irrelevant
    delay_ms(100);
    pioEmptyReceiveQueue();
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

    //without this, the avr eventually starts ignoring 
    //communication. Delay of 1us = Doesn't help.
    //Delay of 10us: OK
    delay_us(guardTime);

    uint32_t s = b;
    uint32_t par = parities[b&0xf] ^ parities[(b>>4)&0xf];
    s |= par << 8;
    pioPut(s,true);
}

static inline
void sendSync(){
    //Send a sync byte
    DEBUG("sync");
    sendByte(0x55);
}

//milliseconds
uint16_t updiReceiveTimeout=4000;

void setReceiveTimeout(uint16_t msec){
    updiReceiveTimeout = msec;
}


static inline
uint8_t recvByte(){


    DEBUG("recvByte()");
    setUPDILED(TRUE);

    uint32_t sdata;

    if(!pioGet(&sdata,updiReceiveTimeout)){
        setUPDILED(FALSE);
        TimeoutError("Timed out on receive",0);
    }

    setUPDILED(FALSE);

    //sspdddddddd

    uint8_t v = sdata & 0xff;
    unsigned parity = 1 & (sdata >> 8);
    unsigned stop1 = 1 & (sdata>>9);
    unsigned stop2 = 1 & (sdata>>10);

    unsigned expectedParity = parities[v&0xf] ^ parities[(v>>4)&0xf];

    if(stop1 != 1 || stop2 != 1)
        FrameError("Stops", v,parity, (stop1<<1) | stop2);

    if(expectedParity != parity)
        ParityError("Parity error", v,parity,(stop1<<1)|stop2);

    DEBUGU8("Received",v);
    return v;
}


static inline
void waitAck(){
    //Wait for an ack byte

    //~ setInput();

    //wait for a quarter of a bit time (guard bit).
    //This also lets the pull-up
    //bring the line high (although it should
    //have been high from the stop bit)
    //and avoids bus contention and spurious start bit
    //detection
    //~ quarterBitTimeDelayFunc();

    uint8_t b = recvByte();
    if(b != 0x40){
        ProtocolError("WaitAck",b);
    }
    return;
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

void enableUpdi(){
    //initialize updi system for communication

    initPio(gpioNumber,bitRate);

    //set line low
    //must be low >200ns and <1us, but
    //AVR's don't seem to mind if it's held low longer.
    pioPut(0xffffffff,false);
    delay_us(1);
    //release line; UPDI holds it low until it's ready
    //for communication; this is always <200us
    pioPut(0x00,false);

    //must send sync character within 14000us = 14ms
    //must not send before 200us
    delay_us(500);

    //parity=0
    pioPut(0x55,false);

    delay_ms(100);

    pioEmptyReceiveQueue();

    //send break in case AVR was stuck before
    sendBreak();

    return;


    //~ setOutput(0);
    //~ delay_us(100);
    //~ setInput();

    //line must be low between 10-200us
    //~ uart_set_break(uart,1);
    //~ delay_us(100);
    //~ uart_set_break(uart,0);

    //Release line. UPDI will hold it low until it's ready for comm,
    //but this is usually pretty fast.
    //~ DEBUG("Waiting for line high");
    //~ while( 0 == recvBit() ){
    //~ }

    //~ delay_us(1000);

    //~ while(uart_is_readable(uart)){
        //~ uart_getc(uart);
    //~ }

    //~ DEBUG("line went high");

    //Then UPDI releases line and pull-up brings it high
    //Within 200us - 13.5ms, send a sync character to initiate transmission
    //~ sendSync();

    //~ setInput();

    //let everything stabilize
    //~ delay_ms(10);

    //~ //ensure avr is not stuck in some previous transaction
    //~ sendBreak();

    //~ DEBUG("connected");


    //~ return;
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
    BOOL ok=TRUE;

    sendSync();

    //LD command, *(ptr++), byte size
    sendByte(0b0010'0100 );

    uint8_t v = recvByte();
    if( *data != v ){
        ok=FALSE;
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
            ok=FALSE;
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

BOOL updiSetBitRate(uint32_t bitRate_){
    bitRate = bitRate_;
    if( pioInitialized() )
        initPio(gpioNumber, bitRate);
    return TRUE;
}

void updiSetGuardTime(unsigned microseconds){
    guardTime = microseconds;
}

//this will have no effect if called after pio initialized
bool updiSetGPIO(unsigned gpioNumber_){
    //don't enable pullup: UPDI target has
    //its own 20k pullup, and we should
    //not have a second one
    if( pioInitialized() )
        return false;
    gpioNumber = gpioNumber_;
    return true;
}
