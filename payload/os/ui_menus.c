#include "ui_int.h"
#include "catalog.h"
#include "petart.h"

static const u16 NEED_COL[N_COUNT] = { RGB(0xFF9F43), RGB(0xFF6B9A), RGB(0xF7B801), RGB(0x3DB8F5), RGB(0x4CC97B), RGB(0xA55BE0) };
static const int ID_GAUGE[N_COUNT] = { A_I_GAUGE_HUNGER, A_I_GAUGE_HAPPY, A_I_GAUGE_ENERGY, A_I_GAUGE_CLEAN, A_I_GAUGE_HEALTH, A_I_GAUGE_SPIRIT };
static const int ID_PAY_ON[N_COUNT] = { A_I_PAY_ON_HUNGER, A_I_PAY_ON_HAPPY, A_I_PAY_ON_ENERGY, A_I_PAY_ON_CLEAN, A_I_PAY_ON_HEALTH, A_I_PAY_ON_SPIRIT };
static const int ID_PAY_OFF[N_COUNT] = { A_I_PAY_OFF_HUNGER, A_I_PAY_OFF_HAPPY, A_I_PAY_OFF_ENERGY, A_I_PAY_OFF_CLEAN, A_I_PAY_OFF_HEALTH, A_I_PAY_OFF_SPIRIT };

#define BLACK 0
#define Z 4096
static int imul(int a, int q12) { return (int)((s64)a * q12 >> 12); }

const img_t *portrait_img(int species, int coat, int stage, const s8 *wear) {
    species = iclamp(species, 0, SP_COUNT - 1);
    stage = iclamp(stage, 0, 2);
    assets_load_portraits();
    const img_t *im = wear ? petart_portrait(species, coat, stage, wear) : NULL;
    if (!im && wear && (wear[0] >= 0 || wear[1] >= 0 || wear[2] >= 0 || wear[3] >= 0)) { petart_pump(); petart_pump(); petart_pump(); }
    return im ? im : PORTRAIT(species, coat, stage);
}
void portrait_draw(int species, int coat, int stage, const s8 *wear, int cxq, int cyq, int rq) {
    const img_t *im = portrait_img(species, coat, stage, wear);
    if (!im) return;
    int s12 = (int)((s64)rq * 2 * 4096 / ((s64)80 * 16));
    gfx_xf_push();
    gfx_xform(cxq, cyq, s12, s12);
    gfx_img(im, 0, 0, 256);
    gfx_xf_pop();
}

void open_dialog(int dlg, const char *title, const char *msg) {
    scr_t *s = push(SC_CONFIRM);
    s->dlg = dlg;
    int i = 0;
    for (; title[i] && i < 31; i++) s->title[i] = title[i];
    s->title[i] = 0;
    for (i = 0; msg[i] && i < 127; i++) s->msg[i] = msg[i];
    s->msg[i] = 0;
    s->sel = (dlg == DLG_RESET || dlg == DLG_POWER || dlg == DLG_GOODBYE) ? 1 : 0;
}
static int dlg_single(int d) { return d == DLG_RETIRE || d == DLG_INFO; }

enum { R_VOLUME, R_CLICKER, R_BRIGHT, R_LANG, R_LIFE, R_NAME, R_CLOCK, R_RESET, R_SCREEN, R_POWER, R_DEV, R_COUNT };
enum { K_PIPS, K_VALUE, K_LINK, K_TOGGLE };
#define S_ROWS 7
#define DEV_UNLOCK_MS 1500
typedef struct { const char *label; int ic, ic_on; u8 kind, danger; } srow_t;
static const srow_t SROWS[R_COUNT] = {
    { "Volume", A_I_SET_SPEAKER, A_I_SET_ON_SPEAKER, K_PIPS, 0 },
    { "Clicker", A_I_SET_CLICKER, A_I_SET_ON_CLICKER, K_TOGGLE, 0 },
    { "Brightness", A_I_SET_BRIGHT, A_I_SET_ON_BRIGHT, K_PIPS, 0 },
    { "Language", A_I_SET_GLOBE, A_I_SET_ON_GLOBE, K_VALUE, 0 },
    { "Lifespan", A_I_SET_HOURGLASS, A_I_SET_ON_HOURGLASS, K_VALUE, 0 },
    { "Pet name", A_I_SET_PENCIL, A_I_SET_ON_PENCIL, K_LINK, 0 },
    { "Set clock", A_I_SET_CLOCK, A_I_SET_ON_CLOCK, K_LINK, 0 },
    { "Reset lineage", A_I_SET_TRASH, A_I_SET_ON_TRASH, K_LINK, 1 },
    { "Screen off after", A_I_SET_MOON, A_I_SET_ON_MOON, K_VALUE, 0 },
    { "Power off", A_I_SET_POWER, A_I_SET_ON_POWER, K_LINK, 1 },
    { "Developer", A_I_SET_CODE, A_I_SET_ON_CODE, K_LINK, 0 },
};
static int set_rows(void) { return G.set.dev ? R_COUNT : R_COUNT - 1; }
typedef struct { int scroll, top; } set_priv_t;
typedef struct { int pos; } tree_priv_t;
typedef struct { int top, topq, n, rows; u32 stamp; } dev_priv_t;

static void open_clock(void) {
    scr_t *c = push(SC_CLOCK);
    u32 t = game_now();
    c->v[0] = hour_of(t); c->v[1] = minute_of(t);
}
static void settings_act(scr_t *s) {
    switch (s->sel) {
    case R_CLICKER: G.set.clicker = !G.set.clicker; if (G.set.clicker) plat_click(); break;
    case R_LANG: lang_set((lang_get() + 1) % LANG_COUNT); break;
    case R_LIFE: G.set.lifespan = (G.set.lifespan + 1) % 4; break;
    case R_NAME: if (G.has_pet) ui_open_name_entry(0); break;
    case R_CLOCK: open_clock(); break;
    case R_RESET: open_dialog(DLG_RESET, TR("Reset everything?"), TR("This erases your pet, family tree, coins and items. It cannot be undone.")); break;
    case R_SCREEN: G.set.screen_off = (G.set.screen_off + 1) % SCREEN_OFF_COUNT; break;
    case R_POWER: open_dialog(DLG_POWER, TR("Turn off?"), TR("Your pet lives in memory and will not survive power off. A new one arrives next time.")); break;
    case R_DEV: push(SC_DEVELOPER); break;
    }
}

static void dialog_yes(scr_t *s) {
    int d = s->dlg;
    pop();
    if (d == DLG_RESET) {
        while (nstack > 1) pop();
        game_reset_all();
        sys_brightness(G.set.brightness);
        new_pet();
    } else if (d == DLG_POWER) {
        sys_power_off();
    } else if (d == DLG_RETIRE) {
        ui_farewell_go();
    } else if (d == DLG_BUY) {
        ui_catalog_buy_confirmed();
    } else if (d == DLG_GOODBYE) {
        pet_say_goodbye();
        while (nstack > 1) pop();
        ui_start_farewell();
    }
}

#define MENU_ROWS 2
static void draw_menu(scr_t *s, int v) {
    int cov = s->cov;
    int k = imul(ease_out(v), Z - cov);
    dim(imul(v, Z - cov * 6 / 10), 82);
    if (cov > 4014) return;
    int x = -(156 * 16 * (Z - k) >> 12);
    static const char *const L[MENU_ROWS] = { "Family Tree", "Settings" };
    static const int I0[MENU_ROWS] = { A_I_MENU_TREE, A_I_MENU_GEAR };
    static const int I1[MENU_ROWS] = { A_I_MENU_ON_TREE, A_I_MENU_ON_GEAR };
    int rh = 34, pw = 188;
    panel_q(x - Q(14), Q(8), Q(pw), Q(58 + MENU_ROWS * rh), Q(16));
    gfx_circle(x + Q(25), Q(29), Q(12), ACC, 256);
    icon_f(A_I_PAW_MENU, x + Q(25), Q(29));
    tx_ls(TY_HEAD, TR("MENU"), x + Q(44), Q(29.5), INK, AL_LEFT, Q(1.5));
    gfx_rrect(x + Q(10), Q(46), Q(pw - 34), Q(1.5), Q(1), EDGE, 256);
    int y0 = 54;
    chip_q(x + Q(6), Q(y0) + s->selq * rh * 16 / 256 + Q(1.5), Q(pw - 26), Q(rh - 3), Q(12), ACC, 1, 1);
    for (int i = 0; i < MENU_ROWS; i++) {
        int on = i == s->sel, y = Q(y0 + i * rh + rh / 2);
        int dx = on ? (ease_back(prog((int)(T - s->bump0), 0, 250)) * 64 >> 12) : 0;
        icon_f(on ? I1[i] : I0[i], x + Q(26) + dx, y);
        if (on) tx_on(TY_BODY, TR(L[i]), x + Q(46) + dx, y + Q(0.5), ACC, AL_LEFT, 0);
        else tx(TY_BODY, TR(L[i]), x + Q(46) + dx, y + Q(0.5), INK, AL_LEFT);
        if (on) icon_f(A_I_CHEVR_W, x + Q(pw - 34) + (wave(ut(), 1047) * 19 >> 12), y);
    }
    battery_tag(314 + (((Z - k) * 80) >> 12), 6);
}

static void draw_status(scr_t *s, int v) {
    const pet_t *p = &G.pet;
    ui_room_side_view(ease_out(v));
    int k = ease_out(v), w = 198;
    int x = Q(116) + (((Z - k) * 220 * 16) >> 12);
    panel_q(x, Q(6), Q(w), Q(208), Q(14));
    tx(TY_HEAD, p->name, x + Q(12), Q(22.5), INK, AL_LEFT);
    const lifespan_t *life = &LIFESPANS[G.set.lifespan];
    const char *ds = life->manual ? TRF("Day {n}", "n", TI(age_days())) : TRF("Day {n}/{total}", "n", TI(age_days()), "total", TI(life->days));
    int dw = Q((TWq(TY_MICRO, ds) + Q(14) + 15) >> 4);
    chip_q(x + Q(w - 10) - dw, Q(14), dw, Q(17), -1, ACC2, 0, 1);
    tx_on(TY_MICRO, ds, x + Q(w - 10) - dw / 2, Q(23), ACC2, AL_CENTER, 0);
    gfx_rrect(x + Q(10), Q(37), Q(w - 20), Q(1.5), Q(1), EDGE, 256);
    int good = good_needs(), lw = 0;
    for (int i = 0; i < N_COUNT; i++) lw = imax(lw, TWq(TY_BODY, TR(NEED_LABEL[i])));
    int bx = x + Q(32) + ((lw + 15) & ~15) + Q(8), bw = x + Q(w - 26) - bx;
    for (int i = 0; i < N_COUNT; i++) {
        int y = Q(52) + i * Q(24), milli = p->need[i];
        int a = ease_out(prog((int)(T - s->t0), 80 + i * 50, 400));
        icon_f(ID_GAUGE[i], x + Q(20), y);
        tx(TY_BODY, TR(NEED_LABEL[i]), x + Q(32), y + Q(0.5), INK, AL_LEFT);
        int by = y - Q(4.5);
        gfx_rrect(bx, by, bw, Q(9), Q(4.5), TRACK, 256);
        u16 col = (good >> i & 1) ? NEED_COL[i] : milli >= 40000 ? RGB(0xF7A440) : RGB(0xF2667A);
        int fw = imax(Q(9), (int)((s64)bw * milli / 100000 * a >> 12));
        gfx_rrect(bx, by, fw, Q(9), Q(4.5), col, 256);
        gfx_rrect(bx + Q(2.5), by + Q(1.5), imax(Q(4), fw - Q(5)), Q(2.5), Q(1.2), WHITE, 90);
        gfx_rrect(bx + (int)((s64)bw * DATA_GOOD / 100) - Q(0.75), by, Q(1.5), Q(9), 0, PANEL, 256);
        if (good >> i & 1) icon_f(A_I_CHECK, x + Q(w - 15), y);
        else gfx_circle(x + Q(w - 15), y, Q(3.5), TRACK, 256);
    }
    gfx_rrect(x + Q(10), Q(185), Q(w - 20), Q(1.5), Q(1), EDGE, 256);
    const char *bond = TR("Bond");
    tx(TY_BODY, bond, x + Q(12), Q(200), INK, AL_LEFT);
    hearts_s(x + Q(20) + TWq(TY_BODY, bond), Q(200), (p->bond + 10000) / 20000, 14);
}

static void row_value(int row, char *buf, const char **out) {
    *out = "";
    switch (row) {
    case R_LANG: *out = LANG_NAME[lang_get()]; break;
    case R_LIFE: *out = TR(LIFESPANS[G.set.lifespan].label); break;
    case R_NAME: *out = G.has_pet ? G.pet.name : "-"; break;
    case R_CLOCK: { u32 t = game_now(); char *p = fmt_2(buf, (u32)hour_of(t)); p = fmt_s(p, ":"); fmt_2(p, (u32)minute_of(t)); *out = buf; break; }
    case R_SCREEN: *out = TR(SCREEN_OFF_LABEL[G.set.screen_off]); break;
    }
}
static void draw_settings(scr_t *s, int v) {
    set_priv_t *sp = SCR_PRIV(s, set_priv_t);
    pattern_bg(v);
    gfx_alpha(v >> 4);
    int k = ease_back(imin(Z, v));
    int x = 20, w = 280, rh = Q(24);
    int y0 = Q(35) + (((Z - k) * 24 * 16) >> 12);
    panel_q(Q(x), y0 - Q(9), Q(w), S_ROWS * rh + Q(16), Q(14));
    ribbon(160, 2 - (((Z - k) * 30) >> 12), TR("Settings"), TY_TITLE, 26, 140);
    int scroll = sp->scroll, nrows = set_rows();
    gfx_clip(x + 4, (y0 >> 4) - 3, w - 8, (S_ROWS * rh >> 4) + 6);
    chip_q(Q(x + 6), y0 + (s->selq * rh >> 8) - (int)((s64)scroll * rh >> 12) + Q(0.5), Q(w - 12), rh - Q(1), Q(11), ACC, 1, 1);
    for (int i = 0; i < nrows; i++) {
        int yrow = y0 + i * rh - (int)((s64)scroll * rh >> 12);
        if (yrow < y0 - rh || yrow > y0 + S_ROWS * rh) continue;
        const srow_t *r = &SROWS[i];
        int on = i == s->sel, y = yrow + rh / 2;
        u16 ink = r->danger ? RGB(0xC2364D) : INK;
        int dx = on ? (ease_back(prog((int)(T - s->bump0), 0, 250)) * 48 >> 12) : 0;
        icon_f(on ? r->ic_on : r->ic, Q(x + 22) + dx, y);
        const char *lab = TR(r->label);
        if (on) tx_on(TY_BODY, lab, Q(x + 40) + dx, y + Q(0.5), ACC, AL_LEFT, 0);
        else tx(TY_BODY, lab, Q(x + 40) + dx, y + Q(0.5), ink, AL_LEFT);
        int rx = Q(x + w - 14);
        if (r->kind == K_PIPS) {
            int adj = on && s->adj, val = i == R_VOLUME ? G.set.volume : G.set.brightness;
            for (int j = 0; j < 5; j++) {
                int up = j < val ? (j * 96 + 5) / 10 : 0;
                u16 c = j < val ? (on ? WHITE : ACC) : (on ? BLACK : TRACK);
                int al = j < val ? 256 : on ? 56 : 256;
                gfx_rrect(rx - Q(62) + j * Q(12) - (adj ? Q(9) : 0), y - Q(7) - up, Q(9), Q(14) + up, Q(3.5), c, al);
            }
            if (adj) {
                int wg = wave(ut(), 898) * 19 >> 12;
                icon_f(A_I_CHEVL10_W, rx - Q(80) - wg, y);
                icon_f(A_I_CHEVR10_W, rx - Q(1) + wg, y);
            } else if (val == 0) {
                if (on) tx_on(TY_BODY, TR("OFF"), rx - Q(69), y + Q(0.5), ACC, AL_RIGHT, 0);
                else tx(TY_BODY, TR("OFF"), rx - Q(69), y + Q(0.5), SOFT, AL_RIGHT);
            }
        } else if (r->kind == K_TOGGLE) {
            int val = G.set.clicker;
            gfx_rrect(rx - Q(34), y - Q(9), Q(34), Q(18), Q(9), val ? GREEN : on ? BLACK : TRACK, val || !on ? 256 : 64);
            gfx_circle(val ? rx - Q(9) : rx - Q(25), y, Q(6.6), WHITE, 256);
            if (on) tx_on(TY_BODY, TR(val ? "ON" : "OFF"), rx - Q(41), y + Q(0.5), ACC, AL_RIGHT, 0);
            else tx(TY_BODY, TR(val ? "ON" : "OFF"), rx - Q(41), y + Q(0.5), SOFT, AL_RIGHT);
        } else {
            char tm[8]; const char *val;
            row_value(i, tm, &val);
            int link = r->kind == K_LINK;
            int room = rx - (link ? Q(14) : 0) - (Q(x + 40) + dx + TWq(TY_BODY, lab) + Q(8));
            char vs[48]; int n = 0;
            while (val[n] && n < 46) { vs[n] = val[n]; n++; }
            vs[n] = 0;
            if (TWq(TY_BODY, vs) > room) {
                while (n > 1 && TWq(TY_BODY, vs) > room) { do n--; while (n > 0 && (vs[n] & 0xC0) == 0x80); vs[n] = 0; }
                do n--; while (n > 0 && (vs[n] & 0xC0) == 0x80);
                if (n < 0) n = 0;
                fmt_s(vs + n, "…");
            }
            if (on) tx_on(TY_BODY, vs, rx - (link ? Q(14) : 0), y + Q(0.5), ACC, AL_RIGHT, 0);
            else tx(TY_BODY, vs, rx - (link ? Q(14) : 0), y + Q(0.5), SOFT, AL_RIGHT);
            if (link) icon_f(on ? A_I_CHEVR_W : A_I_CHEVR11_SOFT, rx - Q(4), y);
        }
    }
    gfx_noclip();
    if (nrows > S_ROWS) {
        int th = S_ROWS * rh * S_ROWS / nrows;
        int ty = y0 + (int)((s64)(S_ROWS * rh - th) * scroll / ((nrows - S_ROWS) * Z));
        gfx_rrect(Q(x + w) - Q(5.5), y0, Q(2.5), S_ROWS * rh, Q(1.2), TRACK, 256);
        gfx_rrect(Q(x + w) - Q(5.5), ty, Q(2.5), th, Q(1.2), SOFT, 256);
    }
    gfx_alpha(256);
}

#define DEV_MAXLINES 40
#define DEV_LH 14
static char dev_lines[DEV_MAXLINES][48];
static void draw_dev(scr_t *s, int v) {
    dev_priv_t *dp = SCR_PRIV(s, dev_priv_t);
    pattern_bg(v);
    gfx_alpha(v >> 4);
    int k = ease_back(imin(Z, v));
    int x = 20, w = 280, rh = Q(24);
    int y0 = Q(35) + (((Z - k) * 24 * 16) >> 12);
    panel_q(Q(x), y0 - Q(9), Q(w), Q(192), Q(14));
    ribbon(160, 2 - (((Z - k) * 30) >> 12), TR("Developer"), TY_TITLE, 26, 140);
    int y = y0 + rh / 2, dx = ease_back(prog((int)(T - s->bump0), 0, 250)) * 48 >> 12;
    chip_q(Q(x + 6), y0 + Q(0.5), Q(w - 12), rh - Q(1), Q(11), ACC, 1, 1);
    icon_f(A_I_SET_ON_CLOCK, Q(x + 22) + dx, y);
    tx_on(TY_BODY, TR("FPS counter"), Q(x + 40) + dx, y + Q(0.5), ACC, AL_LEFT, 0);
    int rx = Q(x + w - 14), val = G.set.fps;
    gfx_rrect(rx - Q(34), y - Q(9), Q(34), Q(18), Q(9), val ? GREEN : BLACK, val ? 256 : 64);
    gfx_circle(val ? rx - Q(9) : rx - Q(25), y, Q(6.6), WHITE, 256);
    tx_on(TY_BODY, TR(val ? "ON" : "OFF"), rx - Q(41), y + Q(0.5), ACC, AL_RIGHT, 0);
    tx(TY_SMALL, TR("Troubleshooting"), Q(x + 14), y0 + rh + Q(13), SOFT, AL_LEFT);
    gfx_rrect(Q(x + 10), y0 + rh + Q(22), Q(w - 20), Q(1.5), Q(1), EDGE, 256);
    if (!dp->stamp || T - dp->stamp >= 500) { dp->stamp = T; dp->n = wrap_n(TY_SMALL, sys_info(), w - 30, dev_lines, DEV_MAXLINES); }
    int ty = y0 + rh + Q(28), boxh = 192 - 9 - (24 + 28) - 6;
    int n = dp->n, rows = boxh / DEV_LH;
    dp->rows = rows;
    dp->top = iclamp(dp->top, 0, imax(0, n - rows));
    gfx_clip(x + 4, ty >> 4, w - 8, rows * DEV_LH);
    for (int i = 0; i < n; i++) {
        int yq = ty + (int)((s64)(i * Z - dp->topq) * DEV_LH * 16 >> 12) + Q(DEV_LH / 2);
        if (yq < ty - Q(DEV_LH) || yq > ty + Q(rows * DEV_LH + DEV_LH)) continue;
        tx(TY_SMALL, dev_lines[i], Q(x + 15), yq, INK, AL_LEFT);
    }
    gfx_noclip();
    if (n > rows) {
        int sh = Q(rows * DEV_LH), bh = sh * rows / n;
        int by = ty + (int)((s64)(sh - bh) * dp->topq / ((n - rows) * Z));
        gfx_rrect(Q(x + w - 9), ty, Q(3), sh, Q(1.5), TRACK, 256);
        gfx_rrect(Q(x + w - 9), by, Q(3), bh, Q(1.5), ACC, 256);
    }
    gfx_alpha(256);
}
static void dev_wheel(scr_t *s, int d) {
    dev_priv_t *dp = SCR_PRIV(s, dev_priv_t);
    int k = iclamp(dp->top + d, 0, imax(0, dp->n - dp->rows));
    if (k != dp->top) { dp->top = k; sfx(SFX_TICK); }
}
static void dev_button(scr_t *s, int b) {
    if (b == UI_MENU) { sfx(SFX_BACK); game_save(); pop(); }
    else if (b == UI_CENTER) { G.set.fps = !G.set.fps; s->bump0 = T; sfx(SFX_SELECT); game_save(); }
}
static void dev_update(scr_t *s, int dt) {
    dev_priv_t *dp = SCR_PRIV(s, dev_priv_t);
    int target = dp->top * Z;
    dp->topq += (target - dp->topq) * ease_k(dt, 22) >> 12;
    if (iabs(target - dp->topq) < 4) dp->topq = target;
}

static void draw_clock(scr_t *s, int v) {
    dim(v, 115);
    int k = ease_back(imin(Z, v));
    pop_begin(Q(160), Q(118), k, k);
    gfx_alpha(v >> 4);
    panel_q(Q(-92), Q(-60), Q(184), Q(120), Q(16));
    ribbon(0, -74, TR("Set clock"), TY_TITLE, 26, 120);
    for (int i = 0; i < 2; i++) {
        int on = s->field == i, x = i ? 36 : -36;
        int b = on ? (ease_back(prog((int)(T - s->bump0), 0, 200)) * 32 >> 12) : 0;
        if (on) chip_q(Q(x - 28), Q(-26) - b, Q(56), Q(52) + b * 2, Q(12), ACC, 1, 1);
        else gfx_rrect(Q(x - 28), Q(-26), Q(56), Q(52), Q(12), TRACK, 256);
        char d[4]; fmt_2(d, (u32)s->v[i]);
        if (on) tx_on(TY_HUGE, d, Q(x), Q(1.5), ACC, AL_CENTER, 0);
        else tx(TY_HUGE, d, Q(x), Q(1.5), INK, AL_CENTER);
        if (on) {
            int o = wave(ut(), 898) * 13 >> 12;
            gfx_tri(Q(x) - Q(5.5), Q(-31.5) - o, Q(x) + Q(5.5), Q(-31.5) - o, Q(x), Q(-37.5) - o, ACC, 256);
            gfx_tri(Q(x) - Q(5.5), Q(34.5) + o, Q(x), Q(40.5) + o, Q(x) + Q(5.5), Q(34.5) + o, ACC, 256);
        }
    }
    gfx_circle(0, Q(-7), Q(3), INK, 256);
    gfx_circle(0, Q(9), Q(3), INK, 256);
    gfx_alpha(256);
    pop_end();
}

static void draw_confirm(scr_t *s, int v) {
    dim(v, 128);
    char lines[4][48];
    int rows, w = 272;
    rows = wrap(TY_BODY, s->msg, w - 36, lines);
    int h = Q(106) + rows * Q(18);
    int k = ease_back(imin(Z, v)), sc = 3072 + (k >> 2);
    pop_begin(Q(160), Q(112), sc, sc);
    gfx_alpha(v >> 4);
    int d = s->dlg, single = dlg_single(d), danger = d == DLG_RESET || d == DLG_POWER;
    panel_q(Q(-w / 2), -h / 2, Q(w), h, Q(18));
    u16 hc = danger ? DANGER : ACC;
    gfx_circle(0, -h / 2, Q(18), hc, 256);
    gfx_ring(0, -h / 2, Q(18), Q(3), PANEL, 256);
    int ic = d == DLG_RESET ? A_I_DLG_TRASH : d == DLG_POWER ? A_I_DLG_POWER : d == DLG_RETIRE || d == DLG_GOODBYE ? A_I_DLG_TREE : d == DLG_BUY ? A_I_DLG_BAG : A_I_DLG_INFO;
    icon_f(ic, 0, -h / 2);
    tx(TY_HEAD, s->title, 0, -h / 2 + Q(34), INK, AL_CENTER);
    for (int i = 0; i < rows; i++) tx(TY_BODY, lines[i], 0, -h / 2 + Q(58) + i * Q(18), INK, AL_CENTER);
    const char *yes = TR(d == DLG_RESET ? "Erase" : d == DLG_POWER ? "Turn off" : d == DLG_RETIRE ? "Goodbye" : d == DLG_GOODBYE ? "Yes" : d == DLG_BUY ? "Buy" : "OK");
    const char *no = TR(d == DLG_POWER || d == DLG_BUY ? "Cancel" : d == DLG_GOODBYE ? "Not yet" : "Keep");
    int nb = single ? 1 : 2, bw = single ? 130 : 112, gap = 12, total = nb * bw + (nb - 1) * gap;
    for (int i = 0; i < nb; i++) {
        int on = i == s->sel, x = -total / 2 + i * (bw + gap), y = h / 2 - Q(38);
        int pp = on ? (ease_back(prog((int)(T - s->bump0), 0, 200)) * 24 >> 12) : 0;
        u16 fill = i == 0 && danger ? DANGER : ACC;
        if (on) chip_q(Q(x) - pp, y - pp, Q(bw) + pp * 2, Q(28) + pp * 2, Q(14), fill, 1, 1);
        else gfx_rrect(Q(x), y, Q(bw), Q(28), Q(14), TRACK, 256);
        if (on) tx_on(TY_BODY, i == 0 ? yes : no, Q(x) + Q(bw) / 2, y + Q(14.5), fill, AL_CENTER, 0);
        else tx(TY_BODY, i == 0 ? yes : no, Q(x) + Q(bw) / 2, y + Q(14.5), SOFT, AL_CENTER);
    }
    gfx_alpha(256);
    pop_end();
}

static void draw_payout(scr_t *s, int v) {
    dim(v, 128);
    int t = (int)(T - s->t0), k = ease_back(imin(Z, v)), sc = 3072 + (k >> 2);
    pop_begin(Q(160), Q(114), sc, sc);
    gfx_alpha(v >> 4);
    panel_q(Q(-128), Q(-84), Q(256), Q(176), Q(16));
    ribbon(0, -98, TR("Good morning!"), TY_TITLE, 26, 150);
    tx(TY_SMALL, TR("Last night's bedtime check"), 0, Q(-50), SOFT, AL_CENTER);
    for (int i = 0; i < N_COUNT; i++) {
        int ok = !(s->pay.lows >> i & 1);
        int kk = ease_back(prog(t, 300 + i * 140, 300));
        int x = -100 + i * 40, y = -20;
        pop_begin(Q(x), Q(y), kk, kk);
        gfx_circle(0, 0, Q(18), ok ? NEED_COL[i] : TRACK, 256);
        gfx_ellipse(0, Q(-8), Q(12), Q(6.5), 0, WHITE, 51);
        icon(ok ? ID_PAY_ON[i] : ID_PAY_OFF[i], 0, 0);
        int k2 = ease_back(prog(t, 450 + i * 140, 250));
        gfx_circle(Q(13), Q(13), imul(Q(8), k2), ok ? RGB(0x2FAE5F) : RGB(0xE0566B), 256);
        if (k2 > 0) gfx_ring(Q(13), Q(13), imul(Q(8), k2), Q(1.5), PANEL, 256);
        if (k2 > 2048) icon(ok ? A_I_CHECK10_W : A_I_X10_W, 13, 13);
        pop_end();
    }
    int k3 = ease_back(prog(t, 1150, 350));
    pop_begin(0, Q(36), k3, k3);
    if (s->pay.owed > 0) {
        char num[12]; char *p = fmt_s(num, "+"); fmt_u(p, (u32)(((s64)s->pay.owed * prog(t, 1200, 600) + 2048) >> 12));
        int wq = TWq(TY_BIG, num);
        icon_f(A_I_COIN28, -wq / 2 - Q(8), 0);
        tx(TY_BIG, num, -wq / 2 + Q(12), Q(1.5), INK, AL_LEFT);
        tx(TY_BODY, TR(s->pay.ok ? "A perfect day!" : "From earlier perfect days"), 0, Q(32), TH->text, AL_CENTER);
    } else {
        tx(TY_HEAD, TR("No coins this time"), 0, Q(-8), INK, AL_CENTER);
        char ln[3][48]; int nl = wrap_n(TY_SMALL, TR("Keep all six needs good until bedtime"), 232, ln, 3);
        for (int i = 0; i < nl; i++) tx(TY_SMALL, ln[i], 0, Q(14) + i * Q(16), SOFT, AL_CENTER);
    }
    pop_end();
    gfx_alpha(256);
    pop_end();
}

typedef struct {
    const char *name; int species, coat, gen, stage, current, days, bond5, perfect;
    const s8 *wear;
} entry_t;
static int tree_count(void) { return G.nline + (G.has_pet ? 1 : 0); }
static void tree_entry(int i, entry_t *e) {
    memset(e, 0, sizeof *e);
    if (i < G.nline) {
        const lineage_t *l = &G.line[i];
        e->name = l->name; e->species = l->species; e->coat = l->coat; e->gen = l->gen; e->stage = 2; e->wear = l->wear;
        e->days = imax(1, (int)((l->retired - l->born + DAY_S / 2) / DAY_S));
        e->bond5 = (l->bond + 10) / 20; e->perfect = l->perfect_days;
    } else {
        const pet_t *p = &G.pet;
        e->name = p->name; e->species = p->species; e->coat = p->coat; e->gen = p->gen; e->stage = p->stage; e->current = 1; e->wear = G.equip;
        e->days = age_days(); e->bond5 = (p->bond + 10000) / 20000; e->perfect = p->perfect_days;
    }
}
static int sin_branch(int xq12) {
    int a = (int)((s64)xq12 * 7334 / 4096000);
    return isin(a & 1023) * 48 >> 12;
}
static void draw_tree(scr_t *s, int v) {
    tree_priv_t *tp = SCR_PRIV(s, tree_priv_t);
    pattern_bg(v);
    gfx_alpha(v >> 4);
    int k = ease_back(imin(Z, v));
    ribbon(160, 6 - (((Z - k) * 30) >> 12), TR("Family Tree"), TY_TITLE, 28, 150);
    int n = tree_count(), pos = tp->pos;
    int cy = 98, pts[2 * 60], np = 0;
    for (int x = -10; x <= SW + 10; x += 6) {
        pts[np++] = Q(x);
        pts[np++] = Q(cy + 30) + sin_branch(x * Z + pos * 78);
    }
    gfx_polyline(pts, np / 2, Q(4), RGB(0xB98558), 256);
    for (int i = -3; i <= n + 2; i++) {
        int lx = Q(160) + (int)((s64)((i * Z + Z / 2) - pos) * 78 * 16 >> 12);
        if (lx < Q(-20) || lx > Q(SW + 20)) continue;
        int ly = Q(cy + 30) + sin_branch(lx * 256 + pos * 78);
        u16 c = i & 1 ? RGB(0x7CC96F) : RGB(0x9BDB8A);
        gfx_ellipse(lx, ly - Q(6), Q(7), Q(3.6), -114, c, 256);
        gfx_ellipse(lx + Q(7), ly + Q(5), Q(6), Q(3.2), 98, c, 256);
    }
    int order[LINEAGE_MAX + 1], no = 0;
    for (int i = 0; i < n; i++) {
        int xq = Q(160) + (int)((s64)(i * Z - pos) * 78 * 16 >> 12);
        if (xq < Q(-50) || xq > Q(SW + 50)) continue;
        order[no++] = i;
    }
    for (int a = 1; a < no; a++) {
        int t = order[a], b = a - 1, dt = iabs(t * Z - pos);
        while (b >= 0 && iabs(order[b] * Z - pos) < dt) { order[b + 1] = order[b]; b--; }
        order[b + 1] = t;
    }
    for (int oi = 0; oi < no; oi++) {
        entry_t e; tree_entry(order[oi], &e);
        if (petart_portrait_loaded(e.species, e.stage)) (void)portrait_img(e.species, e.coat, e.stage, e.wear);
    }
    for (int oi = 0; oi < no; oi++) {
        int i = order[oi];
        entry_t e; tree_entry(i, &e);
        int d = i * Z - pos, sel = i == s->sel;
        int x = Q(160) + (int)((s64)d * 78 * 16 >> 12);
        int near = imax(0, Z - iabs(d));
        int r = Q(22) + (Q(12) * near >> 12) + (sel ? (ease_back(prog((int)(T - s->bump0), 0, 250)) * 32 >> 12) - Q(2) : 0);
        int y = Q(cy) - (Q(6) * near >> 12);
        gfx_circle(x, y + Q(3), r + Q(3.5), SHADE, SHADE_A);
        gfx_circle(x, y, r + Q(3.5), sel ? ACC : EDGE, 256);
        gfx_circle(x, y, r + Q(1.4), PANEL, 256);
        portrait_draw(e.species, e.coat, e.stage, e.wear, x, y, r);
        int bx = x - (r * 78 / 100), by = y - (r * 78 / 100);
        gfx_circle(bx, by, Q(9.5), ACC2, 256);
        gfx_ring(bx, by, Q(9.5), Q(1.5), PANEL, 256);
        tx_on(TY_MICRO, TI(e.gen), bx, by + Q(0.5), ACC2, AL_CENTER, 0);
        if (e.current) {
            int nw = Q((TWq(TY_MICRO, TR("NOW")) + Q(18) + 15) >> 4);
            chip_q(x - nw / 2, y + r - Q(4), nw, Q(16), -1, ACC, 1, 1);
            tx_on(TY_MICRO, TR("NOW"), x, y + r + Q(4.5), ACC, AL_CENTER, Q(0.4));
        }
    }
    if (n > 0) {
        entry_t e; tree_entry(iclamp(s->sel, 0, n - 1), &e);
        int y = Q(148) + (((Z - k) * 60 * 16) >> 12);
        panel_q(Q(16), y, Q(288), Q(66), Q(14));
        tx(TY_HEAD, e.name[0] ? e.name : "???", Q(30), y + Q(15), INK, AL_LEFT);
        tx(TY_SMALL, TRF("{species} · Generation {n}", "species", TR(SPECIES_NAME[e.species]), "n", TI(e.gen)), Q(30), y + Q(33), SOFT, AL_LEFT);
        tx(TY_SMALL, e.current ? TRF("Day {n} · {stage}", "n", TI(e.days), "stage", TR(STAGE_LABEL[e.stage])) : TRN(e.days, "Lived {n} day", "Lived {n} days"),
           Q(30), y + Q(51), INK, AL_LEFT);
        hearts_s(Q(304 - 14 - 5 * 15 + 2), y + Q(15), e.bond5, 13);
        const char *perf = TRF("{n} perfect", "n", TI(e.perfect));
        int pw = TWq(TY_SMALL, perf);
        icon_f(A_I_COIN14, Q(290) - pw - Q(10), y + Q(50));
        tx(TY_SMALL, perf, Q(290), y + Q(51), INK, AL_RIGHT);
        if (n == 1) tx_st(TY_SMALL, TR("Your family tree starts here"), Q(160), y - Q(10), WHITE, RGB(0x3C2210), 7, AL_CENTER);
    }
    gfx_alpha(256);
}

static void menu_wheel(scr_t *s, int d) {
    int o = s->sel; sel_move(s, d, MENU_ROWS, 0);
    if (s->sel != o) sfx(SFX_TICK);
}
static void settings_wheel(scr_t *s, int d) {
    if (s->adj) {
        if (s->sel == R_VOLUME) G.set.volume = iclamp(G.set.volume + d, 0, VOLUME_MAX);
        else { G.set.brightness = iclamp(G.set.brightness + d, 1, 5); sys_brightness(G.set.brightness); }
        sfx(SFX_TICK);
    } else {
        int o = s->sel; sel_move(s, d, set_rows(), 0);
        if (s->sel != o) sfx(SFX_TICK);
    }
}
static void clock_wheel(scr_t *s, int d) {
    if (s->field) s->v[1] = (s->v[1] + d + 60) % 60; else s->v[0] = (s->v[0] + d + 24) % 24;
    s->bump0 = T;
    sfx(SFX_TICK);
}
static void confirm_wheel(scr_t *s, int d) {
    if (dlg_single(s->dlg)) return;
    int o = s->sel; sel_move(s, d, 2, 0);
    if (s->sel != o) sfx(SFX_TICK);
}
static void tree_wheel(scr_t *s, int d) {
    int n = tree_count(), k = iclamp(s->sel + d, 0, imax(0, n - 1));
    if (k != s->sel) { s->sel = k; s->bump0 = T; sfx(SFX_TICK); }
}

static void menu_button(scr_t *s, int b) {
    if (b == UI_MENU) { sfx(SFX_BACK); pop(); }
    else if (b == UI_CENTER) {
        sfx(SFX_SELECT);
        scr_t *n = push(s->sel == 0 ? SC_TREE : SC_SETTINGS);
        if (n->kind == SC_TREE) { int c = tree_count(); n->sel = imax(0, c - 1); SCR_PRIV(n, tree_priv_t)->pos = n->sel * Z; n->selq = n->sel * 256; }
    }
}
static void status_button(scr_t *s, int b) {
    (void)s;
    if (b == UI_MENU || b == UI_CENTER) { sfx(SFX_BACK); pop(); }
}
static void tree_button(scr_t *s, int b) {
    if (b == UI_MENU) { sfx(SFX_BACK); pop(); return; }
    if (b == UI_CENTER && s->sel == G.nline && G.has_pet && pet_can_say_goodbye()) {
        sfx(SFX_SELECT);
        open_dialog(DLG_GOODBYE, TRF("Say goodbye to {name}?", "name", G.pet.name),
                    TRF("{name} will join the Family Tree and a new animal will arrive.", "name", G.pet.name));
    }
}
static void settings_button(scr_t *s, int b) {
    if (s->adj) { if (b == UI_CENTER || b == UI_MENU) { s->adj = 0; sfx(SFX_SELECT); game_save(); } return; }
    if (b == UI_NEXT) {
        s->v[0] = (s->v[0] > 0 && T - (u32)s->v[1] < DEV_UNLOCK_MS ? s->v[0] : 0) + 1;
        s->v[1] = (int)T;
        if (s->v[0] >= 3 && !G.set.dev) {
            G.set.dev = 1; game_save();
            s->sel = R_DEV; s->bump0 = T;
            sfx(SFX_SPARKLE);
            toast(TR("Developer mode on"), A_I_TOAST_CODE, 2000);
        }
        return;
    }
    if (b == UI_MENU) { sfx(SFX_BACK); game_save(); pop(); }
    else if (b == UI_CENTER) {
        sfx(SFX_SELECT);
        s->bump0 = T;
        if (SROWS[s->sel].kind == K_PIPS) s->adj = 1; else settings_act(s);
        game_save();
    }
}
static void clock_button(scr_t *s, int b) {
    if (b == UI_MENU) { sfx(SFX_BACK); if (s->field) s->field = 0; else pop(); }
    else if (b == UI_CENTER) {
        sfx(SFX_SELECT);
        if (!s->field) { s->field = 1; s->bump0 = T; return; }
        u32 now = game_now();
        u32 day = now / DAY_S;
        u32 tgt = day * DAY_S + (u32)s->v[0] * HOUR_S + (u32)s->v[1] * MIN_S;
        game_shift_clock((s32)(tgt - now));
        sys_set_time(tgt);
        game_save();
        pop();
        toast(TR("Clock set"), A_I_TOAST_CLOCK, 2000);
    }
}
static void confirm_button(scr_t *s, int b) {
    if (dlg_single(s->dlg)) {
        if (b == UI_CENTER) { sfx(SFX_SELECT); dialog_yes(s); }
        else if (b == UI_MENU) { sfx(SFX_BACK); if (s->dlg == DLG_RETIRE) dialog_yes(s); else pop(); }
        return;
    }
    if (b == UI_MENU) { sfx(SFX_BACK); pop(); }
    else if (b == UI_CENTER) { if (s->sel == 0) dialog_yes(s); else { sfx(SFX_BACK); pop(); } }
}
static void payout_button(scr_t *s, int b) {
    if (b == UI_CENTER && T - s->t0 > 1200) { sfx(SFX_SELECT); pop(); if (s->pay.owed > 0 && pet_act() == PA_IDLE) pet_play(PA_JOY, 1100, 0); }
}

static void settings_update(scr_t *s, int dt) {
    set_priv_t *sp = SCR_PRIV(s, set_priv_t);
    if (s->sel < sp->top) sp->top = s->sel;
    else if (s->sel > sp->top + S_ROWS - 1) sp->top = s->sel - (S_ROWS - 1);
    sp->top = iclamp(sp->top, 0, set_rows() - S_ROWS);
    int target = sp->top * Z;
    sp->scroll += (target - sp->scroll) * ease_k(dt, 16) >> 12;
    if (iabs(target - sp->scroll) < 4) sp->scroll = target;
}
static void tree_update(scr_t *s, int dt) {
    tree_priv_t *tp = SCR_PRIV(s, tree_priv_t);
    int target = s->sel * Z;
    tp->pos += (int)((s64)(target - tp->pos) * ease_k(dt, 14) >> 12);
    if (iabs(target - tp->pos) < 2) tp->pos = target;
}
static void payout_update(scr_t *s, int dt) {
    (void)dt;
    if (!s->v[1]) { s->v[1] = 1; sfx(s->pay.owed > 0 ? SFX_FANFARE : SFX_WAKE); }
    if (!s->v[0] && T - s->t0 > 1250 && s->pay.owed > 0) { s->v[0] = 1; sfx(SFX_COIN); fx_coins(160, 150, 16); }
}

static int menu_hints(scr_t *s, hint_t *h) {
    (void)s;
    int n = 0;
    HINT(G_WHEEL, "Choose"); HINT(G_CENTER, "Open"); HINT(G_MENU, "Back");
    return n;
}
static int status_hints(scr_t *s, hint_t *h) {
    (void)s;
    int n = 0;
    HINT(G_MENU, "Back");
    return n;
}
static int tree_hints(scr_t *s, hint_t *h) {
    int n = 0;
    HINT(G_WHEEL, "Browse");
    if (s->sel == G.nline && pet_can_say_goodbye()) HINT(G_CENTER, "Say goodbye");
    HINT(G_MENU, "Back");
    return n;
}
static int settings_hints(scr_t *s, hint_t *h) {
    int n = 0;
    if (s->adj) { HINT(G_WHEEL, "Adjust"); HINT(G_CENTER, "Done"); }
    else { HINT(G_WHEEL, "Choose"); HINT(G_CENTER, "Change"); HINT(G_MENU, "Back"); }
    return n;
}
static int dev_hints(scr_t *s, hint_t *h) {
    (void)s;
    int n = 0;
    HINT(G_WHEEL, "Scroll"); HINT(G_CENTER, "Change"); HINT(G_MENU, "Back");
    return n;
}
static int clock_hints(scr_t *s, hint_t *h) {
    int n = 0;
    HINT(G_WHEEL, "Change"); HINT(G_CENTER, s->field ? "Set" : "Next"); HINT(G_MENU, "Cancel");
    return n;
}
static int confirm_hints(scr_t *s, hint_t *h) {
    int n = 0;
    if (dlg_single(s->dlg)) HINT(G_CENTER, "OK");
    else { HINT(G_WHEEL, "Choose"); HINT(G_CENTER, "OK"); HINT(G_MENU, "Back"); }
    return n;
}
static int payout_hints(scr_t *s, hint_t *h) {
    (void)s;
    int n = 0;
    HINT(G_CENTER, "OK");
    return n;
}

static const screen_def_t menu_def = { .input_wheel = menu_wheel, .input_button = menu_button, .draw = draw_menu, .hints = menu_hints };
static const screen_def_t status_def = { .input_button = status_button, .draw = draw_status, .hints = status_hints, .pan = 80 };
static const screen_def_t settings_def = { .input_wheel = settings_wheel, .input_button = settings_button, .update = settings_update, .draw = draw_settings, .hints = settings_hints, .opaque = 1 };
static const screen_def_t dev_def = { .input_wheel = dev_wheel, .input_button = dev_button, .update = dev_update, .draw = draw_dev, .hints = dev_hints, .opaque = 1 };
static const screen_def_t clock_def = { .input_wheel = clock_wheel, .input_button = clock_button, .draw = draw_clock, .hints = clock_hints };
static const screen_def_t confirm_def = { .input_wheel = confirm_wheel, .input_button = confirm_button, .draw = draw_confirm, .hints = confirm_hints };
static const screen_def_t payout_def = { .input_button = payout_button, .update = payout_update, .draw = draw_payout, .hints = payout_hints };
static const screen_def_t tree_def = { .input_wheel = tree_wheel, .input_button = tree_button, .update = tree_update, .draw = draw_tree, .hints = tree_hints, .opaque = 1 };

void ui_menus_register(void) {
    ui_screen_register(SC_MENU, &menu_def);
    ui_screen_register(SC_STATUS, &status_def);
    ui_screen_register(SC_SETTINGS, &settings_def);
    ui_screen_register(SC_DEVELOPER, &dev_def);
    ui_screen_register(SC_CLOCK, &clock_def);
    ui_screen_register(SC_CONFIRM, &confirm_def);
    ui_screen_register(SC_PAYOUT, &payout_def);
    ui_screen_register(SC_TREE, &tree_def);
}

__attribute__((weak)) void ui_room_side_view(int k) { (void)k; }
