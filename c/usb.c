// tud_cdc_n_notify?


#include "tusb.h"
#include "pico/async_context_threadsafe_background.h"

async_context_threadsafe_background_t ctx;
  

static void periodicTask(async_context_t* ctx, async_at_time_worker_t* w){
    tud_task();
    // for(unsigned interface=0;interface<=1;++interface){

    //     //use tud_cdc_n_connected to check for DTR
    //     //use tud_cdc_n_ready to check for data endpoints ready
    //     if( tud_cdc_n_ready(interface) ){
    //         if( tud_cdc_n_available(interface)){
    //             uint8_t buffer[64];
    //             unsigned count = tud_cdc_n_read(interface,buffer,sizeof(buffer));

    //             #warning just for testing
    //             //testing: Echo to other serial if connected
    //             if( tud_cdc_n_ready(1-interface)){
    //                 unsigned av = tud_cdc_n_write_available(1-interface);
    //                 if(av<count)
    //                     count=av;
    //                 tud_cdc_n_write(1-interface,buffer,count);
    //                 tud_cdc_n_write_flush(1-interface);
    //             }
    //         }
    //     }
    // }
    async_context_add_at_time_worker_in_ms(ctx,w,1);

}

//data received
void tud_cdc_rx_cb(uint8_t interface){
    #warning just for testing

    uint8_t buffer[128];
    unsigned count = tud_cdc_n_read(interface,buffer,sizeof(buffer));

    #warning just for testing
    //testing: Echo to other serial if connected
    if( tud_cdc_n_ready(1-interface)){
        unsigned av = tud_cdc_n_write_available(1-interface);
        if(av<count)
            count=av;
        tud_cdc_n_write(1-interface,buffer,count);
        tud_cdc_n_write_flush(1-interface);
    }
}

    if( tud_cdc_n_ready(1-interface)){
        unsigned count=1;
        const char* buffer = "X";
        unsigned av = tud_cdc_n_write_available(1-interface);
        if(av<count)
            count=av;
        tud_cdc_n_write(1-interface,buffer,count);
        tud_cdc_n_write_flush(1-interface);
    }
}

//transmit complete
void tud_cdc_tx_complete_cb(uint8_t interface){

}

async_at_time_worker_t periodicWorker = {
    .do_work = periodicTask
};

void initUSB(){

    async_context_threadsafe_background_init_with_defaults(&ctx);

    //rh = "root hub"
    tusb_rhport_init_t init = {
        .role = TUSB_ROLE_DEVICE,
        .speed = TUSB_SPEED_AUTO
    };

    tusb_init(BOARD_TUD_RHPORT, &init);
    async_context_add_at_time_worker_in_ms(&(ctx.core),&periodicWorker,1);

}

//called when interface is ready
void tud_mount_cb(void){
}

//called when interface is not ready
void tud_umount_cb(void){
}



void tud_cdc_line_state_cb(uint8_t interface, bool dtr, bool rts){
}


void usbLock(){
    async_context_acquire_lock_blocking(&ctx.core);
}

void usbUnlock(){
    async_context_release_lock(&ctx.core);
}