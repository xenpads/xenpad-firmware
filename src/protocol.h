/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 ESSOTEC
 *
 * Deliberately permissive, unlike the rest of the firmware. This file defines
 * the wire protocol, and host software must be free to implement it under any
 * licence, proprietary included. Copyleft here would reach into every program
 * that merely talks to the device, which is not what the GPL on the firmware
 * is meant to do.
 */

#ifndef XENPAD_PROTOCOL_H
#define XENPAD_PROTOCOL_H

/* Single source of truth for everything exchanged with the host.
 * Written to be transcribed into another language byte for byte.
 * Every packet is exactly XENPAD_REPORT_BYTES; unused bytes are zero. */

#include <stdint.h>

#define XENPAD_REPORT_BYTES 64

#define XENPAD_FW_MAJOR 0
#define XENPAD_FW_MINOR 13

/* ---------- device -> host ---------- */

#define RPT_EVENT   0x01
#define RPT_INFO    0x02
#define RPT_ENCODER 0x03

/* RPT_ENCODER: [1] signed delta, [2] layer, [3] whether the knob is captured.
 *
 * A report with delta zero is sent when the capture toggles: without it the
 * host would have to poll the system to keep a captured knob honest even while
 * nobody is turning anything — and on a layer that never captures at all. */
enum { ENC_DELTA = 1, ENC_LAYER = 2, ENC_CAPTURED = 3 };   /* reserved for XenPad Dial, never sent yet */

/* RPT_EVENT */
enum {
    EVT_TYPE      = 0,   /* = RPT_EVENT */
    EVT_GESTURE   = 1,   /* GESTURE_* */
    EVT_BUTTON_ID = 2,   /* 0 — reserved for multi-switch models */
    EVT_UPTIME    = 3,   /* uint32 LE, bytes 3..6 */
    /* Layer the press happened on. Zero on models without a screen; without it
     * the host cannot tell which action to run — every tile of every layer has
     * its own. */
    EVT_LAYER     = 7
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

    /* The keymap as stored in flash — what the device will send after a
     * power cycle, on a machine with no host software.
     *
     * Since 0.13 this reports the committed copy, not the working one. Until
     * 0.12 it reported RAM, which was subtly wrong: a host that switches the
     * runtime keymap per foreground application leaves RAM permanently
     * different from flash, and a host reading these bytes concluded it had no
     * idea what was stored. The cost was one sector erase on every launch of
     * the host application, for a keymap already correct in flash.
     *
     * Older hosts read up to byte 25 and ignore the rest, so this is additive:
     * no version negotiation needed. */
    INF_KEYMAP       = 26,  /* 6 bytes, 26..31 */

    /* Non-zero when the working keymap in RAM differs from the stored one
     * above. Diagnostic only: it says an unsaved change exists, not that the
     * stored bytes are unknown. Do not read it as "cannot tell what is in
     * flash" — that mistake is exactly what 0.13 fixes. */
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
#define PID_XENPAD_OMNI 0x05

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


/* ---------- XenPad Omni: экран (0x30+) ----------
 *
 * Команд с экраном у кнопок нет, и знать их прошивке One/Duo/Trio незачем:
 * неизвестный код она игнорирует. Проверять модель обязан хост.
 * Порт этого блока в app/src/shared/protocol.ts — байт в байт, как и всё
 * остальное в этом файле. */

#define CMD_SET_LAYER     0x30   /* [1] = индекс слоя */
#define CMD_TILE_SET      0x31   /* см. TS_* ниже */
#define CMD_TILE_STATE    0x32   /* как CMD_SET_STATE, плюс [9] = слот */
#define CMD_ALERT_SHOW    0x33   /* см. AL_* ниже */
#define CMD_ALERT_DISMISS 0x34   /* [1] = слот, 0xFF = все */

/* Поля CMD_ALERT_SHOW.
 *
 * AL_SLOT = 0xFF означает «весь экран»: плиточный алерт красит одну плитку,
 * полноэкранный забирает круг целиком — для того, что нельзя пропустить.
 * Цвета в команде нет намеренно: фон берётся из состояния индикации, которое
 * хост уже прислал отдельной командой, и экран совпадает с кольцом.
 * AL_OWNER — чья это плитка: её нажатие гасит алерт и запускает действие,
 * 0xFF, если владельца нет и нажатие только гасит. */
#define AL_SLOT   1
#define AL_PRIO   2
#define AL_TITLE  3    /* 24 байта, ASCII, без нуля в конце */
#define AL_TEXT   27   /* 32 байта */
#define AL_LAYER  59
#define AL_OWNER  60
#define CMD_SCREEN_MODE   0x35   /* [1] = SCREEN_* */
#define CMD_LAYER_SET     0x36   /* см. LS_* ниже */
#define CMD_GRID_SET      0x37   /* [1]=слой [2]=пресет сетки */

/* Границы пуша раскладки. Без них экран мигает посреди передачи, а при
 * уменьшении числа слоёв на устройстве остаются висеть старые: прошивка не
 * знает, что передача закончилась, и удалять ей нечего. */
#define CMD_CONFIG_BEGIN  0x38
#define CMD_CONFIG_END    0x39

/* CMD_TILE_SET */
enum {
    TS_LAYER = 1,
    TS_SLOT  = 2,
    TS_ICON  = 3,   /* номер в таблице иконок прошивки, 0 = без иконки */
    TS_LABEL = 4,   /* 16 байт ASCII, 4..19 */
    TS_R     = 20,
    TS_G     = 21,
    TS_B     = 22,
    /* Заливка плитки. Первый цвет — TS_R/G/B, он же цвет покоя, к которому
     * плитка возвращается после алерта. Второй нужен только для градиента. */
    TS_GRAD  = 23,  /* GRAD_* */
    TS_R2    = 24,
    TS_G2    = 25,
    TS_B2    = 26,
    /* Хеш картинки из кэша, uint32 LE. Ноль — картинки нет, рисовать по
     * номеру встроенной иконки из TS_ICON. */
    TS_ICON_HASH = 27
};

/* Направление заливки.
 *
 * GRAD_RADIAL стоит дороже остальных: LVGL 8.3 умеет только вертикальный и
 * горизонтальный градиент, круговой придётся рисовать в буфер lv_canvas.
 * На плитку 120x120 это 28 КБ в PSRAM — при 8 МБ на плате допустимо, но
 * считается заново при каждой смене раскладки. */
enum {
    GRAD_NONE       = 0,
    GRAD_VERTICAL   = 1,
    GRAD_HORIZONTAL = 2,
    GRAD_RADIAL     = 3,   /* из центра самой плитки */
    /* Из центра стекла. Плитки складываются в один общий переход, расходящийся
     * из середины круга, — на круглом экране это единственная заливка, которая
     * выглядит цельной, а не набором отдельных кусков. */
    GRAD_RADIAL_SCREEN = 4
};

/* CMD_LAYER_SET */
enum {
    LS_INDEX = 1,
    LS_NAME  = 2,   /* 16 байт ASCII, 2..17 */
    LS_R     = 18,
    LS_G     = 19,
    LS_B     = 20,
    /* What the encoder does on this layer, KNOB_*. The knob is a single one
     * and already switches layers, so a layer that wants it for something else
     * has to take it over — hence a mode rather than a dedicated control.
     * Stream Deck+ has four dedicated dials; this trades hardware for a mode
     * with an explicit way in and out. */
    LS_KNOB  = 21
};

/* What a click on the knob does on this layer, and what the knob then controls
 * while captured. The knob is a single one and switches layers by default, so
 * anything else has to take it over — and giving that choice to the layer is
 * what makes one encoder do the work of several dedicated dials. */
enum {
    KNOB_LAYERS = 0,   /* rotation switches layers; a click does nothing extra */
    KNOB_VOLUME = 1,   /* captured: rotation sets system volume, as a media key */
    KNOB_SPACES = 2    /* captured: rotation switches desktops, ctrl+left/right */
};

/* CMD_GRID_SET */
enum { GS_LAYER = 1, GS_PRESET = 2 };

/* CMD_TILE_STATE — поля CMD_SET_STATE плюс адрес плитки.
 *
 * Адрес — это слой и слот, а не один слот: подписка принадлежит плитке
 * конкретного слоя, и алерт с чужого слоя иначе покрасил бы плитку с тем же
 * номером на видимом. Если слой не показан, устройство запоминает состояние и
 * покажет его при переключении, а кольцо повторяет алерт сразу — оно одно на
 * всё устройство и видно всегда. */
enum { TST_SLOT = 9, TST_LAYER = 10 };

/* CMD_SCREEN_MODE */
enum { SCREEN_GRID = 0, SCREEN_ALERT = 1, SCREEN_SLEEP = 2 };

#define XENPAD_LABEL_CHARS 16

/* Больше восьми слоёв дуга-индикатор по краю экрана показать не может.
 * Ограничение интерфейса, а не памяти. */
#define XENPAD_MAX_LAYERS 8

/* Пресеты сетки. Экран круглый: у сетки 3x3 четыре угловые ячейки уходят за
 * край стекла, поэтому три и шесть плиток раскладываются секторами. */
enum {
    GRID_SINGLE   = 0,   /* 1 */
    GRID_HALVES   = 1,   /* 2 */
    GRID_THIRDS   = 2,   /* 3, секторы */
    GRID_QUADS    = 3,   /* 4, квадранты */
    GRID_SEXTANTS = 4,   /* 6, секторы */
    GRID_GRID9    = 5    /* 9 */
};


/* ---------- картинки плиток (0x3A+) ----------
 *
 * Иконка приложения в 64-байтный кадр не влезает, поэтому едет порциями и
 * живёт в кэше устройства. Плитка ссылается на неё хешем: пока картинка не
 * изменилась, повторно её слать не надо — при восьми слоях по девять плиток
 * это разница между парой килобайт и парой сотен.
 *
 * Формат: сначала ICON_SIDE*ICON_SIDE значений RGB565, затем столько же байт
 * прозрачности. Цвет — с домноженной альфой, как отдаёт macOS.
 *
 * Прозрачность едет на устройство, а не сводится на хосте: под иконкой может
 * быть градиент, и сведённая заранее картинка легла бы на него квадратом
 * ровного цвета. Смешивать надо с тем, что реально под точкой. */

#define CMD_ICON_BEGIN 0x3A   /* [1..4]=хеш LE [5..6]=байт всего LE [7]=ширина [8]=высота */
#define CMD_ICON_DATA  0x3B   /* [1..2]=смещение LE [3]=длина [4..]=данные */
#define CMD_ICON_END   0x3C   /* [1..4]=хеш LE: принять в кэш */
#define CMD_ICON_LIST  0x3D   /* запросить, что уже в кэше; ответ RPT_ICONS */

/* Сколько данных влезает в один кадр CMD_ICON_DATA. */
#define ICON_CHUNK_BYTES (XENPAD_REPORT_BYTES - 4)

/* Сторона картинки. 48 точек на плитку 120x120 оставляют вокруг рамку цвета
 * плитки — ту самую, которая краснеет при алерте. Картинка, занявшая ячейку
 * целиком, не оставила бы места сигналу. */
#define ICON_SIDE 48

/* Байт на точку: два цвета плюс один прозрачности. */
#define ICON_BPP 3

/* RPT_ICONS: какие хеши уже в кэше устройства. */
#define RPT_ICONS 0x04
enum {
    ICL_TYPE  = 0,
    ICL_COUNT = 1,   /* сколько хешей в этом отчёте */
    ICL_FIRST = 2    /* дальше uint32 LE подряд */
};


/* Screen settings: backlight and idle timeout.
 *
 * [1]    backlight, 0..255. Zero is rejected: a screen that cannot be lit is
 *        indistinguishable from a broken one.
 * [2..3] seconds of inactivity before the screen sleeps, uint16 LE.
 *        Zero means never.
 * [4]    ring brightness, 0..255. Separate from the screen on purpose: a ring
 *        bright enough to catch the eye from across the room is painful next
 *        to a dim screen at night, and the two are looked at differently.
 *
 * An incoming alert wakes the screen regardless: showing the event is the
 * whole point of the model, and an alert nobody sees is worse than no alert. */
#define CMD_SET_SCREEN 0x3E
enum { SCR_BRIGHT = 1, SCR_SLEEP_SEC = 2, SCR_RING = 4 };


/* Gauge of a knob layer: how the value is drawn while the knob is captured.
 *
 * [1]     layer index
 * [2]     GAUGE_* style
 * [3]     thickness in pixels, 2..40
 * [4..6]  fill colour
 * [7..9]  track colour — the unfilled part
 * [10]    flags, GF_*
 * [11]    step per detent, 1..50; keeps the on-screen estimate in step with
 *         whatever the value actually moves by
 */
#define CMD_SET_GAUGE 0x3F
enum {
    GA_LAYER = 1,
    GA_STYLE = 2,
    GA_WIDTH = 3,
    GA_R = 4, GA_G = 5, GA_B = 6,
    GA_TRACK_R = 7, GA_TRACK_G = 8, GA_TRACK_B = 9,
    GA_FLAGS = 10,
    GA_STEP = 11
};

enum {
    GAUGE_ARC  = 0,   /* arc along the rim, leaves a gap at the bottom */
    GAUGE_RING = 1,   /* full circle, no gap */
    GAUGE_BAR  = 2,   /* horizontal bar across the middle */
    /* A disc growing from the centre outwards. The most natural shape for a
     * round screen: the value is the size of the spot, readable from across
     * the room without reading a number. Thickness does not apply. */
    GAUGE_DISC = 3
};

#define GF_SHOW_VALUE 0x01   /* draw the number in the middle */


/* Real value for the captured knob, sent by the host.
 *
 * [1] current, [2] total. Total zero means the value is a percentage and the
 * device draws a gauge; non-zero means discrete positions — desktops, tabs,
 * presets — and the device draws "current of total".
 *
 * Without this the device can only guess by counting detents, and a guess
 * drifts: at the ends of the range a turn changes nothing, and the count runs
 * away from reality. */
#define CMD_KNOB_VALUE 0x40
enum {
    KV_CUR   = 1,
    KV_TOTAL = 2,
    /* Optional caption, 16 bytes ASCII: which monitor the desktops belong to,
     * which lamp is being dimmed. Empty means keep whatever is there. */
    KV_LABEL = 3
};

#endif