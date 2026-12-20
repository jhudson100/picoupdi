#include "hardware/pio.h"
#include "util.h"
#include "sendReceive.pio.h"
#include "conf.h"
#include "report.h"
#include "pio.h"
#include "hardware/dma.h"

static const int T_STATE_MACHINE ;
static const int R_STATE_MACHINE ;
static PIO pioT = pio0;
static PIO pioR = pio1;
static uint stateMachineT=0xffffffff;
static uint stateMachineR=0xffffffff;
static uint offsetT;
static uint offsetR;
static bool pioActive=false;
const pio_program_t* progT = &sendPio_program;
const pio_program_t* progR = &recvPio_program;
static int gpioNumber = -1;
static int dmaChannel = -1;
pio_sm_config confT;
pio_sm_config confR;

//Largest transaction: Suppose we send 256 bytes
//to the AVR with ST_REPEAT. 
//That means we will have 256 echo-backs
//from the send's = 1024 bytes
//We also get 256 ack's from the AVR (0x40) = 1024 bytes.
//Need to add some margin for transaction setup.
#define RECV_BUFFER_BITS 12
#define RECV_BUFFER_SIZE_BYTES (1<<RECV_BUFFER_BITS)
#define RECV_BUFFER_SIZE_WORDS (RECV_BUFFER_SIZE_BYTES/4)
static uint32_t recvBuffer[RECV_BUFFER_SIZE_WORDS];
static unsigned recvBufferNextToTake=0;

void stopPio(){
    DEBUG("SHUTTING DOWN PIO");
    if( !pioActive ){
        DEBUG("PIO WAS ALREADY SHUTDOWN");
        return;
    }
    DEBUG("STOP PIO");

    dma_channel_abort(dmaChannel);
    dma_channel_unclaim(dmaChannel);
    dmaChannel=-1;

    pio_sm_set_enabled(pioT,stateMachineT,0);
    pio_sm_set_enabled(pioR,stateMachineR,0);
    pio_remove_program(pioT,progT,offsetT);
    pio_remove_program(pioR,progR,offsetR);
    pio_sm_unclaim(pioT,stateMachineT);
    pio_sm_unclaim(pioR,stateMachineR);
    stateMachineT=0xffffffff;
    stateMachineR=0xffffffff;
    pioActive=false;
    return;
}


void initPio(unsigned gpioNumber_, unsigned bitRate){
     
    gpioNumber = gpioNumber_;

    if(bitRate == 0 ){
        stopPio();
        return;
    }

    if( pioActive ){
        stopPio();
    }

    offsetT = pio_add_program(pioT,&sendPio_program);
    offsetR = pio_add_program(pioR,&recvPio_program);
    
    stateMachineT = pio_claim_unused_sm(pioT,false);
    stateMachineR = pio_claim_unused_sm(pioR,false);

    if( stateMachineT < 0 || stateMachineR < 0 ){
        DEBUG("NO STATE MACHINE");
        outputString("NO STATE MACHINE\n");
        return;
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

    // #warning debugging
    // sm_config_set_set_pins(&confR, DEBUG_GPIO_NUMBER ,1 );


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

    // #warning debugging
    // pio_gpio_init(pioR,DEBUG_GPIO_NUMBER);

    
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
    if(rv)
        InternalError("SM init",0);

    rv = pio_sm_init(pioR, stateMachineR, offsetR, &confR );
    if(rv)
        InternalError("SM init",1);
    
    pio_sm_set_enabled(pioT,stateMachineT,true);
    pio_sm_set_enabled(pioR,stateMachineR,true);

    dmaChannel = dma_claim_unused_channel(true);
    DEBUGU32("GOT DMA",dmaChannel);
    pioNewTransaction();
    
    DEBUG("PIO active");
    pioActive=true;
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

void pioPut12(uint32_t v){
    //11 = 1 start bit, 8 data bits, 1 parity bit, 2 stop bits are encoded in v
    //NOTE: Someone will need to empty the receiver's queue since
    //this data will appear there as well
    DEBUGU32("PIO PUT12:",v);
    pio_sm_put_blocking(pioT,stateMachineT,v);
    uint32_t x = pio_sm_get_blocking(pioT,stateMachineT);    //indicates transmission is complete
    if( x != v )
        DEBUGU32("PIO Tmit SM responded:",x);
    return;
}

//v has 8 data bits + 9th bit is parity bit
//special: 0xffffffff
//This function adds the start, parity, and stop bits
//and also reads from the receive queue
void pioPut(uint32_t v){
    if( v == 0xffffffff )
        pioPut12(v);   //break
    else{
        v<<=1;  //start bit
        v |= 0b110000000000;     //stop bits
        pioPut12(v);
        uint32_t r;
        if(!pioGet(&r,100)){
            InternalError("Did not get echo",0);
        } else {
            // DEBUGU32("Got echo",r);
        }
        if( r != v ){
            DEBUGU32U32("ECHO mismatch: exp/actual",v,r);
            InternalError("Echo mismatch",r);
        }
    }
}
/*

    //state machine operation:
    //if we send 0xffffffff, it initiates a break condition.
    //break will continue being active until we send any other value
    //to the state machine at which point break is released.
    //For 0-255: Byte is sent as ordinary byte
    //Note that the parity bit is also included in v so v
    //is really within the range 0...511 (9 bit number)
    pio_sm_put_blocking(pioT,stateMachineT,v);

    unsigned r = pio_sm_get_blocking(pioT,stateMachineT);

    if( breakIsActive ){
        //break has been terminated
        breakIsActive = false;
        //caller will need to flush receiver's queue
        if( r != 0x13 ){
            InternalError("Termination of break should have given 0x13",r);
        }
    } else {
        if( v == 0xffffffff ){
            //we should get 0x08 to indicate that break is active.
            //Caller will need to flush receiver's queue
            //after break is done
            if( r == 0x08 ){
                DEBUG("Break condition now active");
                breakIsActive=true;
            } else {
                InternalError("Break expects 0x08",r);
            }
        } else {
            //sending ordinary byte
            if( r != 0x12 ){
                InternalError("Send ordinary byte expects 0x12",r);
            }

            if( discardRecvQueue ){
                //discard value from receiver's queue; it will be an echo
                //of the sender's value
                uint32_t r = pio_sm_get_blocking(pioR,stateMachineR);
                uint8_t stops = r >> 9;

                //check data+parity and stops
                if( (r & 0x1ff) != v || stops != 3){
                    DEBUGU32U32U32("Wrong receive:",r & 0xff, (r>>8)&1, stops );
                    InternalError("Wrong receive",r);
                } else {
                    DEBUGU32("Correct echo of stops, parity, value=",r);
                }
            }
        }
    }
}
    */

bool pioGet(uint32_t* value, unsigned timeoutMS){
    absolute_time_t deadline = make_timeout_time_ms(timeoutMS);
    unsigned tcount=0;

    while(true){
        tcount =  RECV_BUFFER_SIZE_WORDS - dma_channel_hw_addr(dmaChannel)->transfer_count;
        if( recvBufferNextToTake < tcount ){
            break;
        }
        if( time_reached(deadline) ){
            return false;
        }
    }
    *value = recvBuffer[recvBufferNextToTake++];
    dbgprintf("PIO get: v+p+stops=0x%x, tcount=%d, index=%d, transfcount=%d\n",
        *value, tcount, recvBufferNextToTake-1, dma_channel_hw_addr(dmaChannel)->transfer_count );

    // DEBUGU32("PIO GET v+p+stops:",*value);
    // DEBUGU32U32("TCOUNT , index", tcount, recvBufferNextToTake-1);
    // DEBUGU8("Did overflow? ",pioR->fdebug);

    return true;

    // while( pio_sm_is_rx_fifo_empty(pioR,stateMachineR) ){
    //     if( time_reached(deadline) ){
    //         return false;
    //     }
    // }
    // *value = pio_sm_get_blocking(pioR,stateMachineR);
    
    // DEBUGU8("PIO GET:",*value);
    // DEBUGU8("PIO GET: FDEBUG:",pioR->fdebug);

    // return true;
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
 