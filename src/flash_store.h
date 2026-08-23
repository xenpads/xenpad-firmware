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
