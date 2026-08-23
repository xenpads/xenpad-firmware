/* Unit tests for the indication mixer. Build without the Pico SDK:
 *   cc -I../src -o test_led test_led.c ../src/led.c && ./test_led
 */
#include "led.h"
#include "protocol.h"

#include <stdio.h>

static int failures;

static void ok(const char *title, int cond, const char *detail) {
    printf("%s %-52s %s\n", cond ? "ok  " : "FAIL", title, detail ? detail : "");
    if (!cond) failures++;
}

/* advance time to t, calling compute on every millisecond */
static rgb_t run_to(led_ctx_t *L, uint32_t from, uint32_t to) {
    rgb_t c = L->last;
    for (uint32_t t = from; t <= to; t++) c = led_compute(L, t);
    return c;
}

static uint8_t maxch(rgb_t c) {
    uint8_t m = c.r > c.g ? c.r : c.g;
    return m > c.b ? m : c.b;
}

static char buf[80];
static const char *show(rgb_t c) {
    snprintf(buf, sizeof(buf), "rgb(%u,%u,%u)", c.r, c.g, c.b);
    return buf;
}

int main(void) {
    /* --- resting: after the transition the resting colour comes out, capped --- */
    {
        led_ctx_t L; led_init(&L, 0);
        rgb_t c = run_to(&L, 0, 400);
        ok("resting colour is dim blue once the transition ends",
           c.r == 0 && c.g == 0 && c.b > 0 && c.b < 16, show(c));
    }

    /* --- the transition is interpolated, not a jump --- */
    {
        led_ctx_t L; led_init(&L, 0);
        rgb_t mid = run_to(&L, 0, 150);
        rgb_t end = run_to(&L, 151, 400);
        ok("mid-transition brightness is below the final one",
           mid.b > 0 && mid.b < end.b, show(mid));
    }

    /* --- the 30 % ceiling holds even at level = 255 --- */
    {
        led_ctx_t L; led_init(&L, 0);
        rgb_t white = {255, 255, 255};
        led_set_state(&L, LED_MODE_SOLID, white, 255, 0, LED_PRIO_NORMAL, 0, 0);
        rgb_t c = run_to(&L, 0, 400);
        ok("solid white at level=255 stays under the ceiling",
           maxch(c) <= LED_MAX_BRIGHTNESS, show(c));
    }

    /* --- TTL returns to the resting colour --- */
    {
        led_ctx_t L; led_init(&L, 0);
        rgb_t red = {255, 0, 0};
        led_set_state(&L, LED_MODE_SOLID, red, 255, 0, LED_PRIO_NORMAL, 1, 0);
        rgb_t before = run_to(&L, 0, 500);
        rgb_t after  = run_to(&L, 501, 1500);
        ok("ttl=1 s: red, then back to resting",
           before.r > 0 && after.r == 0 && after.b > 0, show(after));
    }

    /* --- priorities --- */
    {
        led_ctx_t L; led_init(&L, 0);
        rgb_t red = {255, 0, 0}, green = {0, 255, 0};
        led_set_state(&L, LED_MODE_SOLID, red, 255, 0, LED_PRIO_CRITICAL, 0, 0);
        bool low = led_set_state(&L, LED_MODE_SOLID, green, 255, 0, LED_PRIO_LOW, 0, 10);
        ok("low priority does not displace critical", low == false, NULL);

        bool same = led_set_state(&L, LED_MODE_SOLID, green, 255, 0, LED_PRIO_CRITICAL, 0, 20);
        ok("on equal priority the latest one wins", same == true, NULL);
    }

    /* --- the flash is visible over an alert --- */
    {
        led_ctx_t L; led_init(&L, 0);
        rgb_t red = {255, 0, 0};
        led_set_state(&L, LED_MODE_SOLID, red, 255, 0, LED_PRIO_CRITICAL, 0, 0);
        run_to(&L, 0, 400);
        led_flash(&L, GESTURE_SINGLE, 400);
        rgb_t during = run_to(&L, 401, 450);
        rgb_t after  = run_to(&L, 451, 700);
        ok("flash shows green over a red alert",
           during.g > during.r, show(during));
        ok("the flash ends after 120 ms", after.g < after.r || after.b > 0, show(after));
    }

    /* --- IDENTIFY drowns out everything and then expires --- */
    {
        led_ctx_t L; led_init(&L, 0);
        rgb_t red = {255, 0, 0};
        led_set_state(&L, LED_MODE_SOLID, red, 255, 0, LED_PRIO_CRITICAL, 0, 0);
        run_to(&L, 0, 400);
        led_identify(&L, 5, 400);            /* 500 ms */

        int saw_white = 0;
        for (uint32_t t = 401; t <= 900; t++) {
            rgb_t c = led_compute(&L, t);
            if (c.r == c.g && c.g == c.b && c.r > 0) saw_white = 1;
        }
        ok("IDENTIFY shows white over red", saw_white, NULL);

        rgb_t after = run_to(&L, 901, 1400);
        ok("the alert returns after IDENTIFY", after.r > 0 && after.g == 0, show(after));
    }

    /* --- quiet hours lower the ceiling but leave IDENTIFY alone --- */
    {
        led_ctx_t L; led_init(&L, 0);
        rgb_t white = {255, 255, 255};
        led_set_quiet(&L, true, 20);
        led_set_state(&L, LED_MODE_SOLID, white, 255, 0, LED_PRIO_NORMAL, 0, 0);
        rgb_t c = run_to(&L, 0, 400);
        ok("quiet hours: ceiling of 20", maxch(c) <= 20, show(c));

        led_identify(&L, 5, 400);
        int bright = 0;
        for (uint32_t t = 401; t <= 900; t++) {
            rgb_t k = led_compute(&L, t);
            if (maxch(k) > 20) bright = 1;
        }
        ok("quiet hours do not dim IDENTIFY", bright, NULL);
    }

    /* --- breathe really does oscillate --- */
    {
        led_ctx_t L; led_init(&L, 0);
        rgb_t blue = {0, 0, 255};
        led_set_state(&L, LED_MODE_BREATHE, blue, 255, 20, LED_PRIO_NORMAL, 0, 0);
        run_to(&L, 0, 400);                  /* let the transition finish */
        uint8_t lo = 255, hi = 0;
        for (uint32_t t = 401; t <= 1400; t++) {
            rgb_t c = led_compute(&L, t);
            if (c.b < lo) lo = c.b;
            if (c.b > hi) hi = c.b;
        }
        snprintf(buf, sizeof(buf), "min=%u max=%u", lo, hi);
        ok("breathe oscillates and never reaches zero", hi > lo && lo > 0, buf);
    }

    /* --- mode off turns it off --- */
    {
        led_ctx_t L; led_init(&L, 0);
        rgb_t red = {255, 0, 0};
        led_set_state(&L, LED_MODE_OFF, red, 255, 0, LED_PRIO_NORMAL, 0, 0);
        rgb_t c = run_to(&L, 0, 400);
        ok("mode=off turns the LED off", maxch(c) == 0, show(c));
    }

    printf("\n%s\n", failures ? "FAILURES" : "all tests passed");
    return failures ? 1 : 0;
}
