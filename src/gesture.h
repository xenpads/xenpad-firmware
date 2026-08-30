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

#ifndef XENPAD_GESTURE_H
#define XENPAD_GESTURE_H

/* Gesture state machine. Deliberately free of the Pico SDK and TinyUSB so it
 * compiles on the host and can be tested without hardware. */

#include <stdbool.h>
#include <stdint.h>

#define DEBOUNCE_MS   20
#define DOUBLE_GAP_MS 250
#define HOLD_MS       600

typedef struct {
    bool     pressed;          /* level on the previous tick */
    uint32_t press_start;
    uint32_t release_time;
    bool     awaiting_double;  /* the double-click window is open */
    bool     second_press;     /* this press started inside the window */
    bool     hold_fired;       /* hold already reported for this press */
} gesture_state_t;

void gesture_init(gesture_state_t *g);

/* Call from the main loop. Returns GESTURE_NONE or a gesture code;
 * never more than one event per call. */
uint8_t gesture_update(gesture_state_t *g, bool pressed, uint32_t now_ms);

#endif