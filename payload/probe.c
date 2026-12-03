#include "runtime.h"
#include "soc.h"
#include "lcd.h"
#include "i2c.h"
#include "wheel.h"

void *memcpy(void *d, const void *s, unsigned n);
void *memset(void *d, int c, unsigned n);
void *memcpy(void *d, const void *s, unsigned n) { u8 *a = d; const u8 *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, unsigned n) { u8 *a = d; while (n--) *a++ = (u8)c; return d; }

static const u8 font3x5[][5] = {
    {7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},{5,5,7,1,1},
    {7,4,7,1,7},{7,4,7,5,7},{7,1,1,1,1},{7,5,7,5,7},{7,5,7,1,7},
};
static void glyph(u16 x, u16 y, u32 d, u16 c) {
    for (u16 r = 0; r < 5; r++) for (u16 k = 0; k < 3; k++)
        if (font3x5[d][r] & (4 >> k)) lcd_fill_run(x + k * 3, y + r * 3, x + k * 3 + 2, y + r * 3 + 2, c);
}
static u16 number(u16 x, u16 y, u32 v, u16 c) {
    u8 dg[10]; int n = 0;
    do { dg[n++] = (u8)(v % 10); v /= 10; } while (v && n < 10);
    for (int i = n - 1; i >= 0; i--) { glyph(x, y, dg[i], c); x += 12; }
    return x;
}
static u16 rowy(int r) { return (u16)(6 + r * 26); }
static void label(int r, u16 c) { lcd_fill_run(4, rowy(r), 18, rowy(r) + 14, c); }

static inline u32 now_us(void) { return REG(TIMER_USEC); }

#define FB  ((u16 *)0x08200000)
#define SRC ((u32 *)0x08300000)
#define DST ((u32 *)0x08340000)
#define TTB ((u32 *)0x09F00000)

static u32 t_copy(void) {
    u32 t = now_us();
    volatile u32 *s = SRC, *d = DST;
    for (u32 i = 0; i < 38400; i++) d[i] = s[i];
    return now_us() - t;
}
static u32 t_loop(void) {
    u32 t = now_us();
    for (volatile u32 i = 0; i < 1000000; i++) {}
    return now_us() - t;
}
static u32 t_blit(void) {
    u32 t = now_us();
    lcd_blit(0, 0, SCREEN_W, SCREEN_H, FB);
    return now_us() - t;
}

static u32 cp15_ctrl(void) { u32 v; __asm__ volatile("mrc p15, 0, %0, c1, c0, 0" : "=r"(v)); return v; }

static void mmu_on(void) {
    for (u32 i = 0; i < 4096; i++) {
        u32 d = (i << 20) | (3u << 10) | (1u << 4) | 2u;
        if ((i >= 0x080 && i < 0x0A0) || i == 0x220) d |= 0xC;
        TTB[i] = d;
    }
    u32 z = 0;
    __asm__ volatile(
        "mcr p15, 0, %0, c7, c7, 0\n"
        "mcr p15, 0, %0, c7, c10, 4\n"
        "mcr p15, 0, %0, c8, c7, 0\n"
        "mcr p15, 0, %1, c2, c0, 0\n"
        "mcr p15, 0, %2, c3, c0, 0\n"
        :: "r"(z), "r"((u32)TTB), "r"(0xFFFFFFFFu) : "memory");
    u32 c = cp15_ctrl() | 1u | (1u << 2) | (1u << 12);
    __asm__ volatile("mcr p15, 0, %0, c1, c0, 0\n nop\n nop\n nop" :: "r"(c) : "memory");
}

int main(void) {
    gpio_preinit_nano3g();
    timer_us_init();
    if (!i2c_init()) for (;;) delay_ms(1000);
    pmu_preinit_rails();
    bl_off();
    delay_ms(30);
    if (!lcd_cold_start()) { bl_on(); for (;;) delay_ms(1000); }

    for (u32 i = 0; i < 76800; i++) FB[i] = (u16)((i % 320) * 0x41 / 5);
    for (u32 i = 0; i < 38400; i++) SRC[i] = i * 2654435761u;

    u32 tfill = now_us(); lcd_fill(0x0000); tfill = now_us() - tfill;
    bl_on();
    u32 tblit = t_blit();
    u32 tcopy = t_copy(), tloop = t_loop();
    u32 c = cp15_ctrl();

    u8 rtc[6] = {0};
    for (u32 i = 0; i < 6; i++) pmu_read((u8)(0x40 + i), &rtc[i]);
    rtc[0] &= ~0x40u;

    u32 sum = 0;
    for (u32 s = 0; s < 4; s++) {
        pmu_write(0x30, 0x24 | 0x08);
        for (u32 k = 0; k < 20; k++) { delay_us(50); u8 v = 0xFF; pmu_read(0x30, &v); if (!(v & 0x08)) break; }
        u8 hi = 0, lo = 0; pmu_read(0x32, &hi); pmu_read(0x31, &lo);
        sum += ((u32)hi << 2) | (lo & 3u);
    }
    pmu_write(0x30, 0x20);
    u8 sa = 0, sb = 0; pmu_read(PMU_REG_STATUSA, &sa); pmu_read(PMU_REG_STATUSB, &sb);

    if (!(c & 1)) mmu_on();
    u32 tcopy2 = t_copy(), tloop2 = t_loop(), tblit2 = t_blit();

    lcd_fill(0x0841);
    label(0, 0xFFFF);
    u16 x = number(26, rowy(0), (c & 1) * 100 + ((c >> 2) & 1) * 10 + ((c >> 12) & 1), 0xFFFF);
    number(x + 18, rowy(0), c & 0xFFFF, 0xFFFF);
    label(1, 0xF800); number(26, rowy(1), tfill, 0xFFFF);
    label(2, 0x07E0); number(26, rowy(2), tblit, 0xFFFF);
    label(3, 0x001F); number(26, rowy(3), tcopy, 0xFFFF);
    label(4, 0x8410); number(26, rowy(4), tloop, 0xFFFF);
    label(5, 0xFFE0);
    x = number(26, rowy(5), rtc[5] * 100000000u + rtc[4] * 1000000u + rtc[3] * 10000u + rtc[2] * 100u + rtc[1], 0xFFFF);
    number(x + 18, rowy(5), rtc[0], 0xFFFF);
    label(6, 0x07FF);
    x = number(26, rowy(6), 2500 + (sum / 4) * 2000 / 1023, 0xFFFF);
    x = number(x + 18, rowy(6), sa, 0xFFFF);
    number(x + 18, rowy(6), sb, 0xFFFF);
    label(7, 0xF81F);
    x = number(26, rowy(7), tcopy2, 0xFFFF);
    number(x + 18, rowy(7), tloop2, 0xFFFF);
    label(8, 0xFC00); number(26, rowy(8), tblit2, 0xFFFF);
    x = number(26 + 140, rowy(8), cp15_ctrl() & 0xFFFF, 0xFFFF);

    wheel_state_t w; wheel_init(&w);
    u32 held = 0;
    for (;;) {
        delay_ms(20); wheel_poll(&w);
        if (w.buttons & BTN_PLAY) { if ((held += 20) >= 1500) { lcd_sleep(); pmu_power_off(); } } else held = 0;
    }
}
