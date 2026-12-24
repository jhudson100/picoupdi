// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.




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
    
    status_led_init();

    //set system clock to 100MHz
    //false=don't halt if we can't get there exactly
    set_sys_clock_khz(SYSTEM_CLOCK_MHZ*1000,false);

    stdio_init_all();
    initSerialDebugConsole();
    
    initUSB();
    if(!pioInit()){
        dbgprintf("pioInit failed\n");
    }
    commandLoop();
    
    return 0;   //bogus
}
