#include "../runtime.h"
#include "../soc.h"
#include "../lcd.h"
#include "../i2c.h"
#include "../wheel.h"
#include "plat.h"
#include "os.h"
#include "audio.h"
#include "assets.h"
#if TAMA_USB
#include "dbgdev.h"
#include "usbdev.h"
#endif

#ifndef TAMA_WFI
#define TAMA_WFI 1
#endif

#define HEAP_START 0x08800000u
#define HEAP_END   0x09E00000u

extern const u8 assets_start[], assets_end[];
static wheel_state_t wheel;
static u32 wheel_acc_pressed, wheel_acc_released;
static s32 wheel_acc_delta;
static void wheel_drain(void) {
    wheel_poll(&wheel);
    wheel_acc_pressed |= wheel.pressed;
    wheel_acc_released |= wheel.released;
    wheel_acc_delta += wheel.wheel_delta;
}
static u32 last_us, ms_acc, us_rem;
static void ld_init(void);
static void ld_kill(void);

#define VIC_BASE0     0x38E00000u
#define VIC_BASE1     0x38E01000u
#define VIC_IRQSTATUS 0x00u
#define VIC_INTSELECT 0x0Cu
#define VIC_INTENABLE 0x10u
#define VIC_INTENCLR  0x14u
#define IRQ_TIMER32   7u
#define TFCON   (TIMER_BASE + 0xC0u)
#define TFCMD   (TIMER_BASE + 0xC4u)
#define TFDATA0 (TIMER_BASE + 0xC8u)
#define TFPRE   (TIMER_BASE + 0xD0u)
#define TSTAT   (TIMER_BASE + 0x118u)
#define TF_FLAG      (1u << 16)
#define TF_CLEAR_ALL (7u << 16)

static int idle_wfi;

static void wfi_once(void) { __asm__ volatile("mcr p15, 0, %0, c7, c0, 4" : : "r"(0) : "memory"); }

static void tf_start(u32 us) {
    REG(TFCMD) = 0;
    REG(TFDATA0) = us * 12u;
    REG(TFCMD) = 2u;
    REG(TSTAT) = TF_CLEAR_ALL;
    REG(TFCMD) = 1u;
}
static void tf_stop(void) { REG(TFCMD) = 0; REG(TSTAT) = TF_CLEAR_ALL; }

static void idle_init(void) {
#if TAMA_WFI
    REG(VIC_BASE0 + VIC_INTENCLR) = 0xFFFFFFFFu;
    REG(VIC_BASE1 + VIC_INTENCLR) = 0xFFFFFFFFu;
    REG(VIC_BASE0 + VIC_INTSELECT) = 0;
    REG(VIC_BASE1 + VIC_INTSELECT) = 0;
    REG(TFPRE) = 0;
    REG(TFCON) = (1u << 12) | (4u << 8) | (1u << 6);
    REG(VIC_BASE0 + VIC_INTENABLE) = 1u << IRQ_TIMER32;
    tf_start(1000);
    int ok = 0;
    u32 t0 = REG(TIMER_USEC);
    while ((u32)(REG(TIMER_USEC) - t0) < 5000u)
        if ((REG(TSTAT) & TF_FLAG) && (REG(VIC_BASE0 + VIC_IRQSTATUS) & (1u << IRQ_TIMER32))) { ok = 1; break; }
    tf_stop();
    if (!ok) REG(VIC_BASE0 + VIC_INTENCLR) = 1u << IRQ_TIMER32;
    idle_wfi = ok;
#endif
}

static void idle_sleep_us(u32 us) {
    if (us < 100u) return;
    tf_start(us);
    u32 t0 = REG(TIMER_USEC);
    while (!(REG(TSTAT) & TF_FLAG)) {
        if ((u32)(REG(TIMER_USEC) - t0) > us + 3000u) break;
        wfi_once();
#if TAMA_USB
        dbgdev_poll();
#endif
    }
    tf_stop();
}

static u32 ttbr(void) { u32 v; __asm__ volatile("mrc p15, 0, %0, c2, c0, 0" : "=r"(v)); return v & ~0x3FFFu; }
static u32 cp15_ctrl(void) { u32 v; __asm__ volatile("mrc p15, 0, %0, c1, c0, 0" : "=r"(v)); return v; }

void plat_init(void) {
    gpio_preinit_nano3g();
    timer_us_init();
    i2c_init();
    pmu_preinit_rails();
    bl_off();
    delay_ms(30);
    lcd_cold_start();
    lcd_fill(0xFFBC);
    bl_on();
    wheel_init(&wheel);
    last_us = REG(TIMER_USEC);
    idle_init();
    ld_init();
#if TAMA_USB
    dbgdev_init();
#endif
}

u8 *plat_heap(u32 *size) {
    u32 end = HEAP_END, t = ttbr();
    if (t >= HEAP_START && t < end) end = t;
    *size = end - HEAP_START;
    return (u8 *)HEAP_START;
}

const u8 *plat_assets(u32 *size) { *size = (u32)(assets_end - assets_start); return assets_start; }

u32 plat_us(void) { return REG(TIMER_USEC); }

u32 plat_ms(void) {
    u32 now = REG(TIMER_USEC);
    us_rem += now - last_us;
    last_us = now;
    ms_acc += us_rem / 1000;
    us_rem %= 1000;
    return ms_acc;
}

#ifndef TAMA_AUDIO
#define TAMA_AUDIO 1
#endif

#define AU_VOL_MAX 0x70
#ifndef AU_VOL
#define AU_VOL     0x6A
#endif
#if AU_VOL > AU_VOL_MAX
#error "AU_VOL above the safety ceiling"
#endif

#define AU_GATE_DMAC0 25u
#define AU_GATE_I2S0  39u
#define CLKCON3       0x3C50000Cu
#define I2S_BASE      0x3CA00000u
#define I2S_CLKCON    (I2S_BASE + 0x00u)
#define I2S_TXCON     (I2S_BASE + 0x04u)
#define I2S_TXCOM     (I2S_BASE + 0x08u)
#define I2S_TXDB0     (I2S_BASE + 0x10u)
#define I2S_RXCON     (I2S_BASE + 0x30u)
#define I2S_CLKDIV    (I2S_BASE + 0x40u)
#define DMAC_BASE     0x38200000u
#define DMAC_INTTCCLR (DMAC_BASE + 0x08u)
#define DMAC_INTERRCLR (DMAC_BASE + 0x10u)
#define DMAC_CONFIG   (DMAC_BASE + 0x30u)
#define AU_CH         2u
#define DMA_CH(r)     (DMAC_BASE + 0x100u + 0x20u * AU_CH + (r))
#define DMA_SRC       DMA_CH(0x00u)
#define DMA_DEST      DMA_CH(0x04u)
#define DMA_LINK      DMA_CH(0x08u)
#define DMA_CONTROL   DMA_CH(0x0Cu)
#define DMA_CCONFIG   DMA_CH(0x10u)

#define AU_NB      8
#define AU_FR      512
#define AU_LOOK    6
#define AU_HOLD_US 3000000u
#define AU_DMA_CTRL (0x7424A000u | (u32)(AU_FR * 2))
#define AU_DMA_CFG  0x0A81u

typedef struct { u32 src, dst, link, ctl; } au_lli_t;
static s16 au_ring[AU_NB][AU_FR * 2] __attribute__((aligned(32)));
static au_lli_t au_lli[AU_NB] __attribute__((aligned(32)));

static int au_up, au_dead, au_codec, au_i2s_on, au_dma_on;
static int au_starting, au_stopping;
static u32 au_phase_t;
#define AU_SETTLE_US 40000u
#define AU_RAMP_US 20000u
static u32 au_cur, au_wp, au_idle_t, au_naks;
static u32 au_dirty;
static u32 au_sav0, au_sav1, au_savclk;

static void dcache_clean(const void *p, u32 n) {
    u32 a = (u32)p & ~31u, e = ((u32)p + n + 31u) & ~31u;
    for (; a < e; a += 32) __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" : : "r"(a) : "memory");
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4" : : "r"(0) : "memory");
}

static int wm_write(u32 reg, u32 val) {
    int ok = i2c_start(0x34, 0) && i2c_put((u8)((reg << 1) | ((val >> 8) & 1u))) && i2c_put((u8)(val & 0xFFu));
    i2c_stop();
    if (i2c_ready()) REG(IICSTAT) = 0;
    if (!ok) au_naks++;
    return ok;
}

static int au_cursor(void) {
    u32 a = REG(DMA_LINK);
    for (int i = 0; i < 4; i++) { u32 b = REG(DMA_LINK); if (b == a) break; a = b; }
    u32 off = (a & ~3u) - (u32)&au_lli[0];
    if ((off & 15u) || (off >> 4) >= AU_NB) return -1;
    return (int)(((off >> 4) + AU_NB - 1) & (AU_NB - 1));
}

static void au_hw_down(void) {
    if (au_codec && !(au_stopping && (u32)(REG(TIMER_USEC) - au_phase_t) >= AU_RAMP_US)) {
        wm_write(0x05, 0x008);
        if (au_dma_on) delay_ms(20);
    }
    if (au_codec) {
        wm_write(0x1A, 0x000);
        wm_write(0x19, 0x000);
    }
    REG(DMA_CCONFIG) = 0;
    REG(DMAC_INTTCCLR) = 1u << AU_CH;
    REG(DMAC_INTERRCLR) = 1u << AU_CH;
    if (au_i2s_on) REG(I2S_TXCOM) = 0xAu;
    if (au_dma_on || au_i2s_on) REG(CLKCON3) = (REG(CLKCON3) & ~0xFFFFu) | (au_savclk & 0xFFFFu);
    u32 b0 = 1u << (AU_GATE_DMAC0 & 31u), b1 = 1u << (AU_GATE_I2S0 & 31u);
    REG(CLK_PWRCON0) = (REG(CLK_PWRCON0) & ~b0) | (au_sav0 & b0);
    REG(CLK_PWRCON1) = (REG(CLK_PWRCON1) & ~b1) | (au_sav1 & b1);
    au_up = au_codec = au_i2s_on = au_dma_on = 0;
    au_starting = au_stopping = 0;
    au_dirty = 0;
}

static int au_hw_up(void) {
    au_sav0 = REG(CLK_PWRCON0); au_sav1 = REG(CLK_PWRCON1); au_savclk = REG(CLKCON3);
    au_naks = 0; au_cur = au_wp = 0; au_dirty = 0;
    clockgate_enable(AU_GATE_DMAC0, 1);
    clockgate_enable(AU_GATE_I2S0, 1);

    REG(DMAC_CONFIG) = 1;
    REG(DMA_CCONFIG) = 0;
    REG(DMAC_INTTCCLR) = 1u << AU_CH;
    REG(DMAC_INTERRCLR) = 1u << AU_CH;

    REG(I2S_CLKCON) = 1;
    REG(I2S_TXCON) = 0x0B100001u;
    REG(I2S_CLKDIV) = 272u;
    REG(I2S_RXCON) = 0x1000u;
    if (REG(I2S_CLKDIV) != 272u) return 0;

    if (!wm_write(0x0F, 0x000)) return 0;
    au_codec = 1;
    wm_write(0x19, 0x0C0);
    wm_write(0x07, 0x042);
    wm_write(0x1A, 0x1E0);
    wm_write(0x22, 0x123);
    wm_write(0x25, 0x120);
    wm_write(0x24, 0x003);
    wm_write(0x43, 0x008);
    wm_write(0x18, 0x104);
    wm_write(0x1B, 0x040);
    REG(CLKCON3) = (REG(CLKCON3) & ~0xFFFFu) | 0x8000u;
    delay_us(100);
    REG(CLKCON3) &= ~0x8000u;
    wm_write(0x08, 0x123);
    wm_write(0x02, 0x080u | AU_VOL);
    wm_write(0x03, 0x180u | AU_VOL);

    for (int b = 0; b < AU_NB; b++) {
        for (int i = 0; i < AU_FR * 2; i++) au_ring[b][i] = 0;
        au_lli[b].src = (u32)au_ring[b];
        au_lli[b].dst = I2S_TXDB0;
        au_lli[b].link = (u32)&au_lli[(b + 1) & (AU_NB - 1)];
        au_lli[b].ctl = AU_DMA_CTRL;
    }
    dcache_clean(au_ring, sizeof au_ring);
    dcache_clean(au_lli, sizeof au_lli);
    REG(DMA_SRC) = au_lli[0].src;
    REG(DMA_DEST) = au_lli[0].dst;
    REG(DMA_LINK) = au_lli[0].link;
    REG(DMA_CONTROL) = au_lli[0].ctl;
    if (REG(DMA_LINK) != au_lli[0].link) return 0;
    REG(DMA_CCONFIG) = AU_DMA_CFG;
    au_dma_on = 1;
    REG(I2S_TXCOM) = 0x6u;
    au_i2s_on = 1;

    au_starting = 1;
    au_phase_t = REG(TIMER_USEC);
    return 1;
}

static int au_hw_up_finish(void) {
    if (au_cursor() <= 0) return 0;
    wm_write(0x05, 0x000);
    au_starting = 0;
    au_up = 1;
    return 1;
}

static void au_fail(void) {
    au_hw_down();
    au_dead = 1;
    audio_clear();
}

#define GPIO_CMD (GPIO_BASE + 0x200)
void plat_click(void) {
    u32 pc = REG(GPIO_PCON(0));
    REG(GPIO_PCON(0)) = (pc & 0x00FFFFFFu) | 0x53000000u;
    u32 t = REG(TIMER_USEC);
    for (int i = 0; i < 6; i++) {
        REG(GPIO_CMD) = (i & 1) ? 0x60Eu : 0x60Fu;
        t += 250;
        while ((s32)(REG(TIMER_USEC) - t) < 0) {}
    }
    REG(GPIO_CMD) = 0x60Eu;
    REG(GPIO_PCON(0)) = (REG(GPIO_PCON(0)) & 0x00FFFFFFu) | 0xEE000000u;
}

int plat_audio_ready(void) { return TAMA_AUDIO && !au_dead; }

void plat_audio_pump(void) {
#if TAMA_AUDIO
    if (au_dead) return;
    int want = audio_wanted(), busy = audio_busy();
    if (!want) {
        if (au_up || au_starting || au_stopping) au_hw_down();
        if (busy) audio_clear();
        return;
    }
    if (au_stopping) {
        if (busy) { wm_write(0x05, 0x000); au_stopping = 0; au_idle_t = REG(TIMER_USEC); }
        else { if ((u32)(REG(TIMER_USEC) - au_phase_t) >= AU_RAMP_US) au_hw_down(); return; }
    }
    if (!au_up) {
        if (!au_starting) {
            if (!busy) return;
            if (!au_hw_up()) { au_fail(); return; }
            return;
        }
        if ((u32)(REG(TIMER_USEC) - au_phase_t) < AU_SETTLE_US) return;
        if (!au_hw_up_finish()) { au_fail(); return; }
        au_idle_t = REG(TIMER_USEC);
    }
    u32 now = REG(TIMER_USEC);
    int c = au_cursor();
    if (c < 0) { au_fail(); return; }
    au_cur += ((u32)c - au_cur) & (AU_NB - 1);
    if (busy) au_idle_t = now;
    else if ((u32)(now - au_idle_t) > AU_HOLD_US) { wm_write(0x05, 0x008); au_stopping = 1; au_phase_t = now; return; }

    if ((s32)(au_wp - au_cur) < 2) au_wp = au_cur + 2;
    if (busy && (s32)(au_wp - au_cur) > 2) {
        int silent = 1;
        for (u32 b = au_cur + 2; b != au_wp; b++) if (au_dirty & (1u << (b & (AU_NB - 1)))) { silent = 0; break; }
        if (silent) au_wp = au_cur + 2;
    }
    u32 live = (s32)(au_wp - au_cur) > 0 ? au_wp - au_cur : 0;
    for (u32 s = 0; s < AU_NB; s++) {
        if (!(au_dirty & (1u << s)) || (((s - au_cur) & (AU_NB - 1)) < live)) continue;
        for (int i = 0; i < AU_FR * 2; i++) au_ring[s][i] = 0;
        dcache_clean(au_ring[s], sizeof au_ring[s]);
        au_dirty &= ~(1u << s);
    }
    if (busy) {
        while ((s32)(au_wp - au_cur) < AU_LOOK) {
            u32 s = au_wp & (AU_NB - 1);
            if (audio_mix(au_ring[s], AU_FR)) {
                au_dirty |= 1u << s;
                dcache_clean(au_ring[s], sizeof au_ring[s]);
            }
            au_wp++;
        }
    }
#endif
}

void plat_wait_until(u32 ms) {
    for (;;) {
        int lcd_busy = plat_present_poll();
        plat_audio_pump();
#if TAMA_USB
        dbgdev_poll();
#endif
        wheel_drain();
        s32 rem = (s32)(ms - plat_ms());
        if (rem <= 0) return;
        if (!idle_wfi) continue;
        u32 us = (u32)rem * 1000u - us_rem;
        if (audio_busy() && us > 6000u) us = 6000u;
        if (us > 10000u) us = 10000u;
        if (lcd_busy && us > 250u) us = 250u;
        idle_sleep_us(us);
    }
}

void plat_input(input_t *in) {
    wheel_drain();
    u32 h = 0, p = 0, r = 0;
    static const u32 map[5][2] = { { BTN_SELECT, BTN_C }, { BTN_MENU, BTN_M }, { BTN_LEFT, BTN_PREV }, { BTN_RIGHT, BTN_NEXT }, { BTN_PLAY, BTN_P } };
    for (int i = 0; i < 5; i++) {
        if (wheel.buttons & map[i][0]) h |= map[i][1];
        if (wheel_acc_pressed & map[i][0]) p |= map[i][1];
        if (wheel_acc_released & map[i][0]) r |= map[i][1];
    }
    in->held = h; in->pressed = p; in->released = r;
    in->wheel = wheel_acc_delta;
    wheel_acc_pressed = wheel_acc_released = 0; wheel_acc_delta = 0;
    in->touching = wheel.touching;
#if TAMA_USB
    dbg_merge_input(in);
#endif
}

void plat_present(const u16 *fb, int x, int y, int w, int h) {
    plat_present_wait();
    lcd_begin_window((u16)x, (u16)y, (u16)(x + w - 1), (u16)(y + h - 1));
    for (int j = y; j < y + h; j++) {
        const u16 *p = fb + j * 320 + x;
        for (int i = 0; i < w; i++) {
            while (REG(LCD_STATUS) & LCD_ST_BUSY) {}
            REG(LCD_WDATA) = p[i];
        }
    }
    lcd_end_window();
}

#define LD_CH        4u
#define LD_REG(r)    (DMAC_BASE + 0x100u + 0x20u * LD_CH + (r))
#define LD_SRC       LD_REG(0x00u)
#define LD_DEST      LD_REG(0x04u)
#define LD_LINK      LD_REG(0x08u)
#define LD_CONTROL   LD_REG(0x0Cu)
#define LD_CCONFIG   LD_REG(0x10u)
#define LD_DMA_CTRL  0x74240000u
#define LD_DMA_CFG   0x08C1u
#define LD_MAXCOUNT  4095u
#define LD_RECTS     64
#define LD_LLIS      256

static au_lli_t ld_lli[LD_LLIS] __attribute__((aligned(32)));
static struct { u16 x, y, w, h; } ld_q[LD_RECTS];
static int ld_n, ld_i, ld_busy, ld_ok;
static const u16 *ld_src;
static u32 ld_rects, ld_px, ld_polls_late;

static void dcache_clean_all(void) {
    __asm__ volatile("1: mrc p15, 0, APSR_nzcv, c7, c10, 3\n bne 1b\n" : : : "cc", "memory");
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4" : : "r"(0) : "memory");
}

#define LCD_PHTIME_FRAMES 0x22u

static void ld_init(void) {
    REG(LCD_PHTIME) = LCD_PHTIME_FRAMES;
    clockgate_enable(AU_GATE_DMAC0, 1);
    REG(DMAC_CONFIG) = 1;
    REG(LD_CCONFIG) = 0;
    REG(DMAC_INTTCCLR) = 1u << LD_CH;
    REG(DMAC_INTERRCLR) = 1u << LD_CH;
    ld_ok = 1;
}

static void ld_start(int i) {
    int x = ld_q[i].x, y = ld_q[i].y, w = ld_q[i].w, h = ld_q[i].h, n = 0;
    lcd_begin_window((u16)x, (u16)y, (u16)(x + w - 1), (u16)(y + h - 1));
    if (w == 320) {
        u32 left = (u32)w * (u32)h;
        const u16 *p = ld_src + y * 320;
        while (left) {
            u32 c = left > LD_MAXCOUNT ? LD_MAXCOUNT : left;
            ld_lli[n].src = (u32)p; ld_lli[n].dst = LCD_WDATA; ld_lli[n].ctl = LD_DMA_CTRL | c;
            p += c; left -= c; n++;
        }
    } else {
        for (int j = 0; j < h; j++) {
            ld_lli[n].src = (u32)(ld_src + (y + j) * 320 + x); ld_lli[n].dst = LCD_WDATA; ld_lli[n].ctl = LD_DMA_CTRL | (u32)w;
            n++;
        }
    }
    for (int k = 0; k < n; k++) ld_lli[k].link = k + 1 < n ? (u32)&ld_lli[k + 1] : 0;
    dcache_clean(ld_lli, (u32)n * sizeof ld_lli[0]);
    REG(LD_SRC) = ld_lli[0].src;
    REG(LD_DEST) = ld_lli[0].dst;
    REG(LD_LINK) = ld_lli[0].link;
    REG(LD_CONTROL) = ld_lli[0].ctl;
    REG(LD_CCONFIG) = LD_DMA_CFG;
    ld_rects++; ld_px += (u32)(w * h);
}

int plat_present_poll(void) {
    if (!ld_busy) return 0;
    if (REG(LD_CCONFIG) & 1u) return 1;
    if (++ld_i < ld_n) { ld_start(ld_i); return 1; }
    ld_busy = 0;
    return 0;
}

void plat_present_wait(void) {
    u32 t0 = REG(TIMER_USEC), tp = t0;
    while (plat_present_poll()) {
        if ((u32)(REG(TIMER_USEC) - tp) > 3000u) { tp = REG(TIMER_USEC); plat_audio_pump(); }
        if ((u32)(REG(TIMER_USEC) - t0) > 200000u) {
            REG(LD_CCONFIG) = 0;
            ld_busy = 0;
            ld_ok = 0;
            break;
        }
    }
}

static void ld_kill(void) { REG(LD_CCONFIG) = 0; ld_busy = 0; }

void plat_present_rects(const u16 *fb, const u16 (*r)[4], int n) {
    plat_present_wait();
    if (n <= 0) return;
    if (!ld_ok || lcd_dead) { for (int i = 0; i < n; i++) plat_present(fb, r[i][0], r[i][1], r[i][2], r[i][3]); return; }
    if (n > LD_RECTS) n = LD_RECTS;
    for (int i = 0; i < n; i++) { ld_q[i].x = r[i][0]; ld_q[i].y = r[i][1]; ld_q[i].w = r[i][2]; ld_q[i].h = r[i][3]; }
    ld_src = fb; ld_n = n; ld_i = 0; ld_busy = 1;
    dcache_clean_all();
    ld_start(0);
}

int plat_lcd_read(int x, int y, int n, u16 *out, int raw_shift) {
    plat_present_wait();
    if (lcd_dead) return 0;
    lcd_set_mode(LCD_MODE_P8);
    lcd_cmd(CMD_CASET); lcd_data((u16)(x >> 8)); lcd_data((u16)(x & 0xFF)); lcd_data(319 >> 8); lcd_data(319 & 0xFF);
    lcd_cmd(CMD_PASET); lcd_data((u16)(y >> 8)); lcd_data((u16)(y & 0xFF)); lcd_data((u16)(y >> 8)); lcd_data((u16)(y & 0xFF));
    lcd_cmd(0x2E);
    int got = 0;
    for (int i = 0; i < 1 + n; i++) {
        if (!lcd_wait_idle()) break;
        REG(LCD_RDATA) = 0;
        delay_us(2);
        u32 v = 0xFFFFu;
        for (u32 k = 0; k < WAIT_LIMIT; k++) if (REG(LCD_STATUS) & LCD_ST_RDATA) { delay_us(1); v = REG(LCD_DBUFF); break; }
        if (i) out[got++] = (u16)(v >> raw_shift);
    }
    lcd_set_mode(LCD_MODE_P8);
    return got;
}

int plat_present_stats(char *buf, int max) {
    char t[96], *p = t;
    p = fmt_s(p, "lcd dma "); p = fmt_s(p, ld_ok ? "on" : "off"); p = fmt_s(p, ", rects "); p = fmt_u(p, ld_rects);
    p = fmt_s(p, ", px "); p = fmt_u(p, ld_px); (void)ld_polls_late;
    ld_rects = ld_px = 0;
    int l = (int)(p - t); if (l >= max) l = max - 1;
    memcpy(buf, t, (unsigned)l); buf[l] = 0;
    return l;
}

int plat_rtc_get(datetime_t *t) {
    u8 r[6];
    for (int i = 0; i < 6; i++) if (!pmu_read((u8)(0x40 + i), &r[i])) return 0;
    t->sec = r[0] & 0x3F; t->min = r[1]; t->hour = r[2]; t->day = r[3]; t->month = r[4]; t->year = 2000 + r[5];
    if (t->sec > 59 || t->min > 59 || t->hour > 23 || t->day < 1 || t->day > 31 || t->month < 1 || t->month > 12) return 0;
    return 1;
}

void plat_rtc_set(const datetime_t *t) {
    u8 v[6] = { (u8)t->sec, (u8)t->min, (u8)t->hour, (u8)t->day, (u8)t->month, (u8)(t->year - 2000) };
    for (int i = 0; i < 6; i++) pmu_write((u8)(0x40 + i), (u8)(v[i] | (i == 0 ? 0x40 : 0)));
}

void plat_battery(int *mv, int *usb, int *charging) {
    u32 sum = 0;
    for (int s = 0; s < 4; s++) {
        pmu_write(0x30, 0x24 | 0x08);
        for (int k = 0; k < 20; k++) { delay_us(50); u8 v = 0xFF; pmu_read(0x30, &v); if (!(v & 0x08)) break; }
        u8 hi = 0, lo = 0;
        pmu_read(0x32, &hi); pmu_read(0x31, &lo);
        sum += ((u32)hi << 2) | (lo & 3u);
    }
    pmu_write(0x30, 0x20);
    *mv = (int)(2500 + (sum / 4) * 2000 / 1023);
    u8 sa = 0, sb = 0, ch = 0, sy = 0;
    pmu_read(PMU_REG_STATUSA, &sa); pmu_read(PMU_REG_STATUSB, &sb);
    pmu_read(0x21, &ch); pmu_read(PMU_REG_SYSCTRLA, &sy);
    *usb = (sa & 0x08) != 0;
    *charging = *usb && (ch & 0x7E) && !(sy & 0x04) && !(sb & 0x06);
}

void plat_backlight(int level) {
    static const u8 duty[6] = { 0, 3, 8, 14, 22, 31 };
    level = iclamp(level, 0, 5);
    pmu_write(PMU_REG_LEDCTL, level ? (u8)(0xC0 | duty[level]) : 0x00);
}

void plat_display(int on) { (void)on; }
int plat_hold(void) { return pmu_hold_locked(); }

void plat_power_off(void) {
    plat_present_wait();
    plat_save_flush(1);
#if TAMA_USB
    crash_stall_arm(0);
    usb_shutdown();
#endif
    bl_off();
    lcd_sleep();
    for (u32 waited = 0; waited < 3000; waited += 20) {
        wheel_poll(&wheel);
        if (!wheel.buttons) break;
        delay_ms(20);
    }
    delay_ms(150);
    if (au_up || au_starting || au_stopping) au_hw_down();
    for (;;) {
        u8 sa = 0;
        pmu_read(PMU_REG_STATUSA, &sa);
        if (!(sa & 0x08)) break;
        wheel_poll(&wheel);
        if (wheel.buttons) break;
        delay_ms(50);
    }
    pmu_power_off();
}

int plat_debug(char *buf, int n) {
    char tmp[480], *p = tmp;
    p = fmt_s(p, "Caches ");
    p = fmt_s(p, (cp15_ctrl() & 4) ? "on" : "off");
    p = fmt_s(p, ", heap ");
    u32 hs; plat_heap(&hs);
    p = fmt_u(p, hs >> 20);
    p = fmt_s(p, " MB. Sleep ");
    p = fmt_s(p, idle_wfi ? "wfi" : "spin");
    p = fmt_s(p, ", sound ");
    p = fmt_s(p, au_dead ? "failed" : au_up ? "on" : "idle");
    if (au_naks) { p = fmt_s(p, ", codec NAK "); p = fmt_u(p, au_naks); }
    p = fmt_s(p, ".\n");
    p += assets_art_status(p, (int)(tmp + sizeof tmp - p));
#if TAMA_USB
    *p++ = '\n';
    p += usb_status_line(p, (int)(tmp + sizeof tmp - p));
#endif
    int len = (int)(p - tmp);
    if (len >= n) len = n - 1;
    memcpy(buf, tmp, (unsigned)len);
    buf[len] = 0;
    return len;
}

#if TAMA_USB
int plat_usb_vbus(void) { u8 sa = 0; pmu_read(PMU_REG_STATUSA, &sa); return (sa & 0x08) != 0; }

void plat_dbg_audio_kill(void) { REG(DMA_CCONFIG) = 0; REG(I2S_TXCOM) = 0xAu; ld_kill(); }
void plat_dbg_audio_off(void) { plat_present_wait(); au_fail(); }
void plat_dbg_timers_off(void) {
    tf_stop();
    REG(VIC_BASE0 + VIC_INTENCLR) = 0xFFFFFFFFu;
    REG(VIC_BASE1 + VIC_INTENCLR) = 0xFFFFFFFFu;
}
void plat_dbg_backlight_on(void) { pmu_write(PMU_REG_LEDCTL, 0xC0 | 31); }
void plat_dbg_power_cycle(void) {
    u32 t0 = REG(TIMER_USEC);
    for (u32 i = 0; i < 2000000u && (u32)(REG(TIMER_USEC) - t0) < 100000u; i++) {}
    pmu_power_off();
}
#endif

int main(void) {
    if (!os_init()) {
        lcd_fill(0xF800);
        bl_on();
        for (;;) delay_ms(1000);
    }
    for (;;) os_frame();
}
