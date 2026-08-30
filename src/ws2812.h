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

#ifndef XENPAD_WS2812_H
#define XENPAD_WS2812_H

/* Pushes pixels to a WS2812 chain over PIO. All colour logic lives in led.c. */

#include "led.h"

void ws2812_init(uint32_t pin);

/* Sends the same colour to all LED_COUNT pixels.
 * Never blocks: if the FIFO is busy the frame is dropped, which at 100 Hz
 * nobody can see. */
void ws2812_put(rgb_t c);

#endif