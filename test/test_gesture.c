/* Unit tests for the gesture machine. Build without the Pico SDK:
 *   cc -I../src -o test_gesture test_gesture.c ../src/gesture.c && ./test_gesture
 */
#include "gesture.h"
#include "protocol.h"

#include <stdio.h>
#include <string.h>

static int failures;

/* Runs a scenario written as "..###...." — a dot is released, a hash is
 * pressed, one character is one millisecond tick. Collects every event in the
 * order it was reported. */
static void run(const char *timeline, uint8_t *events, int *count, int max) {
    gesture_state_t g;
    gesture_init(&g);
    *count = 0;
    for (uint32_t t = 0; timeline[t]; t++) {
        uint8_t ev = gesture_update(&g, timeline[t] == '#', t);
        if (ev != GESTURE_NONE && *count < max) events[(*count)++] = ev;
    }
}

static const char *name(uint8_t g) {
    switch (g) {
        case GESTURE_SINGLE: return "single";
        case GESTURE_DOUBLE: return "double";
        case GESTURE_HOLD:   return "hold";
        default:             return "?";
    }
}

static void expect(const char *title, const char *timeline,
                   const uint8_t *want, int want_n) {
    uint8_t got[16];
    int got_n;
    run(timeline, got, &got_n, 16);

    int ok = (got_n == want_n) && (want_n == 0 || memcmp(got, want, want_n) == 0);
    printf("%s %-46s expected [", ok ? "ok  " : "FAIL", title);
    for (int i = 0; i < want_n; i++) printf("%s%s", i ? " " : "", name(want[i]));
    printf("] got [");
    for (int i = 0; i < got_n; i++) printf("%s%s", i ? " " : "", name(got[i]));
    printf("]\n");
    if (!ok) failures++;
}

/* timeline building: n characters of c */
static char buf[8192];
static char *tl_reset(void) { buf[0] = 0; return buf; }
static void tl_add(char c, int n) {
    size_t len = strlen(buf);
    for (int i = 0; i < n && len + 1 < sizeof(buf); i++) buf[len++] = c;
    buf[len] = 0;
}

int main(void) {
    /* --- a press shorter than DEBOUNCE_MS is ignored entirely --- */
    tl_reset(); tl_add('.', 10); tl_add('#', 5); tl_add('.', 400);
    expect("5 ms press — bounce, no events", buf, NULL, 0);

    /* --- single click: reported after DOUBLE_GAP_MS --- */
    tl_reset(); tl_add('.', 10); tl_add('#', 50); tl_add('.', 400);
    { uint8_t w[] = {GESTURE_SINGLE};
      expect("50 ms click -> single", buf, w, 1); }

    /* --- double click inside the window --- */
    tl_reset(); tl_add('.', 10); tl_add('#', 50); tl_add('.', 100);
    tl_add('#', 50); tl_add('.', 400);
    { uint8_t w[] = {GESTURE_DOUBLE};
      expect("click, 100 ms pause, click -> double", buf, w, 1); }

    /* --- pause longer than the window: two separate singles --- */
    tl_reset(); tl_add('.', 10); tl_add('#', 50); tl_add('.', 300);
    tl_add('#', 50); tl_add('.', 400);
    { uint8_t w[] = {GESTURE_SINGLE, GESTURE_SINGLE};
      expect("click, 300 ms pause, click -> single single", buf, w, 2); }

    /* --- hold: reported exactly at the threshold, release stays quiet --- */
    tl_reset(); tl_add('.', 10); tl_add('#', 900); tl_add('.', 400);
    { uint8_t w[] = {GESTURE_HOLD};
      expect("900 ms hold -> hold, release stays quiet", buf, w, 1); }

    /* --- hold fires before release --- */
    {
        gesture_state_t g;
        gesture_init(&g);
        uint8_t ev = GESTURE_NONE;
        uint32_t fired_at = 0;
        for (uint32_t t = 0; t < 800; t++) {
            uint8_t e = gesture_update(&g, t >= 10, t);   /* button still held */
            if (e != GESTURE_NONE && ev == GESTURE_NONE) { ev = e; fired_at = t; }
        }
        int ok = (ev == GESTURE_HOLD) && (fired_at == 10 + HOLD_MS);
        printf("%s %-46s at tick %u\n", ok ? "ok  " : "FAIL",
               "hold fires without waiting for release", fired_at);
        if (!ok) failures++;
    }

    /* --- a second press outlasting the window must not fake a single --- */
    tl_reset(); tl_add('.', 10); tl_add('#', 50); tl_add('.', 100);
    tl_add('#', 700); tl_add('.', 400);
    { uint8_t w[] = {GESTURE_HOLD};
      expect("click then hold -> hold only", buf, w, 1); }

    /* --- bounce on release must not fake a double --- */
    tl_reset(); tl_add('.', 10); tl_add('#', 50); tl_add('.', 3);
    tl_add('#', 4); tl_add('.', 400);
    { uint8_t w[] = {GESTURE_SINGLE};
      expect("click + 4 ms bounce -> single, not double", buf, w, 1); }

    /* --- the window is measured to the second PRESS, not its release --- */
    /* the second press comes after 200 ms (inside the window) but lasts
     * 100 ms, so its release lands at 300 ms — outside it */
    tl_reset(); tl_add('.', 10); tl_add('#', 50); tl_add('.', 200);
    tl_add('#', 100); tl_add('.', 400);
    { uint8_t w[] = {GESTURE_DOUBLE};
      expect("second press inside the window, release outside -> double", buf, w, 1); }

    /* --- a press genuinely outside the window -> two singles --- */
    tl_reset(); tl_add('.', 10); tl_add('#', 50); tl_add('.', 300);
    tl_add('#', 100); tl_add('.', 400);
    { uint8_t w[] = {GESTURE_SINGLE, GESTURE_SINGLE};
      expect("second press outside the window -> single single", buf, w, 2); }

    printf("\n%s\n", failures ? "FAILURES" : "all tests passed");
    return failures ? 1 : 0;
}
