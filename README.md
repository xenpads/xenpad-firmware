# XENPAD firmware

Firmware for XENPAD — a physical button for your desk that works in both
directions. A press does something on your computer; something happening on your
computer lights the button up.

Board is a Waveshare RP2040-Zero, a mechanical switch and a WS2812 that is
already on it. Built with the Pico SDK and TinyUSB.

The desktop app that drives it is a separate, closed-source product. This
firmware works without it — see below.

---

## Get it on the board

Nothing to install, nothing to build. Every release carries a ready `.uf2`:

**[Download the latest image](https://github.com/xenpads/xenpad-firmware/releases/latest/download/xenpad_one.uf2)**

1. Hold **BOOT** on the board and plug in USB.
2. A disk named `RPI-RP2` appears.
3. Drop `xenpad_one.uf2` onto it.

The board reboots on its own and comes back as XENPAD. Identical on macOS,
Windows and Linux: the bootloader presents itself as a USB drive, so no driver
and no tool is involved.

Out of the box a click sends **F13**, a double click **F16**, a hold **F17** —
picked because F14 and F15 are unusable on macOS, see the notes at the end. The
keys are stored on the device, so they work on a computer with nothing installed.

Images are built by CI from the commit they are released from, so what you flash
corresponds to the source you can read here. Building it yourself is only needed
if you are changing the firmware.

The version a release carries is the one the device reports back over USB: both
come from the same constant in `src/protocol.h`, and the tag is derived from it
rather than typed by hand. If the button says 0.12, it is running the image from
the 0.12 release.

---

## Two USB interfaces, and why

```
XENPAD One  (one USB device)
├── Interface 0 · HID Keyboard      sends real keystrokes
└── Interface 1 · HID Vendor 0xFF00 private channel, 64-byte reports
```

The vendor interface is not a keyboard, so macOS does not put it behind Input
Monitoring — the same split Logitech uses for HID++. That is the whole reason
the device is not read as a plain keyboard.

The keyboard interface is not a fallback anyone should be ashamed of: it is how
the interesting feature works. A gesture assigned a shortcut is sent **by the
device**, as a genuine keystroke. macOS never asks for Accessibility permission,
it works in password fields and in games that reject synthetic input, and it
keeps working on a computer where nothing is installed — the shortcut lives in
this device's own flash.

Routing is per gesture: a click can go out as a hardware shortcut while a hold
is handed to the app over the vendor channel.

## Gestures

Click, double click and hold, from a single switch on `GP26`.

```c
#define DEBOUNCE_MS     20
#define DOUBLE_GAP_MS  250
#define HOLD_MS        600
```

Hold fires the moment the threshold is crossed, without waiting for release —
so it suits the actions you would regret triggering by accident. A single click
is therefore reported 250 ms late: that is the price of telling it apart from a
double click.

The state machine has no dependency on the SDK and is covered by tests that run
on the host.

## The LED

One WS2812 on `GP16`, driven over PIO, mixed from four layers by priority:

1. `IDENTIFY` — white blink, drowns out everything, for telling several buttons apart
2. gesture flash — 120 ms, visible **over** an alert, so a press is always acknowledged
3. host state — colour, pattern, `level`, `priority`, `ttl`
4. resting colour — dim blue by default, meaning "the device is alive"

Brightness never exceeds 30 % even at `level = 255`: a button on a desk should
not glare. Transitions are interpolated over 300 ms and `breathe` follows a sine
table, because a sawtooth looks cheap. A gesture clears the alert layer — the
natural "seen it" gesture — and reports the press to the host.

The mixer, like the gesture machine, builds without the SDK and is tested on the
host.

## Wiring

| Part | Where |
|---|---|
| Switch | between `GP26` and `GND`, either way round |
| LED | WS2812 on `GP16`, already on the board |

Two wires, no resistors — the pull-up is internal, a press reads as logic zero.

## Building

Only needed if you are changing the firmware — for flashing it, see
[Get it on the board](#get-it-on-the-board).

```bash
brew install cmake picotool
brew install --cask gcc-arm-embedded
export PICO_SDK_PATH=$HOME/pico/pico-sdk

mkdir -p build && cd build
cmake -DPICO_BOARD=waveshare_rp2040_zero .. && make -j8
```

CI pins the SDK to **2.3.0** — the version this firmware was verified with on
hardware. An image built against a different SDK is a different image.

## Flashing without the BOOT button

`CMD_REBOOT_BOOTSEL` puts the device into its bootloader over USB. This matters
once the board is inside a closed case, where the button is unreachable.

```bash
cd tools && make
./xencmd 1f && sleep 3 && picotool load -x ../build/xenpad_one.uf2
```

Settings survive a reflash: they live in the last flash sector, which the image
does not touch.

## Tests

Three modules are deliberately free of any SDK dependency so they can be tested
without hardware. Two of the gesture tests exist because of defects found on a
real board.

```bash
cd test
cc -I../src -o test_gesture  test_gesture.c  ../src/gesture.c  && ./test_gesture
cc -I../src -o test_led      test_led.c      ../src/led.c      && ./test_led
cc -I../src -o test_settings test_settings.c ../src/settings.c && ./test_settings
```

## Tools

`tools/` holds small host-side probes used to verify the firmware without the
app — macOS only, no dependencies beyond the system frameworks.

| | |
|---|---|
| `xenprobe` | opens the vendor channel, decodes `RPT_INFO` |
| `xenlisten` | prints gestures in real time |
| `xencmd` | sends an arbitrary command in hex |
| `demo.py` | walks every LED mode |
| `keytest.html` | checks the keyboard interface in a browser |

`xenprobe.c` doubles as a reference for anyone writing their own host software:
same device filter, same 64-byte report handling.

## Protocol

`src/protocol.h` is the single source of truth: command codes, report layouts
and field offsets. It is written to be transcribed into another language byte
for byte.

Reports are always 64 bytes, unused bytes zero. An unknown command is ignored
silently — no reply, no reset.

`RPT_INFO` reports the fallback keymap the device is running, plus a flag saying
whether it has been written to flash. Host software needs both: the keys tell it
what is in effect, the flag tells it whether that would survive unplugging.
Without them a host cannot know what is on the device and has to write the
keymap on every start to be sure, which costs a flash erase each time.

The flag means "RAM has been touched since boot", not "RAM differs from flash" —
the device does not read the sector back to compare. Setting a key and then
setting it back still reports uncommitted. Erring towards one extra write is
cheaper than claiming something is stored when it is not.

## Notes for anyone reading the code

**F14 and F15 are unusable on macOS.** The system reserves them for screen
brightness and never delivers them to applications. The default layout is
therefore F13/F16/F17, and it took remapping a gesture to a plain letter to
prove it.

**The keyboard release report is not optional.** An early version sent the key
down and never released it: one click produced 748 auto-repeats and locked up
the machine's keyboard until the board was unplugged. In a text field the defect
is invisible, because F-keys print nothing.

**The double-click window is measured to the second press, not its release.**
Measuring to the release let the duration of the click eat into the window, and
a double click at a normal pace was read as two singles.

**Flash endurance shaped the design.** 100 000 erase cycles per sector, so the
keymap is written only on an explicit commit, never on every change, and the
write is verified by reading it back.

## USB identifiers

`0x1209:0xFEE1`

VID `0x1209` belongs to [pid.codes](https://pid.codes), the free sub-licence for
open source projects. PID `0xFEE1` is claimed for XENPAD One by
[pull request #1266](https://github.com/pidcodes/pidcodes.github.com/pull/1266)
and is not in use by anything else.

Firmware before 0.11 reported `0x4001`, an unclaimed number used while the
application was being prepared. If you flashed one of those builds, reflash — the
current image is the one host software looks for.

## Licence

Not one licence but three, and the split is deliberate.

**The firmware is GPL-3.0-or-later** — everything in `src/` except the file
below. Build on it and sell the result if you like; the licence has no quarrel
with money. What it asks is that whoever receives your modified firmware can
also receive its source. See [LICENSE](LICENSE).

**The protocol and the tools are MIT** — `src/protocol.h` and `tools/`.
Software that talks to the device must be free to carry any licence it wants,
proprietary included, and copyleft on a header full of wire formats would
reach into every program that merely opens the USB interface. Write your
integration under whatever terms suit you. See [LICENSES/MIT.txt](LICENSES/MIT.txt).

**One file is not ours** — `ws2812.pio` comes from Raspberry Pi's pico-examples
under BSD-3-Clause and keeps its original header.

[NOTICE](NOTICE) has the full map, and every file states its own terms in an
SPDX line at the top.

Releases up to v0.12 were MIT. That grant is not revoked: a copy obtained under
it stays under it.

### Commercial licence

ESSOTEC holds the copyright in full, so the GPL is an offer to you rather than
a constraint on us. If you want to ship modified XENPAD firmware in a product
without publishing your changes, that is available under a separate commercial
licence — write to hello@xenpads.com.

Contributions carry a licence grant that keeps this possible; see
[CONTRIBUTING.md](CONTRIBUTING.md) before sending a pull request.
