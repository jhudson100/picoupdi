#include "tusb.h"
#include "pico/async_context_threadsafe_background.h"

async_context_threadsafe_background_t ctx;

//worker to pump the usb port
void pumpUSB(async_context_t* ctx, async_at_time_worker_t* w){
    tud_task();
    //run every 1 msec
    async_context_add_at_time_worker_in_ms(ctx,pumpUSB,1);
}

void initUSB(){

    //rh = "root hub"
    tusb_rhport_init_t init = {
        .role = TUSB_ROLE_DEVICE,
        .speed = TUSB_SPEED_AUTO
    };
    tusb_init(BOARD_TUD_RHPORT, &init);
    ??set up task to be called periodically to examine buffers
}

void tud_mount_cb(){

}

void tud_umount_cb(){

}

void task(){
    for(unsigned interface=0;interface<=1;++interface){
        if( tud_cdc_n_connected(interface) ){
            if( tud_cdc_n_available(interface)){
                uint8_t buffer[64];
                unsigned count = tud_cdc_n_read(interface,buffer,sizeof(buffer));

                //testing: Echo to other serial if connected
                if( tud_cdc_n_connected(1-interface)){
                    tud_cdc_n_write(1-interface,buffer,count);
                    tud_cdc_n_write_flush(1-interface);
                }
            }
        }
    }
}

void tud_cdc_line_state_cb(uint8_t interface, bool dtr, bool rts){
}

    //stdio_init_all();

    //periodically pump USB for data
    //NOTE: Must use locking around calls to tinyUSB
    //(except for the background worker)

    //FIXME: Check return value
    async_context_threadsafe_background_init_with_defaults(&ctx);

    //start the polling
    async_context_add_at_time_worker_in_ms(&ctx,pumpUSB,1);
}

void usbLock(){
    async_context_acquire_lock_blocking(&ctx);
}

void usbUnlock(){
    async_context_release_lock(&ctx);
}