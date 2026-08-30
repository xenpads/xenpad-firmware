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

#include "flash_store.h"

#include <string.h>

#include "hardware/flash.h"
#include "hardware/sync.h"
#include "pico/flash.h"

/* The last flash sector, past the end of the firmware image. */
#define STORE_OFFSET (PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE)

void flash_store_read(uint8_t *blob, size_t n) {
    const uint8_t *src = (const uint8_t *)(XIP_BASE + STORE_OFFSET);
    memcpy(blob, src, n);
}

bool flash_store_write(const uint8_t *blob, size_t n) {
    if (n > FLASH_PAGE_SIZE) return false;

    /* Flash can only be programmed a whole page at a time. */
    uint8_t page[FLASH_PAGE_SIZE];
    memset(page, 0xFF, sizeof(page));
    memcpy(page, blob, n);

    uint32_t irq = save_and_disable_interrupts();
    flash_range_erase(STORE_OFFSET, FLASH_SECTOR_SIZE);
    flash_range_program(STORE_OFFSET, page, FLASH_PAGE_SIZE);
    restore_interrupts(irq);

    /* Read it back: flash wears out, and losing the keymap silently is worse
     * than reporting a failure. */
    return memcmp((const uint8_t *)(XIP_BASE + STORE_OFFSET), blob, n) == 0;
}