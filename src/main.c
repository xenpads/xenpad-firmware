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

#include <string.h>

#include "bsp/board_api.h"
#include "hardware/gpio.h"
#include "pico/bootrom.h"
#include "pico/time.h"
#include "pico/unique_id.h"
#include "tusb.h"

#include "board_config.h"
#include "flash_store.h"
#include "gesture.h"
#include "led.h"
#include "protocol.h"
#include "settings.h"
#include "usb_descriptors.h"
#include "ws2812.h"

/* ------------------------------------------------------------------ */
/* state                                                               */

/* Per-gesture divert mask: bit set -> the gesture goes to the vendor channel.
 * Zero at boot, so with no app around the button behaves as a keyboard. */
static uint8_t divert_mask;

/* Gestures the host wants to hear about in addition to the shortcut being
 * sent. Toggles are impossible without it: the button sends the hotkey in
 * hardware, and the app would never learn it was pressed. */
static uint8_t notify_mask;
static gesture_state_t gest;
static led_ctx_t led;

/* Fallback keymap: CMD_SET_FALLBACK touches RAM only, flash is written on an
 * explicit CMD_COMMIT. Defaults and parsing live in settings.c. */
static settings_t settings;

/* Deferred flash write: erasing a sector runs with interrupts off for tens of
 * milliseconds, which must never happen inside a USB callback. */
static bool commit_pending;

/* RAM differs from flash. Reported in RPT_INFO so the host can tell an
 * uncommitted keymap from a stored one — the two look identical otherwise, and
 * only the stored one survives unplugging. */
static bool keymap_dirty;

/* What is actually in flash. Kept separately because settings.fallback is the
 * working copy and a host is free to rewrite it at any moment — one does, per
 * foreground application — which leaves the working copy permanently unlike
 * the stored one. Reporting the working copy made a host unable to tell what
 * it had already saved, and it saved again on every launch. */
static keymap_entry_t committed[3];

/* synthetic tap on the keyboard interface */
static bool     key_down;
static uint32_t key_release_at;

/* deferred jump to the bootloader, so the host gets its acknowledgement */
static bool     bootsel_pending;
static uint32_t bootsel_at;

static uint32_t now_ms(void) {
    return to_ms_since_boot(get_absolute_time());
}

/* ------------------------------------------------------------------ */
/* keyboard interface                                                  */

static void kb_raw(uint8_t modifiers, uint8_t keycode) {
    uint8_t report[8] = {0};
    report[0] = modifiers;
    report[2] = keycode;
    if (tud_hid_n_ready(HID_ITF_KEYBOARD)) {
        tud_hid_n_report(HID_ITF_KEYBOARD, 0, report, sizeof(report));
    }
}

static void kb_release(void) {
    kb_raw(0, 0);
    key_down = false;
}

static void kb_tap(uint8_t gesture) {
    if (gesture < GESTURE_SINGLE || gesture > GESTURE_HOLD) return;
    const keymap_entry_t *k = &settings.fallback[gesture - GESTURE_SINGLE];

    /* Release the previous key first, or the host sees a second key pressed
     * on top of one still held down. */
    if (key_down) kb_release();

    kb_raw(k->modifiers, k->keycode);
    key_down = true;
    key_release_at = now_ms() + KEY_TAP_MS;
}

/* ------------------------------------------------------------------ */
/* vendor interface                                                    */

static void vendor_send(const uint8_t *report) {
    /* If the app hangs and stops draining reports, drop the event silently:
     * blocking on the send would take the whole device down. */
    if (tud_hid_n_ready(HID_ITF_VENDOR)) {
        tud_hid_n_report(HID_ITF_VENDOR, 0, report, XENPAD_REPORT_BYTES);
    }
}

static void send_info(void) {
    uint8_t r[XENPAD_REPORT_BYTES] = {0};
    char serial[PICO_UNIQUE_BOARD_ID_SIZE_BYTES * 2 + 1];

    pico_get_unique_board_id_string(serial, sizeof(serial));

    r[INF_TYPE]       = RPT_INFO;
    r[INF_FW_MAJOR]   = XENPAD_FW_MAJOR;
    r[INF_FW_MINOR]   = XENPAD_FW_MINOR;
    r[INF_DIVERTED]   = divert_mask;
    memcpy(&r[INF_SERIAL], serial, XENPAD_SERIAL_CHARS);
    r[INF_PRODUCT_ID] = XENPAD_PRODUCT_ID;
    r[INF_HW_REV]     = XENPAD_HW_REV;
    r[INF_UNIT_NUMBER + 0]  = (uint8_t)(UNIT_NUMBER      );
    r[INF_UNIT_NUMBER + 1]  = (uint8_t)(UNIT_NUMBER  >> 8);
    r[INF_EDITION_SIZE + 0] = (uint8_t)(EDITION_SIZE     );
    r[INF_EDITION_SIZE + 1] = (uint8_t)(EDITION_SIZE >> 8);

    /* Deliberately `committed`, not `settings.fallback`: the host asks what is
     * stored, and the working copy is not it. See INF_KEYMAP in protocol.h. */
    for (int i = 0; i < 3; i++) {
        r[INF_KEYMAP + i * 2 + 0] = committed[i].modifiers;
        r[INF_KEYMAP + i * 2 + 1] = committed[i].keycode;
    }
    r[INF_KEYMAP_DIRTY] = keymap_dirty ? 1 : 0;

    vendor_send(r);
}

static void send_event(uint8_t gesture) {
    uint8_t r[XENPAD_REPORT_BYTES] = {0};
    uint32_t up = now_ms();

    r[EVT_TYPE]      = RPT_EVENT;
    r[EVT_GESTURE]   = gesture;
    r[EVT_BUTTON_ID] = 0;
    r[EVT_UPTIME + 0] = (uint8_t)(up      );
    r[EVT_UPTIME + 1] = (uint8_t)(up >>  8);
    r[EVT_UPTIME + 2] = (uint8_t)(up >> 16);
    r[EVT_UPTIME + 3] = (uint8_t)(up >> 24);

    vendor_send(r);
}

/* ------------------------------------------------------------------ */

int main(void) {
    board_init();

    gpio_init(SWITCH_PIN);
    gpio_set_dir(SWITCH_PIN, GPIO_IN);
    gpio_pull_up(SWITCH_PIN);

    gesture_init(&gest);

    /* Keymap from flash; on a bad magic, version or CRC fall back to defaults. */
    {
        uint8_t blob[SETTINGS_BLOB_BYTES];
        flash_store_read(blob, sizeof(blob));
        if (!settings_unpack(blob, &settings)) settings_defaults(&settings);
        /* Whatever we ended up with is what flash will yield next boot: either
         * it came from there, or defaults were stored on the first commit. */
        memcpy(committed, settings.fallback, sizeof(committed));
    }

    ws2812_init(LED_PIN);
    led_init(&led, now_ms());

    tusb_rhport_init_t rh_init = {
        .role  = TUSB_ROLE_DEVICE,
        .speed = TUSB_SPEED_FULL
    };
    TU_ASSERT(tud_rhport_init(0, &rh_init));
    board_init_after_tusb();

    uint64_t next_poll = 0;
    uint64_t next_led  = 0;

    while (true) {
        tud_task();

        uint64_t us = time_us_64();
        if (us >= next_poll) {
            next_poll = us + POLL_INTERVAL_US;

            uint32_t t = now_ms();
            bool pressed = !gpio_get(SWITCH_PIN);   /* pulled up */

            uint8_t ev = gesture_update(&gest, pressed, t);
            if (ev != GESTURE_NONE) {
                /* Light up before checking for a host: with no app, and even
                 * with no USB at all, the button must still blink on a press —
                 * otherwise it looks dead. */
                led_flash(&led, ev, t);
                /* A press clears the alert — the natural "seen it" gesture. */
                led_clear_state(&led, t);

                /* The event goes to exactly one interface; no accidental
                 * duplication under any circumstances. */
                if (!tud_mounted()) {
                    /* No host: events are dropped, never queued. */
                } else if (divert_mask & GESTURE_BIT(ev)) {
                    send_event(ev);
                } else {
                    kb_tap(ev);
                    /* Duplication here is deliberate and explicitly asked
                     * for by the host, not a side effect. */
                    if (notify_mask & GESTURE_BIT(ev)) send_event(ev);
                }
            }

            if (key_down && (int32_t)(t - key_release_at) >= 0) kb_release();

            if (commit_pending) {
                commit_pending = false;
                uint8_t blob[SETTINGS_BLOB_BYTES];
                settings_pack(&settings, blob);
                /* Cleared only on a verified write: flash_store_write reads the
                 * sector back. Reporting "stored" for a write that silently
                 * failed would be worse than reporting nothing. */
                if (flash_store_write(blob, sizeof(blob))) {
                    keymap_dirty = false;
                    memcpy(committed, settings.fallback, sizeof(committed));
                }
            }

            if (bootsel_pending && (int32_t)(t - bootsel_at) >= 0) {
                reset_usb_boot(0, 0);   /* never returns */
            }
        }

        /* LED at 100 Hz. Faster is pointless: the WS2812 cannot show it and
         * the PIO would be busy for nothing. */
        if (us >= next_led) {
            next_led = us + 10000;
            ws2812_put(led_compute(&led, now_ms()));
        }
    }
}

/* ------------------------------------------------------------------ */
/* TinyUSB callbacks                                                   */

void tud_mount_cb(void) {
    divert_mask = 0;
    notify_mask = 0;
    key_down = false;
    gesture_init(&gest);
}

void tud_umount_cb(void) {
    /* USB went away — fall back to pure keyboard behaviour. */
    divert_mask = 0;
    notify_mask = 0;
    key_down = false;
    gesture_init(&gest);
}

uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id,
                               hid_report_type_t report_type,
                               uint8_t *buffer, uint16_t reqlen) {
    (void)instance; (void)report_id; (void)report_type;
    (void)buffer; (void)reqlen;
    return 0;
}

void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id,
                           hid_report_type_t report_type,
                           uint8_t const *buffer, uint16_t bufsize) {
    (void)report_id;

    /* The host also sends SET_REPORT to the keyboard interface for the Caps
     * and Num lock LEDs; only the vendor one concerns us. */
    if (instance != HID_ITF_VENDOR || report_type != HID_REPORT_TYPE_OUTPUT ||
        bufsize < 2) {
        return;
    }

    switch (buffer[0]) {
        case CMD_SET_DIVERT:
            divert_mask = buffer[1] & DIVERT_ALL;
            notify_mask = (bufsize >= 3 ? buffer[2] : 0) & DIVERT_ALL;
            /* A gesture may have moved to vendor mid-tap. */
            if (key_down) kb_release();
            break;

        case CMD_GET_INFO:
        case CMD_PING:
            send_info();
            break;

        case CMD_SET_FALLBACK:
            if (bufsize >= 4 &&
                buffer[FB_GESTURE] >= GESTURE_SINGLE &&
                buffer[FB_GESTURE] <= GESTURE_HOLD) {
                keymap_entry_t *k = &settings.fallback[buffer[FB_GESTURE] - GESTURE_SINGLE];
                if (k->modifiers != buffer[FB_MODIFIERS] || k->keycode != buffer[FB_KEYCODE]) {
                    k->modifiers = buffer[FB_MODIFIERS];
                    k->keycode   = buffer[FB_KEYCODE];
                    keymap_dirty = true;
                }
            }
            break;

        case CMD_COMMIT:
            /* The main loop performs the write; we are in a USB callback. */
            commit_pending = true;
            break;

        case CMD_SET_LED:
            if (bufsize >= 4) {
                rgb_t c = {buffer[LEDC_R], buffer[LEDC_G], buffer[LEDC_B]};
                led_set_idle(&led, c, now_ms());
            }
            break;

        case CMD_SET_STATE:
            if (bufsize >= 9) {
                rgb_t c = {buffer[ST_R], buffer[ST_G], buffer[ST_B]};
                led_set_state(&led, buffer[ST_MODE], c, buffer[ST_LEVEL],
                              buffer[ST_PERIOD], buffer[ST_PRIORITY],
                              buffer[ST_TTL], now_ms());
            }
            break;

        case CMD_CLEAR_STATE:
            led_clear_state(&led, now_ms());
            break;

        case CMD_IDENTIFY:
            led_identify(&led, buffer[1], now_ms());
            break;

        case CMD_SET_QUIET:
            if (bufsize >= 3) {
                led_set_quiet(&led, buffer[Q_ON] != 0, buffer[Q_CEILING]);
            }
            break;

        case CMD_REBOOT_BOOTSEL:
            bootsel_pending = true;
            bootsel_at = now_ms() + 50;
            break;

        default:
            /* Unknown commands are ignored silently: no reply, no reset. */
            break;
    }
}