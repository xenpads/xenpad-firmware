#ifndef XENPAD_PROTOCOL_H
#define XENPAD_PROTOCOL_H

/* Single source of truth for everything exchanged with the host.
 * Written to be transcribed into another language byte for byte.
 * Every packet is exactly XENPAD_REPORT_BYTES; unused bytes are zero. */

#include <stdint.h>

#define XENPAD_REPORT_BYTES 64

#define XENPAD_FW_MAJOR 0
#define XENPAD_FW_MINOR 12

/* ---------- device -> host ---------- */

#define RPT_EVENT   0x01
#define RPT_INFO    0x02
#define RPT_ENCODER 0x03   /* reserved for XenPad Dial, never sent yet */

/* RPT_EVENT */
enum {
    EVT_TYPE      = 0,   /* = RPT_EVENT */
    EVT_GESTURE   = 1,   /* GESTURE_* */
    EVT_BUTTON_ID = 2,   /* 0 — reserved for multi-switch models */
    EVT_UPTIME    = 3    /* uint32 LE, bytes 3..6 */
};

/* RPT_INFO */
enum {
    INF_TYPE         = 0,   /* = RPT_INFO */
    INF_FW_MAJOR     = 1,
    INF_FW_MINOR     = 2,
    INF_DIVERTED     = 3,
    INF_SERIAL       = 4,   /* 16 ASCII bytes, 4..19 */
    INF_PRODUCT_ID   = 20,
    INF_HW_REV       = 21,
    INF_UNIT_NUMBER  = 22,  /* uint16 LE, 22..23 */
    INF_EDITION_SIZE = 24,  /* uint16 LE, 24..25 */

    /* The active fallback keymap, three {modifiers, keycode} pairs in gesture
     * order: single, double, hold. Added in 0.12.
     *
     * Without it the host cannot tell what is on the device, so it had to write
     * the keymap on every start to be sure — an erase cycle per launch on a
     * program that starts with the computer. It also had no way to show what is
     * actually assigned, only what it believed it had assigned.
     *
     * Older hosts read up to byte 25 and ignore the rest, so this is additive:
     * no version negotiation needed. */
    INF_KEYMAP       = 26,  /* 6 bytes, 26..31 */

    /* Non-zero when the keymap in RAM has not been written to flash. What the
     * bytes above report is what takes effect now; this says whether it would
     * survive a power cycle. Without it a host that set the keymap and then
     * died before committing would, on restart, see its own values reported
     * back and conclude there was nothing to do. */
    INF_KEYMAP_DIRTY = 32
};

#define XENPAD_SERIAL_CHARS 16
#define XENPAD_KEYMAP_BYTES 6

/* ---------- gestures ---------- */

#define GESTURE_NONE   0
#define GESTURE_SINGLE 1
#define GESTURE_DOUBLE 2
#define GESTURE_HOLD   3

/* Gesture bit inside the divert mask. */
#define GESTURE_BIT(g) (1u << ((g) - GESTURE_SINGLE))
#define DIVERT_ALL     0x07

/* ---------- product line ---------- */

#define PID_XENPAD_ONE  0x01
#define PID_XENPAD_DIAL 0x02
#define PID_XENPAD_DUO  0x03
#define PID_XENPAD_TRIO 0x04

/* ---------- host -> device ---------- */

/* [1] = per-gesture mask. Bit N set -> gesture N+1 goes to the vendor
 *       interface; clear -> it goes out on the keyboard interface using its
 *       stored fallback key.
 *         0x00 — everything to the keyboard (the state at boot)
 *         0x07 — everything to the vendor channel
 *       This is what allows "a click sends a shortcut in hardware while a hold
 *       is handled by the app": a real keyboard works where synthetic events
 *       are dropped, and needs no permission from the OS.
 *
 * [2] = "notify as well" mask. For gestures left on the keyboard interface the
 *       device additionally sends RPT_EVENT. Toggles need this: the button
 *       sends the shortcut itself, yet the host still has to learn about the
 *       press to change the state colour. Bits also set in [1] are ignored —
 *       the event is sent there anyway. The byte was unused before, so older
 *       hosts send zero. */
#define CMD_SET_DIVERT     0x10
#define CMD_GET_INFO       0x11   /* replies with RPT_INFO */
#define CMD_IDENTIFY       0x12   /* [1] = duration in 100 ms units */
#define CMD_SET_LED        0x13   /* [1]=r [2]=g [3]=b — resting colour */
#define CMD_SET_FALLBACK   0x14   /* [1]=gesture [2]=modifiers [3]=keycode */
#define CMD_COMMIT         0x15   /* persist the fallback keymap to flash */
#define CMD_PING           0x16   /* replies with RPT_INFO */
#define CMD_SET_STATE      0x17   /* indication, see the LED section in README */
#define CMD_SET_QUIET      0x18   /* [1] = 0|1, [2] = brightness ceiling */
#define CMD_CLEAR_STATE    0x19   /* back to the resting colour */
#define CMD_REBOOT_BOOTSEL 0x1F   /* reboot into the USB bootloader */

/* CMD_SET_FALLBACK */
enum {
    FB_GESTURE   = 1,
    FB_MODIFIERS = 2,
    FB_KEYCODE   = 3
};

/* CMD_SET_STATE */
enum {
    ST_MODE     = 1,   /* 0=off, 1=solid, 2=breathe, 3=blink, 4=strobe */
    ST_R        = 2,
    ST_G        = 3,
    ST_B        = 4,
    ST_LEVEL    = 5,   /* 0..255, scales brightness */
    ST_PERIOD   = 6,   /* in 50 ms units, for breathe/blink/strobe */
    ST_PRIORITY = 7,   /* 0=low, 1=normal, 2=critical */
    ST_TTL      = 8    /* seconds, 0 = never expires */
};

/* CMD_SET_LED */
enum { LEDC_R = 1, LEDC_G = 2, LEDC_B = 3 };

/* CMD_SET_QUIET */
enum { Q_ON = 1, Q_CEILING = 2 };

#endif
