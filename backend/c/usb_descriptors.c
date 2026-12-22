// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.


#include "tusb.h"
#include <stdint.h>
#include "pico/unique_id.h"

//ref: https://github.com/raspberrypi/usb-pid
//RP VID=0x2e8a, PID=9 for SDK CDC UART
#define USB_VID 0x2e8a
#define USB_PID 0x0009

#define USB_VERSION 0x0200
#define DEV_VERSION 0x0100

static tusb_desc_device_t devdes = {
    .bLength=sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = USB_VERSION,
    .bDeviceClass=TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = USB_VID,
    .idProduct = USB_PID,
    .bcdDevice = DEV_VERSION,
    .iManufacturer = 1,
    .iProduct = 2,
    .iSerialNumber = 3,
    .bNumConfigurations = 1
};

//tinyusb will call this to get deswcriptor info
const uint8_t* tud_descriptor_device_cb(){
    return (uint8_t*) &devdes;
}

static uint8_t desc_conf[] = {


    //descriptor 0: Info about device configuration
    TUD_CONFIG_DESCRIPTOR(
        1,      //config num
        4,      //interface count: 2 in, 2 out
        0,      //string index
        TUD_CONFIG_DESC_LEN + 2 * TUD_CDC_DESC_LEN,   //length: config descriptor + 2 cdc's
        0,      //attribs
        100     //power in mA
    ),

    //descriptor 1: CDC 1
    //interface num, index for string, endpoint notification addr,
    //ep notif size, ep data addr (out), ep data addr (in), size
    TUD_CDC_DESCRIPTOR( 0,      //interface num
                        4,      //string index
                        0x81,   //endpoint address: notification
                        16,     //endpoint size: notification
                        2,      //endpoint address: data out
                        0x82,   //endpoint address: data in
                        64      //endpoint size
    ),
    
     //descriptor 2: CDC 2
    //interface num, index for string, endpoint notification addr,
    //ep notif size, ep data addr (out), ep data addr (in), size
    TUD_CDC_DESCRIPTOR( 2,      //interface num
                        4,      //string index
                        0x83,   //endpoint address: notification
                        16,     //endpoint size: notification
                        4,      //endpoint address: data out
                        0x84,   //endpoint address: data in
                        64      //endpoint size
    )
};

const uint8_t* tud_descriptor_configuration_cb(uint8_t index){
    return desc_conf;
}
 
struct StringDescriptor{
    uint8_t length;
    uint8_t type;
    uint8_t data[64];
};

void copy16(struct StringDescriptor* desc, const char* sdata){
    unsigned i=0;
    uint8_t* src = (uint8_t*) sdata;
    while(i<64 && *src){
        //little endian
        desc->data[i++] = *src++;
        desc->data[i++] = 0;
    }
    desc->length = i;
    while(i<64){
        desc->data[i++] = 0;
    }
}

const uint16_t* tud_descriptor_string_cb(uint8_t index, uint16_t lang){

    //must be static since we return a pointer to it
    static struct StringDescriptor desc;

    desc.type = TUSB_DESC_STRING;
    desc.length = 0;

    switch(index){
        case 0:
            //language ID: English
            desc.data[0] = 0x09;
            desc.data[1] = 0x04;
            desc.length = 2;
            break;
        case 1:
            //manufacturer
            copy16(&desc, "UPDI2040");
            break;
        case 2:
            //product
            copy16(&desc,"UPDI2040v1");
            break;
        case 3:
        {
            char serial[32];
            pico_get_unique_board_id_string(serial+6,sizeof(serial)-6);
            serial[0] = 'U';
            serial[1] = 'P';
            serial[2] = 'D';
            serial[3] = 'I';
            serial[4] = '0';
            serial[5] = '_';
            copy16(&desc,serial);
            break;
        }
        case 4:
            //interface
            copy16(&desc,"TinyUSB CDC");
            break;
        default:
            return NULL;
    }

    //also account for header length: Two more bytes
    desc.length += 2;
    return (uint16_t*) &desc;
}