#include "os.h"
#include "plat.h"
#include "gfx.h"
#include "assets.h"
#include "game.h"
#include "ui.h"
#include "audio.h"
#include "dbgcmd.h"
#include "room.h"
#include "petart.h"
#ifdef TAMA_HOST
#include <stdlib.h>
#endif

#define FRAME_MS 33
#define WHEEL_STEP 4
#define PLAY_HOLD_MS 2500

static u32 base_s, base_ms;
static u32 last_rtc_sync, last_tick, last_batt, last_input, frame_next;
static int wheel_acc, screen_on = 1, dimmed, play_held, play_fired, prev_hold;
static u32 play_t0;
static char info[512];

static u32 days_from_civil(int y, int m, int d) {
    y -= m <= 2;
    int era = y / 400, yoe = y - era * 400;
    int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (u32)(era * 146097 + doe - 730425);
}
static void civil_from_days(u32 z0, datetime_t *t) {
    int z = (int)z0 + 730425;
    int era = z / 146097, doe = z - era * 146097;
    int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int y = yoe + era * 400, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    t->day = doy - (153 * mp + 2) / 5 + 1;
    t->month = mp + (mp < 10 ? 3 : -9);
    t->year = y + (t->month <= 2);
}
static u32 to_secs(const datetime_t *t) {
    return days_from_civil(t->year, t->month, t->day) * DAY_S + (u32)(t->hour * 3600 + t->min * 60 + t->sec);
}

static u32 build_secs(void) {
    static const char mon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char *d = __DATE__, *tm = __TIME__;
    datetime_t t;
    t.month = 1;
    for (int i = 0; i < 12; i++) if (d[0] == mon[i * 3] && d[1] == mon[i * 3 + 1] && d[2] == mon[i * 3 + 2]) t.month = i + 1;
    t.day = (d[4] == ' ' ? 0 : d[4] - '0') * 10 + d[5] - '0';
    t.year = (d[7] - '0') * 1000 + (d[8] - '0') * 100 + (d[9] - '0') * 10 + d[10] - '0';
    t.hour = (tm[0] - '0') * 10 + tm[1] - '0';
    t.min = (tm[3] - '0') * 10 + tm[4] - '0';
    t.sec = (tm[6] - '0') * 10 + tm[7] - '0';
    return to_secs(&t);
}

static u32 clock_now(void) { return base_s + (plat_ms() - base_ms) / 1000; }

static void sync_rtc(void) {
    datetime_t t;
    if (plat_rtc_get(&t)) {
        u32 s = to_secs(&t);
        if (s >= build_secs() - DAY_S) { base_s = s; base_ms = plat_ms(); return; }
    }
    if (!base_s) {
        base_s = build_secs() + 120;
        base_ms = plat_ms();
        sys_set_time(base_s);
    }
}

void sys_set_time(u32 s) {
    datetime_t t;
    civil_from_days(s / DAY_S, &t);
    t.hour = (int)(s % DAY_S / 3600); t.min = (int)(s % 3600 / 60); t.sec = (int)(s % 60);
    plat_rtc_set(&t);
    base_s = s; base_ms = plat_ms();
    game_set_now(s);
}
void sys_power_off(void) { game_save(); plat_backlight(0); plat_power_off(); }
void sys_brightness(int level) { plat_backlight(level); }
const char *sys_info(void) {
    char *p = fmt_s(info, "Version 0.1, a virtual pet for iPod nano (3rd generation).\n");
    p += plat_debug(p, (int)(info + sizeof info - p));
    if (p < info + sizeof info - 2) {
        *p++ = '\n';
        p += plat_save_status(p, (int)(info + sizeof info - p));
    }
    return info;
}

static void poll_battery(void) {
    int mv, usb, chg;
    plat_battery(&mv, &usb, &chg);
    static const u16 curve[11] = { 3500, 3670, 3720, 3750, 3770, 3800, 3860, 3920, 3980, 4070, 4170 };
    int pct = 100;
    if (mv <= curve[0]) pct = 0;
    else for (int i = 0; i < 10; i++) if (mv < curve[i + 1]) { pct = i * 10 + (mv - curve[i]) * 10 / (curve[i + 1] - curve[i]); break; }
    if (usb && pct > 99 && !chg) pct = 100;
    ui_battery(pct, chg);
}

int os_init(void) {
    plat_init();
    audio_init();
    u32 hs;
    u8 *heap = plat_heap(&hs);
    u16 *back = (u16 *)heap, *front = back + SW * SH;
    gfx_init(back, front);
    u32 fbs = SW * SH * 2 * 2;
    if (!assets_init(heap + fbs, hs - fbs)) return 0;
    sync_rtc();
    game_init(clock_now());
    rnd_seed(base_s ^ (plat_ms() * 2654435761u));
    game_load();
    u32 ms = plat_ms();
    ui_init(ms);
    last_rtc_sync = last_tick = last_input = frame_next = ms;
    last_batt = ms - 60000;
    plat_backlight(G.set.brightness);
    return 1;
}

static int last_touching;

static settings_t set_seen;
static char name_seen[NAME_BYTES];
static int set_init, set_pend;
static u32 set_due;
static void settings_watch(u32 ms) {
    if (!set_init) { set_seen = G.set; memcpy(name_seen, G.pet.name, NAME_BYTES); set_init = 1; return; }
    if (memcmp(&set_seen, &G.set, sizeof set_seen) || memcmp(name_seen, G.pet.name, NAME_BYTES)) {
        set_seen = G.set; memcpy(name_seen, G.pet.name, NAME_BYTES);
        set_pend = 1; set_due = ms + 2000;
    }
    if (set_pend && (s32)(ms - set_due) >= 0) { set_pend = 0; game_save(); plat_save_flush(1); }
}
const char *os_screen_state(void) { return !screen_on ? "off" : dimmed ? "dim" : "on"; }
#ifndef TAMA_BUILD_INFO
#define TAMA_BUILD_INFO "sim"
#endif
const char *os_version(void) { return "tama-os " TAMA_BUILD_INFO " " __DATE__ " " __TIME__; }
void os_idle_info(unsigned *idle_ms, int *touching, int *awake) { *idle_ms = plat_ms() - last_input; *touching = last_touching; *awake = ui_keep_awake(); }

static void wake_screen(void) {
    if (!screen_on || dimmed) plat_backlight(G.set.brightness);
    screen_on = 1; dimmed = 0;
}

#define FPS_WINDOW_US 500000u
static void idle_work(u32 until_ms) {
#ifdef TAMA_HOST
    (void)until_ms;
    static int slices = -1;
    if (slices < 0) { const char *e = getenv("TAMA_SIM_IDLE"); slices = e ? atoi(e) : 0; }
    for (int i = 0; i < slices; i++) if (!room_compose_idle()) break;
#else
    static u32 est = 1200;
    s32 rem_ms = (s32)(until_ms - plat_ms());
    if (rem_ms <= 1) return;
    u32 t_end = plat_us() + (u32)rem_ms * 1000u;
    assets_step_cap(1000);
    for (int n = 0; n < 200; n++) {
        u32 t = plat_us();
        if ((s32)(t_end - t) < (s32)(est + 1500)) break;
        int more;
        more = room_idle(8 * 1024);
        more |= petart_idle();
        u32 dt = plat_us() - t;
        est = dt > est ? dt : (est * 15 + dt) / 16;
        plat_audio_pump();
        plat_present_poll();
        if (!more) break;
    }
    assets_step_cap(3000);
#if TAMA_DBG
    { s32 over = (s32)(plat_us() - t_end); dbg_prof("idle_over", 0, over > 0 ? (u32)over : 0); }
#endif
#endif
}

static u32 fps_t0, fps_last, fps_n, fps_work_us;
static int fps_ok;
static void fps_note(u32 start_us, u32 now_us) {
    if (!fps_ok || now_us - fps_last > 400000u) { fps_ok = 1; fps_t0 = fps_last = now_us; fps_n = 0; fps_work_us = 0; return; }
    fps_last = now_us;
    fps_n++; fps_work_us += now_us - start_us;
    u32 el = now_us - fps_t0;
    if (el >= FPS_WINDOW_US) {
        ui_debug_fps((int)((fps_n * 10000000u + el / 2) / el), (int)((fps_work_us / fps_n + 50u) / 100u));
        fps_t0 = now_us; fps_n = 0; fps_work_us = 0;
    }
}

void os_frame(void) {
    u32 ms = plat_ms(), us0 = plat_us();
    if (ms - last_rtc_sync >= 60000) { last_rtc_sync = ms; sync_rtc(); }
    game_set_now(clock_now());
    if (ms - last_tick >= 1000) { last_tick = ms; game_tick(); }
    if (ms - last_batt >= 20000) { last_batt = ms; poll_battery(); }

    input_t in;
    plat_input(&in);
    int any = in.pressed || in.wheel || in.released || (!screen_on && in.touching);
    int hold = plat_hold();
    if (hold) {
        if (screen_on) { screen_on = 0; plat_backlight(0); game_save(); plat_save_flush(0); }
        any = 0;
    } else if (any) {
        int was_off = !screen_on;
        last_input = ms;
        wake_screen();
        if (was_off) { any = 0; in.pressed = 0; in.wheel = 0; wheel_acc = 0; play_held = 0; }
    } else if (prev_hold) {
        last_input = ms;
        wake_screen();
    }
    prev_hold = hold;

    if (screen_on && any) {
        wheel_acc += in.wheel;
        int steps = 0;
        while (wheel_acc >= WHEEL_STEP) { wheel_acc -= WHEEL_STEP; ui_wheel(1); steps++; }
        while (wheel_acc <= -WHEEL_STEP) { wheel_acc += WHEEL_STEP; ui_wheel(-1); steps++; }
        if (G.set.clicker && (steps || (in.pressed & (BTN_C | BTN_M | BTN_P | BTN_PREV | BTN_NEXT)))) plat_click();
        if (in.pressed & BTN_C) ui_button(UI_CENTER);
        if (in.pressed & BTN_M) ui_button(UI_MENU);
        if (in.pressed & BTN_PREV) ui_button(UI_PREV);
        if (in.pressed & BTN_NEXT) ui_button(UI_NEXT);
        if (in.pressed & BTN_P) { play_held = 1; play_fired = 0; play_t0 = ms; }
        if ((in.released & BTN_P) && play_held) { if (!play_fired) ui_button(UI_PLAY); play_held = 0; }
    }
    if (play_held && !play_fired && (in.held & BTN_P) && ms - play_t0 >= PLAY_HOLD_MS) { play_fired = 1; last_input = ms; ui_button(UI_PLAY_HOLD); }
    last_touching = in.touching;
    if (in.touching || ui_keep_awake()) last_input = ms;

    settings_watch(ms);

    int off_s = SCREEN_OFF_S[G.set.screen_off];
    if (screen_on && off_s) {
        u32 idle = ms - last_input;
        if (idle >= (u32)off_s * 1000) { screen_on = 0; plat_backlight(0); game_save(); plat_save_flush(0); }
        else if (!dimmed && idle + 5000 >= (u32)off_s * 1000) { dimmed = 1; plat_backlight(1); }
    }

    audio_frame(screen_on);
    if (screen_on) {
#if TAMA_DBG
        static u32 prev_start_us;
        static int prev_on;
        u32 t0 = plat_us();
#endif
        ui_update(ms);
#if TAMA_DBG
        u32 t1 = plat_us();
#endif
        plat_present_poll();
#ifdef TAMA_HOST
        { static int scrub = -1; if (scrub < 0) { const char *e = getenv("TAMA_SIM_SCRUB"); scrub = e && *e == '1'; }
          if (scrub) { u16 *f = gfx_fb(); for (int i = 0; i < SW * SH; i++) f[i] = (u16)(0xF81F ^ (i * 2654435761u >> 20)); } }
#endif
        ui_draw();
#if TAMA_DBG
        u32 t2 = plat_us();
#endif
        plat_audio_pump();
#if TAMA_DBG
        int px = gfx_present(0);
#else
        gfx_present(0);
#endif
        plat_audio_pump();
#if TAMA_DBG
        u32 t3 = plat_us();
        dbg_note_phases(t1 - t0, t2 - t1, t3 - t2, (u32)px, prev_on && us0 - prev_start_us < 400000u ? us0 - prev_start_us : 0);
        prev_start_us = us0; prev_on = 1;
#endif
        dbg_prof_frame();
        fps_note(us0, plat_us());
        dbg_note_frame(plat_ms() - ms);
        frame_next += FRAME_MS;
        if ((s32)(frame_next - plat_ms()) < 0) frame_next = plat_ms();
        idle_work(frame_next);
        plat_wait_until(frame_next);
    } else {
        ui_update(ms);
        dbg_note_frame(plat_ms() - ms);
        frame_next = ms + 100;
        plat_wait_until(frame_next);
    }
}
