

//The backend to handle low-level communication

// #include <stdio.h>
// #include <stdlib.h>
// #include <ctype.h>
// #include <setjmp.h>
// #include <string.h>

#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "pico/status_led.h"
#include "hardware/pwm.h"

#include "report.h"
#include "scratchspace.h"
#include "conf.h"
#include "updi.h"
#include "pio.h"
#include "usb.h"
#include "tusb_config.h"
#include "commands.h"


int main(){

    //set system clock to 100MHz
    //false=don't halt if we can't get there exactly
    set_sys_clock_khz(SYSTEM_CLOCK_MHZ*1000,false);

    initSerialDebugConsole();
    
    status_led_init();

    status_led_set_state(1);
    delay_ms(250);  //bootup LED time
    status_led_set_state(0);


    fputs("PICO UPDI DEBUG CONSOLE\n",stdout);
    DEBUG("DEBUG MODE ACTIVE");

    initUSB();

    commandLoop();
    
    return 0;   //bogus
}
