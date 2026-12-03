#include "ui_int.h"
#include "petart.h"
#include "wear.h"
#ifdef TAMA_HOST
#include <stdio.h>
#include <stdlib.h>
#endif

int stage_on, stage_x, stage_far;
stage_pet_t stage_pet = { P_IDLE, 0, 256, 0, 0, -1 };
void (*stage_under)(void);

#define SP_BYTES (600 * 1024)
#define SP_ENT 48
typedef struct { u32 key; u32 used; u32 off, size; } sp_ent_t;
static u8 sp_buf[SP_BYTES] __attribute__((aligned(4)));
static sp_ent_t sp_ent[SP_ENT];
static u32 sp_head, sc_tick;
static int sp_new;
static int warm_q[40], warm_n;

#define BAKE_GX Q(160)
static int bake_gy(void) { return home_ground[G.pet.stage][1].floor_y_q4; }
int stage_bake_pxu(void) { return home_ground[G.pet.stage][1].pxu_q8 >> 4; }
static int scale12(void) { return game_pxu[stage_far ? 2 : 1] * 4096 / stage_bake_pxu(); }

static u8 *sp_alloc(u32 n) {
    n = (n + 3) & ~3u;
    if (n > SP_BYTES) return NULL;
    if (sp_head + n > SP_BYTES) sp_head = 0;
    int pick = -1;
    for (int i = 0; i < SP_ENT; i++) {
        sp_ent_t *e = &sp_ent[i];
        if (e->size && e->off < sp_head + n && sp_head < e->off + e->size) e->size = 0;
        if (!e->size) pick = i;
    }
    if (pick < 0) {
        pick = 0;
        for (int i = 1; i < SP_ENT; i++) if (sp_ent[i].used < sp_ent[pick].used) pick = i;
    }
    sp_ent[pick].key = 0; sp_ent[pick].used = ++sc_tick; sp_ent[pick].off = sp_head; sp_ent[pick].size = n;
    sp_new = pick;
    u8 *r = sp_buf + sp_head;
    sp_head += n;
    return r;
}

static u8 *shrink(const img_t *im, int s12) {
    int gx = BAKE_GX, gy = bake_gy();
    int sw = im->w, sh = im->h;
    const u16 *col = img_px(im);
    const u8 *al = img_alpha(im);
    int x0q = (im->x * 16 - gx), y0q = (im->y * 16 - gy);
    int x1q = x0q + sw * 16, y1q = y0q + sh * 16;
    int dx0 = (int)(((s64)x0q * s12) >> 16), dy0 = (int)(((s64)y0q * s12) >> 16);
    int dx1 = (int)((((s64)x1q * s12 + 65535) >> 16)), dy1 = (int)((((s64)y1q * s12 + 65535) >> 16));
    int w = dx1 - dx0, h = dy1 - dy0;
    if (w <= 0 || h <= 0) return NULL;
    u8 *dst = sp_alloc((u32)(12 + w * h * 3 + 4));
    if (!dst) return NULL;
    img_t *o = (img_t *)dst;
    gfx_img_changed();
    o->type = IMG_RGBA; o->w = (u16)w; o->h = (u16)h; o->x = (s16)dx0; o->y = (s16)dy0; o->flags = 0;
    u16 *oc = (u16 *)(o + 1);
    u8 *oa = (u8 *)(oc + w * h);
    u32 inv = (u32)(((s64)1 << 28) / s12);
    int srcx0 = (gx << 12) - (im->x << 16);
    int srcy0 = (gy << 12) - (im->y << 16);
    for (int v = 0; v < h; v++) {
        int ya = (int)((s64)(dy0 + v) * (s64)inv) + srcy0, yb = ya + (int)inv;
        int ty0 = ya >> 16, ty1 = (yb - 1) >> 16;
        for (int u = 0; u < w; u++) {
            int xa = (int)((s64)(dx0 + u) * (s64)inv) + srcx0, xb = xa + (int)inv;
            int tx0 = xa >> 16, tx1 = (xb - 1) >> 16;
            u32 Wt = 0, A = 0, B = 0, R = 0, G = 0, Bl = 0;
            for (int ty = ty0; ty <= ty1; ty++) {
                int wy = imin(yb, (ty + 1) << 16) - imax(ya, ty << 16);
                wy >>= 8;
                if (wy <= 0) continue;
                for (int tx = tx0; tx <= tx1; tx++) {
                    int wx = (imin(xb, (tx + 1) << 16) - imax(xa, tx << 16)) >> 8;
                    if (wx <= 0) continue;
                    u32 wgt = (u32)(wx * wy) >> 8;
                    Wt += wgt;
                    if (tx < 0 || ty < 0 || tx >= sw || ty >= sh) continue;
                    u32 a = al[ty * sw + tx];
                    if (!a) continue;
                    u32 wa = wgt * a;
                    A += wa;
                    u16 c = col[ty * sw + tx];
                    if (c) { B += wa; R += wa * (u32)(c >> 11); G += wa * (u32)((c >> 5) & 63); Bl += wa * (u32)(c & 31); }
                }
            }
            int i = v * w + u;
            if (!A || !Wt) { oc[i] = 0; oa[i] = 0; continue; }
            u32 a8 = (A + Wt / 2) / Wt;
            if (a8 > 255) a8 = 255;
            oa[i] = (u8)a8;
            if (!B) { oc[i] = 0; continue; }
            u32 r = (R + A / 2) / A, g = (G + A / 2) / A, b = (Bl + A / 2) / A;
            u16 c = (u16)((imin((int)r, 31) << 11) | (imin((int)g, 63) << 5) | imin((int)b, 31));
            oc[i] = c ? c : 1;
        }
    }
    return dst;
}

static u32 sc_key(int pose) {
    return (u32)((((G.pet.species * PET_MAX_COATS + G.pet.coat) * PET_STAGES + G.pet.stage) * 0x4000 + (pose & 0x3FFF)) * 2 + stage_far) + 1;
}
static const img_t *sc_get(int pose) {
    u32 key = sc_key(pose);
    for (int i = 0; i < SP_ENT; i++)
        if (sp_ent[i].size && sp_ent[i].key == key) { sp_ent[i].used = ++sc_tick; return (const img_t *)(sp_buf + sp_ent[i].off); }
    const img_t *im = PA_IS(pose) ? petart_img(pose) : PET(pose);
    if (!im) return NULL;
    u8 *dst = shrink(im, scale12());
    if (!dst) return NULL;
    sp_ent[sp_new].key = key;
#ifdef TAMA_HOST
    if (getenv("TAMA_PET")) { const img_t *o = (const img_t *)dst; fprintf(stderr, "shrink pose %#x: src x%d y%d %dx%d -> %dx%d at %d,%d = %d bytes\n", pose, im->x, im->y, im->w, im->h, o->w, o->h, o->x, o->y, 12 + o->w * o->h * 3); }
#endif
    return (const img_t *)dst;
}
void stage_warm(int pose) { if (pose >= 0 && warm_n < 40) warm_q[warm_n++] = pose; }
static int game_art_wait;
int stage_game_art(int kind) {
    int r = petart_game_ready(G.pet.species, G.pet.coat, G.pet.stage, kind);
    game_art_wait = !r;
    return r;
}
void stage_update(void) {
    petart_pump();
    if (game_art_wait) { petart_pump(); petart_pump(); petart_pump(); }
    if (warm_n) {
        int p = warm_q[0];
        if (PA_IS(p) && !petart_img(p)) return;
        sc_get(p);
        for (int i = 1; i < warm_n; i++) warm_q[i - 1] = warm_q[i];
        warm_n--;
    }
}

int stage_idle_pose(void) {
    switch (pet_mood()) {
    case MOOD_HAPPY: return P_HAPPY;
    case MOOD_SAD: case MOOD_HUNGRY: return P_SAD;
    case MOOD_TIRED: return P_TIRED;
    case MOOD_SICK: return P_SICK;
    default: return P_IDLE;
    }
}

void stage_enter(int far_) {
    stage_on = 1; stage_far = far_; stage_x = 0; stage_under = NULL;
    stage_pet.pose = P_SMILE; stage_pet.hop = 0; stage_pet.sy = 256; stage_pet.dx = 0; stage_pet.lean = 0; stage_pet.ov = -1;
    warm_n = 0;
    wear_load(G.pet.species, G.pet.stage, G.equip);
    wear_set_sick(G.pet.sick);
    memset(sp_ent, 0, sizeof sp_ent); sp_head = 0;
}
void stage_leave(void) { stage_on = 0; stage_under = NULL; warm_n = 0; }

static void stage_layers(const img_t *im, const img_t *ov, int wp, int X, int Y, int sx, int sy, int s12) {
    gfx_sprite(im, X, Y, X, Y, sx, sy, 256, NULL, 1);
    if (wp >= 0) {
        int k = s12 >> 4;
        wear_draw(wp, X - ((BAKE_GX + 8) >> 4), Y - ((bake_gy() + 8) >> 4), X, Y, k * sx >> 8, k * sy >> 8, 256, NULL);
    }
    if (ov) gfx_sprite(ov, X, Y, X, Y, sx, sy, 256, NULL, 1);
}

void stage_draw(void) {
    gfx_plate(IMG(A_BG_STAGE), 0);
    if (stage_under) stage_under();
    if (!G.has_pet) return;
    int k = stage_far ? 2 : 1, s12 = scale12();
    int tx16 = Q(160) + (int)((s64)stage_x * game_pxu[k] >> 12), ty16 = game_gy[k];
    int tx = (tx16 + 8) >> 4, ty = (ty16 + 8) >> 4;
    const img_t *im = sc_get(stage_pet.pose);
    const img_t *ov = stage_pet.ov >= 0 ? sc_get(stage_pet.ov) : NULL;
    if (ov) im = sc_get(stage_pet.pose);
    int wp = petart_wear_pose(stage_pet.pose);
    int hop = stage_pet.hop * s12 >> 12, dx = stage_pet.dx * s12 >> 12;
    int sy = stage_pet.sy, sx = 256 - (sy - 256) / 2;
    int shadow_a = imax(110, 256 - stage_pet.hop * 5);
    if (!im) return;
    gfx_sprite(im, tx, ty, tx, ty, 256, 256, shadow_a, NULL, 2);
    if (iabs(stage_pet.lean) >= 2) {
        const short *an = pet_anchor[G.pet.species * PET_STAGES + G.pet.stage];
        int bx = tx16 + (int)((s64)(an[2] * 16 - BAKE_GX) * s12 >> 12);
        int by = ty16 + (int)((s64)(an[3] * 16 - bake_gy()) * s12 >> 12);
        gfx_xf_push();
        gfx_xf_translate(bx, by); gfx_xf_rotate(stage_pet.lean); gfx_xf_translate(-bx, -by);
        stage_layers(im, ov, wp, tx + dx, ty - hop, sx, sy, s12);
        gfx_xf_pop();
    } else stage_layers(im, ov, wp, tx + dx, ty - hop, sx, sy, s12);
}

static const int STAGE_S256[3] = { 184, 220, 256 };
int stage_hop_px(int units_q12) { return (int)((s64)units_q12 * STAGE_S256[G.pet.stage] * stage_bake_pxu() >> 24); }
void stage_pose_joy(int a) {
    int fade = imax(0, 4096 - a * 4096 / 1440);
    stage_pet.pose = P_JOY; stage_pet.dx = 0; stage_pet.lean = 0; stage_pet.ov = -1;
    stage_pet.hop = stage_hop_px((iabs(isin(a * 1178 / 1000)) * 34 / 100) * fade >> 12);
    stage_pet.sy = 256 + (isin(a * 2355 / 1000) * 6 / 100 >> 4);
}
void stage_pose_idle(int t) {
    stage_pet.pose = stage_idle_pose(); stage_pet.dx = 0; stage_pet.lean = 0; stage_pet.hop = 0; stage_pet.ov = -1;
    stage_pet.sy = 256 + (wave((u32)t, 2992) * 14 >> 12) * 256 / 1000;
}

int game_x16(int x_q12) { return Q(160) + (int)((s64)x_q12 * game_pxu[0] >> 12); }
int game_y16(int y_q12, int k) {
    if (y_q12 < 0) y_q12 = 0;
    int i = y_q12 >> 10, f = y_q12 & 1023;
    if (i >= 24) { i = 23; f = 1024 + (y_q12 - 24 * 1024); }
    return game_ytab[k][i] + (int)((s64)(game_ytab[k][i + 1] - game_ytab[k][i]) * f >> 10);
}
int pet_height_q12(void) { return game_pet_h[G.pet.species * PET_STAGES + G.pet.stage] * 4096 / 1000; }

int exp_decay(int rate, int dt_ms) {
    int z = rate * dt_ms * 4096 / 1000;
    int p = 4096 - z / 64;
    if (p < 0) p = 0;
    for (int i = 0; i < 6; i++) p = p * p >> 12;
    return 4096 - p;
}

void game_hud(int v, int frac, int score, int ic) {
    int k = ease_out(v);
    gfx_xf_push();
    gfx_xf_translate(0, -(int)((s64)(4096 - imin(k, 4096)) * Q(30) >> 12));
    th_panel(Q(8), Q(6), Q(200), Q(24), Q(12), PANEL, EDGE, 1);
    gfx_img(IMG(A_G_CLOCK + th_idx), 21, 18, 256);
    int rest = iclamp(4096 - frac, 0, 4096);
    int fw = Q(166) * rest >> 12;
    gfx_rrect(Q(33), Q(13.5), Q(166), Q(9), Q(4.5), TRACK, 256);
    gfx_rrect(Q(33), Q(13.5), imax(Q(9), fw), Q(9), Q(4.5), frac > 3277 ? DANGER : ACC, 256);
    gfx_rrect(Q(35.5), Q(15), imax(Q(4), fw - Q(5)), Q(2.5), Q(1.2), WHITE, 102);
    char s[12]; fmt_u(s, (u32)score);
    int w = imax(60, (TWq(TY_HEAD, s) + Q(40)) >> 4);
    th_panel(Q(312 - w), Q(6), Q(w), Q(24), Q(12), PANEL, EDGE, 1);
    gfx_img(IMG(ic), 312 - w + 15, 18, 256);
    tx(TY_HEAD, s, Q(312 - w + 29), Q(18.5), INK, AL_LEFT);
    gfx_xf_pop();
}

void game_bigword(int which, int t) {
    static const int ids[5] = { A_G_W_3, A_G_W_2, A_G_W_1, A_G_W_GO, A_G_W_FIN };
    int id = ids[which];
    if (G.set.lang == LANG_FI) { if (which == GW_GO) id = A_G_W_GO_FI; else if (which == GW_FINISH) id = A_G_W_FIN_FI; }
    int k = (int)((s64)ease_back(prog(t, 0, 250)) * (4096 - prog(t, 450, 150)) >> 12);
    if (k <= 0) return;
    gfx_xf_push();
    gfx_xform(Q(160), Q(104), k, k);
    gfx_img(IMG(id), 0, 0, 256);
    gfx_xf_pop();
}

void game_result(int t, int score, int stars, const char *label) {
    static const char *const names[4] = { "Nice try!", "Good!", "Great!", "Perfect!" };
    static const int chip_n[4] = { 22, 29, 37, 44 };
    gfx_flash(DIM, 115 * imin(t, 250) / 250);
    int k = ease_back(prog(t, 0, 350));
    int s12 = 2867 + (int)((s64)k * 1229 >> 12);
    gfx_alpha(imin(256, t * 256 / 200));
    gfx_xf_push();
    gfx_xform(Q(160), Q(116), s12, s12);
    th_panel(Q(-112), Q(-84), Q(224), Q(172), Q(18), PANEL, EDGE, 1);
    ribbon(0, -98, TR(names[stars]), TY_TITLE, 28, 150);
    for (int i = 0; i < 3; i++) {
        int kk = ease_back(prog(t, 350 + i * 220, 300));
        int on = i < stars;
        gfx_xf_push();
        gfx_xf_translate(Q(-50 + i * 50), Q(-42 - (i == 1 ? 6 : 0)));
        if (on) gfx_xf_scale(imax(kk, 1), imax(kk, 1));
        gfx_xf_rotate((i - 1) * 29);
        gfx_img_color(IMG(A_G_STAR44), 0, 2, SHADE, SHADE_A);
        gfx_img_color(IMG(A_G_STAR44), 0, 0, on ? RGB(0xE99A00) : EDGE, 256);
        gfx_img_color(IMG(A_G_STAR37), 0, -1, on ? RGB(0xFFD24A) : TRACK, 256);
        gfx_xf_pop();
    }
    char buf[40]; char *p = fmt_s(buf, TR(label)); p = fmt_s(p, "  "); fmt_u(p, (u32)score);
    tx(TY_HEAD, buf, 0, Q(8), INK, AL_CENTER);
    int k2 = ease_back(prog(t, 1000, 300));
    if (k2 > 0) {
        gfx_xf_push();
        gfx_xform(0, Q(50), k2, k2);
        const char *hs = TRF("Happiness +{n}", "n", TI(chip_n[stars]));
        int hw = (TWq(TY_BODY, hs) + Q(54) + 15) >> 4;
        th_chip(-Q(hw) / 2, Q(-14), Q(hw), Q(28), Q(14), RGB(0xFF6B9A), 1, 1);
        gfx_img(IMG(A_G_HEART12), -hw / 2 + 18, 0, 256);
        tx_on(TY_BODY, hs, -Q(hw) / 2 + Q(32), Q(1), RGB(0xFF6B9A), AL_LEFT, 0);
        gfx_xf_pop();
    }
    gfx_xf_pop();
    gfx_alpha(256);
}

void game_exit(int frac) {
    pop();
    stage_leave();
    petart_ice_joy(G.pet.species, G.pet.coat, pet_dstage());
    pet_place_rug();
    if (frac < 0) { pet_play(PA_IDLE, 0, 0); return; }
    seq_start(SEQ_PLAYED, frac);
}

void ui_games_register(void) {}
