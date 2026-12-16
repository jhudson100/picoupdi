// tud_cdc_n_notify?


#include "tusb.h"
#include "pico/stdio.h"
#include "pico/stdio/driver.h"
#include "pico/async_context_threadsafe_background.h"

#include "RingBuffer.h"

#define STDIO_INTERFACE 0
#define SERIAL_MONITOR_INTERFACE 1

//FIXME: Check: Should we have a ring buffer here, or just rely
//on TinyUSB's buffer?

RingBuffer fromHostToStdio
RingBuffer fromStdioToHost;
RingBuffer fromUartToHost;
RingBuffer fromHostToUart;



async_context_threadsafe_background_t asyncContext;

    
//write all data from buf to usb
//return false if underlying layer doesn't accept
//all the bytes
bool writeAll(uint8_t interface, const char* buf, unsigned count){
    while(count > 0 ){
        unsigned nw = tud_cdc_n_write(interface,buf,count);
        if( nw == 0 )
            return false;
        buf += nw;
        count -= nw;
    }
    return true;
}

//This function should only be called from async context.
//send as many bytes as we can from the given outgoingData ring buffer.
//when the interface signals it can't accept more data,
//stop. This function must be called while holding the async lock.
void sendFromRingBufferToUSB( unsigned interface, RingBuffer* rbuff){
    if( tud_cdc_n_connected(interface)){
        while( rbuff->count > 0 ){
            unsigned count = tud_cdc_n_write_available(interface);
            char buf[64];
            if( sizeof(buf) < count )
                count = sizeof(buf);
            if( outgoingData[interface].count < count )
                count = outgoingData[interface].count;
            if( count == 0 )
                break;
            for(unsigned i=0;i<count;++i){
                buf[i] = ringBufferTake(&outgoingData[interface]);
            }
            writeAll(interface,buf,count);
            tud_cdc_n_write_flush(interface);
        }
    }
}

//get as much data as we can from the interface to the incomingData ring buffer,
//up to the capacity of the buffer. If disconnected, stop,
//this function must be called while holding the async lock
void recvFromUSBToRingBuffer(unsigned interface, RingBuffer* rbuff){
    while(tud_cdc_n_connected(interface)){
        char buf[16];
        unsigned count = tud_cdc_n_available(interface);
        unsigned ba = RING_BUFFER_SIZE - rbuff->count;
        if( ba < count )
            count = ba;
        if( sizeof(buf) < count )
            count = sizeof(buf);
        if( count == 0 )
            break;
        unsigned nr = tud_cdc_n_read(interface,buf,count);
        if( nr == 0 ){
            //error?
            break;
        }
        for(unsigned i=0;i<nr;++i){
            ringBufferPut(rbuff,buf[i]);
        }
    }
}

static void periodicTask(async_context_t* ctx, async_at_time_worker_t* w){
    tud_task();

    if( tud_cdc_n_connected(STDIO_INTERFACE) ){
        recvFromUSBToRingBuffer(STDIO_INTERFACE, &fromHostToStdio );
        sendFromRingBufferToUSB(STDIO_INTERFACE, &fromStdioToHost );
    } else {
        ringBufferClear(&fromHostToStdio);
        ringBufferClear(&fromStdioToHost);
    }
    
    if( tud_cdc_n_connected(SERIAL_MONITOR_INTERFACE) ){
        recvFromUSBToRingBuffer(SERIAL_MONITOR_INTERFACE, &fromHostToUart);
        sendFromRingBufferToUSB(SERIAL_MONITOR_INTERFACE, &fromUartToHost );
    } else {
        ringBufferClear(&fromHostToUart);
        ringBufferClear(&fromUartToHost);
    }

   async_context_add_at_time_worker_in_ms(ctx,w,1);

//data received. This is called from within
//the tud_task callback, so we need not take the lock
void tud_cdc_rx_cb(uint8_t interface){
    switch(interface){
        case STDIO_INTERFACE:
            recvFromUSBToRingBuffer(interface, &fromHostToStdio);
            break;
        case SERIAL_MONITOR_INTERFACE:
            recvFromUSBToRingBuffer(interface, &fromHostToUart);
            ?push data out to uart if possible
            break;
    }
}

//dispatched by tud_task in async context
//transmit to USB complete: If we have data buffered, push it out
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
}


//called by stdio to write data; need to lock
//to ensure no concurrent access to usb or ring buffers
void stdio_outchars(const char* b, int len){
    while(len>0){
        usbLock();

        if(!tud_cdc_n_connected(STDIO_INTERFACE) ){
            break;
        }

        //FIXME: Make function to put multiple characters to ring buffer at once
        while(len>0 && outgoingData[STDIO_INTERFACE].count < RING_BUFFER_SIZE ){
            ringBufferPut(&outgoingData[STDIO_INTERFACE],*b);
            b++;
            len--;
        }
        usbUnlock();
        if( len > 0 ){
            //ring buffer is full.
            //wait for outgoing data to drain
            //since there's no provision for stdio_outchars to
            //return failure code to caller
            sleep_ms(1);
        }
    }
}

//called by stdio when it requests output to be flushed
//need to lock to prevent async task from accessing usb at the same time
void stdio_outflush(){
    usbLock();
    tud_cdc_n_write_flush(STDIO_INTERFACE);
    usbUnlock();
}


//called by stdio when it wants to read characters
//need to lock so async task doesn't try to access buffer at the same time
int stdio_inchars(char* b, int len){
    usbLock();
    int nr=0;
    //FIXME: Make function to extract multiple bytes from ring buffer at once
    while( len > 0 && incomingData[STDIO_INTERFACE].count > 0 ){
        *b = ringBufferTake(&incomingData[STDIO_INTERFACE] );
        b++;
        len--;
        nr++;
    }
    usbUnlock();
    return nr;
}

static async_at_time_worker_t uartWorker = {
        .do_work = readAndWriteAsMuchUartDataAsPossible;
    };
    
void readAndWriteAsMuchUartDataAsPossibleAndReenableInterrupts(async_context_t* ctx,
    async_at_time_worker* _w)
{
    
    while( uart_is_readable(SERIAL_MONITOR_UART) && fromUartToHost.count < RING_BUFFER_SIZE ){
        char c = uart_getc(SERIAL_MONITOR_UART);
        ringBufferPut( &fromUartToHost, c );
    }
        
    while( uart_is_writable(SERIAL_MONITOR_UART) && fromHostToUart.count > 0 ){
        uint8_t tmp = ringBufferTake( &fromHostToUart );
        uart_putc_raw(SERIAL_MONITOR_UART, tmp);
    }

    if( uart_is_readable(SERIAL_MONITOR_UART) || fromHostToUart.count > 0 ){
        //need to try again later. Leave interrupts disabled
        async_context_add_at_time_worker_in_ms(&(asyncContext.core),&uartWorker,1);
    } else {
        //reenable uart interrupts

        //receive interrupt is cleared
        //when receive fifo is sufficiently empty
        
        //transmit interrupt requires explicit clear
        //ref: https://stackoverflow.com/questions/76367736/uart-tx-produce-endless-interrupts-how-to-acknowlage-the-interrupt
        uart0->icr = UART_UARTICR_TXIC_BITS;

        #warning write to UARTECR to clear errors

        ??re-enable uart interrupts
    }
}

//runs in async context. This function is scheduled when
//UART issues an interrupt. 
void processUARTData(async_context_t* ctx, async_when_pending_worker* w){
    readAndWriteAsMuchUartDataAsPossibleAndReenableInterrupts(0,0);
}

void uartIRQ(){
    static async_when_pending_worker_t w = {
        .do_work = processUARTData
    };
    async_context_set_work_pending(&asyncContext, &w);

    //mask interrupts until async handler has executed
    //so we don't have to worry about uart IRQ interrupting
    //code that's accessing the ring buffers
    ??disable uart interrupts
}



void initUSB(){

    //set up ring buffers for buffering usb i/o
    for(int i=0;i<2;++i){
        ringBufferInit(&outgoingData[0]);
        ringBufferInit(&incomingData[1]);
    }


    //set up our stdio replacement
    static stdio_driver_t myStdio = {
        .out_chars = stdio_outchars,
        .out_flush = stdio_outflush,
        .in_chars = stdio_inchars,
        .crlf_enabled=false
    };

    //true=is enabled
    stdio_set_driver_enabled(&myStdio,true);
    //use only our driver
    stdio_filter_driver(&myStdio);


    //rh = "root hub"
    tusb_rhport_init_t init = {
        .role = TUSB_ROLE_DEVICE,
        .speed = TUSB_SPEED_FULL
    };
    tusb_init(BOARD_TUD_RHPORT, &init);

    //must set gpio first
    gpio_set_function(SERIAL_MONITOR_DATA_IN, GPIO_FUNC_UART);
    gpio_set_function(SERIAL_MONITOR_DATA_OUT, GPIO_FUNC_UART);
    //then init uart
    uart_init(uart_get_instance(SERIAL_MONITOR_UART), SERIAL_MONITOR_BIT_RATE );

    //set up interrupt handler
    irq_set_exclusive_handler(SERIAL_MONITOR_UART_IRQ, uartIRQ)

    //enable in the interrupt controller
    irq_set_enabled(SERIAL_MONITOR_UART_IRQ, true);

    //enable the irq in the peripheral: recv and send
    uart_set_irqs_enabled(SERIAL_MONITOR_UART_IRQ, true,true);
    
    //set up periodic task to run and service USB and uart I/O
    async_context_threadsafe_background_init_with_defaults(&asyncContext);

    static async_at_time_worker_t periodicWorker = {
        .do_work = periodicTask
    };
    async_context_add_at_time_worker_in_ms(&(ctx.core),&periodicWorker,1);

}
