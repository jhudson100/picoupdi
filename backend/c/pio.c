#include "hardware/pio.h"
#include "util.h"
#include "sendReceive.pio.h"
#include "conf.h"
#include "report.h"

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

void initPio(unsigned gpioNumber_, unsigned bitRate){
    //if bitRate is zero: Stop PIO
    static int gpioNumber = -1;
     
    gpioNumber = gpioNumber_;

    if(bitRate == 0 ){
       DEBUG("SHUTTING DOWN PIO");
        if( !pioActive ){
            DEBUG("PIO WAS ALREADY SHUTDOWN");
            return;
        }
        DEBUG("STOP PIO");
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

    if( pioActive ){
        //shut it down first
        initPio(gpioNumber,0);
    }

    offsetT = pio_add_program(pioT,&sendPio_program);
    offsetR = pio_add_program(pioR,&recvPio_program);
    
    stateMachineT = pio_claim_unused_sm(pioT,false);
    stateMachineR = pio_claim_unused_sm(pioR,false);

    if( stateMachineT < 0 || stateMachineR < 0 ){
        DEBUG("NO STATE MACHINE");
        fputs("NO STATE MACHINE\n",stdout);
        return;
    }
    
    pio_sm_config confT = sendPio_program_get_default_config(offsetT);
    pio_sm_config confR = recvPio_program_get_default_config(offsetR);

    //set clock divider
    //PIO program takes 16 PIO cycles per bit
    sm_config_set_clkdiv( &confT, F_CPU/(16.0f*bitRate));
    sm_config_set_clkdiv( &confR, F_CPU/(16.0f*bitRate));

    //associate pins with GPIO's
    sm_config_set_in_pins( &confT, gpioNumber );
    sm_config_set_set_pins( &confT, gpioNumber, 1 );
    sm_config_set_out_pins( &confT, gpioNumber, 1 );
    sm_config_set_in_pins( &confR, gpioNumber );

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
    //we've sent data. FIXME: Could also join
    //transmit fifo; caller could check if fifo
    //is empty to decide if data has been sent.
    // sm_config_set_fifo_join(&confT, PIO_FIFO_JOIN_TX);
    sm_config_set_fifo_join(&confR, PIO_FIFO_JOIN_RX);

    //apply conf. Also clears the fifos.
    int rv = pio_sm_init(pioT, stateMachineT, offsetT, &confT );
    if(rv)
        InternalError("SM init",0);

    rv = pio_sm_init(pioR, stateMachineR, offsetR, &confR );
    if(rv)
        InternalError("SM init",1);
    
    //start the machines
    pio_sm_set_enabled(pioT,stateMachineT,true);
    pio_sm_set_enabled(pioR,stateMachineR,true);

    //verify state machine has started
    unsigned r = pio_sm_get_blocking(pioT,stateMachineT);
    if( r != 0x05 ){
        InternalError("State machine not started",r);
    }
    pioActive=true;
}


void pioPut(uint32_t v, bool discardRecvQueue){
    static bool breakIsActive=false;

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
                //discard value from receiver's queue
                uint32_t r = pio_sm_get_blocking(pioR,stateMachineR);
                // DEBUGU32("Recv echo back",r);
                //mask off stop bits
                if( (r & 0x1ff) != v ){
                    // DEBUGU32U32U32("Wrong receive:",v,r,r&0x1ff);
                    while(pio_sm_get_rx_fifo_level(pioR,stateMachineR)){
                        DEBUGU32("bogus recv fifo:",pio_sm_get_blocking(pioR,stateMachineR));
                    }
                    InternalError("Wrong receive",r);
                }
            }
        }
    }
}

BOOL pioGet(uint32_t* value, unsigned timeoutMS){
    absolute_time_t deadline = make_timeout_time_ms(timeoutMS);
    while( pio_sm_is_rx_fifo_empty(pioR,stateMachineR) ){
        if( time_reached(deadline) ){
            return FALSE;
        }
    }
    *value = pio_sm_get_blocking(pioR,stateMachineR);
    return TRUE;
}

bool pioEmptyReceiveQueue(){
    absolute_time_t deadline = make_timeout_time_ms(200);
    do{
        if( time_reached(deadline) ){
            return false;
        }
        DEBUG("CLEARING recv fifo");
        pio_sm_clear_fifos(pioR,stateMachineR);
        delay_ms(50);
    } while( pio_sm_get_rx_fifo_level(pioR,stateMachineR) > 0 );
    return true;
}

bool pioInitialized(){
    return pioActive;
}