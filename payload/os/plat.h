#ifndef TAMA_PLAT_H
#define TAMA_PLAT_H
#include "base.h"

enum { BTN_C = 1, BTN_M = 2, BTN_PREV = 4, BTN_NEXT = 8, BTN_P = 16 };

typedef struct {
    u32 held;
    u32 pressed;
    u32 released;
    int wheel;
    int touching;
} input_t;

typedef struct { int year, month, day, hour, min, sec; } datetime_t;

void plat_init(void);
u8 *plat_heap(u32 *size);
const u8 *plat_assets(u32 *size);
u32 plat_ms(void);
u32 plat_us(void);
void plat_wait_until(u32 ms);
void plat_input(input_t *in);
void plat_present(const u16 *fb, int x, int y, int w, int h);
void plat_present_rects(const u16 *fb, const u16 (*r)[4], int n);
int plat_present_poll(void);
void plat_present_wait(void);
int plat_present_stats(char *buf, int max);
int plat_rtc_get(datetime_t *t);
void plat_rtc_set(const datetime_t *t);
void plat_battery(int *mv, int *usb, int *charging);
void plat_backlight(int level);
void plat_display(int on);
int plat_hold(void);
void plat_power_off(void);
int plat_debug(char *buf, int n);

int plat_save_load(u8 *buf, int max);
void plat_save_store(const u8 *buf, int n);
int plat_art_open(u32 *size, const char **why);
int plat_art_read(u32 off, void *dst, u32 len);

int plat_audio_ready(void);
void plat_audio_pump(void);
void plat_click(void);

void plat_save_flush(int force);
int plat_save_status(char *buf, int n);

#endif
