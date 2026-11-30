#pragma once
#include "xfer.h"

/* Byte link to the PC over the ESP32-S3 native USB (USB-Serial-JTAG, shows
 * up as a COM port). The console is moved to UART0 in sdkconfig.defaults so
 * no log text mixes with the transfer frames. */
void usb_link_init(void);
extern const xfer_io_t usb_link_io;
