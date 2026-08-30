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

#ifndef XENPAD_BOARD_CONFIG_H
#define XENPAD_BOARD_CONFIG_H

/* Board bindings, kept apart so that supporting a custom board or another
 * model of the line never means touching main.c. */

/* Waveshare RP2040-Zero and compatible clones */

#define SWITCH_PIN      26   /* switch between GP26 and GND, internal pull-up */
#define LED_PIN         16   /* WS2812, already on the board */
#define LED_COUNT        1   /* not a literal 1 in the code: room for a strip */

#define XENPAD_PRODUCT_ID PID_XENPAD_ONE
#define XENPAD_HW_REV     0x01

/* Units are told apart by the USB serial derived from the flash chip's unique
 * id: unique by construction, free at manufacturing time, and visible to the
 * host before the vendor channel is even opened. A separate numbering scheme
 * would solve nothing and create work, so these stay zero and one firmware
 * image serves every board.
 *
 * The RPT_INFO fields remain reserved: adding them later would mean reflashing
 * devices already sold, while filling them in can happen any time numbered
 * editions appear. */
#define UNIT_NUMBER  0
#define EDITION_SIZE 0

/* Switch polling. A 1 ms step is plenty. */
#define POLL_INTERVAL_US 1000

/* Synthetic tap on the keyboard interface: how long the key is held before
 * the release report goes out. */
#define KEY_TAP_MS 20

#endif