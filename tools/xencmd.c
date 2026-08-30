/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 ESSOTEC
 *
 * Deliberately permissive, unlike the rest of the firmware. This file defines
 * the wire protocol, and host software must be free to implement it under any
 * licence, proprietary included. Copyleft here would reach into every program
 * that merely talks to the device, which is not what the GPL on the firmware
 * is meant to do.
 */

// Sends an arbitrary command to the XenPad vendor interface.
//   ./xencmd 14 02 00 05     -> CMD_SET_FALLBACK, gesture 2, mod 0, keycode 0x05
// clang -framework IOKit -framework CoreFoundation -o xencmd xencmd.c
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hid/IOHIDManager.h>
#include <stdio.h>
#include <stdlib.h>

static IOHIDDeviceRef dev = NULL;

static void found(void *c, IOReturn r, void *s, IOHIDDeviceRef d) {
    (void)c; (void)r; (void)s;
    if (!dev) dev = d;
}

int main(int argc, char **argv) {
    if (argc < 2) { printf("expects command bytes in hex\n"); return 2; }

    IOHIDManagerRef mgr = IOHIDManagerCreate(kCFAllocatorDefault, kIOHIDOptionsTypeNone);
    int vid = 0x1209, pid = 0xFEE1, page = 0xFF00;
    CFMutableDictionaryRef m = CFDictionaryCreateMutable(kCFAllocatorDefault, 3,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(m, CFSTR(kIOHIDVendorIDKey), CFNumberCreate(NULL, kCFNumberIntType, &vid));
    CFDictionarySetValue(m, CFSTR(kIOHIDProductIDKey), CFNumberCreate(NULL, kCFNumberIntType, &pid));
    CFDictionarySetValue(m, CFSTR(kIOHIDPrimaryUsagePageKey), CFNumberCreate(NULL, kCFNumberIntType, &page));
    IOHIDManagerSetDeviceMatching(mgr, m);
    IOHIDManagerRegisterDeviceMatchingCallback(mgr, found, NULL);
    IOHIDManagerScheduleWithRunLoop(mgr, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
    IOHIDManagerOpen(mgr, kIOHIDOptionsTypeNone);
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 1.5, false);

    if (!dev) { printf("[-] XenPad not found\n"); return 1; }

    uint8_t out[64] = {0};
    int n = argc - 1; if (n > 64) n = 64;
    for (int i = 0; i < n; i++) out[i] = (uint8_t)strtol(argv[i + 1], NULL, 16);

    IOReturn r = IOHIDDeviceSetReport(dev, kIOHIDReportTypeOutput, 0, out, 64);
    printf("sent:");
    for (int i = 0; i < n; i++) printf(" %02X", out[i]);
    printf("  -> %s\n", r == kIOReturnSuccess ? "OK" : "FAILED");
    return r == kIOReturnSuccess ? 0 : 1;
}