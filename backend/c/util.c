#include "util.h"
#include <stdio.h>
#include "conf.h"
#include "pico/stdlib.h"
#include "pico/status_led.h"

//we use the RTC to implement sleeps
//RTC ticks at approx 1 msec rate,
void sleep(uint8_t msec)
{
    busy_wait_ms(msec);
}

void setUPDILED(BOOL state){
    status_led_set_state(state);
}
