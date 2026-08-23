#ifndef XENPAD_BOARD_CONFIG_H
#define XENPAD_BOARD_CONFIG_H

/* Board bindings, kept apart so that supporting a custom board or another
 * model of the line never means touching main.c. */

/* Waveshare RP2040-Zero and compatible clones */

#define SWITCH_PIN      26   /* switch between GP26 and GND, internal pull-up */
#define LED_PIN         16   /* WS2812, already on the board */
#define LED_COUNT        1   /* not a literal 1 in the code: room for a strip */

#define XENPAD_PRODUCT_ID PID_XENPAD_ONE
#define XENPAD_HW_REV     0x01

/* Units are told apart by the USB serial derived from the flash chip's unique
 * id: unique by construction, free at manufacturing time, and visible to the
 * host before the vendor channel is even opened. A separate numbering scheme
 * would solve nothing and create work, so these stay zero and one firmware
 * image serves every board.
 *
 * The RPT_INFO fields remain reserved: adding them later would mean reflashing
 * devices already sold, while filling them in can happen any time numbered
 * editions appear. */
#define UNIT_NUMBER  0
#define EDITION_SIZE 0

/* Switch polling. A 1 ms step is plenty. */
#define POLL_INTERVAL_US 1000

/* Synthetic tap on the keyboard interface: how long the key is held before
 * the release report goes out. */
#define KEY_TAP_MS 20

#endif
