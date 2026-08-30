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

#include "settings.h"

#include <string.h>

/* HID usage ids as plain numbers rather than TinyUSB constants: this module
 * has to build on the host without the SDK. F13=0x68 … F17=0x6C. */
#define KEY_F13 0x68
#define KEY_F16 0x6B
#define KEY_F17 0x6C

/* Blob layout:
 *   [0..3]   magic
 *   [4]      version
 *   [5]      reserved, 0
 *   [6..11]  three {modifiers, keycode} pairs
 *   [12..13] reserved, 0
 *   [14..15] crc16 over bytes [0..13]
 */
#define OFF_MAGIC   0
#define OFF_VERSION 4
#define OFF_MAP     6
#define OFF_CRC     14

void settings_defaults(settings_t *s) {
    memset(s, 0, sizeof(*s));
    s->fallback[0].keycode = KEY_F13;   /* single */
    s->fallback[1].keycode = KEY_F16;   /* double */
    s->fallback[2].keycode = KEY_F17;   /* hold   */
}

uint16_t settings_crc16(const uint8_t *data, size_t n) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < n; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (int b = 0; b < 8; b++) {
            crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021)
                                 : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

void settings_pack(const settings_t *s, uint8_t *blob) {
    memset(blob, 0, SETTINGS_BLOB_BYTES);

    blob[OFF_MAGIC + 0] = (uint8_t)(SETTINGS_MAGIC      );
    blob[OFF_MAGIC + 1] = (uint8_t)(SETTINGS_MAGIC >>  8);
    blob[OFF_MAGIC + 2] = (uint8_t)(SETTINGS_MAGIC >> 16);
    blob[OFF_MAGIC + 3] = (uint8_t)(SETTINGS_MAGIC >> 24);
    blob[OFF_VERSION]   = SETTINGS_VERSION;

    for (int i = 0; i < 3; i++) {
        blob[OFF_MAP + i * 2 + 0] = s->fallback[i].modifiers;
        blob[OFF_MAP + i * 2 + 1] = s->fallback[i].keycode;
    }

    uint16_t crc = settings_crc16(blob, OFF_CRC);
    blob[OFF_CRC + 0] = (uint8_t)(crc     );
    blob[OFF_CRC + 1] = (uint8_t)(crc >> 8);
}

bool settings_unpack(const uint8_t *blob, settings_t *s) {
    uint32_t magic = (uint32_t)blob[OFF_MAGIC + 0]
                   | ((uint32_t)blob[OFF_MAGIC + 1] <<  8)
                   | ((uint32_t)blob[OFF_MAGIC + 2] << 16)
                   | ((uint32_t)blob[OFF_MAGIC + 3] << 24);
    if (magic != SETTINGS_MAGIC) return false;
    if (blob[OFF_VERSION] != SETTINGS_VERSION) return false;

    uint16_t want = (uint16_t)blob[OFF_CRC] | ((uint16_t)blob[OFF_CRC + 1] << 8);
    if (want != settings_crc16(blob, OFF_CRC)) return false;

    for (int i = 0; i < 3; i++) {
        s->fallback[i].modifiers = blob[OFF_MAP + i * 2 + 0];
        s->fallback[i].keycode   = blob[OFF_MAP + i * 2 + 1];
    }
    return true;
}