#ifndef XENPAD_WS2812_H
#define XENPAD_WS2812_H

/* Pushes pixels to a WS2812 chain over PIO. All colour logic lives in led.c. */

#include "led.h"

void ws2812_init(uint32_t pin);

/* Sends the same colour to all LED_COUNT pixels.
 * Never blocks: if the FIFO is busy the frame is dropped, which at 100 Hz
 * nobody can see. */
void ws2812_put(rgb_t c);

#endif
