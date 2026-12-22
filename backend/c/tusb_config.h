// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.

#pragma once

//this file (by name) is used by the SDK to configure tinyusb


#define BOARD_TUD_RHPORT        0
// #define CFG_TUSB_OS             OPT_OS_NONE
// #define CFG_TUSB_DEBUG          0
#define CFG_TUD_ENABLED         1
#define CFG_TUD_MAX_SPEED       TUSB_SPEED_FULL
//not using DMA so we can define these as empty
#define CFG_TUSB_MEM_SECTION
#define CFG_TUSB_MEM_ALIGN

//can send max of 64 bytes per message
#define CFG_TUD_ENDPOINT0_SIZE 64

//implement two CDC (serial) ports
#define CFG_TUD_CDC 2

//1=use notification endpoint: tud_cdc_n_notify
#define CFG_TUD_CDC_NOTIFY  0

//do not retain fifo data across disconnect/reconnect
#define CFG_TUD_CDC_RX_PERSISTENT 0
#define CFG_TUD_CDC_TX_PERSISTENT 0

//do not use zero-length packet for multi-packet receive
#define CFG_TUD_CDC_RX_NEED_ZLP 0

//fifo for data transfer (software side)
#define CFG_TUD_CDC_RX_BUFSIZE 1024
#define CFG_TUD_CDC_TX_BUFSIZE 1024

//buffers for cdc (endpoint transfer buffer)
#define CFG_TUD_CDC_RX_EPSIZE 512
#define CFG_TUD_CDC_TX_EPSIZE 512


// #define CFG_TUSB_MCU ????



