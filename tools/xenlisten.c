/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 ESSOTEC
 *
 * Deliberately permissive, unlike the rest of the firmware. This file defines
 * the wire protocol, and host software must be free to implement it under any
 * licence, proprietary included. Copyleft here would reach into every program
 * that merely talks to the device, which is not what the GPL on the firmware
 * is meant to do.
 */

// Listens for XenPad gestures: sets divert=1, prints RPT_EVENT, restores 0.
// clang -framework IOKit -framework CoreFoundation -o xenlisten xenlisten.c
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hid/IOHIDManager.h>
#include <stdio.h>

#define VID 0x1209
#define PID 0xFEE1
#define USAGE_PAGE 0xFF00
#define RPT 64
#define LISTEN_SECONDS 75.0

static IOHIDDeviceRef dev = NULL;
static uint8_t inbuf[RPT];
static int n_single, n_double, n_hold, n_other;

static const char *gname(uint8_t g) {
    switch (g) { case 1: return "SINGLE"; case 2: return "DOUBLE"; case 3: return "HOLD"; }
    return "???";
}

static void on_report(void *c, IOReturn r, void *s, IOHIDReportType t,
                      uint32_t rid, uint8_t *rep, CFIndex len) {
    (void)c; (void)r; (void)s; (void)t; (void)rid; (void)len;
    if (rep[0] != 0x01) return;
    uint32_t up = rep[3] | (rep[4] << 8) | (rep[5] << 16) | ((uint32_t)rep[6] << 24);
    switch (rep[1]) {
        case 1: n_single++; break;
        case 2: n_double++; break;
        case 3: n_hold++; break;
        default: n_other++; break;
    }
    printf("  RPT_EVENT  gesture=%-6s button=%u  uptime=%u ms\n",
           gname(rep[1]), rep[2], up);
    fflush(stdout);
}

static void found(void *c, IOReturn r, void *s, IOHIDDeviceRef d) {
    (void)c; (void)r; (void)s;
    if (dev) return;
    dev = d;
    IOHIDDeviceRegisterInputReportCallback(d, inbuf, RPT, on_report, NULL);

    uint8_t out[RPT] = {0};
    out[0] = 0x10; out[1] = 1;                       // CMD_SET_DIVERT 1
    IOHIDDeviceSetReport(d, kIOHIDReportTypeOutput, 0, out, RPT);
    printf("[+] divert=1 — keyboard is silent, listening for %.0f s\n", LISTEN_SECONDS);
    printf("    press: single, double, hold (>0.6 s)\n\n");
    fflush(stdout);
}

int main(void) {
    IOHIDManagerRef mgr = IOHIDManagerCreate(kCFAllocatorDefault, kIOHIDOptionsTypeNone);
    int vid = VID, pid = PID, page = USAGE_PAGE;
    CFMutableDictionaryRef m = CFDictionaryCreateMutable(kCFAllocatorDefault, 3,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(m, CFSTR(kIOHIDVendorIDKey), CFNumberCreate(NULL, kCFNumberIntType, &vid));
    CFDictionarySetValue(m, CFSTR(kIOHIDProductIDKey), CFNumberCreate(NULL, kCFNumberIntType, &pid));
    CFDictionarySetValue(m, CFSTR(kIOHIDPrimaryUsagePageKey), CFNumberCreate(NULL, kCFNumberIntType, &page));
    IOHIDManagerSetDeviceMatching(mgr, m);
    IOHIDManagerRegisterDeviceMatchingCallback(mgr, found, NULL);
    IOHIDManagerScheduleWithRunLoop(mgr, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
    if (IOHIDManagerOpen(mgr, kIOHIDOptionsTypeNone) != kIOReturnSuccess) {
        printf("[-] could not open the HID device\n"); return 1;
    }

    CFRunLoopRunInMode(kCFRunLoopDefaultMode, LISTEN_SECONDS, false);

    if (dev) {
        uint8_t out[RPT] = {0};
        out[0] = 0x10; out[1] = 0;                   // CMD_SET_DIVERT 0
        IOHIDDeviceSetReport(dev, kIOHIDReportTypeOutput, 0, out, RPT);
    }
    printf("\n=== RESULT ===\n  single=%d  double=%d  hold=%d  other=%d\n",
           n_single, n_double, n_hold, n_other);
    printf("  divert restored to 0\n");
    return 0;
}