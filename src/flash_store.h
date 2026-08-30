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

#ifndef XENPAD_FLASH_STORE_H
#define XENPAD_FLASH_STORE_H

/* Reads and writes the settings blob in the last flash sector.
 * Split from settings.c so the layout itself can be tested on the host. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void flash_store_read(uint8_t *blob, size_t n);

/* Erases the sector and writes the blob. Runs with interrupts disabled for
 * tens of milliseconds, so call it only from the main loop and only on an
 * explicit CMD_COMMIT — never on every keymap change. */
bool flash_store_write(const uint8_t *blob, size_t n);

#endif