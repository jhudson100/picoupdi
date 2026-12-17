// tud_cdc_n_notify?


#include "tusb.h"
#include "pico/stdio.h"
#include "pico/stdio/driver.h"
#include "pico/async_context_threadsafe_background.h"
#include "hardware/uart.h"
#include "hardware/gpio.h"
#include "pico/status_led.h"

#include "conf.h"
#include "RingBuffer.h"
#include "util.h"

#define STDIO_INTERFACE 0
#define SERIAL_MONITOR_INTERFACE 1


//buffers for holding data to be sent from one place to another
RingBuffer fromHostToStdio;
RingBuffer fromStdioToHost;
RingBuffer fromUartToHost;
RingBuffer fromHostToUart;


async_context_threadsafe_background_t asyncContext;

void usbLock(){
    async_context_acquire_lock_blocking(&asyncContext.core);
}

void usbUnlock(){
    async_context_release_lock(&asyncContext.core);
}


typedef void (*AvailableCallback)(void*);
AvailableCallback stdioDataAvailableCallback;
void* availableParam;
void stdio_set_avail_callback(AvailableCallback f, void* param){
    usbLock();
    stdioDataAvailableCallback = f;
    availableParam = param;
    usbUnlock();
}

//this should only be called from async context
void pullAsMuchDataFromUartToRingBufferAsPossible(){
    while( uart_is_readable(SERIAL_MONITOR_UART) && fromUartToHost.count < RING_BUFFER_SIZE ){
        uint8_t c;
        uart_read_blocking(SERIAL_MONITOR_UART,&c, 1);
        ringBufferPut( &fromUartToHost, c );
    }
}
    
//this should only be called from async context
void sendAsMuchDataFromRingBufferToUartAsPossible(){
    //send as much data out the uart as we can, stopping if the uart can't accept more data
    //or the ring buffer is empty
    while( uart_is_writable(SERIAL_MONITOR_UART) && fromHostToUart.count > 0 ){
        uint8_t tmp = ringBufferTake( &fromHostToUart );
        uart_write_blocking(SERIAL_MONITOR_UART, &tmp, 1);
    }
}

//This function should only be called from async context.
//send as many bytes as we can from the given outgoingData ring buffer.
//when the interface signals it can't accept more data,
//stop. This function must be called while holding the async lock
//or else from async context
void sendFromRingBufferToUSB( unsigned interface, RingBuffer* rbuff){
    if( tud_cdc_n_connected(interface)){
        while( rbuff->count > 0 ){
            char buf[64];

            unsigned count = min( 
                tud_cdc_n_write_available(interface),
                min( rbuff->count, sizeof(buf) )
            );
            if( count == 0 )
                return;
            for(unsigned i=0;i<count;++i){
                buf[i] = ringBufferTake(rbuff);
            }

            char* p = buf;
            while(count > 0 ){
                unsigned nw = tud_cdc_n_write(interface,p,count);
                if( nw == 0 )
                    return;
                p += nw;
                count -= nw;
            }
        }
        tud_cdc_n_write_flush(interface);
    }
}

//get as much data as we can from the interface to the incomingData ring buffer,
//up to the capacity of the buffer. If disconnected, stop.
//This function must be called while holding the async lock or
//from async context
void recvFromUSBToRingBuffer(unsigned interface, RingBuffer* rbuff){

    bool didRecv=false;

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
        didRecv=true;
        for(unsigned i=0;i<nr;++i){
            ringBufferPut(rbuff,buf[i]);
        }
    }
    if( interface == STDIO_INTERFACE && didRecv ){
        stdioDataAvailableCallback(availableParam);
    }
}

//task that is called every millisecond to handle usb events
//This is called from async context so we don't need to worry about locking
//We pull data from USB to ring buffers in case we got a 
//receive notification from TinyUSB at a time when the ring buffers were full.
//In that case, we need to drain them whenever space becomes available.
static void periodicTask(async_context_t* ctx, async_at_time_worker_t* w){
    tud_task();

    if( tud_cdc_n_connected(STDIO_INTERFACE) ){
        recvFromUSBToRingBuffer(STDIO_INTERFACE, &fromHostToStdio );
        sendFromRingBufferToUSB(STDIO_INTERFACE, &fromStdioToHost );
        // if( fromHostToStdio.count && stdioDataAvailableCallback ){
        //     stdioDataAvailableCallback(availableParam);
        // }
    } else {
        ringBufferClear(&fromHostToStdio);
        ringBufferClear(&fromStdioToHost);
    }
    
    if( tud_cdc_n_connected(SERIAL_MONITOR_INTERFACE) ){
        recvFromUSBToRingBuffer(SERIAL_MONITOR_INTERFACE, &fromHostToUart);
        sendAsMuchDataFromRingBufferToUartAsPossible();

        pullAsMuchDataFromUartToRingBufferAsPossible(); //take the opportunity to empty the uart queue
        sendFromRingBufferToUSB(SERIAL_MONITOR_INTERFACE, &fromUartToHost );

    } else {
        ringBufferClear(&fromHostToUart);
        ringBufferClear(&fromUartToHost);
    }

    async_context_add_at_time_worker_in_ms(ctx,w,1);
}

//data received. This is called from within
//the tud_task callback, so we need not take the lock
void tud_cdc_rx_cb(uint8_t interface){
    switch(interface){
        case STDIO_INTERFACE:
            recvFromUSBToRingBuffer(interface, &fromHostToStdio);
            // if( fromHostToStdio.count && stdioDataAvailableCallback ){
            //     stdioDataAvailableCallback(availableParam);
            // }
            break;
        case SERIAL_MONITOR_INTERFACE:
            recvFromUSBToRingBuffer(interface, &fromHostToUart);
            sendAsMuchDataFromRingBufferToUartAsPossible();
            break;
    }
}

//dispatched by tud_task in async context
//transmit to USB complete: If we have data buffered, try to push it out
//the USB interface
void tud_cdc_tx_complete_cb(uint8_t interface){
    switch(interface){
        case STDIO_INTERFACE:
            sendFromRingBufferToUSB( interface, &fromStdioToHost );
            break;
        case SERIAL_MONITOR_INTERFACE:
            sendFromRingBufferToUSB( interface, &fromUartToHost );
            break;
    }
}

//called by tud_task in async context when interface is ready
void tud_mount_cb(void){
}

//called by tud_task in async context when interface is not ready (unplugged)
void tud_umount_cb(void){
}

//called by tud_task in async context when line state changes
void tud_cdc_line_state_cb(uint8_t interface, bool dtr, bool rts){
    switch(interface){
        case STDIO_INTERFACE:
            printf("PICO_UPDI_BACKEND\r\n");
            return;
        case SERIAL_MONITOR_INTERFACE:
            const char* c = "SERIAL_MONITOR\r\n";
            const char* p = c;
            while(*p){
                ringBufferPut(&fromUartToHost,*p);
                p++;
            }
            return;
    } 
}


//called by stdio to write data; need to lock
//to ensure no concurrent access to usb or ring buffers
void stdio_outchars(const char* b, int len){
    while(len>0){
        usbLock();

        if(!tud_cdc_n_connected(STDIO_INTERFACE) ){
            usbUnlock();
            break;
        }

        //FIXME: Make function to put multiple characters to ring buffer at once
        while(len>0 && fromStdioToHost.count < RING_BUFFER_SIZE ){
            ringBufferPut(&fromStdioToHost,*b);
            b++;
            len--;
        }

        //don't hold the lock when sleeping
        usbUnlock();

        if( len > 0 ){
            //ring buffer is full.
            //wait for outgoing data to drain
            //since there's no provision for stdio_outchars to
            //return "num bytes written" to caller
            //FIXME: Use semaphore here?
            sleep_ms(1);
        }
    }
}

//called by stdio when it requests output to be flushed.
//need to lock to prevent async task from accessing usb at the same time
void stdio_outflush(){
    usbLock();
    if( tud_cdc_n_connected(STDIO_INTERFACE ))
        tud_cdc_n_write_flush(STDIO_INTERFACE);
    usbUnlock();
}


//called by stdio when it wants to read characters
//need to lock so async task doesn't try to access buffer at the same time
int stdio_inchars(char* b, int len){
    usbLock();
    int nr=0;
    //FIXME: Make function to extract multiple bytes from ring buffer at once
    while( len > 0 && fromHostToStdio.count > 0 ){
        *b = ringBufferTake( &fromHostToStdio );
        b++;
        len--;
        nr++;
    }
    usbUnlock();
    return nr;
}
    
//this function processes as much uart data (send/receive) as possible and, if all data
//has been processed, re-enables UART interrupts. Returns true if all data processed;
//false if not
bool readAndWriteAsMuchUartDataAsPossibleAndReenableInterrupts()
{
    //pull as much data as we can from the uart, stopping if ring buffer fills or
    //the uart has no more data
    pullAsMuchDataFromUartToRingBufferAsPossible();
    sendAsMuchDataFromRingBufferToUartAsPossible();

    //if the uart still has data for us or the outgoing ring buffer is not empty,
    //we must try again later. Leave interrupts disabled
    if( uart_is_readable(SERIAL_MONITOR_UART) || fromHostToUart.count > 0 ){
        return false;
    } else {
        //receive interrupt is cleared
        //when receive fifo is sufficiently empty
        //so that should be the case here
        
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
    //in the near future
    if( !readAndWriteAsMuchUartDataAsPossibleAndReenableInterrupts() ){
        async_context_add_at_time_worker_in_ms(ctx,w,1); 
    }
}
        
//runs in async context. This function is scheduled using pending-work when
//UART issues an interrupt.
void processUARTData(async_context_t* ctx, async_when_pending_worker_t* w){
    //if buffer fills or there's a stall, schedule another attempt
    //in a short time to push more data. Otherwise, we're done
    if( !readAndWriteAsMuchUartDataAsPossibleAndReenableInterrupts() ){
        static async_at_time_worker_t uartWorker = {
            .do_work = processUARTData_time
        };
        async_context_add_at_time_worker_in_ms(ctx,&uartWorker,1);
    }
}

void uartIRQ(){
    static async_when_pending_worker_t w = {
        .do_work = processUARTData
    };
    async_context_set_work_pending(&asyncContext.core, &w);

    //mask uart interrupts until async handler has executed
    //so we don't have to worry about uart IRQ interrupting
    //code that's accessing the ring buffers
    uart_set_irqs_enabled(SERIAL_MONITOR_UART, false, false);
}



void initUSB(){

    //set up ring buffers
    ringBufferInit(&fromStdioToHost);
    ringBufferInit(&fromHostToStdio);
    ringBufferInit(&fromUartToHost);
    ringBufferInit(&fromHostToUart);
     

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


    //set up our stdio replacement
    static stdio_driver_t myStdio = {
        .out_chars = stdio_outchars,
        .out_flush = stdio_outflush,
        .in_chars = stdio_inchars,
        .set_chars_available_callback=stdio_set_avail_callback,
        .crlf_enabled=false
    };

    //true=is enabled
    stdio_set_driver_enabled(&myStdio,true);
    //use only our driver
    stdio_filter_driver(&myStdio);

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


void setSerialBaudRate(unsigned rate){
    uart_set_irqs_enabled(SERIAL_MONITOR_UART, false,false);
    uart_tx_wait_blocking(SERIAL_MONITOR_UART);
    uart_set_baudrate(SERIAL_MONITOR_UART, rate);
    uart_set_irqs_enabled(SERIAL_MONITOR_UART, true,true);
}