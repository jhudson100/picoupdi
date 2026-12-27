// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.



#include <tusb.h>
#include "pico/async_context_threadsafe_background.h"
#include "hardware/gpio.h"
#include "pico/status_led.h"

#include "conf.h"
#include "RingBuffer.h"
#include "util.h"

#define UPDI_INTERFACE 0
#define SERIAL_MONITOR_INTERFACE 1


//buffers for holding data to be sent from one place to another
RingBuffer fromHostToUpdi;
RingBuffer fromUpdiToHost;
RingBuffer fromMonToHost;
RingBuffer fromHostToMon;


async_context_threadsafe_background_t asyncContext;

void usbLock(){
    async_context_acquire_lock_blocking(&asyncContext.core);
}

void usbUnlock(){
    async_context_release_lock(&asyncContext.core);
}

//this should only be called from async context
void pullAsMuchDataFromUartToRingBufferAsPossible(bool lock){
    while( uart_is_readable(SERIAL_MONITOR_UART) && fromMonToHost.count < RING_BUFFER_SIZE ){
        uint8_t c;
        //we verified  the uart is readable, so this should not block
        uart_read_blocking(SERIAL_MONITOR_UART,&c, 1);
        //this should never fail since we checked for capacity
        ringBufferPut( lock ? &asyncContext : NULL, &fromMonToHost, c );
    }
}
    
//this should only be called from async context or when holding the async lock
void sendAsMuchDataFromRingBufferToUartAsPossible(bool lock){
    //send as much data out the uart as we can, stopping if the uart can't accept more data
    //or the ring buffer is empty
    while( uart_is_writable(SERIAL_MONITOR_UART) && fromHostToMon.count > 0 ){
        char c;
        bool took = ringBufferTake( lock ? &asyncContext : NULL, &fromHostToMon, &c );
        if(took){
            uart_write_blocking(SERIAL_MONITOR_UART, (uint8_t*) &c, 1);
        } else {
            break;
        }
    }
}

//Send as many bytes as we can from the given outgoingData ring buffer.
//when the interface signals it can't accept more data,
//stop. This function takes the async lock.
void sendFromRingBufferToUSB( bool lock, unsigned interface, RingBuffer* rbuff){
    if(lock)
        usbLock();
    bool keepLooping=true;
    if( tud_cdc_n_connected(interface)){
        while( keepLooping ){
            
            char buf[64];

            unsigned count = min( 
                tud_cdc_n_write_available(interface),
                min( 
                    rbuff->count, 
                    sizeof(buf) 
                )
            );
            if( count == 0 )
                break;
            for(unsigned i=0;i<count;++i){
                //we already hold the lock, so don't lock again
                ringBufferTake( NULL, rbuff, &buf[i]);
            }

            char* p = buf;
            while(count > 0 ){
                unsigned nw = tud_cdc_n_write(interface,p,count);
                if( nw == 0 ){
                    //usb was disconnected? Discard rest of data
                    keepLooping=false;
                    break;
                }
                p += nw;
                count -= nw;
            }
        }
        tud_cdc_n_write_flush(interface);
    }
    if( lock )
        usbUnlock();
}

//get as much data as we can from the interface to the incomingData ring buffer,
//up to the capacity of the buffer. If disconnected, stop.
void recvFromUSBToRingBuffer(bool lock, unsigned interface, RingBuffer* rbuff){
    if( lock )
        usbLock();
    while(tud_cdc_n_connected(interface)){
        char buf[64];
        unsigned count = min(
                tud_cdc_n_available(interface),
                min(
                    RING_BUFFER_SIZE - rbuff->count,
                    sizeof(buf)
                )
        );
        if( count == 0 )
            break;
        unsigned nr = tud_cdc_n_read(interface,buf,count);
        if( nr == 0 ){
            //error?
            break;
        }
        //this should never fail since nr <= count
        //we're holding the lock, so don't lock again
        for(unsigned i=0;i<nr;++i){
            ringBufferPut( NULL,rbuff,buf[i]);
        }
    }
    if(lock)
        usbUnlock();
}

//task that is called every millisecond to handle usb events
//This is called from async context so we don't need to take the lock.
//We pull data from USB to ring buffers in case we got a 
//receive notification from TinyUSB at a time when the ring buffers were full.
//In that case, we need to drain them whenever space becomes available.
static void periodicTask(async_context_t* ctx, async_at_time_worker_t* w){

    // static unsigned ledtick=0;
    // static bool ledstate=true;
    // ledtick++;
    // if(ledtick == 250 ){
    //     ledstate = !ledstate;
    //     ledtick=0;
    //     status_led_set_state(ledstate);
    // }
    tud_task();

    if( tud_cdc_n_connected(UPDI_INTERFACE) ){
        recvFromUSBToRingBuffer(false, UPDI_INTERFACE, &fromHostToUpdi );
        sendFromRingBufferToUSB(false, UPDI_INTERFACE, &fromUpdiToHost );
    } else {
        ringBufferClear(NULL,&fromHostToUpdi);
        ringBufferClear(NULL,&fromUpdiToHost);
    }
    
    if( tud_cdc_n_connected(SERIAL_MONITOR_INTERFACE) ){
        recvFromUSBToRingBuffer(false, SERIAL_MONITOR_INTERFACE, &fromHostToMon);
        sendAsMuchDataFromRingBufferToUartAsPossible(false);
        pullAsMuchDataFromUartToRingBufferAsPossible(false); //take the opportunity to empty the uart queue
        sendFromRingBufferToUSB(false,SERIAL_MONITOR_INTERFACE, &fromMonToHost );

    } else {
        ringBufferClear(NULL,&fromHostToMon);
        ringBufferClear(NULL,&fromMonToHost);
    }

    async_context_add_at_time_worker_in_ms(ctx,w,1);
}

//data received. This is called from within
//the tud_task callback, so we need not take the lock
void tud_cdc_rx_cb(uint8_t interface){
    switch(interface){
        case UPDI_INTERFACE:
            recvFromUSBToRingBuffer(false, interface, &fromHostToUpdi);
            break;
        case SERIAL_MONITOR_INTERFACE:
            recvFromUSBToRingBuffer(false, interface, &fromHostToMon);
            sendAsMuchDataFromRingBufferToUartAsPossible(false);
            break;
    }
}

//dispatched by tud_task in async context so we need not take the lock.
//transmit to USB complete: If we have data buffered, try to push it out
//the USB interface
void tud_cdc_tx_complete_cb(uint8_t interface){
    switch(interface){
        case UPDI_INTERFACE:
            sendFromRingBufferToUSB( false , interface, &fromUpdiToHost );
            break;
        case SERIAL_MONITOR_INTERFACE:
            sendFromRingBufferToUSB( false, interface, &fromMonToHost );
            break;
    }
}

//called by tud_task in async context when interface is ready
void tud_mount_cb(void){
}

//called by tud_task in async context when interface is not ready (unplugged)
void tud_umount_cb(void){
}

//since we can't set uart params in irq context and since
//line coding callback is called from irq context,
//we must make a note of the changes so they can be set
//by the main code if needed
static uint32_t baud ;
static uint32_t stop_bits ;
static uint32_t data_bits;
static uart_parity_t parity;
static bool uartChangePending=false;
bool getUpdatedUartParameters(uint32_t* baud_, uint32_t* stopb_, uint32_t* par_, uint32_t* data_){
    async_context_acquire_lock_blocking(&asyncContext.core);
    bool rv;
    if( uartChangePending){
        *baud_=baud;
        *stopb_=stop_bits;
        *par_=parity;
        *data_=data_bits;
        uartChangePending=false;
        rv = true;
    } else {
        rv = false;
    }
    async_context_release_lock(&asyncContext.core);
    return rv;
}
//called by tud_task when line parameters change
void tud_cdc_line_coding_cb( uint8_t interface, cdc_line_coding_t const* conf ){
    if( interface != SERIAL_MONITOR_INTERFACE )
        return;
   
    baud = conf->bit_rate;
    stop_bits = conf->stop_bits;    //0=1, 1=1.5, 2=2
    parity = conf->parity; //0=none, 1=odd, 2=even, 3=mark, 4=space
    data_bits = conf->data_bits; //5-8

    if( data_bits < 5 || data_bits > 8 )
        return;
    if( stop_bits== 1 )
        return;
    if( stop_bits == 0 )
        stop_bits = 1;
    switch(parity){
        case 0:
            parity = UART_PARITY_NONE; break;
        case 1:
            parity = UART_PARITY_ODD; break;
        case 2:
            parity = UART_PARITY_EVEN; break;
        default:
            return;
    }
    uartChangePending=true;
}


//called by tud_task in async context when line state changes
void tud_cdc_line_state_cb(uint8_t interface, bool dtr, bool rts){
    switch(interface){
        case UPDI_INTERFACE:
            outputString("PICO_UPDI_BACKEND\r\n");
            return;

        case SERIAL_MONITOR_INTERFACE:
            const char* c = "SERIAL_MONITOR\r\n";
            const char* p = c;
            while(*p){
                //if we've just gone from disconnected to connected,
                //the ring buffer should be empty so this 
                //should not fail. If it does fail, we just drop the data.
                ringBufferPut(NULL,&fromMonToHost,*p);
                p++;
            }
            return;
    } 
}

//this function processes as much uart data (send/receive) as possible and, if all data
//has been processed, re-enables UART interrupts. Returns true if all data processed;
//false if not
bool readAndWriteAsMuchUartDataAsPossibleAndReenableInterrupts(bool lock)
{
    //pull as much data as we can from the uart, stopping if ring buffer fills or
    //the uart has no more data
    pullAsMuchDataFromUartToRingBufferAsPossible(lock);
    sendAsMuchDataFromRingBufferToUartAsPossible(lock);

    //if the uart still has data for us or we still have data
    //that needs to be sent to the uart,
    //we must try again later. Leave interrupts disabled
    if( uart_is_readable(SERIAL_MONITOR_UART) || fromHostToMon.count > 0 ){
        return false;
    } else {
        //receive interrupt is cleared
        //when receive fifo is sufficiently empty
        //so that condition is satisfied.
        
        //transmit interrupt is only triggered when 
        //fifo space goes from "too little" to "sufficient".
        //But we must clear the interrupt flag so the cpu won't
        //keep transferring to the interrupt handler.
        //ref: https://stackoverflow.com/questions/76367736/uart-tx-produce-endless-interrupts-how-to-acknowlage-the-interrupt
        uart_get_hw(SERIAL_MONITOR_UART)->icr = UART_UARTICR_TXIC_BITS;

        //clear error bits. We don't do anything with error conditions.
        //OE: Overrun error
        //BE: Break error
        //PE: Parity error
        //FE: Framing error
        //RT: Receive timeout
        uart_get_hw(SERIAL_MONITOR_UART)->icr = (UART_UARTICR_OEIC_BITS | UART_UARTICR_BEIC_BITS | UART_UARTICR_PEIC_BITS | UART_UARTICR_FEIC_BITS | UART_UARTICR_RTIC_BITS);

        //re-enable interrupts 
        uart_set_irqs_enabled(SERIAL_MONITOR_UART, true, true);
        
        return true;
    }
}

void processUARTData_time( async_context_t* ctx, async_at_time_worker_t* w){
    //try to process uart data; if not possible, schedule another attempt
    //in the near future. We have the ctx lock so we need not take the lock here
    if( !readAndWriteAsMuchUartDataAsPossibleAndReenableInterrupts(false) ){
        async_context_add_at_time_worker_in_ms(ctx,w,1); 
    }
}
        
//runs in async context. This function is scheduled using pending-work when
//UART issues an interrupt. If we can't handle all the data immediately,
//we schedule a time-based task in the near future to try again.
//No need to take the lock since we're in async context
void processUARTData(async_context_t* ctx, async_when_pending_worker_t* w){
    //if buffer fills or there's a stall, schedule another attempt
    //in a short time to push more data. Otherwise, we're done
    if( !readAndWriteAsMuchUartDataAsPossibleAndReenableInterrupts(false) ){
        static async_at_time_worker_t uartWorker = {
            .do_work = processUARTData_time
        };
        async_context_add_at_time_worker_in_ms(ctx,&uartWorker,1);
    }
    async_context_remove_when_pending_worker(ctx,w);
}

void uartIRQ(){
    static async_when_pending_worker_t w = {
        .do_work = processUARTData
    };
    async_context_set_work_pending(&asyncContext.core, &w);

    //mask uart interrupts until async handler has executed
    //so we don't have to worry about uart IRQ interrupting
    //code that's accessing the ring buffers (the async lock
    //only protects against the async context's concurrency,
    //not against IRQ concurrency)
    uart_set_irqs_enabled(SERIAL_MONITOR_UART, false, false);
}

void initUSB(){


    //set up ring buffers. This must be done before the USB system
    //has been initialized
    ringBufferInit(&fromUpdiToHost);
    ringBufferInit(&fromHostToUpdi);

    ringBufferInit(&fromMonToHost);
    ringBufferInit(&fromHostToMon);
     
    //rh = "root hub"
    tusb_rhport_init_t init = {
        .role = TUSB_ROLE_DEVICE,
        .speed = TUSB_SPEED_FULL
    };

    //this is needed to prevent spurious IDE warnings
    #ifndef BOARD_TUD_RHPORT
    #define BOARD_TUD_RHPORT 0
    #endif
    
    tusb_init(BOARD_TUD_RHPORT, &init);

      //set up periodic task to run and pull data as needed
    async_context_threadsafe_background_init_with_defaults(&asyncContext);

    static async_at_time_worker_t periodicWorker = {
        .do_work = periodicTask
    };
    async_context_add_at_time_worker_in_ms(&(asyncContext.core),&periodicWorker,1);

    //set up UART forwarding
    //must set gpio function first to avoid losing data
    gpio_set_function(SERIAL_MONITOR_DATA_IN, GPIO_FUNC_UART);
    gpio_set_function(SERIAL_MONITOR_DATA_OUT, GPIO_FUNC_UART);
    
    //After GPIO is set up, initialize uart
    uart_init(SERIAL_MONITOR_UART, SERIAL_MONITOR_BIT_RATE );

    //set up interrupt handler for uart interrupts
    irq_set_exclusive_handler(SERIAL_MONITOR_UART_IRQ, uartIRQ);

    //enable interrupts in the interrupt controller, but this
    //doesn't tell the uart to fire off interrupts
    irq_set_enabled(SERIAL_MONITOR_UART_IRQ, true);

    //enable the irq in the peripheral itself: recv and send
    //Note: Send interrupt only fires when fifo goes from
    //"too full" to "sufficient space available." It does
    //not continue to fire after that.
    uart_set_irqs_enabled(SERIAL_MONITOR_UART, true,true);

}
 


void outputChar(char c){
    while(!ringBufferPut(&asyncContext, &fromUpdiToHost,c) ){
    }
}

void outputString(const char* s){
    while(*s){
        outputChar(*s++);
    }
}

bool pollUpdiChar(char* c){
    return ringBufferTake(&asyncContext,&fromHostToUpdi,c);
}


void readData(void* p, unsigned count){
    char* c = (char*) p;
    while(count>0){
        while( !ringBufferTake( &asyncContext, &fromHostToUpdi,c)){
        }
        c++;
        count--;
    }
}
  
