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

#include "gesture.h"
#include "protocol.h"

#include <string.h>

void gesture_init(gesture_state_t *g) {
    memset(g, 0, sizeof(*g));
    g->pressed = false;
}

uint8_t gesture_update(gesture_state_t *g, bool pressed, uint32_t now_ms) {
    uint8_t ev = GESTURE_NONE;
    bool was = g->pressed;

    if (!was && pressed) {
        /* Press edge. The double-click window is measured to the second
         * PRESS, not to its release: measuring to the release let the duration
         * of the click eat into the window, and a double click had to be made
         * unnaturally fast. */
        g->press_start = now_ms;
        g->hold_fired = false;
        g->second_press = g->awaiting_double &&
                          (uint32_t)(now_ms - g->release_time) < DOUBLE_GAP_MS;
    } else if (was && pressed) {
        /* Held down: hold fires the moment the threshold is crossed, without
         * waiting for release. */
        if (!g->hold_fired && (uint32_t)(now_ms - g->press_start) >= HOLD_MS) {
            g->hold_fired = true;
            g->awaiting_double = false;
            g->second_press = false;
            ev = GESTURE_HOLD;
        }
    } else if (was && !pressed) {
        /* Release edge. */
        uint32_t held = now_ms - g->press_start;

        if (held < DEBOUNCE_MS) {
            /* Bounce: as if the press never happened, window untouched. */
        } else if (g->hold_fired) {
            /* Hold already reported; the release produces nothing. */
        } else if (g->second_press) {
            g->awaiting_double = false;
            g->second_press = false;
            ev = GESTURE_DOUBLE;
        } else {
            g->awaiting_double = true;
            g->release_time = now_ms;
        }
    }

    g->pressed = pressed;

    /* The double-click window expired, so it was a single click. Only checked
     * while the button is up: otherwise a second press lasting longer than the
     * window would report a single in the middle of a hold. */
    if (ev == GESTURE_NONE && !pressed && g->awaiting_double &&
        (uint32_t)(now_ms - g->release_time) >= DOUBLE_GAP_MS) {
        g->awaiting_double = false;
        ev = GESTURE_SINGLE;
    }

    return ev;
}