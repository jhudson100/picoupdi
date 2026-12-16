// tud_cdc_n_notify?


#include "tusb.h"
#include "pico/async_context_threadsafe_background.h"
#include "pico/stdio.h"
#include "pico/stdio/driver.h"

#include "RingBuffer.h"

#define STDIO_INTERFACE 0
#define SERIAL_MONITOR_INTERFACE 1

//FIXME: Check: Should we have a ring buffer here, or just rely
//on TinyUSB's buffer?

//data from USB
RingBuffer incomingData[2];

//data to USB
RingBuffer outgoingData[2];


async_context_threadsafe_background_t ctx;
 
void usbLock(){
    async_context_acquire_lock_blocking(&ctx.core);
}

void usbUnlock(){
    async_context_release_lock(&ctx.core);
}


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

//send as many bytes as we can from the given outgoingData ring buffer.
//when the interface signals it can't accept more data,
//stop.
void sendFromRingBuffer(unsigned interface){
    if( tud_cdc_n_connected(interface)){
        while( outgoingData[interface].count > 0 ){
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
//up to the capacity of the buffer. If disconnected, stop
void getToRingBuffer(unsigned interface){
    while(tud_cdc_n_connected(interface)){
        char buf[64];
        unsigned count = tud_cdc_n_available(interface);
        unsigned ba = RING_BUFFER_SIZE - incomingData[interface].count;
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
            ringBufferPut(&incomingData[interface],buf[i]);
        }
    }
}

static void periodicTask(async_context_t* ctx, async_at_time_worker_t* w){
    tud_task();
    for(unsigned i=0;i<2;++i){
        if( tud_cdc_n_connected(i)){
            getToRingBuffer(i);
            sendFromRingBuffer(i);
        } else {
            ringBufferClear( &incomingData[i] );
            ringBufferClear( &outgoingData[i] );
        }
    }

    //for the serial monitor: Forward data to/from rp2040 UART
    #warning FORWARD DATA

    async_context_add_at_time_worker_in_ms(ctx,w,1);

}

//data received
void tud_cdc_rx_cb(uint8_t interface){
    getToRingBuffer(interface);
}

//dispatched by tud_task
//transmit complete: If we have data buffered, push it out
//the interface
void tud_cdc_tx_complete_cb(uint8_t interface){
    sendFromRingBuffer(interface);
}


//called when interface is ready
void tud_mount_cb(void){
}

//called when interface is not ready (unplugged)
void tud_umount_cb(void){

}

//called when line state changes
void tud_cdc_line_state_cb(uint8_t interface, bool dtr, bool rts){
}


void outchars(const char* b, int len){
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
            //Periodic task runs every msec, so we can delay here
            //and wait for capacity to become available. If 
            //usb is unplugged, buffers are continuously cleared,
            //so we'll get space that way.
            sleep_ms(1);
        }
    }
}

void outflush(){
    usbLock();
    tud_cdc_n_write_flush(STDIO_INTERFACE);
    usbUnlock();
}

int inchars(char* b, int len){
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

void initUSB(){

    //set up ring buffers for buffering usb i/o
    for(int i=0;i<2;++i){
        ringBufferInit(&outgoingData[0]);
        ringBufferInit(&incomingData[1]);
    }


    //set up our stdio replacement
    static stdio_driver_t myStdio = {
        .out_chars = outchars,
        .out_flush = outflush,
        .in_chars = inchars,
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


    //set up periodic task to run and service USB I/O
    async_context_threadsafe_background_init_with_defaults(&ctx);

    static async_at_time_worker_t periodicWorker = {
        .do_work = periodicTask
    };

    async_context_add_at_time_worker_in_ms(&(ctx.core),&periodicWorker,1);

}
