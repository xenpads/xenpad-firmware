#ifndef XENPAD_USB_DESCRIPTORS_H
#define XENPAD_USB_DESCRIPTORS_H

#include <stdint.h>

#include "protocol.h"   /* XENPAD_REPORT_BYTES and the protocol codes */

enum {
    HID_ITF_KEYBOARD,
    HID_ITF_VENDOR,
    HID_ITF_COUNT
};

#endif