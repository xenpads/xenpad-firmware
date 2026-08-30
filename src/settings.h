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

#ifndef XENPAD_SETTINGS_H
#define XENPAD_SETTINGS_H

/* The fallback keymap stored in flash. Like gesture.c and led.c, free of the
 * Pico SDK: layout and CRC are covered by host tests. Talking to the flash
 * itself lives in flash_store.c. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SETTINGS_MAGIC       0x31504E58u   /* "XNP1" little endian */
#define SETTINGS_VERSION     1
#define SETTINGS_BLOB_BYTES  16

typedef struct {
    uint8_t modifiers;
    uint8_t keycode;
} keymap_entry_t;

typedef struct {
    keymap_entry_t fallback[3];   /* single, double, hold */
} settings_t;

/* Default layout: F13/F16/F17.
 * F14 and F15 are avoided — macOS reserves them for screen brightness. */
void settings_defaults(settings_t *s);

/* Serialises into SETTINGS_BLOB_BYTES; the CRC is computed here. */
void settings_pack(const settings_t *s, uint8_t *blob);

/* Returns false when the magic, version or CRC does not match. In that case s
 * is left untouched and the caller must fall back to settings_defaults(). */
bool settings_unpack(const uint8_t *blob, settings_t *s);

uint16_t settings_crc16(const uint8_t *data, size_t n);

#endif