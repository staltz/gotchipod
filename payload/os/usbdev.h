/*
 * Derived from Rockbox firmware/drivers/usb-designware.c and
 * firmware/target/arm/s5l8702/usb-s5l8702.c (GPL-2.0-or-later; see usbdev.c).
 * Modified 2026 for GotchiPod.
 */

#ifndef TAMA_USBDEV_H
#define TAMA_USBDEV_H
#include "base.h"

typedef struct {
    u32 polls, work_polls;
    u32 work_us_total, work_us_max;
    u32 vbus_checks, vbus_us_max;
    u32 resets, enums, setups, stalls;
    u32 rx_bytes, tx_bytes, tx_drops, tx_timeouts, rx_timeouts;
    u32 errors;
} usb_stats_t;

void usb_init(void);
void usb_poll(void);
int usb_connected(void);
int usb_configured(void);
int usb_powered(void);

int usb_cdc_read(u8 *p, int max);
int usb_cdc_write(const u8 *p, u32 n);
void usb_cdc_drain(void);
int usb_cdc_raw_read(void *dst, u32 len, u32 timeout_ms);

void usb_shutdown(void);
void usb_resume(void);
void usb_recover(void);

const usb_stats_t *usb_stats(void);
int usb_status_line(char *buf, int n);
const char *usb_state_name(void);

int plat_usb_vbus(void);

#endif
