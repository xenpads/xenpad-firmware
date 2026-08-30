/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026 ESSOTEC
 *
 * This file is part of the XENPAD firmware. It is free software: you may
 * redistribute and modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation, either version 3 of
 * the License, or (at your option) any later version. See LICENSE.
 *
 * A commercial licence, free of the obligation to publish your changes, is
 * available from ESSOTEC — see README.
 */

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