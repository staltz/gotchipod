#include "dbgdev.h"
#include "dbglink.h"
#include "usbdev.h"
#include "../soc.h"
#include "../lcd.h"
#include "gfx.h"

#define STALL_US 10000000u

crash_info_t crash_info;
int crash_active;
static int vectors_ok, stall_armed;
static u32 stall_last_hb, stall_since_us;

extern u8 crash_vec_template[], crash_vec_template_end[];
void crash_set_stacks(u32 top);
void crash_banked(u32 mode, u32 out[2]);
u32 crash_cp15_far(void);
u32 crash_cp15_fsr(void);
void crash_cache_sync(void);
void crash_enter(u32 *frame, u32 kind, u32 spsr) __attribute__((noreturn, used));
int crash_fiq_tick(void) __attribute__((used));

static const char *const kind_names[] = {
    "none", "undefined instruction", "prefetch abort", "data abort", "unexpected IRQ", "unexpected reset", "frame stall", "software interrupt"
};
const char *crash_kind_name(u32 k) { return k < 8 ? kind_names[k] : "?"; }
int crash_vectors_ok(void) { return vectors_ok; }
int crash_stall_armed(void) { return stall_armed; }

static int ttb_maps_zero(void) {
    u32 t;
    __asm__ volatile("mrc p15, 0, %0, c2, c0, 0" : "=r"(t));
    t &= ~0x3FFFu;
    if (t < 0x08000000u || t >= 0x0A000000u) return 0;
    u32 e = *(volatile u32 *)t;
    return (e & 3u) == 2u && (e & 0xFFF00000u) == 0;
}

void crash_install(void) {
    vectors_ok = 0;
    if (!ttb_maps_zero()) { dbg_log("crash: address 0 is not mapped to itself, no vectors"); return; }
    u32 base = VECTOR_BASE;
    __asm__ volatile("" : "+r"(base));
    volatile u32 *v = (volatile u32 *)base;
    const u32 *src = (const u32 *)crash_vec_template;
    int n = (int)((crash_vec_template_end - crash_vec_template) / 4);
    for (int i = 0; i < n; i++) v[i] = src[i];
    crash_cache_sync();
    int ok = 1;
    for (int i = 0; i < n; i++) if (v[i] != src[i]) ok = 0;
    if (!ok) { dbg_log("crash: the vectors did not stick (address 0 is not RAM)"); return; }
    crash_set_stacks(EXC_STACK_TOP);
    vectors_ok = 1;
    dbg_log("crash: vectors installed");
}

#define TDCON   (TIMER_BASE + 0x60u)
#define TDCMD   (TIMER_BASE + 0x64u)
#define TDDATA0 (TIMER_BASE + 0x68u)
#define TDPRE   (TIMER_BASE + 0x70u)
#define TBCON   (TIMER_BASE + 0x20u)
#define VIC0    0x38E00000u
#define IRQ_TIMER 8u

static void cpsr_fiq(int enable) {
    u32 c;
    __asm__ volatile("mrs %0, cpsr" : "=r"(c));
    if (enable) c &= ~0x40u; else c |= 0x40u;
    __asm__ volatile("msr cpsr_c, %0" : : "r"(c) : "memory");
}

void crash_stall_arm(int on) {
    on = !!on;
    if (on == stall_armed) return;
    if (on) {
        if (!vectors_ok) return;
        stall_last_hb = dbg_heartbeat;
        stall_since_us = REG(TIMER_USEC);
        REG(TBCON) = REG(TBCON) & ~((1u << 12) | (1u << 13));
        REG(TDCMD) = 2;
        REG(TDPRE) = 12000000u / 16u / 10000u - 1u;
        REG(TDDATA0) = 10000u;
        REG(TDCON) = (1u << 12) | (2u << 8) | (1u << 6);
        REG(TDCMD) = 1;
        REG(VIC0 + 0x0Cu) |= 1u << IRQ_TIMER;
        REG(VIC0 + 0x10u) = 1u << IRQ_TIMER;
        stall_armed = 1;
        cpsr_fiq(1);
        dbg_log("crash: stall detector armed");
    } else {
        cpsr_fiq(0);
        REG(VIC0 + 0x14u) = 1u << IRQ_TIMER;
        REG(VIC0 + 0x0Cu) &= ~(1u << IRQ_TIMER);
        REG(TDCMD) = 0;
        REG(TDCON) = REG(TDCON) & ~(1u << 12);
        stall_armed = 0;
        dbg_log("crash: stall detector off");
    }
}

int crash_fiq_tick(void) {
    REG(TDCON) = REG(TDCON);
    u32 now = REG(TIMER_USEC);
    if (dbg_heartbeat != stall_last_hb) { stall_last_hb = dbg_heartbeat; stall_since_us = now; return 0; }
    return (u32)(now - stall_since_us) > STALL_US;
}

static const u8 font5x7[64][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},{0x00,0x56,0x36,0x00,0x00},
    {0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},{0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},{0x00,0x7F,0x41,0x41,0x00},
    {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x7F,0x00},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40},
};

#define COLS 26
#define ROWS 15
static char scr[ROWS][COLS + 1];
static u16 scr_col[ROWS];
static u16 scr_bg = 0x8000;

static char *hex(char *p, u32 v, int digits) {
    for (int i = (digits - 1) * 4; i >= 0; i -= 4) *p++ = "0123456789ABCDEF"[(v >> i) & 15u];
    return p;
}
static void put_line(int row, u16 colour, const char *s) {
    int i = 0;
    for (; s[i] && i < COLS; i++) {
        char c = s[i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        scr[row][i] = c;
    }
    scr[row][i] = 0;
    scr_col[row] = colour;
}

static int lcd_px(u16 v) {
    for (u32 i = 0; i < 200000u; i++) {
        if (!(REG(LCD_STATUS) & LCD_ST_BUSY)) { REG(LCD_WDATA) = v; return 1; }
    }
    return 0;
}

static void draw_screen(void) {
    lcd_begin_window(0, 0, 319, 239);
    for (int y = 0; y < 240; y++) {
        int row = y / 16, gy = (y % 16) / 2;
        for (int x = 0; x < 320; x++) {
            int col = x / 12, gx = (x % 12) / 2;
            u16 px = scr_bg;
            if (col < COLS && gx < 5 && gy < 7) {
                char c = scr[row][col];
                if (c >= 0x20 && c <= 0x5F && (font5x7[c - 0x20][gx] >> gy) & 1) px = scr_col[row];
            }
            if (!lcd_px(px)) { lcd_end_window(); return; }
        }
    }
    lcd_end_window();
}

static void paint(void) {
    char t[COLS + 8], *p;
    scr_bg = 0x8000;
    for (int r = 0; r < ROWS; r++) { scr[r][0] = 0; scr_col[r] = 0xFFFF; }
    put_line(0, 0xFFE0, "GOTCHIPOD CRASH");
    put_line(1, 0xFFFF, crash_kind_name(crash_info.kind));
    p = t; p = fmt_s(p, "PC "); p = hex(p, crash_info.pc, 8); *p = 0; put_line(2, 0xFFFF, t);
    p = t; p = fmt_s(p, "LR "); p = hex(p, crash_info.lr, 8); p = fmt_s(p, " SP "); p = hex(p, crash_info.sp, 8); *p = 0; put_line(3, 0xFFFF, t);
    p = t; p = fmt_s(p, "CPSR "); p = hex(p, crash_info.cpsr, 8); *p = 0; put_line(4, 0xFFFF, t);
    p = t; p = fmt_s(p, "FAR "); p = hex(p, crash_info.far, 8); p = fmt_s(p, " FSR "); p = hex(p, crash_info.fsr, 3); *p = 0; put_line(5, 0xFFFF, t);
    for (int i = 0; i < 13; i += 2) {
        p = t; p = fmt_s(p, "R"); p = fmt_u(p, (u32)i); p = fmt_s(p, i < 10 ? " " : ""); p = hex(p, crash_info.r[i], 8);
        if (i + 1 < 13) { p = fmt_s(p, " R"); p = fmt_u(p, (u32)i + 1); p = fmt_s(p, i + 1 < 10 ? " " : ""); p = hex(p, crash_info.r[i + 1], 8); }
        *p = 0;
        put_line(6 + i / 2, 0xFFFF, t);
    }
    char u[80];
    usb_status_line(u, sizeof u);
    put_line(13, 0x07FF, u);
    put_line(14, 0xFFE0, "TAMA.PY CRASH   OR RESET");
    draw_screen();
}

void dbgdev_show(const char *l1, const char *l2) {
    for (int r = 0; r < ROWS; r++) { scr[r][0] = 0; scr_col[r] = 0xFFFF; }
    scr_bg = 0x0010;
    put_line(1, 0xFFE0, "GOTCHIPOD");
    put_line(6, 0xFFFF, l1);
    put_line(8, 0xFFFF, l2);
    draw_screen();
}

void crash_print(dbg_out_t *o) {
    crash_info_t *c = &crash_info;
    if (!c->count) {
        dbg_printf(o, "no crash since boot (vectors %s, stall detector %s)\n",
                   vectors_ok ? "installed" : "NOT installed", stall_armed ? "armed" : "idle");
        return;
    }
    dbg_printf(o, "CRASH: %s  (crashes since boot: %u)\n", crash_kind_name(c->kind), c->count);
    dbg_printf(o, "pc=%08x lr=%08x sp=%08x cpsr=%08x\n", c->pc, c->lr, c->sp, c->cpsr);
    if (c->kind == CRASH_DABT) dbg_printf(o, "fault address %08x, status %03x\n", c->far, c->fsr);
    for (int i = 0; i < 13; i += 4) {
        dbg_printf(o, "r%d=%08x", i, c->r[i]);
        for (int j = i + 1; j < i + 4 && j < 13; j++) dbg_printf(o, "  r%d=%08x", j, c->r[j]);
        dbg_printf(o, "\n");
    }
    dbg_printf(o, "heartbeat %u (frames), up %u ms\n", c->heartbeat, c->uptime_ms);
    dbg_printf(o, "stack at sp:\n");
    for (int i = 0; i < 24; i += 4) dbg_printf(o, "  %08x: %08x %08x %08x %08x\n", c->sp + (u32)i * 4u, c->stack[i], c->stack[i + 1], c->stack[i + 2], c->stack[i + 3]);
    dbg_printf(o, "last log lines:\n");
    char tail[600];
    dbg_log_tail(tail, sizeof tail, 8);
    dbg_printf(o, "%s", tail);
}

static int crash_exec(dbg_out_t *o, const char *line) {
    char buf[128], *tok[8];
    int n = 0;
    while (line[n] && n < (int)sizeof buf - 1) { buf[n] = line[n]; n++; }
    buf[n] = 0;
    int argc = dbg_tokens(buf, tok, 8);
    if (argc == 0) return 0;
    if (dbg_streq(tok[0], "ping") || dbg_streq(tok[0], "version") || dbg_streq(tok[0], "log")) return dbg_exec(o, line);
    if (dbg_streq(tok[0], "shot")) {
        if (gfx_fb()) o->bin(o, "shot", gfx_fb(), SW * SH * 2);
        else dbg_eprintf(o, "no frame buffer\n");
        return 0;
    }
    if (dbgdev_cmd(o, argc, tok, line)) return 0;
    dbg_eprintf(o, "the firmware has crashed: only crash, run, reboot, peek, peekraw, log, usb, ping, version and shot work\n");
    return -1;
}

void crash_enter(u32 *frame, u32 kind, u32 spsr) {
    static int depth;
    int d = ++depth;
    crash_info.count++;
    if (d > 4) for (;;) {}
    crash_info.kind = kind;
    if (d == 1) {
        for (int i = 0; i < 13; i++) crash_info.r[i] = frame[i];
        crash_info.pc = frame[13];
        crash_info.cpsr = spsr;
        u32 b[2] = { 0, 0 };
        crash_banked(spsr & 0x1Fu, b);
        crash_info.sp = b[0]; crash_info.lr = b[1];
        crash_info.far = kind == CRASH_DABT ? crash_cp15_far() : 0;
        crash_info.fsr = kind == CRASH_DABT || kind == CRASH_PABT ? crash_cp15_fsr() : 0;
        for (int i = 0; i < 24; i++) crash_info.stack[i] = 0;
        if (crash_info.sp >= 0x08000000u && crash_info.sp < 0x09FFFF00u && !(crash_info.sp & 3u))
            for (int i = 0; i < 24; i++) crash_info.stack[i] = ((volatile u32 *)crash_info.sp)[i];
        crash_info.heartbeat = dbg_heartbeat;
        crash_info.uptime_ms = REG(TIMER_USEC) / 1000u;
    }
    crash_active = 1;
    if (stall_armed) { cpsr_fiq(0); REG(VIC0 + 0x14u) = 1u << IRQ_TIMER; REG(TDCMD) = 0; stall_armed = 0; }
    plat_dbg_audio_kill();
    dbg_log("CRASH %s pc=%x lr=%x sp=%x", crash_kind_name(kind), crash_info.pc, crash_info.lr, crash_info.sp);
    if (d <= 2) {
        plat_dbg_backlight_on();
        paint();
    }
    usb_recover();
    dbglink_init(dbgdev_link_io(), crash_exec);
    for (;;) {
        usb_poll();
        dbglink_poll();
        dbgdev_do_pending();
    }
}

void crash_test(dbg_out_t *o, const char *what) {
    if (dbg_streq(what, "abort")) {
        dbg_printf(o, "reading unmapped memory\n");
        if (o->flush) o->flush(o);
        volatile u32 *p = (volatile u32 *)0xF0000000u;
        (void)*p;
    } else if (dbg_streq(what, "undef")) {
        dbg_printf(o, "executing an undefined instruction\n");
        if (o->flush) o->flush(o);
        __asm__ volatile(".word 0xE7F000F0");
    } else if (dbg_streq(what, "hang")) {
        dbg_printf(o, "hanging: the stall detector should fire in about 10 s\n");
        if (o->flush) o->flush(o);
        for (;;) {}
    } else {
        dbg_eprintf(o, "crashtest hang | abort | undef\n");
    }
}
