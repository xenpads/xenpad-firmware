# Probes — checking the firmware without the app

Four small tools used to verify the firmware on real hardware. No dependencies:
system frameworks only, no `hidapi`, no `node-hid`.

```bash
make            # builds xenprobe, xenlisten, xencmd
```

macOS only. The desktop app is a separate product; these exist so the firmware
can be exercised without it.

`xenprobe.c` doubles as a reference for anyone writing their own host software:
the same device filter by VID/PID/usage page, the same 64-byte report handling.

---

## `xenprobe` — is the channel alive

Opens the vendor interface, runs `CMD_GET_INFO` and `CMD_PING`, toggles
`CMD_SET_DIVERT` on and off, and decodes `RPT_INFO` field by field.

```
$ ./xenprobe
[+] vendor interface opened, no Input Monitoring prompt
>>> command 0x11 arg=0 -> OK
    RPT_INFO:
      fw          = 0.10
      serial      = 53032847485C589C
      product_id  = 0x01
```

No line about Input Monitoring means the device was not found: check that the
board is not sitting in its bootloader and that the PID matches
`usb_descriptors.c`.

## `xenlisten` — gestures in real time

Sets `divert = 1`, prints incoming `RPT_EVENT` for 75 seconds, then restores
`divert = 0` and reports a count per gesture. While it runs the keyboard
interface stays silent, so no key can get stuck.

## `xencmd` — any command

Bytes in hex, zero-padded to 64.

```bash
./xencmd 1f            # CMD_REBOOT_BOOTSEL — bootloader, no BOOT button needed
./xencmd 10 01         # CMD_SET_DIVERT, click only
./xencmd 14 02 00 05   # CMD_SET_FALLBACK: gesture 2, no modifiers, keycode 'b'
```

Reflashing without opening the case:

```bash
./xencmd 1f && sleep 3 && picotool load -x ../build/xenpad_one.uf2
```

## `demo.py` — every LED mode

Walks the indication through alert, notice, ttl, strobe, identify and quiet
hours. Needs `xencmd` built.

## `keytest.html` — the keyboard interface

A page for the browser: catches `keydown` and `keyup`, counts auto-repeats and
ticks off the three gestures. Needed because F-keys print no characters, so a
text field proves nothing.

A red banner saying auto-repeat arrived means the firmware never sent the key
release report and the key is stuck — exactly how that defect was found in
version 0.1.

**Note:** macOS reserves F14 and F15 for screen brightness and never delivers
them to the browser. That is why the default layout is F13/F16/F17.
