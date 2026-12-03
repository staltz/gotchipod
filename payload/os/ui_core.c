#include "ui_int.h"
#ifdef TAMA_HOST
#include <stdio.h>
#endif
#include "plat.h"
#include "dbgcmd.h"
#include "room.h"

u32 T;
static u32 last_T, t_boot;
static int batt_pct = 100, batt_chg;
static u32 hint_t0;
static int letter_target, letter_now, flash_a;

u32 ut(void) { return T - t_boot; }

int ease_k(int dt, int rate) {
    s32 y = (s32)((s64)dt * rate * 65536 / 8000);
    s64 y2 = ((s64)y * y) >> 16, y3 = (y2 * y) >> 16, y4 = (y3 * y) >> 16;
    s32 e = (s32)(65536 - y + y2 / 2 - y3 / 6 + y4 / 24);
    for (int i = 0; i < 3; i++) e = (s32)(((s64)e * e) >> 16);
    return 4096 - (e >> 4);
}

int TW(int f, const char *s) { return (text_w(FONT(f), s, 0) + 15) >> 4; }
void icon(int id, int x, int y) { gfx_img(IMG(ITH(id)), x, y, 256); }
void icon_f(int id, int xq, int yq) {
    int fx = xq & 15, fy = yq & 15;
    if (!fx && !fy) { icon(id, xq >> 4, yq >> 4); return; }
    gfx_xf_push(); gfx_xf_translate(fx, fy); icon(id, xq >> 4, yq >> 4); gfx_xf_pop();
}

static void tx_gen(int f, const char *s, int xq, int yq, u16 c, int al, int lsq, int has_st, u16 st, int sw2) {
    const font_t *fo = FONT(f);
    if (!fo || !s || !*s) return;
    int w = text_w(fo, s, lsq);
    int lx = al == AL_CENTER ? xq - w / 2 : al == AL_RIGHT ? xq - w : xq, y = yq;
    gfx_xf_snap(&lx, &y);
    if (has_st) text_stroke_q(fo, s, lx, y, c, st, sw2, 256, lsq);
    else text_q(fo, s, lx, y, c, 256, lsq);
}
int TWq(int f, const char *s) { return text_w(FONT(f), s, 0); }
int TY_SW2(int f) { return f == TY_MICRO || f == TY_SMALL || f == TY_BODY ? 6 : 8; }
void tx(int f, const char *s, int xq, int yq, u16 c, int al) { tx_gen(f, s, xq, yq, c, al, 0, 0, 0, 0); }
void tx_ls(int f, const char *s, int xq, int yq, u16 c, int al, int lsq) { tx_gen(f, s, xq, yq, c, al, lsq, 0, 0, 0); }
void tx_st(int f, const char *s, int xq, int yq, u16 c, u16 st, int sw2, int al) { tx_gen(f, s, xq, yq, c, al, 0, 1, st, sw2 ? sw2 : TY_SW2(f)); }
void tx_on(int f, const char *s, int xq, int yq, u16 bg, int al, int lsq) {
    u16 ink, st;
    int has = ink_on(bg, &ink, &st);
    tx_gen(f, s, xq, yq, ink, al, lsq, has, st, TY_SW2(f));
}
void pop_begin(int cx, int cy, int sx, int sy) { gfx_xf_push(); gfx_xform(cx, cy, sx, sy); }
void pop_end(void) { gfx_xf_pop(); }
void panel_q(int x, int y, int w, int h, int r) { th_panel(x, y, w, h, r, PANEL, EDGE, 1); }
void panel_edge(int x, int y, int w, int h, int r, u16 edge) { th_panel(x, y, w, h, r, PANEL, edge, 1); }
void chip_q(int x, int y, int w, int h, int r, u16 fill, int shadow, int gloss) { th_chip(x, y, w, h, r, fill, shadow, gloss); }
void hearts_s(int xq, int yq, int n, int size) {
    int on = size >= 14 ? A_I_HEART14_ON : size >= 13 ? A_I_HEART13_ON : A_I_HEART_ON;
    int off = size >= 14 ? A_I_HEART14_OFF : size >= 13 ? A_I_HEART13_OFF : A_I_HEART_OFF;
    for (int i = 0; i < 5; i++) icon_f(i < n ? on : off, xq + i * (size + 2) * 16 + size * 8, yq);
}
void hearts(int xq, int yq, int n) { hearts_s(xq, yq, n, 11); }
void dim(int v, int a) { gfx_fill(0, 0, SW, SH, DIM, a * v >> 12); }

u32 ui_bench(int what) {
    u32 t0 = plat_us();
    for (int i = 0; i < 8; i++) {
        switch (what) {
        case 0: pattern_bg(2048); break;
        case 1: pattern_bg(4096); break;
        case 2: dim(4096, 128); break;
        case 3: room_draw(); break;
        case 4: { extern int room_bench_warp(int); if (!room_bench_warp(i)) return 1; } break;
        case 5: gfx_alpha(128); panel_q(Q(20), Q(26), Q(280), Q(200), Q(14)); gfx_alpha(256); break;
        case 6: panel_q(Q(20), Q(26), Q(280), Q(200), Q(14)); break;
        case 7: memcpy(gfx_fb(), gfx_front(), SW * SH * 2); break;
        default: return 0;
        }
    }
    return (plat_us() - t0) / 8;
}
int wave(u32 t, u32 period) { return isin((int)((t % period) * 1024 / period)); }
int vq(int v) { return v >> 4; }

void ribbon(int cx, int y, const char *s, int f, int h, int minw) {
    int w = imax(minw, TW(f, s) + 34), x = cx - w / 2;
    gfx_rrect(Q(x - 7), Q(y + 5), Q(w + 14), Q(h), Q(3), 0, 46);
    u16 tail = mix565(ACC, 0, 56);
    int my = (y + h / 2) * 16 + 56;
    for (int sd = 0; sd < 2; sd++) {
        int o = sd ? Q(x + w + 8) : Q(x - 8), i = sd ? Q(x + w - 6) : Q(x + 6), n = sd ? Q(x + w + 3) : Q(x - 3);
        gfx_tri(o, Q(y + 4), i, Q(y + 4), n, my, tail, 256);
        gfx_tri(i, Q(y + 4), i, Q(y + h + 3), n, my, tail, 256);
        gfx_tri(n, my, i, Q(y + h + 3), o, Q(y + h + 3), tail, 256);
    }
    gfx_chip(Q(x), Q(y), Q(w), Q(h), Q(6), ACC, 0, 1);
    tx_on(f, s, Q(cx), Q(y) + Q(h) / 2 + Q(0.5), ACC, AL_CENTER, Q(0.5));
}

void panel(int x, int y, int w, int h, int r) { th_panel(Q(x), Q(y), Q(w), Q(h), Q(r), PANEL, EDGE, 1); }

int wrap_n(int f, const char *s, int maxw, char (*out)[48], int maxn) {
    int n = 0;
    char line[48]; int ll = 0;
    line[0] = 0;
    while (*s && n < maxn) {
        const char *w = s;
        while (*s && *s != ' ' && *s != '\n') s++;
        char cand[48]; int cl = 0;
        for (int i = 0; i < ll && cl < 46; i++) cand[cl++] = line[i];
        if (ll && cl < 46) cand[cl++] = ' ';
        for (const char *p = w; p < s && cl < 46; p++) cand[cl++] = *p;
        cand[cl] = 0;
        if (ll && TW(f, cand) > maxw) {
            memcpy(out[n++], line, ll + 1);
            ll = 0;
            for (const char *p = w; p < s && ll < 46; p++) line[ll++] = *p;
            line[ll] = 0;
        } else { memcpy(line, cand, cl + 1); ll = cl; }
        if (*s == '\n' && n < maxn) { memcpy(out[n++], line, ll + 1); ll = 0; line[0] = 0; }
        if (*s) s++;
    }
    if (ll && n < maxn) memcpy(out[n++], line, ll + 1);
    return n;
}
int wrap(int f, const char *s, int maxw, char out[4][48]) { return wrap_n(f, s, maxw, out, 4); }

#define FX_MAX 128
static fx_t fxs[FX_MAX];

fx_t *fx_add(int type, int x, int y, int vx, int vy, int size, int max_ms) {
    for (int i = 0; i < FX_MAX; i++) if (!fxs[i].used) {
        fx_t *p = &fxs[i];
        memset(p, 0, sizeof *p);
        p->used = 1; p->type = (u8)type; p->x = x * 16; p->y = y * 16; p->vx = vx * 16; p->vy = vy * 16;
        p->size = size; p->max = max_ms; p->color = WHITE; p->ph = rnd_range(0, 1024);
        return p;
    }
    return &fxs[FX_MAX - 1];
}
void fx_hearts(int x, int y, int n) {
    for (int i = 0; i < n; i++) {
        fx_t *p = fx_add(FX_HEART, x + rnd_range(-15, 16), y + rnd_range(-5, 6), rnd_range(-10, 11), -28 - rnd_range(0, 22), 9 + rnd_range(0, 7), 1100 + rnd_range(0, 400));
        p->grow = 1; p->color = RGB(0xFF5C8A);
    }
}
void fx_sparks(int x, int y, int n, u16 col) {
    for (int i = 0; i < n; i++) {
        int a = rnd_range(0, 1024), v = 30 + rnd_range(0, 60);
        fx_t *p = fx_add(FX_STAR4, x, y, v * icos(a) >> 12, v * isin(a) >> 12, 6 + rnd_range(0, 7), 600 + rnd_range(0, 400));
        p->drag = 3; p->color = col; p->vr = 652;
    }
}
void fx_ring(int x, int y, u16 col, int size) { fx_t *p = fx_add(FX_RING, x, y, 0, 0, size, 450); p->color = col; }
void fx_text(int x, int y, const char *s, u16 col, u16 stroke, int font) {
    fx_t *p = fx_add(FX_TEXT, x, y, 0, -22, 12, 900);
    p->s = s; p->color = col; p->color2 = stroke; p->font = (u8)font; p->grow = 1;
}
void fx_coins(int x, int y, int n) {
    for (int i = 0; i < n; i++) {
        int a = 768 + rnd_range(-180, 180), v = 70 + rnd_range(0, 70);
        fx_t *p = fx_add(FX_COIN, x, y, v * icos(a) >> 12, v * isin(a) >> 12, 10 + rnd_range(0, 5), 900 + rnd_range(0, 400));
        p->g = 260;
    }
}

void fx_confetti(int n) {
    static const u16 cols[6] = { RGB(0xFF5C8A), RGB(0xFFD24A), RGB(0x5BC8FF), RGB(0x7BE495), RGB(0xB39DFF), RGB(0xFF9F43) };
    for (int i = 0; i < n; i++) {
        fx_t *p = fx_add(FX_CONFETTI, rnd_range(0, SW), -10 - rnd_range(0, 60), rnd_range(-20, 20), 50 + rnd_range(0, 70), 5 + rnd_range(0, 4), 2200 + rnd_range(0, 1000));
        p->g = 30; p->color = cols[i % 6];
        p->ph = rnd_range(0, 978);
        p->vr = rnd_range(-489, 489);
    }
}

static void fx_update(int dt) {
    for (int i = 0; i < FX_MAX; i++) {
        fx_t *p = &fxs[i];
        if (!p->used) continue;
        p->life += dt;
        if (p->life < 0) continue;
        if (p->life >= p->max) { p->used = 0; continue; }
        p->vy += p->g * 16 * dt / 1000;
        if (p->drag) { p->vx -= p->vx * p->drag * dt / 1000; p->vy -= p->vy * p->drag * dt / 1000; }
        p->x += p->vx * dt / 1000;
        p->y += p->vy * dt / 1000;
        p->rot += p->vr * dt / 1000;
    }
}

static void fx_draw(void) {
    static const int native[] = { 14, 12, 12, 12, 12, 13, 16, 12, 12, 12, 12, 12, 12, 13 };
    static const int ids[] = { A_I_P_HEART, A_I_P_STAR4, A_I_P_STAR5, A_I_P_Z, A_I_P_BUBBLE, A_I_P_NOTE, A_I_P_VEIN, A_I_P_COIN, 0, 0, 0, 0, 0, A_I_P_FAITH };
    for (int i = 0; i < FX_MAX; i++) {
        fx_t *p = &fxs[i];
        if (!p->used || p->life < 0) continue;
        int k = p->life * 4096 / p->max;
        int a = k < 492 ? k * 256 / 492 : k > 2867 ? (4096 - k) * 256 / 1229 : 256;
        int x = p->x >> 4, y = p->y >> 4;
        int sc = p->size * 256;
        if (p->grow) sc = sc * (1638 + (ease_back(imin(4096, k * 4)) * 2458 >> 12)) >> 12;
        switch (p->type) {
        case FX_RING:
            gfx_ring(p->x, p->y, p->size * (1229 + k) >> 8, imax(1, (2 * (4096 - k)) >> 8), p->color, a);
            break;
        case FX_DOT: gfx_circle(p->x, p->y, p->size / 2, p->color, a); break;
        case FX_PUFF: gfx_circle(p->x, p->y, p->size * (1229 + (k * 1638 >> 12)) >> 8, WHITE, a * 218 >> 8); break;
        case FX_TEXT: {
            int f = p->grow ? 1638 + (ease_back(imin(4096, k * 4)) * 2458 >> 12) : 4096;
            gfx_alpha(a);
            gfx_xf_push();
            gfx_xform_rot(p->x, p->y, f, f, p->rot);
            tx_st(p->font, p->s, 0, 0, p->color, p->color2, 6, AL_CENTER);
            gfx_xf_pop();
            gfx_alpha(256);
            break;
        }
        case FX_CONFETTI: {
            int sq = icos((int)(p->life * 1304 / 1000) + p->ph);
            gfx_xf_push();
            gfx_xform_rot(p->x, p->y, 4096, sq, p->vr * p->life / 1000);
            gfx_rrect(-Q(p->size) / 2, -Q(p->size) / 4, Q(p->size), Q(p->size) / 2, 0, p->color, a);
            gfx_xf_pop();
            break;
        }
        case FX_COIN: {
            int sx = iabs(icos((int)(p->life * 1466 / 1000) + p->ph)) * 230 >> 12;
            gfx_img_scaled(IMG(A_I_P_COIN), x, y, x, y, imax(26, sx * (sc / native[7]) >> 8), sc / native[7], a, NULL);
            break;
        }
        default: {
            int s = sc / native[p->type];
            const img_t *im = IMG(ids[p->type]);
            if (p->rot || p->vr) {
                int s12 = s * 16;
                if (p->type == FX_VEIN) gfx_img_rot(im, p->x, p->y, p->rot, s12, a, NULL);
                else gfx_img_rot_color(im, p->x, p->y, p->rot, s12, p->color, a);
            }
            else if (p->type == FX_Z || p->type == FX_BUBBLE || p->type == FX_VEIN) gfx_img_scaled(im, x, y, x, y, s, s, a, NULL);
            else gfx_img_scaled_color(im, x, y, s, s, p->color, a);
        }
        }
    }
}

static char toast_msg[64]; static int toast_ic; static u32 toast_t0, toast_dur;
static char ban_title[40], ban_sub[64]; static u32 ban_t0, ban_dur;

void toast(const char *msg, int ic, int dur) {
    int i = 0;
    for (; msg[i] && i < 63; i++) toast_msg[i] = msg[i];
    toast_msg[i] = 0;
    toast_ic = ic; toast_t0 = T; toast_dur = (u32)dur;
}
void banner(const char *title, const char *sub, int dur) {
    int i = 0;
    for (; title[i] && i < 39; i++) ban_title[i] = title[i];
    ban_title[i] = 0;
    for (i = 0; sub[i] && i < 63; i++) ban_sub[i] = sub[i];
    ban_sub[i] = 0;
    ban_t0 = T; ban_dur = (u32)dur;
}
static void draw_toast(void) {
    if (!toast_dur || T - toast_t0 > toast_dur) return;
    int t = (int)(T - toast_t0);
    int k = (int)((s64)ease_back(prog(t, 0, 280)) * (4096 - prog(t, (int)toast_dur - 200, 200)) >> 12);
    if (k <= 0) return;
    char ln[3][48];
    int pad = toast_ic >= 0 ? 40 : 24, n = wrap_n(TY_BODY, toast_msg, 282 - pad, ln, 3), tw0 = 0;
    for (int i = 0; i < n; i++) tw0 = imax(tw0, TWq(TY_BODY, ln[i]));
    int w = (tw0 + 15) / 16 + pad, h = 10 + n * 18;
    pop_begin(Q(160), Q(212) - Q(h) / 2, 2458 + (k * 1638 >> 12), k);
    gfx_alpha(imin(256, k >> 4));
    panel_q(-w * 8, -h * 8, Q(w), Q(h), imin(Q(14), h * 8));
    if (toast_ic >= 0) icon_f(toast_ic, -w * 8 + Q(17), 0);
    for (int i = 0; i < n; i++) {
        int yq = (2 * i - (n - 1)) * Q(9) + Q(0.5);
        if (toast_ic >= 0) tx(TY_BODY, ln[i], -w * 8 + Q(31), yq, INK, AL_LEFT);
        else tx(TY_BODY, ln[i], 0, yq, INK, AL_CENTER);
    }
    gfx_alpha(256);
    pop_end();
}
static void draw_banner(void) {
    if (!ban_dur || T - ban_t0 > ban_dur) return;
    int t = (int)(T - ban_t0);
    int k = (int)((s64)ease_back(prog(t, 0, 400)) * (4096 - prog(t, (int)ban_dur - 250, 250)) >> 12);
    if (k <= 0) return;
    pop_begin(Q(160), Q(42), k, k);
    gfx_alpha(imin(256, k * 3 >> 5));
    int f = TWq(TY_TITLE, ban_title) + Q(50) <= Q(296) ? TY_TITLE : TY_HEAD;
    ribbon(0, -16, ban_title, f, 28, 150);
    if (ban_sub[0]) {
        int w = TWq(TY_BODY, ban_sub) + Q(26);
        panel_q(-w / 2, Q(19), w, Q(24), Q(12));
        tx(TY_BODY, ban_sub, 0, Q(31.5), INK, AL_CENTER);
    }
    gfx_alpha(256);
    pop_end();
}
int banner_active(void) { return ban_dur && T - ban_t0 < ban_dur; }

static const int GW[] = { 14, 14, 38, 15, 13, 13 };
static const int GID[] = { A_I_G_CENTER, A_I_G_WHEEL, A_I_G_MENU, A_I_G_PLAY, A_I_G_PREV, A_I_G_NEXT };
#define HINT_BG RGB(0x28180E)
#define HINT_BAR RGB(0x24140C)
static void hints(const hint_t *h, int n, int a) {
    if (a <= 2 || !n) return;
    int total = 0, ws[5];
    for (int i = 0; i < n; i++) { ws[i] = GW[h[i].g] * 16 + 64 + TWq(TY_SMALL, TR(h[i].label)); total += ws[i]; }
    total += (n - 1) * 160;
    int x = (((SW * 16 - total) / 2 + 8) >> 4) * 16, y = 228;
    gfx_alpha(a);
    gfx_rrect(x - Q(10), Q(y - 10), total + Q(20), Q(20), Q(10), HINT_BAR, 200);
    for (int i = 0; i < n; i++) {
        icon(GID[h[i].g], ((x + 8) >> 4) + 6, y);
        tx(TY_SMALL, TR(h[i].label), x + GW[h[i].g] * 16 + 64, Q(y) + Q(0.5), WHITE, AL_LEFT);
        x += ws[i] + 160;
    }
    gfx_alpha(256);
}

static void edge_hints(const int ids[2], int a) {
    if (a <= 2) return;
    gfx_alpha(a);
    int y = 116, h = 46, w = 22;
    int s6 = wave(ut(), 2417);
    int p = s6 > 0 ? s6 : 0;
    int p2 = p * p >> 12, p3 = p2 * p >> 12;
    int pw6 = p3 * p3 >> 12;
    for (int side = 0; side < 2; side++) {
        if (ids[side] < 0) continue;
        int sg = side ? 1 : -1;
        int nudge = (pw6 * 35 >> 12) * sg;
        int slide = (256 - a) * 10 * 16 * sg >> 8;
        int cx = (side ? Q(SW - w / 2 + 1) : Q(w / 2 - 1)) + slide;
        gfx_rrect((side ? Q(SW - w) : Q(-12)) + slide, Q(y - h / 2), Q(w + 12), Q(h), Q(11), HINT_BG, 154);
        icon(side ? A_I_G_NEXT : A_I_G_PREV, ((cx - Q(6.5) + nudge + 8) >> 4) + 6, y - 10);
        icon(ids[side], (cx + 8) >> 4, ((y * 16 + 136 + 8) >> 4));
    }
    gfx_alpha(256);
}

void ui_letterbox(int on) { letter_target = on ? 4096 : 0; }
void ui_flash(int a) { flash_a = imax(flash_a, a); }
int ui_letterbox_amount(void) { return letter_now; }

void pattern_bg(int v) {
    int a = v >> 4;
    if (a <= 0) return;
    static const int ids[] = { A_PAT_DOTS, A_PAT_STRIPES, A_PAT_CHECKS, A_PAT_STARS, A_PAT_PETALS };
    int kind = TH->pat;
    if (kind < 0 || kind > TP_PETALS) kind = TP_DOTS;
    u32 o = (u32)((u64)ut() * 7 % 112000);
    int px, py;
    if (kind == TP_STRIPES) {
        s32 o28 = (s32)(o % 28000);
        px = (int)(((s64)o28 * 3492 / 4096 + 500) / 1000) - 28;
        py = -(int)(((s64)o28 * 2141 / 4096 + 500) / 1000) - 28;
    } else {
        px = (int)((o + 500) / 1000);
        py = kind == TP_DOTS ? (int)((o / 2 + 500) / 1000) : px;
    }
    gfx_pattern(IMG(ids[kind]), px, py, TH->pat_a, TH->pat_b, a);
}

scr_t stack[STACK_MAX], gone[GONE_MAX];
int nstack, ngone;
scr_t *top(void) { return &stack[nstack - 1]; }
scr_t *push(int kind) {
    if (nstack >= 8) return top();
    scr_t *s = &stack[nstack++];
    memset(s, 0, sizeof *s);
    s->kind = kind; s->t0 = T; s->bump0 = T;
    return s;
}
void pop(void) {
    if (nstack <= 1) return;
    scr_t *s = &stack[--nstack];
    if (ngone < 4) { gone[ngone] = *s; gone[ngone].leaving = 1; gone[ngone].out0 = T; ngone++; }
    hint_t0 = T;
}
int vis(const scr_t *s) {
    if (s->leaving) return 4096 - prog((int)(T - s->out0), 0, 180);
    return prog((int)(T - s->t0), 0, 220);
}
int is_top(int kind) { return top()->kind == kind; }
int find(int kind) { for (int i = 0; i < nstack; i++) if (stack[i].kind == kind) return 1; return 0; }

void sel_move(scr_t *s, int d, int n, int wrapsel) {
    int k = wrapsel ? (s->sel + d + n) % n : iclamp(s->sel + d, 0, n - 1);
    if (k != s->sel) { s->sel = k; s->bump0 = T; }
}

static screen_def_t sdefs[SC_COUNT];
static const screen_def_t no_def;
#define MAX_HOOKS 8
static ui_hook_t hooks[MAX_HOOKS];
static int nhooks;

void ui_screen_register(int kind, const screen_def_t *def) { sdefs[kind] = *def; }
void ui_hook_add(const ui_hook_t *h) { if (nhooks < MAX_HOOKS) hooks[nhooks++] = *h; }
static const screen_def_t *def_of(const scr_t *s) { return s->kind >= 0 && s->kind < SC_COUNT ? &sdefs[s->kind] : &no_def; }

const char *pname(void) { return G.pet.name[0] ? G.pet.name : TR("Your pet"); }

int battery_tag(int x, int y) {
    int w = (TWq(TY_SMALL, "100%") + Q(40) + 15) >> 4, bx = x - w;
    panel(bx, y, w, 24, 12);
    int lv = iclamp(batt_pct, 0, 100);
    u16 col = (batt_chg || lv >= 40) ? RGB(0x34C46B) : lv >= 20 ? RGB(0xF5B30A) : RGB(0xEE4351);
    int gx = Q(bx + 8), gy = Q(y + 7), gw = Q(19), gh = Q(10);
    gfx_rrect(gx, gy, gw, gh, Q(2.8), INK, 256);
    gfx_rrect(gx + Q(1.4), gy + Q(1.4), gw - Q(2.8), gh - Q(2.8), Q(1.7), PANEL, 256);
    gfx_rrect(gx + gw + Q(0.4), gy + Q(2.8), Q(1.8), gh - Q(5.6), Q(0.8), INK, 256);
    int blink = (!batt_chg && lv < 10) ? 115 + (iabs(isin((int)(T * 489 / 1000))) * 141 >> 12) : 256;
    gfx_rrect(gx + Q(2.4), gy + Q(2.4), imax(Q(1.6), (gw - Q(4.8)) * lv / 100), gh - Q(4.8), Q(1), col, blink);
    if (batt_chg) {
        int cx = gx + gw / 2, cy = gy + gh / 2;
        gfx_tri(cx + Q(1.4), cy - Q(5.4), cx - Q(3.2), cy + Q(1), cx + Q(0.8), cy + Q(1), INK, 256);
        gfx_tri(cx - Q(1.4), cy + Q(5.4), cx + Q(3.2), cy - Q(1), cx - Q(0.8), cy - Q(1), INK, 256);
        gfx_tri(cx + Q(1.1), cy - Q(4.4), cx - Q(2.3), cy + Q(0.6), cx + Q(0.4), cy + Q(0.6), WHITE, 256);
        gfx_tri(cx - Q(1.1), cy + Q(4.4), cx + Q(2.3), cy - Q(0.6), cx - Q(0.4), cy - Q(0.6), WHITE, 256);
    }
    char b[8]; char *p = fmt_u(b, (u32)lv); fmt_s(p, "%");
    u16 lowc = lv < 20 ? RGB(0xBE3641) : RGB(0xC48F08);
    tx(TY_SMALL, b, Q(bx + w - 8), Q(y) + Q(12.5), (!batt_chg && lv < 20) ? lowc : INK, AL_RIGHT);
    return w;
}
int coin_tag(int x, int y, int n, int right) {
    char s[12]; fmt_u(s, (u32)imax(0, n));
    int w = (TWq(TY_BODY, s) + Q(34) + 15) >> 4, bx = right ? x - w : x;
    panel(bx, y, w, 24, 12);
    icon_f(A_I_COIN16, Q(bx + 13), Q(y) + Q(11.5));
    tx(TY_BODY, s, Q(bx + 25), Q(y) + Q(12.5), INK, AL_LEFT);
    return w;
}

void ui_hints_show(void) { hint_t0 = T; }
void ui_wheel(int d) {
    hint_t0 = T;
    scr_t *s = top();
    const screen_def_t *def = def_of(s);
    if (def->input_wheel) def->input_wheel(s, d);
}
void ui_button(int b) {
    hint_t0 = T;
    if (b == UI_PLAY_HOLD) {
        if (!find(SC_CONFIRM)) open_dialog(DLG_POWER, TR("Turn off?"), TR("Your pet lives in memory and will not survive power off. A new one arrives next time."));
        return;
    }
    scr_t *s = top();
    const screen_def_t *def = def_of(s);
    if (def->input_button) def->input_button(s, b);
}
void ui_battery(int pct, int charging) { batt_pct = pct; batt_chg = charging; }

static int dbg_fps10 = -1, dbg_work10;
void ui_debug_fps(int fps10, int work10) { dbg_fps10 = fps10; dbg_work10 = work10; }
static void draw_debug_fps(void) {
    char a[12], b[12], *p = a, *q = b;
    if (dbg_fps10 < 0) { fmt_s(p, "-- fps"); fmt_s(q, "-- ms"); }
    else {
        p = fmt_u(p, (u32)(dbg_fps10 + 5) / 10); fmt_s(p, " fps");
        q = fmt_u(q, (u32)dbg_work10 / 10); q = fmt_s(q, "."); q = fmt_u(q, (u32)dbg_work10 % 10); fmt_s(q, " ms");
    }
    int w = TW(TY_SMALL, "000 fps") + 10, h = 29, x = 3, y = SH - 3 - h;
    gfx_alpha(256);
    gfx_rrect(Q(x), Q(y), Q(w), Q(h), Q(7), 0x0000, 175);
    tx(TY_SMALL, a, Q(x + 5), Q(y) + Q(8.5), WHITE, AL_LEFT);
    tx(TY_SMALL, b, Q(x + 5), Q(y) + Q(21), RGB(0xBFC3D0), AL_LEFT);
}
int ui_keep_awake(void) {
    if (def_of(top())->keep_awake) return 1;
    for (int i = 0; i < nhooks; i++) if (hooks[i].keep_awake && hooks[i].keep_awake()) return 1;
    return 0;
}

void ui_init(u32 ms) {
    T = last_T = t_boot = ms;
    letter_target = letter_now = flash_a = 0;
    memset(sdefs, 0, sizeof sdefs);
    nhooks = 0;
    ui_catalog_register_pre();
    ui_pet_register();
    ui_life_register();
    ui_catalog_register();
    ui_home_register();
    ui_menus_register();
    ui_games_register();
    ui_catch_register();
    ui_rhythm_register();
    ui_catalog_register_post();
    nstack = 0; ngone = 0;
    push(SC_HOME);
    hint_t0 = T;
    toast_ic = -1;
    for (int i = 0; i < nhooks; i++) if (hooks[i].init) hooks[i].init();
}

void ui_update(u32 ms) {
    T = ms;
    int dt = (int)imin((int)(T - last_T), 100);
    last_T = T;
    for (int i = 0; i < ngone;) {
        if (T - gone[i].out0 >= 180) { for (int j = i + 1; j < ngone; j++) gone[j - 1] = gone[j]; ngone--; }
        else i++;
    }
    int k22 = ease_k(dt, 22), k16 = ease_k(dt, 16);
    for (int i = 0; i < nstack; i++) {
        scr_t *s = &stack[i];
        int target = s->sel * 256;
        s->selq += (target - s->selq) * k22 >> 12;
        if (iabs(target - s->selq) < 2) s->selq = target;
        int ct = i < nstack - 1 ? 4096 : 0;
        s->cov += (ct - s->cov) * k16 >> 12;
        if (iabs(ct - s->cov) < 8) s->cov = ct;
    }
    letter_now += (letter_target - letter_now) * ease_k(dt, 7) >> 12;
    flash_a = imax(0, flash_a - dt * 4096 * 16 / 10000);
    PROF("u_fx", 0, fx_update(dt));
    for (int i = 0; i < nhooks; i++) if (hooks[i].update) PROF("u_hook", i, hooks[i].update(dt));
    scr_t *s = top();
    const screen_def_t *def = def_of(s);
    if (def->update) PROF("u_scr", s->kind, def->update(s, dt));
}

static void draw_screen(scr_t *s) {
    int v = vis(s);
    const screen_def_t *def = def_of(s);
    if (def->draw) def->draw(s, v);
}

static int screen_pan(void) {
    for (int i = 0; i < nstack; i++) if (def_of(&stack[i])->pan) return ease_out(vis(&stack[i])) * def_of(&stack[i])->pan >> 12;
    for (int i = 0; i < ngone; i++) if (def_of(&gone[i])->pan) return ease_out(vis(&gone[i])) * def_of(&gone[i])->pan >> 12;
    return 0;
}

void ui_draw(void) {
    int pan = screen_pan();
    int occ = 0;
    for (int i = nstack - 1; i >= 1 && !occ; i--) if (def_of(&stack[i])->opaque && vis(&stack[i]) >= 4096 && gfx_get_alpha() == 256) occ = i;
    if (occ) gfx_hide(1);
    for (int i = 0; i < nhooks; i++) if (hooks[i].draw_base) { PROF("hook", i, hooks[i].draw_base(pan)); plat_present_poll(); }
    for (int i = 1; i < nstack; i++) {
        if (i == occ) {
            gfx_hide(0);
#ifdef TAMA_HOST
            if (gfx_get_alpha() != 256) fprintf(stderr, "ui_draw: screen %d is drawn opaque under alpha %d: what it hides was not drawn\n", stack[i].kind, gfx_get_alpha());
#endif
        }
        PROF("scr", stack[i].kind, draw_screen(&stack[i]));
        plat_present_poll();
    }
    if (occ) gfx_hide(0);
    for (int i = 0; i < ngone; i++) PROF("gone", gone[i].kind, draw_screen(&gone[i]));
    if (letter_now > 40) gfx_letterbox(Q(18) * letter_now >> 12, RGB(0x17121F), 256);
    PROF("fx", 0, fx_draw());
    plat_present_poll();
    for (int i = 1; i < nstack; i++) if (def_of(&stack[i])->draw_top) PROF("top", stack[i].kind, def_of(&stack[i])->draw_top(&stack[i], vis(&stack[i])));
    for (int i = 0; i < ngone; i++) if (def_of(&gone[i])->draw_top) def_of(&gone[i])->draw_top(&gone[i], vis(&gone[i]));
    PROF("banner", 0, draw_banner(); draw_toast());
    if (flash_a > 0) gfx_flash(WHITE, imin(256, flash_a >> 4));
    hint_t h[5];
    scr_t *s = top();
    const screen_def_t *def = def_of(s);
    int n = def->hints ? def->hints(s, h) : 0;
    int a = vq(vis(s));
    if (def->hint_fade) a = imin(256, (int)(6000 - imin(6000, (int)(T - hint_t0))) * 256 / 1000);
    PROF("hints", 0, hints(h, n, a));
    int ids[2];
    if (def->edges && def->edges(s, ids)) edge_hints(ids, a);
    if (G.set.fps) draw_debug_fps();
}
