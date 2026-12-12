#pragma once

//this file (by name) is used by the SDK to configure tinyusb


// #define BOARD_TUD_RHPORT        0

#define CFG_TUSB_OS             OPT_OS_NONE
#define CFG_TUSB_DEBUG          0
#define CFG_TUD_ENABLED         1
#define CFG_TUD_MAX_SPEED       BOARD_TUD_MAX_SPEED
//not using DMA so we can define these as empty
#define CFG_TUSB_MEM_SECTION
#define CFG_TUSB_MEM_ALIGN

//can send max of 64 bytes per message
#define CFG_TUD_ENDPOINT0_SIZE 64

//implement two CDC (serial) ports
#define CFG_TUD_CDC 2

//use notification endpoint
#define CFG_TUD_CDC_NOTIFY  1

//fifo for cdc
#define CFG_TUD_CDC_RX_BUFSIZE 64
#define CFG_TUD_CDC_TX_BUFSIZE 64

//buffers for cdc
#define CFG_TUD_CDC_RX_EPSIZE 64
#define CFG_TUD_CDC_TX_EPSIZE 64


// #define CFG_TUSB_MCU ????



