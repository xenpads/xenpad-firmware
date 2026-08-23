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
