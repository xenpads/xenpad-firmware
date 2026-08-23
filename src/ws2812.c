#include "ws2812.h"
#include "board_config.h"

#include "hardware/pio.h"
#include "ws2812.pio.h"

#define WS2812_FREQ 800000

static PIO  pio;
static uint sm;
static uint offset;

void ws2812_init(uint32_t pin) {
    /* Let the SDK pick a free PIO block and a slot for the program: a
     * hardcoded pio0/sm0 breaks the moment anything else wants PIO. */
    bool ok = pio_claim_free_sm_and_add_program_for_gpio_range(
        &ws2812_program, &pio, &sm, &offset, pin, 1, true);
    if (!ok) return;

    ws2812_program_init(pio, sm, offset, pin, WS2812_FREQ, false);
}

void ws2812_put(rgb_t c) {
    /* WS2812 expects GRB, most significant byte first. The PIO program shifts
     * left, so the 24 bits sit in the top of the word. */
    uint32_t grb = ((uint32_t)c.g << 16) | ((uint32_t)c.r << 8) | (uint32_t)c.b;

    for (int i = 0; i < LED_COUNT; i++) {
        if (pio_sm_is_tx_fifo_full(pio, sm)) return;
        pio_sm_put(pio, sm, grb << 8u);
    }
}
