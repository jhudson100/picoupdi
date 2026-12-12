//this file (by name) is used by tinyusb to list the usb descriptors
#include "tusb.h"
#include <stdint.h>

#define USB_PID 0x1000

//experimental. TODO: Get VID
#define USB_VID 0xcafe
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

//tinyusb will clal this to get deswcriptor info
uint8_t* tud_descriptor_device_cb(){
    return (uint8_t*) &devdes;
}


#define CONFIG_TOTAL_LEN ( )

static uint8_t desc_conf[] = {
    //descriptor 0: Info about device
    //config num, count of interfaces, index of string, length, attrib, power (mA)
    TUD_CONFIG_DESCRIPTOR(
        1,      //config num
        4,      //interface count
        0,      //string index
        TUD_CONFIG_DESC_LEN + CFG_TUD_CDC * TUD_CDC_DESC_LEN,   //length
        0,      //attribs
        100     //power in mA
    ),

    //descriptor 1: CDC #0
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
    
     //descriptor 1: CDC #0
    //interface num, index for string, endpoint notification addr,
    //ep notif size, ep data addr (out), ep data addr (in), size
    TUD_CDC_DESCRIPTOR( 1,      //interface num
                        4,      //string index
                        0x83,   //endpoint address: notification
                        16,     //endpoint size: notification
                        4,      //endpoint address: data out
                        0x84,   //endpoint address: data in
                        64      //endpoint size
    )
};

uint8_t* tud_descriptor_configuration_cb(uint8_t index){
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
uint16_t* tud_descriptor_string_cb(uint8_t index, uint16_t lang){

    //must be static since we return a pointer to it
    static struct StringDescriptor desc;

    desc.type = TUSB_DESC_STRING;

    switch(index){
        case 0:
            //language ID: English
            desc.data[0] = 0x09;
            desc.data[1] = 0x04;
            desc.length = 1;
            break;
        case 1:
            //manufacturer
            copy16(&desc, "TinyUSB");
            break;
        case 2:
            //product
            copy16(&desc,"TinyUSB device");
            break;
        case 3:
            desc.length = board_usb_get_serial( desc.data, 32 );
            break;
        case 4:
            //interface
            copy16(&desc,"TinyUSB CDC");
            break;
        default:
            return NULL;
    }

    //also account for header length: Two more bytes
    desc.length += 2;
    return &desc;
}