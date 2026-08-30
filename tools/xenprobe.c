/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 ESSOTEC
 *
 * Deliberately permissive, unlike the rest of the firmware. This file defines
 * the wire protocol, and host software must be free to implement it under any
 * licence, proprietary included. Copyleft here would reach into every program
 * that merely talks to the device, which is not what the GPL on the firmware
 * is meant to do.
 */

// Probe for the XenPad One vendor interface.
// clang -framework IOKit -framework CoreFoundation -o xenprobe xenprobe.c
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hid/IOHIDManager.h>
#include <stdio.h>
#include <string.h>

#define VID 0x1209
#define PID 0xFEE1
#define USAGE_PAGE 0xFF00
#define RPT 64

static IOHIDDeviceRef dev = NULL;
static uint8_t inbuf[RPT];

static void dump(const char *tag, const uint8_t *b, int n) {
    printf("%s", tag);
    for (int i = 0; i < n; i++) printf("%02X ", b[i]);
    printf("\n");
}

static void on_report(void *ctx, IOReturn res, void *sender, IOHIDReportType type,
                      uint32_t rid, uint8_t *report, CFIndex len) {
    (void)ctx; (void)res; (void)sender; (void)type; (void)rid;
    printf("\n<<< INPUT REPORT (%ld bytes)\n", (long)len);
    dump("    hex[0..27]: ", report, len < 28 ? (int)len : 28);

    if (report[0] == 0x02) {
        char serial[17] = {0};
        memcpy(serial, report + 4, 16);
        printf("    RPT_INFO:\n");
        printf("      fw          = %u.%u\n", report[1], report[2]);
        printf("      diverted    = %u\n", report[3]);
        printf("      serial      = %s\n", serial);
        printf("      product_id  = 0x%02X\n", report[20]);
        printf("      hw_rev      = 0x%02X\n", report[21]);
        printf("      unit_number = %u\n", report[22] | (report[23] << 8));
        printf("      edition     = %u\n", report[24] | (report[25] << 8));
        if (report[1] > 0 || report[2] >= 12) {   /* keymap added in 0.12 */
            static const char *g[] = {"single", "double", "hold  "};
            for (int i = 0; i < 3; i++)
                printf("      key %s  = mod 0x%02X  code 0x%02X\n",
                       g[i], report[26 + i * 2], report[27 + i * 2]);
            printf("      uncommitted = %s\n", report[32] ? "yes" : "no");
        }
    } else if (report[0] == 0x01) {
        printf("    RPT_EVENT: gesture=%u button=%u\n", report[1], report[2]);
    }
    fflush(stdout);
}

static void found(void *ctx, IOReturn res, void *sender, IOHIDDeviceRef d) {
    (void)ctx; (void)res; (void)sender;
    if (dev) return;
    dev = d;
    printf("[+] vendor interface opened, no Input Monitoring prompt\n");
    IOHIDDeviceRegisterInputReportCallback(d, inbuf, RPT, on_report, NULL);
}

static void send_cmd(uint8_t cmd, uint8_t arg) {
    uint8_t out[RPT] = {0};
    out[0] = cmd;
    out[1] = arg;
    IOReturn r = IOHIDDeviceSetReport(dev, kIOHIDReportTypeOutput, 0, out, RPT);
    printf("\n>>> command 0x%02X arg=%u -> %s\n", cmd, arg,
           r == kIOReturnSuccess ? "OK" : "FAILED");
    fflush(stdout);
}

static void step(CFRunLoopTimerRef t, void *info) {
    (void)t;
    static int n = 0;
    if (!dev) { printf("[-] device not found\n"); CFRunLoopStop(CFRunLoopGetCurrent()); return; }
    switch (n++) {
        case 0: send_cmd(0x11, 0); break;               // CMD_GET_INFO
        case 1: send_cmd(0x16, 0); break;               // CMD_PING
        case 2: send_cmd(0x10, 1); break;               // CMD_SET_DIVERT 1
        case 3: send_cmd(0x11, 0); break;               // GET_INFO — expect diverted=1
        case 4: send_cmd(0x10, 0); break;               // CMD_SET_DIVERT 0
        case 5: send_cmd(0x11, 0); break;               // GET_INFO — expect diverted=0
        default: CFRunLoopStop(CFRunLoopGetCurrent());
    }
    (void)info;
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
        printf("[-] IOHIDManagerOpen failed\n");
        return 1;
    }

    CFRunLoopTimerContext tc = {0};
    CFRunLoopTimerRef t = CFRunLoopTimerCreate(kCFAllocatorDefault,
        CFAbsoluteTimeGetCurrent() + 0.6, 0.6, 0, 0, step, &tc);
    CFRunLoopAddTimer(CFRunLoopGetCurrent(), t, kCFRunLoopDefaultMode);

    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 8.0, false);
    printf("\n[done]\n");
    return 0;
}