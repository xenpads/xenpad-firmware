/* Unit tests for keymap storage. Build without the Pico SDK:
 *   cc -I../src -o test_settings test_settings.c ../src/settings.c && ./test_settings
 */
#include "settings.h"

#include <stdio.h>
#include <string.h>

static int failures;

static void ok(const char *title, int cond, const char *detail) {
    printf("%s %-50s %s\n", cond ? "ok  " : "FAIL", title, detail ? detail : "");
    if (!cond) failures++;
}

int main(void) {
    uint8_t blob[SETTINGS_BLOB_BYTES];
    settings_t a, b;
    char buf[80];

    /* --- defaults --- */
    settings_defaults(&a);
    snprintf(buf, sizeof(buf), "%02X %02X %02X",
             a.fallback[0].keycode, a.fallback[1].keycode, a.fallback[2].keycode);
    ok("defaults are F13/F16/F17",
       a.fallback[0].keycode == 0x68 &&
       a.fallback[1].keycode == 0x6B &&
       a.fallback[2].keycode == 0x6C, buf);

    /* --- round trip --- */
    a.fallback[0].modifiers = 0x02; a.fallback[0].keycode = 0x04;  /* Shift+A */
    a.fallback[1].modifiers = 0x08; a.fallback[1].keycode = 0x05;  /* Cmd+B   */
    a.fallback[2].modifiers = 0x00; a.fallback[2].keycode = 0x29;  /* Esc     */
    settings_pack(&a, blob);
    memset(&b, 0, sizeof(b));
    ok("pack -> unpack succeeds", settings_unpack(blob, &b), NULL);
    ok("the keymap survived the round trip",
       memcmp(&a, &b, sizeof(a)) == 0, NULL);

    /* --- a corrupted CRC is rejected --- */
    settings_pack(&a, blob);
    blob[7] ^= 0xFF;
    ok("a corrupted byte is caught by the CRC", settings_unpack(blob, &b) == false, NULL);

    /* --- a foreign magic is rejected --- */
    settings_pack(&a, blob);
    blob[0] ^= 0xFF;
    ok("a foreign magic is rejected", settings_unpack(blob, &b) == false, NULL);

    /* --- a different version is rejected --- */
    settings_pack(&a, blob);
    blob[4] = SETTINGS_VERSION + 1;
    ok("a foreign version is rejected", settings_unpack(blob, &b) == false, NULL);

    /* --- erased flash (all 0xFF) is rejected --- */
    memset(blob, 0xFF, sizeof(blob));
    ok("erased flash is not mistaken for a keymap",
       settings_unpack(blob, &b) == false, NULL);

    /* --- all zeros are rejected too --- */
    memset(blob, 0x00, sizeof(blob));
    ok("a zeroed sector is not mistaken for a keymap",
       settings_unpack(blob, &b) == false, NULL);

    /* --- the struct is not damaged when parsing fails --- */
    settings_defaults(&b);
    memset(blob, 0xFF, sizeof(blob));
    settings_unpack(blob, &b);
    ok("the struct is untouched when parsing fails",
       b.fallback[0].keycode == 0x68, NULL);

    printf("\n%s\n", failures ? "FAILURES" : "all tests passed");
    return failures ? 1 : 0;
}
