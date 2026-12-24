// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.

#include "hardware/pio.h"
#include "util.h"
#include "sendReceive.pio.h"
#include "conf.h"
#include "report.h"
#include "pio.h"
#include "hardware/dma.h"
#include "try.h"

static_assert(sizeof(sendPio_program_instructions) < 32*2);
static_assert(sizeof(recvPio_program_instructions) + sizeof(wavePio_program_instructions) < 32*2);

static PIO pioT = pio0;     //transmit to avr
static uint stateMachineT=0;

static PIO pioR = pio1;     //recv from avr
static uint stateMachineR=0;

static PIO pioW= pio1;      //waveform generation
static uint stateMachineW=1;

static uint offsetT;
static uint offsetR;
static uint offsetW;

static bool updiPioActive=false;
const pio_program_t* progT = &sendPio_program;
const pio_program_t* progR = &recvPio_program;
const pio_program_t* progW = &wavePio_program;
static int gpioNumber = -1;
static int dmaChannel = -1;
pio_sm_config confT;
pio_sm_config confR;
pio_sm_config confW;

//Largest transaction: Suppose we send 256 bytes
//to the AVR with ST_REPEAT. 
//That means we will have 256 echo-backs
//from the send's = 1024 bytes
//We also get 256 ack's from the AVR (0x40) = 1024 bytes.
//Total: 2048 bytes.
//Need to add some margin for transaction setup.
#define RECV_BUFFER_BITS 12
#define RECV_BUFFER_SIZE_BYTES (1<<RECV_BUFFER_BITS)
#define RECV_BUFFER_SIZE_WORDS (RECV_BUFFER_SIZE_BYTES/4)
static uint32_t recvBuffer[RECV_BUFFER_SIZE_WORDS];
static unsigned recvBufferNextToTake=0;

void stopUpdiPio(){
    DEBUG("SHUTTING DOWN PIO");
    if( !updiPioActive ){
        DEBUG("PIO WAS ALREADY SHUTDOWN");
        return;
    }
    DEBUG("STOP PIO");

    dma_channel_abort(dmaChannel);
    dma_channel_unclaim(dmaChannel);
    dmaChannel=-1;

    pio_sm_set_enabled(pioT,stateMachineT,0);
    pio_sm_set_enabled(pioR,stateMachineR,0);
    updiPioActive=false;
    return;
}

bool startWaveformPio(unsigned freq, unsigned* actualFreq){
    pio_sm_set_enabled(pioW,stateMachineW,0);
    pio_sm_set_pindirs_with_mask(pioW,stateMachineW,(0<<WAVE_GPIO),(1<<WAVE_GPIO));
    gpio_set_dir(WAVE_GPIO,false);  //make it input
    if(freq == 0 ){
        *actualFreq=0;
        return true;
    }

    //freq = F_CPU / divisor
    // divisor = F_CPU / freq
    //This is a 32 bit value, so we can set any frequency we'd need
    //Note that this is the time for half a cycle, so we must divide by 2
    unsigned cyclesPerHalfWave = F_CPU / freq;
    unsigned cycles1,cycles2;
    if( cyclesPerHalfWave % 2 ){
        cycles1 = cyclesPerHalfWave / 2;
        cycles2 = cycles1+1;
    } else {
        cycles1 = cyclesPerHalfWave / 2;
        cycles2 = cycles1;
    }
    dbgprintf("cyclesPerHalfWave=%d\n",cyclesPerHalfWave);

    if( cycles1 < 2 || cycles2 < 2 )
        return false;


    gpio_set_dir(WAVE_GPIO,true);  //make it output
    gpio_set_pulls(WAVE_GPIO,false,false);
    gpio_set_function(WAVE_GPIO,pio_get_funcsel(pioW));
    confW = wavePio_program_get_default_config(offsetW);
    sm_config_set_clkdiv( &confW, 1);
    sm_config_set_set_pins( &confW, WAVE_GPIO, 1 );
    sm_config_set_sideset_pins( &confW, WAVE_GPIO );
    pio_gpio_init(pioW,WAVE_GPIO);
    pio_sm_set_pindirs_with_mask(pioW,stateMachineW,(1<<WAVE_GPIO),(1<<WAVE_GPIO));

    //2 cycles for set and jmp
    //ok if this is zero; jmp will not jmp at all
    pio_sm_put_blocking(pioW,stateMachineW,cycles1-2);
    pio_sm_put_blocking(pioW,stateMachineW,cycles2-2);
    
    pio_sm_exec_wait_blocking(pioW,stateMachineW, pio_encode_pull(false,true));
    pio_sm_exec_wait_blocking(pioW,stateMachineW, pio_encode_mov(pio_y,pio_osr));
    pio_sm_exec_wait_blocking(pioW,stateMachineW, pio_encode_pull(false,true));
    int rv = pio_sm_init(pioW, stateMachineW, offsetW, &confW );
    dbgprintf("pio_sm_init %d\n",rv);
    pio_sm_set_enabled(pioW,stateMachineW,true);
    *actualFreq = F_CPU / (cycles1+cycles2);
    return true;
}

//these are done once at bootup
bool pioInit(){
    offsetT = pio_add_program(pioT,&sendPio_program);
    offsetR = pio_add_program(pioR,&recvPio_program);
    offsetW = pio_add_program(pioW,&wavePio_program);
    if( offsetT < 0 || offsetR < 0 || offsetW < 0 ){
        fputs("Bad pio offset\n",stdout);
        return false;
    }
    dbgprintf("pioInit OK\n");
    return true;
}


bool __attribute__((warn_unused_result)) startUpdiPio(unsigned gpioNumber_, unsigned bitRate) 
{ 
     
    gpioNumber = gpioNumber_;

    if(bitRate == 0 ){
        stopUpdiPio();
        return true;
    }

    if( updiPioActive ){
        stopUpdiPio();
    }

    
    confT = sendPio_program_get_default_config(offsetT);
    confR = recvPio_program_get_default_config(offsetR);

    //set clock divider
    //PIO program takes 16 PIO cycles per bit
    unsigned divisor = F_CPU/(16.0f*bitRate);
    sm_config_set_clkdiv( &confT, divisor);
    sm_config_set_clkdiv( &confR, divisor );

    DEBUGU32("Set pio clock to",F_CPU / divisor);

    //associate pins with GPIO's
    sm_config_set_in_pins( &confT, gpioNumber );
    sm_config_set_set_pins( &confT, gpioNumber, 1 );
    sm_config_set_out_pins( &confT, gpioNumber, 1 );
    sm_config_set_in_pins( &confR, gpioNumber );

    gpio_set_function(gpioNumber,pio_get_funcsel(pioT));
    gpio_set_pulls(gpioNumber,false,false);  // Microchip says not to use pull downs at all
    gpio_set_input_enabled(gpioNumber,true);

    //fast/12ma works to 200kbps; slow/4ma does too
    gpio_set_slew_rate(gpioNumber,GPIO_SLEW_RATE_SLOW);
    gpio_set_drive_strength(gpioNumber,GPIO_DRIVE_STRENGTH_4MA);


    //This configures the pad for input (set inputEnable=1)
    //and output (set outputDisable=0) and sets gpio mux
    //to use PIO
    pio_gpio_init(pioT,gpioNumber);
    //don't call gpio_init for pioR
    //since pio input does not use the gpio mux
    //and we don't want to switch output away
    //from the transmit pio

    //shift right on both, no autopull, 0 autopull threshold
    sm_config_set_out_shift(&confT, true, false,0);
    sm_config_set_in_shift(&confT, true, false, 0);
    sm_config_set_out_shift(&confR, true, false,0);
    sm_config_set_in_shift(&confR, true, false, 0);
    
    
    //join the receive fifo. Can't join the send
    //fifo because we communicate back to the caller when
    //we've sent data. 
    sm_config_set_fifo_join(&confR, PIO_FIFO_JOIN_RX);

    //apply conf. Also clears the fifos.
    int rv = pio_sm_init(pioT, stateMachineT, offsetT, &confT );
    if(rv){
        InternalError("SM init",0); //ok
        return false;
    }

    rv = pio_sm_init(pioR, stateMachineR, offsetR, &confR );
    if(rv){
        InternalError("SM init",1); //ok
        return false;
    }
    
    pio_sm_set_enabled(pioT,stateMachineT,true);
    pio_sm_set_enabled(pioR,stateMachineR,true);

    dmaChannel = dma_claim_unused_channel(true);
    DEBUGU32("GOT DMA",dmaChannel);
    TRY(pioNewTransaction());
    
    DEBUG("PIO active");
    updiPioActive=true;
    return true;
}


void restartDMA()
{
    DEBUG("restartDMA");

    dma_channel_abort(dmaChannel);
    recvBufferNextToTake = 0;

    dma_channel_config_t dconf = dma_channel_get_default_config(dmaChannel);

    //send 32 bits at a time. This is the default.
    channel_config_set_transfer_data_size(&dconf,DMA_SIZE_32);

    //always read from the same address: The state machine's recv fifo
    channel_config_set_read_increment(&dconf, false);

    //increment the destination address
    channel_config_set_write_increment(&dconf, true);
    //previous is the same as:
    //channel_config_set_write_address_update_type(DMA_ADDRESS_UPDATE_INCREMENT);

    //dreq: Use state machine's fifo data request flag. false=use recv fifo
    //could have also said DREQ_PIO#_RX#
    channel_config_set_dreq(&dconf, pio_get_dreq(pioR,stateMachineR,false));

    //treat buffer as a ring buffer. true=apply to write addresses
    // channel_config_set_ring(&dconf, true, RING_BUFFER_BITS );

    //true=start now
    dma_channel_configure( 
        dmaChannel, 
        &dconf, 
        recvBuffer, 
        &pioR->rxf[stateMachineR],
        dma_encode_transfer_count(RECV_BUFFER_SIZE_WORDS),
        true
    );

    DEBUGU32("DMA started; transfcount",dma_channel_hw_addr(dmaChannel)->transfer_count);
}

bool __attribute__((warn_unused_result)) pioPut12(uint32_t v){
    //11 = 1 start bit, 8 data bits, 1 parity bit, 2 stop bits are encoded in v
    //NOTE: Someone will need to empty the receiver's queue since
    //this data will appear there as well
    DEBUGU32("PIO PUT12:",v);
    pio_sm_put_blocking(pioT,stateMachineT,v);
    uint32_t x = pio_sm_get_blocking(pioT,stateMachineT);    //indicates transmission is complete
    if( x != v )
        DEBUGU32("PIO Tmit SM responded:",x);
    return true;
}

//v has 8 data bits + 9th bit is parity bit
//special: 0xffffffff
//This function adds the start, parity, and stop bits
//and also reads from the receive queue
bool __attribute__((warn_unused_result)) pioPut(uint32_t v) {
    if( v == 0xffffffff )
        TRY(pioPut12(v));   //break
    else{
        v<<=1;  //start bit
        v |= 0b110000000000;     //stop bits
        TRY(pioPut12(v));
        uint32_t r;
        if(!pioGet(&r,100)){
            if( r == 0xffffffff ){
                InternalError("Did not get echo",0);
                return false;
            } else {
                InternalError("Echo decode error",r);
                return false;
            }
        } else {
            // DEBUGU32("Got echo",r);
        }
        if( r != v ){
            DEBUGU32U32("ECHO mismatch: exp/actual",v,r);
            InternalError("Echo mismatch",r); //ok
            return false;
        }
    }
    return true;
}

//if this returns true, the decoded received value is in *value
//(decoded = redundant samples removed; 12 bits total: start is bit 0,
//8 data, 1 parity, 2 stop bits)
//if this returns false, the raw received value is in *value
//The raw value is 31 bits long and so will range from 0x00000000...0x7fffffff.
//A timeout is indicated by 0xffffffff
bool __attribute__((warn_unused_result)) pioGet(uint32_t* value, unsigned timeoutMS)  {
    absolute_time_t deadline = make_timeout_time_ms(timeoutMS);

    unsigned tcount=0;

    while(true){

        //tcount = how many transactions have completed so far
        tcount =  RECV_BUFFER_SIZE_WORDS - dma_channel_hw_addr(dmaChannel)->transfer_count;

        if( recvBufferNextToTake < tcount ){
            break;
        }
        if( time_reached(deadline) ){
            *value = 0xffffffff;
            return false;
        }
    }

    *value = 0;
    unsigned origv = recvBuffer[recvBufferNextToTake++];

    //we don't right justify in the pio program to save an instruction,
    //so do that now
    origv >>= 1;

    unsigned v = origv;

    //we took several samples to help with error detection
    //check them now
    // 32 bits: 
    //  s2, s1, s1, p,p,p,  d7,d7,d7, ... d0,d0,d0, st,st 

    //since we could not have started the receive without seeing at least one start bit,
    //if either of the captured start bits are 0, that is sufficient for a best-of-three vote
    switch( v & 0b11 ){
        case 0b11:
            *value = origv;
            dbgprintf("Bad start bits",origv);
            return false;
    }

    v>>=2;

    //value to OR-into *value
    //FIXME: Should we use best-of-three voting
    //or require all three bits to match?
    unsigned mask = 0b10;
    //9 bits: d0-d7 + parity; 3 samples each
    for(int i=0;i<9;++i){
        //valid for zero: 000, 001, 010, 100,
        //valid for one:  011, 101, 110, 111
        switch( v & 0b111 ){
            case 0:
            case 1:
            case 2:
            case 4:
                break;
            case 3:
            case 5:
            case 6:
            case 7:
                *value |= mask;
                break;
        }
        mask <<= 1;
        v >>= 3;
    }

    //stop bits
    //require that both stop1 and stop2 bits are 1
    if( v == 0b11 ){
        *value |= 0b110000000000;
        return true;
    } else {
        *value = origv;
        return false;
    }
}

//empties the receive fifo
//and starts a new DMA transaction
bool pioNewTransaction(){
    
    dma_channel_abort(dmaChannel);
    recvBufferNextToTake=0;

    pio_sm_set_enabled(pioR,stateMachineR,false);
    pio_sm_init(pioR, stateMachineR, offsetR, &confR );
    pio_sm_set_enabled(pioR,stateMachineR,true);
    
    restartDMA();
    return true;


    // absolute_time_t deadline = make_timeout_time_ms(1000);
    // do{
    //     if( time_reached(deadline) ){
    //         return false;
    //     }
    //     DEBUG("CLEARING recv fifo");
    //     while(pio_sm_get_rx_fifo_level(pioR,stateMachineR)){
    //         uint32_t v = pio_sm_get_blocking(pioR,stateMachineR);
    //         DEBUGU32("CLEAR FIFO: GOT",v);
    //     }
    //     //ensure any in-progress communication completes
    //     #warning should reduce this
    //     delay_ms(1);
    // } while( pio_sm_get_rx_fifo_level(pioR,stateMachineR) > 0 );

}
 