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

#include "led.h"
#include "protocol.h"

#include <string.h>

/* One sine period, 64 points, 0..255. A sine on purpose: breathe driven by a
 * sawtooth looks cheap. */
static const uint8_t sine64[64] = {
    128, 140, 152, 165, 176, 188, 198, 208, 218, 226, 234, 240, 245, 250, 253, 254,
    255, 254, 253, 250, 245, 240, 234, 226, 218, 208, 198, 188, 176, 165, 152, 140,
    128, 115, 103,  90,  79,  67,  57,  47,  37,  29,  21,  15,  10,   5,   2,   1,
      0,   1,   2,   5,  10,  15,  21,  29,  37,  47,  57,  67,  79,  90, 103, 115
};

/* ------------------------------------------------------------------ */
/* colour arithmetic                                                   */

static uint8_t mul8(uint8_t a, uint8_t b) {
    return (uint8_t)(((uint16_t)a * b + 127) / 255);
}

static rgb_t scale_rgb(rgb_t c, uint8_t f) {
    rgb_t o = { mul8(c.r, f), mul8(c.g, f), mul8(c.b, f) };
    return o;
}

static uint8_t lerp8(uint8_t a, uint8_t b, uint32_t num, uint32_t den) {
    int32_t d = (int32_t)b - (int32_t)a;
    return (uint8_t)((int32_t)a + (d * (int32_t)num) / (int32_t)den);
}

static rgb_t lerp_rgb(rgb_t a, rgb_t b, uint32_t num, uint32_t den) {
    rgb_t o = { lerp8(a.r, b.r, num, den),
                lerp8(a.g, b.g, num, den),
                lerp8(a.b, b.b, num, den) };
    return o;
}

/* The ceiling scales every channel equally, so the hue never drifts. */
static rgb_t apply_ceiling(rgb_t c, uint8_t ceiling) {
    return scale_rgb(c, ceiling);
}

/* ------------------------------------------------------------------ */
/* transitions                                                         */

static void begin_transition(led_ctx_t *L, uint32_t now) {
    L->from = L->last_raw;
    L->transition_start = now;
}

/* ------------------------------------------------------------------ */

void led_init(led_ctx_t *L, uint32_t now) {
    memset(L, 0, sizeof(*L));
    L->idle = LED_IDLE_DEFAULT;
    L->quiet_ceiling = 255;
    L->transition_start = now;
}

void led_set_idle(led_ctx_t *L, rgb_t c, uint32_t now) {
    L->idle = c;
    if (!L->state_active) begin_transition(L, now);
}

bool led_set_state(led_ctx_t *L, uint8_t mode, rgb_t c, uint8_t level,
                   uint8_t period, uint8_t priority, uint8_t ttl_s, uint32_t now) {
    /* Critical displaces normal, normal displaces low; on equal priority the
     * most recent one wins. */
    if (L->state_active && priority < L->priority) return false;

    L->state_active  = true;
    L->mode          = mode;
    L->state_color   = c;
    L->level         = level;
    L->period        = period;
    L->priority      = priority;
    L->state_started = now;
    L->state_expires = ttl_s ? now + (uint32_t)ttl_s * 1000 : 0;

    begin_transition(L, now);
    return true;
}

void led_clear_state(led_ctx_t *L, uint32_t now) {
    if (!L->state_active) return;
    L->state_active = false;
    L->state_expires = 0;
    begin_transition(L, now);
}

void led_identify(led_ctx_t *L, uint8_t duration_100ms, uint32_t now) {
    uint32_t d = duration_100ms ? duration_100ms : 20;   /* 2 s by default */
    L->identify_until = now + d * 100;
}

void led_set_quiet(led_ctx_t *L, bool on, uint8_t ceiling) {
    L->quiet = on;
    L->quiet_ceiling = ceiling;
}

void led_flash(led_ctx_t *L, uint8_t gesture, uint32_t now) {
    rgb_t c;
    switch (gesture) {
        case GESTURE_SINGLE: c = (rgb_t){  0, 255,   0}; break;
        case GESTURE_DOUBLE: c = (rgb_t){  0, 128, 255}; break;
        case GESTURE_HOLD:   c = (rgb_t){255, 128,   0}; break;
        default: return;
    }
    L->flash_color  = c;
    L->flash_until  = now + LED_FLASH_MS;
    L->flash_active = true;
}

/* ------------------------------------------------------------------ */

static uint8_t anim_factor(const led_ctx_t *L, uint32_t now) {
    uint32_t period = L->period ? (uint32_t)L->period * 50 : LED_DEFAULT_PERIOD_MS;
    uint32_t phase  = (now - L->state_started) % period;

    switch (L->mode) {
        case LED_MODE_SOLID:
            return 255;
        case LED_MODE_BREATHE: {
            uint32_t i = (phase * 64) / period;
            /* Never reaches zero — a floor of 40, or breathing reads as blinking. */
            return (uint8_t)(40 + ((uint32_t)sine64[i & 63] * (255 - 40)) / 255);
        }
        case LED_MODE_BLINK:
            return phase * 2 < period ? 255 : 0;
        case LED_MODE_STROBE:
            return phase * 10 < period ? 255 : 0;
        default:
            return 0;   /* LED_MODE_OFF */
    }
}

rgb_t led_compute(led_ctx_t *L, uint32_t now) {
    /* TTL guards against "the app died and the button blinks forever". */
    if (L->state_active && L->state_expires &&
        (int32_t)(now - L->state_expires) >= 0) {
        led_clear_state(L, now);
    }

    /* Layer 1 — IDENTIFY drowns out everything; quiet hours do not apply. */
    if (L->identify_until) {
        if ((int32_t)(now - L->identify_until) < 0) {
            uint32_t ph = now % LED_IDENTIFY_PERIOD_MS;
            uint8_t on = (ph * 2 < LED_IDENTIFY_PERIOD_MS) ? 255 : 0;
            rgb_t w = {on, on, on};
            L->last_raw = w;
            L->last = apply_ceiling(w, LED_MAX_BRIGHTNESS);
            return L->last;
        }
        L->identify_until = 0;
        begin_transition(L, now);
    }

    /* layers 3 and 4 */
    rgb_t target;
    if (L->state_active) {
        target = scale_rgb(scale_rgb(L->state_color, L->level), anim_factor(L, now));
    } else {
        target = L->idle;
    }

    /* Interpolated transition: snapping between colours looks cheap. */
    uint32_t dt = now - L->transition_start;
    if (dt < LED_TRANSITION_MS) {
        target = lerp_rgb(L->from, target, dt, LED_TRANSITION_MS);
    }

    L->last_raw = target;

    uint8_t ceiling = LED_MAX_BRIGHTNESS;
    if (L->quiet && L->quiet_ceiling < ceiling) ceiling = L->quiet_ceiling;
    rgb_t out = apply_ceiling(target, ceiling);

    /* Layer 2 — the flash goes over layer 3 rather than replacing it: the
     * acknowledgement of a press must be visible on any background, including
     * a blinking alert. */
    if (L->flash_active) {
        if ((int32_t)(now - L->flash_until) < 0) {
            out = apply_ceiling(L->flash_color, LED_MAX_BRIGHTNESS);
        } else {
            L->flash_active = false;
        }
    }

    L->last = out;
    return out;
}