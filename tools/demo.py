#!/usr/bin/env python3
"""Walks the XenPad LED through every mode.

Drives CMD_SET_STATE and its neighbours; needs ./xencmd built (run make).

    python3 demo.py

Doubles as a storyboard for a demo clip: scene one is an alert, cleared by a
press of the button.
"""
import subprocess
import sys
import time

XENCMD = "./xencmd"


def cmd(*bytes_hex, note=""):
    args = [XENCMD] + list(bytes_hex)
    r = subprocess.run(args, capture_output=True, text=True)
    if r.returncode != 0:
        print(f"  [!] failed: {r.stdout.strip()} {r.stderr.strip()}")
        sys.exit(1)
    if note:
        print(f"  {note}")


def scene(seconds, title):
    print(f"\n[{seconds:>2} s] {title}")


# 0x17 = CMD_SET_STATE: mode r g b level period priority ttl
# modes: 0=off 1=solid 2=breathe 3=blink 4=strobe

scene(10, "CRITICAL ALERT — red pulse. Press the button and it clears.")
cmd("17", "02", "ff", "00", "00", "ff", "14", "02", "00")
time.sleep(10)

scene(6, "ORDINARY NOTICE — blue blink, lower priority.")
cmd("19")                                    # CLEAR_STATE
cmd("17", "03", "00", "40", "ff", "ff", "10", "01", "00")
time.sleep(6)

scene(6, "TTL — green, clears itself after 3 s with no command at all.")
cmd("17", "01", "00", "ff", "00", "ff", "00", "01", "03")
time.sleep(6)

scene(6, "STROBE — the angriest one, for 'everything is on fire'.")
cmd("17", "04", "ff", "20", "00", "ff", "08", "02", "00")
time.sleep(6)

scene(5, "IDENTIFY — white blink: 'this one, out of the three plugged in'.")
cmd("12", "1e")
time.sleep(5)

scene(8, "QUIET HOURS — the same red pulse with the ceiling lowered.")
cmd("18", "01", "0c")                        # SET_QUIET on, ceiling 12
cmd("17", "02", "ff", "00", "00", "ff", "14", "02", "00")
time.sleep(8)

scene(0, "Back to resting.")
cmd("18", "00", "ff")                        # quiet hours off
cmd("19")                                    # CLEAR_STATE
print("\ndone — back to dim blue")
