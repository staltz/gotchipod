#include "dbgdev.h"
#include "dbglink.h"
#include "usbdev.h"
#include "plat.h"
#include "gfx.h"
#include "../soc.h"

extern u8 crash_reloc_start[], crash_reloc_end[];
void crash_cache_sync(void);

static int stall_enabled = 1;
static int was_connected;
enum { PEND_NONE, PEND_RESET, PEND_START, PEND_REINIT };
static int pending;

static u32 bench_loop(u32 n) {
    u32 t0 = REG(TIMER_USEC);
    __asm__ volatile(
        "1:\n"
        "add r1, r1, #1\n add r1, r1, #1\n add r1, r1, #1\n add r1, r1, #1\n"
        "add r1, r1, #1\n add r1, r1, #1\n add r1, r1, #1\n add r1, r1, #1\n"
        "subs %0, %0, #1\n bne 1b\n" : "+r"(n) : : "r1", "cc");
    return REG(TIMER_USEC) - t0;
}
static void cmd_bench(dbg_out_t *o) {
    u32 n = 200000, us = bench_loop(n);
    dbg_printf(o, "loop: %u iterations in %u us -> %u MHz (12 cycles/iter)\n", n, us, n * 12 / (us ? us : 1));
    u16 *fb = gfx_fb();
    static u16 tmp[SW * SH];
    u32 t0 = REG(TIMER_USEC);
    for (int i = 0; i < 10; i++) memcpy(tmp, fb, SW * SH * 2);
    u32 t1 = REG(TIMER_USEC);
    dbg_printf(o, "memcpy 150 KB fb->bss x10: %u us each (%u MB/s)\n", (t1 - t0) / 10, 1536000u / ((t1 - t0) ? (t1 - t0) : 1));
    volatile u32 sum = 0; const u32 *p = (const u32 *)fb;
    t0 = REG(TIMER_USEC);
    for (int k = 0; k < 10; k++) for (int i = 0; i < SW * SH / 2; i += 8) sum += p[i];
    t1 = REG(TIMER_USEC);
    dbg_printf(o, "read stride 32B over fb x10: %u us each\n", (t1 - t0) / 10);
    u32 ctrl; __asm__ volatile("mrc p15, 0, %0, c1, c0, 0" : "=r"(ctrl));
    u32 ttb; __asm__ volatile("mrc p15, 0, %0, c2, c0, 0" : "=r"(ttb));
    ttb &= ~0x3FFFu;
    const u32 *tt = (const u32 *)ttb;
    dbg_printf(o, "cp15 ctrl %x ttb %x; sections: 0x080=%x 0x088=%x 0x09E=%x 0x220=%x 0x383=%x\n", ctrl, ttb, tt[0x080], tt[0x088], tt[0x09E], tt[0x220], tt[0x383]);
    dbg_printf(o, "clk: 00=%x 04=%x 08=%x 0c=%x 10=%x 14=%x 18=%x 1c=%x 20=%x 24=%x 40=%x 44=%x 48=%x 4c=%x 60=%x\n",
        REG(0x3C500000), REG(0x3C500004), REG(0x3C500008), REG(0x3C50000C), REG(0x3C500010), REG(0x3C500014), REG(0x3C500018),
        REG(0x3C50001C), REG(0x3C500020), REG(0x3C500024), REG(0x3C500040), REG(0x3C500044), REG(0x3C500048), REG(0x3C50004C), REG(0x3C500060));
    dbg_printf(o, "lcd: con %x phtime %x status %x\n", REG(LCD_CON), REG(LCD_PHTIME), REG(LCD_STATUS));
    u16 *ir = (u16 *)0x22010000u;
    t0 = REG(TIMER_USEC);
    for (int k = 0; k < 10; k++) for (int i = 0; i < SW * SH / 2; i += 8) sum += ((const u32 *)ir)[i];
    t1 = REG(TIMER_USEC);
    dbg_printf(o, "read stride 32B over IRAM x10: %u us each\n", (t1 - t0) / 10);
    t0 = REG(TIMER_USEC);
    for (int i = 0; i < 10; i++) memcpy(ir, fb, SW * SH * 2);
    t1 = REG(TIMER_USEC);
    dbg_printf(o, "memcpy fb->IRAM x10: %u us each\n", (t1 - t0) / 10);
    u16 *bufs[2] = { tmp, ir };
    for (int b = 0; b < 2; b++) {
        u16 *d = bufs[b];
        t0 = REG(TIMER_USEC);
        for (int k = 0; k < 4; k++) for (int i = 0; i < SW * SH; i++) { u32 x = d[i]; d[i] = (u16)((x >> 1) & 0x7BEF); }
        t1 = REG(TIMER_USEC);
        dbg_printf(o, "rmw 76800 px in %s x4: %u us each\n", b ? "IRAM" : "SDRAM", (t1 - t0) / 4);
    }
}

static u32 run_size;

static void irq_off(void) {
    u32 c;
    __asm__ volatile("mrs %0, cpsr" : "=r"(c));
    c |= 0xC0u;
    __asm__ volatile("msr cpsr_c, %0" : : "r"(c) : "memory");
}

static u32 us_now(void) { return REG(TIMER_USEC); }
static void wait_ms(u32 ms) { u32 t = us_now(); while ((u32)(us_now() - t) < ms * 1000u) {} }

static int io_rx(void *c, u8 *p, int max) { (void)c; return usb_cdc_read(p, max); }
static int io_tx(void *c, const u8 *p, u32 n) { (void)c; return usb_cdc_write(p, n); }
static int io_raw(void *c, void *d, u32 n, u32 t) { (void)c; return usb_cdc_raw_read(d, n, t); }
static void io_drain(void *c) { (void)c; usb_cdc_drain(); }
static const dbglink_io_t link_io = { io_rx, io_tx, io_raw, io_drain, 0 };
const dbglink_io_t *dbgdev_link_io(void) { return &link_io; }

void dbgdev_init(void) {
    crash_install();
    usb_init();
    dbglink_init(&link_io, 0);
    dbg_log("%s", dbg_version());
}

void dbgdev_quiesce(void) {
    crash_stall_arm(0);
    if (!crash_active) plat_save_flush(1);
    plat_dbg_audio_off();
    usb_shutdown();
    plat_dbg_timers_off();
    irq_off();
}

void dbgdev_reset(void) {
    dbgdev_quiesce();
    REG(0x3C800000u) = 0x100000u;
    plat_dbg_power_cycle();
    for (;;) {}
}

static void start_staged(void) {
    dbgdev_show("STARTING", "THE NEW BUILD");
    dbgdev_quiesce();
    u32 n = (u32)(crash_reloc_end - crash_reloc_start);
    memcpy((void *)RUN_RELOC, crash_reloc_start, n);
    crash_cache_sync();
    irq_off();
    ((void (*)(u32, u32, u32, u32))RUN_RELOC)(RUN_STAGE, RUN_LOAD, (run_size + 31u) & ~31u, RUN_LOAD);
    for (;;) {}
}

void dbgdev_do_pending(void) {
    if (pending == PEND_NONE || dbglink_busy()) return;
    int p = pending;
    pending = PEND_NONE;
    usb_cdc_drain();
    wait_ms(150);
    if (p == PEND_RESET) dbgdev_reset();
    else if (p == PEND_START) start_staged();
    else if (p == PEND_REINIT) { usb_shutdown(); wait_ms(500); usb_resume(); }
}

void dbgdev_poll(void) {
    usb_poll();
    int c = usb_connected();
    if (c != was_connected) {
        was_connected = c;
        dbg_log("link %s", c ? "open" : "closed");
        crash_stall_arm(c && stall_enabled);
    }
    dbglink_poll();
    if (pending) dbgdev_do_pending();
}

void dbgp_shot(dbg_out_t *o, const char *arg) {
    (void)arg;
    if (!o->bin) { dbg_eprintf(o, "shot: only over the USB link\n"); return; }
    if (!gfx_fb()) { dbg_eprintf(o, "shot: no frame buffer yet\n"); return; }
    o->bin(o, "shot", gfx_front(), SW * SH * 2);
}

void dbgp_hold_switch(dbg_out_t *o, int on) {
    (void)on;
    dbg_eprintf(o, "hold: the HOLD switch is a physical switch on the device\n");
}

int dbgp_cmd(dbg_out_t *o, int argc, char **argv, const char *line) { return dbgdev_cmd(o, argc, argv, line); }

static int range_ok(u32 a, u32 n, int dram_only) {
    u32 e = a + n;
    if (!n || e < a) return 0;
    if (a >= 0x08000000u && e <= 0x0A000000u) return 1;
    if (!dram_only && e <= 0x00040000u) return 1;
    return 0;
}

static void cmd_peek(dbg_out_t *o, int argc, char **argv) {
    if (argc < 2) { dbg_eprintf(o, "peek ADDR [LEN]: read-only dump of RAM (SDRAM 08000000-09FFFFFF, IRAM 0-3FFFF), up to 256 bytes\n"); return; }
    u32 a = dbg_strtoul(argv[1], 0, 0), n = argc > 2 ? dbg_strtoul(argv[2], 0, 0) : 64;
    if (n > 256) n = 256;
    if (!range_ok(a, n, 0)) { dbg_eprintf(o, "peek: %08x+%u is not RAM\n", a, n); return; }
    for (u32 i = 0; i < n; i += 16) {
        dbg_printf(o, "%08x:", a + i);
        for (u32 j = i; j < i + 16 && j < n; j++) dbg_printf(o, " %02x", ((volatile u8 *)a)[j]);
        dbg_printf(o, "\n");
    }
}

static void cmd_peekraw(dbg_out_t *o, int argc, char **argv) {
    if (argc < 3 || !o->bin) { dbg_eprintf(o, "peekraw ADDR LEN: binary dump over the link, SDRAM only, up to 1 MiB\n"); return; }
    u32 a = dbg_strtoul(argv[1], 0, 0), n = dbg_strtoul(argv[2], 0, 0);
    if (n > (1u << 20) || !range_ok(a, n, 1)) { dbg_eprintf(o, "peekraw: %08x+%u is not SDRAM or is too long\n", a, n); return; }
    o->bin(o, "mem", (const void *)a, n);
}

static void cmd_usb(dbg_out_t *o, int argc, char **argv) {
    if (argc > 1 && dbg_streq(argv[1], "reinit")) {
        dbg_printf(o, "usb: the port will disconnect and enumerate again\n");
        pending = PEND_REINIT;
        return;
    }
    char t[200];
    usb_status_line(t, sizeof t);
    dbg_printf(o, "%s\n", t);
    const usb_stats_t *s = usb_stats();
    dbg_printf(o, "vbus now: %d, hardware %s, vectors %s, stall detector %s%s\n", plat_usb_vbus(), usb_powered() ? "up" : "down",
               crash_vectors_ok() ? "ok" : "none", crash_stall_armed() ? "armed" : "idle", stall_enabled ? "" : " (disabled)");
    dbg_printf(o, "polls %u, with work %u (avg %u us, max %u us); VBUS reads %u (max %u us)\n", s->polls, s->work_polls,
               s->work_polls ? s->work_us_total / s->work_polls : 0, s->work_us_max, s->vbus_checks, s->vbus_us_max);
    dbg_printf(o, "bus resets %u, enumerations %u, setup packets %u, stalls %u\n", s->resets, s->enums, s->setups, s->stalls);
    dbg_printf(o, "rx %u bytes, tx %u bytes, dropped %u, tx timeouts %u, rx timeouts %u, errors %u\n", s->rx_bytes, s->tx_bytes, s->tx_drops, s->tx_timeouts, s->rx_timeouts, s->errors);
}

static void cmd_memmap(dbg_out_t *o) {
    dbg_printf(o, "00000000 vectors (IRAM, only if installed)\n");
    dbg_printf(o, "08000000 image (8 MiB limit); run copies a new image here\n");
    dbg_printf(o, "08800000 heap; %08x run staging; %08x relocator; exception stacks below %08x\n", RUN_STAGE, RUN_RELOC, EXC_STACK_TOP);
    dbg_printf(o, "09E00000 stack (top 09F00000); 09F00000 flash driver buffers; 09FFC000 MMU table\n");
}

static int cmd_run(dbg_out_t *o, int argc, char **argv) {
    if (argc < 3) { dbg_eprintf(o, "run SIZE 0xCRC32: upload an image over the link into RAM and start it (use tools/tama.py run)\n"); return 1; }
    u32 size = dbg_strtoul(argv[1], 0, 0), crc = dbg_strtoul(argv[2], 0, 0);
    if (size < 4096 || size > RUN_MAX) { dbg_eprintf(o, "run: size must be 4096..%u\n", RUN_MAX); return 1; }
    if (!o->raw_rx) { dbg_eprintf(o, "run: only over the USB link\n"); return 1; }
    u32 hs;
    u32 heap = (u32)plat_heap(&hs);
    if (heap + hs < RUN_RELOC + 0x1000u) { dbg_eprintf(o, "run: the heap is too small for the staging area\n"); return 1; }
    crash_stall_arm(0);
    if (!crash_active) plat_save_flush(1);
    plat_dbg_audio_off();
    dbg_printf(o, "run: %u bytes into %08x (inside the heap: the running game is overwritten, a failed upload ends in a reboot)\n", size, RUN_STAGE);
    dbg_printf(o, ".READY\n");
    if (o->flush) o->flush(o);
    char t[24], *p = t;
    p = fmt_u(p, size >> 10); p = fmt_s(p, " KB"); *p = 0;
    dbgdev_show("RECEIVING", t);
    int rc = o->raw_rx(o, (void *)RUN_STAGE, size, 10000);
    if (rc) {
        dbg_eprintf(o, "run: upload failed (%d); rebooting\n", rc);
        pending = PEND_RESET;
        return 1;
    }
    u32 got = dbg_crc32((const void *)RUN_STAGE, size, 0);
    if (got != crc) {
        dbg_eprintf(o, "run: crc mismatch (got %08x, expected %08x); rebooting\n", got, crc);
        pending = PEND_RESET;
        return 1;
    }
    run_size = size;
    dbg_printf(o, "run: %u bytes received, crc %08x ok; starting the new build (RAM only, nothing written to flash)\n", size, got);
    pending = PEND_START;
    return 1;
}

int dbgdev_cmd(dbg_out_t *o, int argc, char **argv, const char *line) {
    (void)line;
    const char *c = argv[0];
    if (dbg_streq(c, "peek")) cmd_peek(o, argc, argv);
    else if (dbg_streq(c, "peekraw")) cmd_peekraw(o, argc, argv);
    else if (dbg_streq(c, "usb")) cmd_usb(o, argc, argv);
    else if (dbg_streq(c, "memmap")) cmd_memmap(o);
    else if (dbg_streq(c, "run")) return cmd_run(o, argc, argv);
    else if (dbg_streq(c, "crash")) crash_print(o);
    else if (dbg_streq(c, "reboot")) {
        dbg_printf(o, "rebooting (save flushed as at power-off)\n");
        pending = PEND_RESET;
    }
    else if (dbg_streq(c, "stall")) {
        if (argc > 1 && dbg_streq(argv[1], "off")) { stall_enabled = 0; crash_stall_arm(0); }
        else if (argc > 1 && dbg_streq(argv[1], "on")) { stall_enabled = 1; crash_stall_arm(usb_connected()); }
        dbg_printf(o, "stall detector: %s, %s\n", stall_enabled ? "enabled" : "disabled", crash_stall_armed() ? "armed" : "idle");
    }
    else if (dbg_streq(c, "bench")) cmd_bench(o);
    else if (dbg_streq(c, "phtime")) {
        if (argc > 1) { plat_present_wait(); REG(LCD_PHTIME) = dbg_strtoul(argv[1], NULL, 0); }
        dbg_printf(o, "LCD_PHTIME %x\n", REG(LCD_PHTIME));
    }
    else if (dbg_streq(c, "lcdbench")) {
        const u16 *f = gfx_front();
        plat_present_wait();
        u32 t0 = REG(TIMER_USEC);
        plat_present(f, 0, 0, SW, SH);
        u32 t1 = REG(TIMER_USEC);
        u16 rr[1][4] = { { 0, 0, SW, SH } };
        plat_present_rects(f, (const u16 (*)[4])rr, 1);
        u32 t2 = REG(TIMER_USEC);
        plat_present_wait();
        u32 t3 = REG(TIMER_USEC);
        dbg_printf(o, "full screen: cpu %u us; dma start %u us, done after %u us\n", t1 - t0, t2 - t1, t3 - t1);
    }
    else if (dbg_streq(c, "lcdtest")) {
        extern int plat_lcd_read(int x, int y, int n, u16 *out, int raw_shift);
        int x = argc > 1 ? dbg_atoi(argv[1]) : 0, y = argc > 2 ? dbg_atoi(argv[2]) : 0;
        int w = argc > 3 ? dbg_atoi(argv[3]) : 20, h = argc > 4 ? dbg_atoi(argv[4]) : 2;
        if (w < 1 || w > 320 || h < 1 || h > 240 || x + w > 320 || y + h > 240) { dbg_eprintf(o, "bad rectangle\n"); return 1; }
        static u16 save[320 * 240], rb[320 * 8 + 16];
        u16 *f = (u16 *)gfx_front();
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) save[j * w + i] = f[(y + j) * SW + x + i];
        for (int mode = 0; mode < 2; mode++) {
            for (int j = 0; j < h; j++) for (int i = 0; i < w; i++)
                f[(y + j) * SW + x + i] = (u16)(((u32)(i * 7 + j * 13 + mode * 5) * 2654435761u) >> 16) | 1u;
            for (int j = 0; j < h; j++) for (int i = 1; i < w; i++) if (f[(y + j) * SW + x + i] == f[(y + j) * SW + x + i - 1]) f[(y + j) * SW + x + i] ^= 0x0820;
            if (!mode) plat_present(f, x, y, w, h);
            else { u16 rr[1][4] = { { (u16)x, (u16)y, (u16)w, (u16)h } }; plat_present_rects(f, (const u16 (*)[4])rr, 1); plat_present_wait(); }
            int bad_rows = 0, checked = 0, short_rows = 0;
            for (int j = 0; j < h; j++) {
                int seg = w < 40 ? w : 40;
                for (int x0 = 0; x0 < w; x0 += seg) {
                    int n = imin(seg, w - x0);
                    int got = plat_lcd_read(x + x0, y + j, n * 2 * 5 + 4, rb, 0);
                    u16 px[400]; int np = 0, prev = -1;
                    for (int k = 2; k + 1 < got && np < 400; k += 2) {
                        u32 w1 = rb[k], w2 = rb[k + 1];
                        int v = (int)(((w1 >> 4) & 31) << 11 | (((w1 & 7) << 3) | (w2 >> 6)) << 5 | ((w2 >> 1) & 31));
                        if (v != prev) px[np++] = (u16)v;
                        prev = v;
                    }
                    if (np < n) { short_rows++; continue; }
                    checked++;
                    int ok = 0, bi = 0;
                    for (int lead = 0; lead <= 3 && !ok && lead + n <= np; lead++) {
                        int i = 0;
                        while (i < n && px[lead + i] == f[(y + j) * SW + x + x0 + i]) i++;
                        if (i == n) ok = 1; else if (i > bi) bi = i;
                    }
                    if (!ok) {
                        if (bad_rows < 3) dbg_printf(o, "  %s row %d: matched %d of %d pixels from x %d\n", mode ? "dma" : "cpu", y + j, bi, n, x + x0);
                        bad_rows++;
                    }
                }
            }
            dbg_printf(o, "%s: %d pieces checked, %d differ, %d too short to tell\n", mode ? "dma" : "cpu", checked, bad_rows, short_rows);
        }
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) f[(y + j) * SW + x + i] = save[j * w + i];
        plat_present(f, x, y, w, h);
    }
    else if (dbg_streq(c, "lcdpeek")) {
        extern int plat_lcd_read(int x, int y, int n, u16 *out, int raw_shift);
        int x = argc > 1 ? dbg_atoi(argv[1]) : 0, y = argc > 2 ? dbg_atoi(argv[2]) : 0, n = argc > 3 ? dbg_atoi(argv[3]) : 8;
        if (n < 1) n = 1;
        if (n > 30) n = 30;
        u16 b[96];
        int got = plat_lcd_read(x, y, n > 46 ? 94 : 2 + 2 * n, b, 0);
        const u16 *f = gfx_front();
        dbg_printf(o, "words %d:", got);
        for (int i = 0; i < got; i++) dbg_printf(o, " %x", b[i]);
        dbg_printf(o, "\nsent:");
        for (int i = 0; i < n; i++) dbg_printf(o, " %x", f[y * SW + x + i]);
        dbg_printf(o, "\n");
    }
    else if (dbg_streq(c, "crashtest")) crash_test(o, argc > 1 ? argv[1] : "");
    else if (dbg_streq(c, "perf")) {
        const usb_stats_t *s = usb_stats();
        u32 hs; plat_heap(&hs);
        dbg_printf(o, "heap %u KB; usb poll: %u calls, %u with work (avg %u us, max %u us); VBUS read max %u us\n", hs >> 10, s->polls,
                   s->work_polls, s->work_polls ? s->work_us_total / s->work_polls : 0, s->work_us_max, s->vbus_us_max);
    }
    else return 0;
    return 1;
}
