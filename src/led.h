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

#ifndef XENPAD_LED_H
#define XENPAD_LED_H

/* The indication mixer. Like gesture.c, deliberately free of the Pico SDK so it
 * compiles on the host and is covered by tests. Output lives in ws2812.c. */

#include <stdbool.h>
#include <stdint.h>

typedef struct { uint8_t r, g, b; } rgb_t;

/* CMD_SET_STATE modes */
enum {
    LED_MODE_OFF     = 0,
    LED_MODE_SOLID   = 1,
    LED_MODE_BREATHE = 2,
    LED_MODE_BLINK   = 3,
    LED_MODE_STROBE  = 4
};

/* priorities within the state layer */
enum {
    LED_PRIO_LOW      = 0,
    LED_PRIO_NORMAL   = 1,
    LED_PRIO_CRITICAL = 2
};

/* Brightness ceiling: a button on a desk must not glare. 76/255 ≈ 30 %. */
#define LED_MAX_BRIGHTNESS 76

#define LED_TRANSITION_MS      300   /* interpolation between states */
#define LED_FLASH_MS           120   /* gesture flash */
#define LED_IDENTIFY_PERIOD_MS 160   /* blink period while identifying */
#define LED_DEFAULT_PERIOD_MS 1000   /* used when the host sends period = 0 */

/* Default resting colour: blue at the very bottom of the scale. After the
 * ceiling it comes out as 2 of 255 — the background only has to say "the button
 * is alive"; drawing attention is the alert's job. WS2812 cannot go below 1.
 * Tune it live with ./xencmd 13 00 00 <B>, where B=4 gives 1, 7 -> 2, 11 -> 3. */
#define LED_IDLE_DEFAULT ((rgb_t){0, 0, 7})

typedef struct {
    rgb_t idle;                /* layer 4 */

    /* layer 3 — state set by the host */
    bool     state_active;
    uint8_t  mode, level, period, priority;
    rgb_t    state_color;
    uint32_t state_started;
    uint32_t state_expires;    /* 0 = never expires */

    /* layer 2 — gesture flash */
    bool     flash_active;
    rgb_t    flash_color;
    uint32_t flash_until;

    /* layer 1 — IDENTIFY */
    uint32_t identify_until;

    /* quiet hours: lowers the ceiling for every layer except IDENTIFY */
    bool     quiet;
    uint8_t  quiet_ceiling;

    /* Interpolation. from and last_raw are pre-ceiling values: mixing a capped
     * value with an uncapped one would make the colour sag mid-transition. */
    rgb_t    from;
    uint32_t transition_start;
    rgb_t    last_raw;         /* last tick's target, before the ceiling */
    rgb_t    last;             /* last colour actually emitted */
} led_ctx_t;

void led_init(led_ctx_t *L, uint32_t now);

void led_set_idle(led_ctx_t *L, rgb_t c, uint32_t now);

/* Returns false when the state is rejected as lower priority. */
bool led_set_state(led_ctx_t *L, uint8_t mode, rgb_t c, uint8_t level,
                   uint8_t period, uint8_t priority, uint8_t ttl_s, uint32_t now);

void led_clear_state(led_ctx_t *L, uint32_t now);
void led_identify(led_ctx_t *L, uint8_t duration_100ms, uint32_t now);
void led_set_quiet(led_ctx_t *L, bool on, uint8_t ceiling);
void led_flash(led_ctx_t *L, uint8_t gesture, uint32_t now);

/* Call from the main loop; returns the colour to push to the LED. */
rgb_t led_compute(led_ctx_t *L, uint32_t now);

#endif