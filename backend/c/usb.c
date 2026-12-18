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
    bool doCall = (fromStdioToHost.count > 0);
    usbUnlock();
    if( f && doCall ){
        f(param);
    }
}

//this should only be called from async context
void pullAsMuchDataFromUartToRingBufferAsPossible(bool lock){
    while( uart_is_readable(SERIAL_MONITOR_UART) && fromUartToHost.count < RING_BUFFER_SIZE ){
        uint8_t c;
        //we verified  the uart is readable, so this should not block
        uart_read_blocking(SERIAL_MONITOR_UART,&c, 1);
        //this should never fail since we checked for capacity
        ringBufferPutNoBlockIfFull( lock ? &asyncContext : NULL, &fromUartToHost, c );
    }
}
    
//this should only be called from async context or when holding the async lock
void sendAsMuchDataFromRingBufferToUartAsPossible(bool lock){
    //send as much data out the uart as we can, stopping if the uart can't accept more data
    //or the ring buffer is empty
    while( uart_is_writable(SERIAL_MONITOR_UART) && fromHostToUart.count > 0 ){
        char c;
        bool took = ringBufferTakeNoBlockIfEmpty( lock ? &asyncContext : NULL, &fromHostToUart, &c );
        if(took){
            uart_write_blocking(SERIAL_MONITOR_UART, &c, 1);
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
                min( rbuff->count, sizeof(buf) )
            );
            if( count == 0 )
                break;
            //this should never fail since we verified count above
            for(unsigned i=0;i<count;++i){
                ringBufferTakeNoBlockIfEmpty( lock ? &asyncContext : NULL, rbuff, &buf[i]);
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
        //this should never fail since we verified capacity above
        for(unsigned i=0;i<nr;++i){
            ringBufferPutNoBlockIfFull( lock ? &asyncContext : NULL,rbuff,buf[i]);
        }
    }
    if(lock)
        usbUnlock();
    #warning need to call data available callback? But we don't know if it calls functions that can't be called in interrupt handler
}

//task that is called every millisecond to handle usb events
//This is called from async context so we don't need to take the lock.
//We pull data from USB to ring buffers in case we got a 
//receive notification from TinyUSB at a time when the ring buffers were full.
//In that case, we need to drain them whenever space becomes available.
static void periodicTask(async_context_t* ctx, async_at_time_worker_t* w){
    tud_task();

    if( tud_cdc_n_connected(STDIO_INTERFACE) ){
        recvFromUSBToRingBuffer(false, STDIO_INTERFACE, &fromHostToStdio );
        sendFromRingBufferToUSB(false, STDIO_INTERFACE, &fromStdioToHost );
    } else {
        ringBufferClear(NULL,&fromHostToStdio);
        ringBufferClear(NULL,&fromStdioToHost);
    }
    
    if( tud_cdc_n_connected(SERIAL_MONITOR_INTERFACE) ){
        recvFromUSBToRingBuffer(false, SERIAL_MONITOR_INTERFACE, &fromHostToUart);
        sendAsMuchDataFromRingBufferToUartAsPossible(false);
        pullAsMuchDataFromUartToRingBufferAsPossible(false); //take the opportunity to empty the uart queue
        sendFromRingBufferToUSB(false,SERIAL_MONITOR_INTERFACE, &fromUartToHost );

    } else {
        ringBufferClear(NULL,&fromHostToUart);
        ringBufferClear(NULL,&fromUartToHost);
    }

    async_context_add_at_time_worker_in_ms(ctx,w,1);
}

//data received. This is called from within
//the tud_task callback, so we need not take the lock
void tud_cdc_rx_cb(uint8_t interface){
    switch(interface){
        case STDIO_INTERFACE:
            recvFromUSBToRingBuffer(false, interface, &fromHostToStdio);
            // if( fromHostToStdio.count && stdioDataAvailableCallback ){
            //     stdioDataAvailableCallback(availableParam);
            // }
            break;
        case SERIAL_MONITOR_INTERFACE:
            recvFromUSBToRingBuffer(false, interface, &fromHostToUart);
            sendAsMuchDataFromRingBufferToUartAsPossible(false);
            break;
    }
}

//dispatched by tud_task in async context so we need not take the lock.
//transmit to USB complete: If we have data buffered, try to push it out
//the USB interface
void tud_cdc_tx_complete_cb(uint8_t interface){
    switch(interface){
        case STDIO_INTERFACE:
            sendFromRingBufferToUSB( false , interface, &fromStdioToHost );
            break;
        case SERIAL_MONITOR_INTERFACE:
            sendFromRingBufferToUSB( false, interface, &fromUartToHost );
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
                //if we've just gone from disconnected to connected,
                //the ring buffer should be empty so this 
                //should not fail. If it does fail, we just drop the data.
                ringBufferPutNoBlockIfFull(NULL,&fromUartToHost,*p);
                p++;
            }
            return;
    } 
}

//called by stdio to write data
void stdio_outchars(const char* b, int len){
    usbLock();
    bool conn = tud_cdc_n_connected(STDIO_INTERFACE);
    usbUnlock();

    if(!conn ){
        //ignore the rest of the data
        return;
    }

    while(len>0){
        //FIXME: Make function to put multiple characters to ring buffer at once?
        //if usb is disconnected, ring buffer will be automatically cleared,
        //so we need not check for that case here; the 'put' will
        //eventually succeed.
        ringBufferPutBlockIfFull(&asyncContext, &fromStdioToHost,*b);
        b++;
        len--;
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
//Block if data not available
int stdio_inchars(char* b, int len){
    int nr=0;

    if(len==0)
        return 0;

    //block on first character; don't block for the rest
    char c = ringBufferTakeBlockIfEmpty(&asyncContext,&fromHostToStdio);
    *b = c;
    b++;
    nr++;
    len--;

    //take as many as we can until we reach len or buffer is exhausted
    while( len > 0 ){
        if( !ringBufferTakeNoBlockIfEmpty(&asyncContext, &fromHostToStdio, b ) )
            break;
        b++;
        nr++;
        len--;

    }
    return nr;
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
    if( uart_is_readable(SERIAL_MONITOR_UART) || fromHostToUart.count > 0 ){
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

    // set up our stdio replacement
    static stdio_driver_t myStdio = {
        .out_chars = stdio_outchars,
        .out_flush = stdio_outflush,
        .in_chars = stdio_inchars,
        //.set_chars_available_callback=stdio_set_avail_callback,
        .crlf_enabled=false
    };

    // true=is enabled
    stdio_set_driver_enabled(&myStdio,true);
    // use only our driver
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


#if 0
void mygetc(void* p){
    ringBufferTakeBlockIfEmpty(&asyncContext,&fromHostToStdio);
}

void myputc(int c, void* p){
    ringBufferPutBlockIfFull(&asyncContext, &fromStdioToHost, c);
}

void myputs(const char* s, void* p){
    while(*s){
        ringBufferPutBlockIfFull(&asyncContext, &fromStdioToHost, *s++);
    }
}

void myfgets(char* s, int size, void* p){
    while(size>1){
        char c = ringBufferTakeBlockIfEmpty(&asyncContext,&fromHostToStdio);
        *s++ = c;
        if( c == '\n' )
            break;
        size--;
    }
    *s=0;
}

int myfread(void* p, int size, int nmemb, void* x){
    char* c = (char*) p;
    int n = size*nmemb; //FIXME: Should we worry about overflow?
    while(n>0){
        *c++ = ringBufferTakeBlockIfEmpty(&asyncContext,&fromHostToStdio);
        n--;
    }
    return nmemb;
}

int myfwrite(void* p, int size, int nmemb, void* x){
    char* c = (char*) p;
    int n = size*nmemb; //FIXME: Should we worry about overflow?
    while(n>0){
        ringBufferPutBlockIfFull(&asyncContext,&fromStdioToHost,*c);
        c++;
        n--;
    }
    return nmemb;
}

int myfflush(void* p){
    //nothing to do
}
#endif
