#include "room.h"
#include "assets.h"
#include "gfx.h"
#include "game.h"
#include "items.h"
#include "plat.h"
#include "dbgcmd.h"
int ease_k(int dt, int rate);
#ifdef TAMA_HOST
#include <stdio.h>
#include <stdlib.h>
#define LAGTRACE(...) do { if (getenv("TAMA_LAG")) fprintf(stderr, __VA_ARGS__); } while (0)
#define ROOMTRACE(...) do { if (getenv("TAMA_ROOM_TRACE")) fprintf(stderr, __VA_ARGS__); } while (0)
#else
#define LAGTRACE(...) do { (void)lag_view_f; (void)lag_pet_f; } while (0)
#define ROOMTRACE(...) do { } while (0)
#endif
static u32 lag_frame, lag_view_f, lag_pet_f;
static int lag_view_pend, lag_pet_pend, lag_pet_g;

#define GW 21
#define GH 16
#define NBUF 5
#define NBUF_HEAP 3
#define NFIX (ASLOT_RFIX2 - ASLOT_RFIX0 + 1)
#define NLIT (ASLOT_RLIT4 - ASLOT_RLIT0 + 1)
#define BULB_RGB_BASE 256

typedef struct { u8 a, b; s8 w[12]; } lit_t;
typedef struct { int x0, y0, x1, y1; } rect_t;
typedef struct {
    u16 *px;
    int view, st, skyq;
    lit_t L;
    s8 eq[6];
    u32 stamp;
    u32 used;
    u8 valid;
} buf_t;

static buf_t bufs[NBUF];
static u16 bss_px[NBUF - NBUF_HEAP][SW * SH] __attribute__((aligned(32)));
static u32 room_gen;
static u16 *wc_px;
static u32 wc_key[9];
static int wc_ok;
static u8 *acc;
static int acc_y0;
#define ACC(y, x) (acc + (((y) - acc_y0) * SW + (x)) * 3)
static u32 clk, stamp_n;
static int cur_rv = -1, to_rv = -1, base_view = ROOM_HOME;
static u32 vt_t0, vt_dur;
static int vt_out;
static int vt_hold, vt_st0;
static u32 vt_r1;
static int vt_r1on;
#define VT_FADE_MS 160
static int pan_q12, s_q8, s_init;
static int last_buf = -1;
static int w_v0, w_px, w_py, w_sig = 4096, w_v1 = -1, w_w1;
static int w1_px, w1_py, w1_sig;
static int prefetch_view = ROOM_SIDE, prefetch_view2 = -1;
static int slot_tag[ASLOT_COUNT];
static int busy;
static s16 gains[3][GH * GW * 3];

#define R8(c) ((((c) >> 8) & 0xF8) | ((c) >> 13))
#define G8(c) ((((c) >> 3) & 0xFC) | (((c) >> 9) & 3))
#define B8(c) ((((c) << 3) & 0xF8) | (((c) >> 2) & 7))

static inline int clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static inline int rv_of(int view, int stage) {
    if (room_view_flags[view] & RVF_INDEP) stage = 2;
    return view * 3 + (2 - iclamp(stage, 0, 2));
}
static inline int vst(int rv, int st) { return (room_view_flags[rv / 3] & RVF_AWAKE) ? 0 : st; }
_Static_assert(ROOM_VIEWS == ROOM_VIEW_COUNT, "room.h ROOM_* does not match VIEW_NAMES in bake_room.js");
static inline const int *vi(int rv) { return room_vinfo[rv]; }

static void light_of(int m, int asleep, lit_t *L) {
    L->a = L->b = asleep ? RKF_NIGHT_S : RKF_NIGHT_A;
    for (int c = 0; c < 12; c++) L->w[c] = 0;
    if (m >= 510 && m < 990) { L->a = L->b = RKF_DAY; return; }
    for (int i = 0; i < ROOM_SEG_COUNT; i++) {
        const room_seg_t *s = &room_seg[i];
        if (s->asleep != asleep || m < s->m0 || m >= s->m1) continue;
        int pos = (m - s->m0) * (s->n - 1) * 16 / (s->m1 - s->m0);
        int i0 = pos >> 4, f = pos & 15, i1 = imin(i0 + 1, s->n - 1);
        L->a = s->a; L->b = s->b;
        for (int c = 0; c < 12; c++) {
            int w0 = room_segw[s->first + i0][c], w1 = room_segw[s->first + i1][c];
            L->w[c] = (s8)(w0 + (((w1 - w0) * f) >> 4));
        }
        return;
    }
}
static int lit_eq(const lit_t *a, const lit_t *b) {
    if (a->a != b->a || a->b != b->b) return 0;
    if (a->a == a->b) return 1;
    for (int c = 0; c < 12; c++) if (a->w[c] != b->w[c]) return 0;
    return 1;
}
static int minute_now(void) { u32 t = game_now(); return hour_of(t) * 60 + minute_of(t); }

static void eq_of(s8 *e) {
    static const s8 first[6] = { IT_WP_PEACH, IT_FL_OAK, IT_RUG_CREAM, IT_PL_FERN, IT_WALL_CLOCK, IT_FURN_LAMP };
    static const s8 count[6] = { 4, 3, 3, 4, 3, 3 };
    static const s8 slot[6] = { SLOT_WALLPAPER, SLOT_FLOOR, SLOT_RUG, SLOT_PLANT, SLOT_WALL, SLOT_FURN };
    for (int i = 0; i < 6; i++) {
        int it = G.equip[slot[i]], k = it - first[i];
        e[i] = (s8)(it < 0 || k < 0 || k >= count[i] ? (i < 3 ? 0 : -1) : k);
    }
}

static int find_fix(int rv) {
    if (room_fix_group[room_art[rv]] < 0) return -1;
    rv = room_art[rv];
    for (int i = 0; i < NFIX; i++) if (assets_slot_group(ASLOT_RFIX0 + i) == room_fix_group[rv]) return i;
    return -1;
}
static int find_lit(int rv, int kf) {
    int g = room_lit_group[room_art[rv]][kf];
    if (g < 0) return -1;
    for (int i = 0; i < NLIT; i++) if (assets_slot_group(ASLOT_RLIT0 + i) == g) return i;
    return -1;
}

static void want_group(int g, int first, int n, const int *keep, int nkeep, int nall) {
    for (int i = 0; i < n; i++) if (slot_tag[first + i] == g) return;
    if (busy) return;
    if (assets_group_yield()) return;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < n; i++) {
            int tag = slot_tag[first + i], used = 0;
            for (int k = 0; k < (pass ? nkeep : nall); k++) if (keep[k] == tag) used = 1;
            if (used) continue;
            int r = assets_group_begin(g, first + i);
            if (r == 0) return;
            slot_tag[first + i] = g;
            busy = r == 2;
            return;
        }
}

static int wf[4], nwf;
static int wl[12], nwl;
static void add_fix(int rv) { if (rv < 0) return; rv = room_art[rv]; for (int i = 0; i < nwf; i++) if (wf[i] == room_fix_group[rv]) return; if (nwf < 4) wf[nwf++] = room_fix_group[rv]; }
static void add_lit(int rv, int kf) { if (rv < 0) return; int g = room_lit_group[room_art[rv]][kf]; if (g < 0) return; for (int i = 0; i < nwl; i++) if (wl[i] == g) return; if (nwl < 12) wl[nwl++] = g; }
static void add_light(int rv, int m, int st) {
    lit_t L;
    if (rv < 0) return;
    light_of(m, vst(rv, st), &L);
    add_lit(rv, L.a); add_lit(rv, L.b);
}

static int lq(void) { return (s_q8 + 16) & ~31; }
static int stage_rv(int view) { return rv_of(view, G.has_pet ? G.pet.stage - (G.pet.grew ? 1 : 0) : 2); }

static void plan_loads(void) {
    int m = minute_now(), ts = G.has_pet && G.pet.asleep;
    int mv = to_rv >= 0, st = mv ? vt_st0 : s_q8 >= 128;
    nwf = nwl = 0;
    int other = mv ? to_rv : pan_q12 > 0 ? stage_rv(ROOM_SIDE) : -1;
    add_fix(cur_rv); add_fix(other);
    add_light(cur_rv, m, st);
    if (!mv && (ts != st || (lq() > 0 && lq() < 256))) add_light(cur_rv, m, !st);
    if (other >= 0) add_light(other, m, mv ? ts : st);
    if (!mv && prefetch_view != ROOM_SIDE) add_light(cur_rv, m, !st);
    add_fix(stage_rv(prefetch_view));
    if (prefetch_view2 >= 0) add_fix(stage_rv(prefetch_view2));
    if (other < 0) add_light(stage_rv(prefetch_view), m, prefetch_view == ROOM_BED ? 1 : prefetch_view == ROOM_HOME ? 0 : st);
    if (other < 0 && prefetch_view2 >= 0) add_light(stage_rv(prefetch_view2), m, st);
    add_light(cur_rv, (m + 25) % 1440, st);
    add_light(cur_rv, m, !st);
}

static int pcam_want(void);

static void service(u32 budget) {
    if (busy) {
        int r = assets_group_step(budget);
        if (r != 0) busy = 0;
        if (r < 0) return;
    }
    if (busy) return;
    plan_loads();
    for (int i = 0; i < nwf && !busy; i++) want_group(wf[i], ASLOT_RFIX0, NFIX, wf, i, nwf);
    for (int i = 0; i < nwl && !busy; i++) want_group(wl[i], ASLOT_RLIT0, NLIT, wl, imin(i, NLIT), imin(nwl, NLIT));
    if (!busy) { int g = pcam_want(); if (g > 0) want_group(g, ASLOT_PCAM, 1, NULL, 0, 0); }
    if (busy) { int r = assets_group_step(budget); if (r != 0) busy = 0; }
}

static inline void over(u8 *d, int r, int g, int b, int a) {
    if (a >= 256) { d[0] = (u8)r; d[1] = (u8)g; d[2] = (u8)b; return; }
    d[0] = (u8)(d[0] + (((r - d[0]) * a) >> 8));
    d[1] = (u8)(d[1] + (((g - d[1]) * a) >> 8));
    d[2] = (u8)(d[2] + (((b - d[2]) * a) >> 8));
}

static void gain_row(const s16 *g, int y, int i0, int i1, int *V) {
    int fy = y & 15, gy = 16 - fy;
    const s16 *p0 = g + ((y >> 4) * GW + i0) * 3, *p1 = p0 + GW * 3;
    for (int k = 0, n = (i1 - i0 + 1) * 3; k < n; k++) V[k] = p0[k] * gy + p1[k] * fy;
}

static int clip_to(const img_t *im, rect_t c, rect_t *o) {
    o->x0 = imax(c.x0, im->x); o->y0 = imax(c.y0, im->y);
    o->x1 = imin(c.x1, im->x + im->w); o->y1 = imin(c.y1, im->y + im->h);
    return o->x0 < o->x1 && o->y0 < o->y1;
}

static void plane(const img_t *P, const s16 *g, rect_t c) {
    rect_t r;
    int V[GW * 3];
    if (!P || !clip_to(P, c, &r)) return;
    int i0 = r.x0 >> 4, i1 = ((r.x1 - 1) >> 4) + 1;
    for (int y = r.y0; y < r.y1; y++) {
        const u16 *sp = img_px(P) + (y - P->y) * P->w - P->x;
        u8 *d = ACC(y, r.x0);
        gain_row(g, y, i0, i1, V);
        for (int x = r.x0; x < r.x1; ) {
            int fx = x & 15, end = x + imin(16 - fx, r.x1 - x);
            const int *v = V + ((x >> 4) - i0) * 3;
            int e0 = v[3] - v[0], e1 = v[4] - v[1], e2 = v[5] - v[2];
            int a0 = v[0] * 16 + fx * e0, a1 = v[1] * 16 + fx * e1, a2 = v[2] * 16 + fx * e2;
            for (; x < end; x++, d += 3, a0 += e0, a1 += e1, a2 += e2) {
                u16 s = sp[x];
                d[0] = (u8)clamp8((R8(s) * (a0 >> 8)) >> 7);
                d[1] = (u8)clamp8((G8(s) * (a1 >> 8)) >> 7);
                d[2] = (u8)clamp8((B8(s) * (a2 >> 8)) >> 7);
            }
        }
    }
}

static void rug(const img_t *P, const s16 *g, rect_t c) {
    rect_t r;
    int V[GW * 3];
    if (!P || !clip_to(P, c, &r)) return;
    int i0 = r.x0 >> 4, i1 = ((r.x1 - 1) >> 4) + 1;
    for (int y = r.y0; y < r.y1; y++) {
        const u16 *sp = img_px(P) + (y - P->y) * P->w - P->x;
        const u8 *sa = img_alpha(P) + (y - P->y) * P->w - P->x;
        u8 *d = ACC(y, r.x0);
        gain_row(g, y, i0, i1, V);
        for (int x = r.x0; x < r.x1; ) {
            int fx = x & 15, end = x + imin(16 - fx, r.x1 - x);
            const int *v = V + ((x >> 4) - i0) * 3;
            int e0 = v[3] - v[0], e1 = v[4] - v[1], e2 = v[5] - v[2];
            int a0 = v[0] * 16 + fx * e0, a1 = v[1] * 16 + fx * e1, a2 = v[2] * 16 + fx * e2;
            for (; x < end; x++, d += 3, a0 += e0, a1 += e1, a2 += e2) {
                int a = sa[x];
                if (!a) continue;
                u16 s = sp[x];
                over(d, clamp8((R8(s) * (a0 >> 8) * ROOM_RUG_UP) >> 15), clamp8((G8(s) * (a1 >> 8) * ROOM_RUG_UP) >> 15), clamp8((B8(s) * (a2 >> 8) * ROOM_RUG_UP) >> 15), a + (a >> 7));
            }
        }
    }
}

static void layer(const img_t *A, const img_t *B, const s8 *w, rect_t c) {
    rect_t r;
    if (!A || !clip_to(A, c, &r)) return;
    int w0 = w[0], w1 = w[1], w2 = w[2];
    for (int y = r.y0; y < r.y1; y++) {
        int o = (y - A->y) * A->w - A->x;
        const u16 *pa = img_px(A) + o; const u8 *aa = img_alpha(A) + o;
        u8 *d = ACC(y, r.x0);
        if (!B) {
            for (int x = r.x0; x < r.x1; x++, d += 3) {
                int a = aa[x];
                if (!a) continue;
                u16 ca = pa[x];
                over(d, R8(ca), G8(ca), B8(ca), a + (a >> 7));
            }
            continue;
        }
        const u16 *pb = img_px(B) + o; const u8 *ab = img_alpha(B) + o;
        for (int x = r.x0; x < r.x1; x++, d += 3) {
            int a = aa[x], a2 = ab[x];
            if (!(a | a2)) continue;
            u16 ca = pa[x], cc = pb[x];
            int cr = R8(ca), cg = G8(ca), cb = B8(ca);
            a += ((a2 - a) * w1) >> 5;
            if (a <= 0) continue;
            cr = clamp8(cr + (((R8(cc) - cr) * w0) >> 5));
            cg = clamp8(cg + (((G8(cc) - cg) * w1) >> 5));
            cb = clamp8(cb + (((B8(cc) - cb) * w2) >> 5));
            if (a > 255) a = 255;
            over(d, cr, cg, cb, a + (a >> 7));
        }
    }
}

static void unlit(const img_t *I, int mul, rect_t c) {
    rect_t r;
    if (!I || !clip_to(I, c, &r)) return;
    for (int y = r.y0; y < r.y1; y++) {
        int o = (y - I->y) * I->w - I->x;
        const u16 *p = img_px(I) + o; const u8 *a = img_alpha(I) + o;
        u8 *d = ACC(y, r.x0);
        for (int x = r.x0; x < r.x1; x++, d += 3) {
            int k = a[x];
            if (!k) continue;
            u16 s = p[x];
            over(d, clamp8(R8(s) * mul >> 8), clamp8(G8(s) * mul >> 8), clamp8(B8(s) * mul >> 8), k + (k >> 7));
        }
    }
}

static const u8 STARS[8][3] = { { 18, 22, 16 }, { 44, 60, 12 }, { 70, 16, 14 }, { 102, 44, 18 }, { 30, 96, 12 }, { 112, 90, 13 }, { 58, 34, 10 }, { 88, 72, 11 } };

typedef struct {
    int top[3], bot[3], day;
    int sun, sx, sy;
    int cut[3];
    int cloud;
} sky_t;

static int disc_cov(int du, int dv, int r) {
    if (du > r + 256 || du < -r - 256 || dv > r + 256 || dv < -r - 256) return 0;
    int d = (int)isqrt((u32)(du * du + dv * dv));
    return iclamp(r + 128 - d, 0, 256);
}
static int ell_cov(int du, int dv, int rx, int ry) {
    if (du > rx + 256 || du < -rx - 256 || dv > ry + 256 || dv < -ry - 256) return 0;
    int rm = imin(rx, ry);
    int nu = du * rm / rx, nv = dv * rm / ry;
    int d = (int)isqrt((u32)(nu * nu + nv * nv));
    return iclamp(rm + 128 - d, 0, 256);
}

static void sky_setup(sky_t *s, int m) {
    int q = m / 15, f = m % 15;
    const u8 *a = room_sky[q], *b = room_sky[imin(q + 1, 96)];
    for (int c = 0; c < 3; c++) {
        s->top[c] = a[c] + ((b[c] - a[c]) * f) / 15;
        s->bot[c] = a[3 + c] + ((b[3 + c] - a[3 + c]) * f) / 15;
    }
    s->day = a[6] + ((b[6] - a[6]) * f) / 15;
    int dq = (m - 360) * 4096 / 780;
    if (dq > -205 && dq < 4301) {
        int c = iclamp(dq, 0, 4096);
        s->sun = 1; s->sx = 14 * 256 + (dq * 100 * 256 >> 12); s->sy = 100 * 256 - (isin(c * 512 >> 12) * 76 * 256 >> 12);
    } else {
        int nq = ((m + 300) % 1440) * 4096 / 660, c = iclamp(nq, 0, 4096);
        s->sun = 0; s->sx = 18 * 256 + (nq * 92 * 256 >> 12); s->sy = 96 * 256 - (isin(c * 512 >> 12) * 66 * 256 >> 12);
        int t = iclamp(s->sy * 128 / (128 * 256), 0, 128);
        for (int k = 0; k < 3; k++) s->cut[k] = s->top[k] + (s->bot[k] - s->top[k]) * t / 128;
    }
    s->cloud = s->day > 102;
}

static void sky_px(const sky_t *s, int u, int v, int *o) {
    int t = iclamp(v, 0, 128 * 256);
    int c[3];
    for (int k = 0; k < 3; k++) c[k] = s->top[k] + ((s->bot[k] - s->top[k]) * (t >> 4)) / (128 * 16);
    if (s->day < 128) {
        int al = 230 * (256 - s->day * 2) >> 8;
        for (int i = 0; i < 8; i++) {
            int cv = disc_cov(u - STARS[i][0] * 256, v - STARS[i][1] * 256, STARS[i][2] * 256 / 10);
            if (cv) for (int k = 0; k < 3; k++) c[k] += ((255 - c[k]) * (cv * al >> 8)) >> 8;
        }
    }
    if (s->sun) {
        int g = disc_cov(u - s->sx, v - s->sy, 22 * 256);
        if (g) { int a = g * 90 >> 8; c[0] += ((255 - c[0]) * a) >> 8; c[1] += ((244 - c[1]) * a) >> 8; c[2] += ((200 - c[2]) * a) >> 8; }
        int d = disc_cov(u - s->sx, v - s->sy, 13 * 256);
        if (d) { c[0] += ((255 - c[0]) * d) >> 8; c[1] += ((244 - c[1]) * d) >> 8; c[2] += ((194 - c[2]) * d) >> 8; }
    } else {
        int g = disc_cov(u - s->sx, v - s->sy, 20 * 256);
        if (g) { int a = g * 46 >> 8; c[0] += ((255 - c[0]) * a) >> 8; c[1] += ((255 - c[1]) * a) >> 8; c[2] += ((230 - c[2]) * a) >> 8; }
        int d = disc_cov(u - s->sx, v - s->sy, 12 * 256);
        if (d) { c[0] += ((255 - c[0]) * d) >> 8; c[1] += ((246 - c[1]) * d) >> 8; c[2] += ((214 - c[2]) * d) >> 8; }
        int b = disc_cov(u - (s->sx + 6 * 256), v - (s->sy - 4 * 256), 10 * 256 + 128);
        if (b) for (int k = 0; k < 3; k++) c[k] += ((s->cut[k] - c[k]) * b) >> 8;
    }
    if (s->cloud) {
        int al = 217 * s->day >> 8;
        static const s8 CL[2][3] = { { 34, 38, 10 }, { 96, 84, 8 } };
        for (int i = 0; i < 2; i++) {
            int sc = CL[i][2], x = CL[i][0] * 256, y = CL[i][1] * 256;
            int cv = ell_cov(u - x, v - y, 18 * 256 * sc / 10, 7 * 256 * sc / 10);
            int c2 = ell_cov(u - x - 8 * 256 * sc / 10, v - y + 6 * 256 * sc / 10, 9 * 256 * sc / 10, 7 * 256 * sc / 10);
            if (c2 > cv) cv = c2;
            if (cv) { int a = cv * al >> 8; for (int k = 0; k < 3; k++) c[k] += ((255 - c[k]) * a) >> 8; }
        }
    }
    for (int k = 0; k < 3; k++) o[k] = clamp8(c[k]);
}

typedef struct { int cloud, cx, cy, rx, ry, cx2, cy2, rx2, ry2, mul, tgt[3]; } sky_op_t;
#define SKY_OPS 16

static int sky_ops(const sky_t *s, sky_op_t *o) {
    int n = 0;
    if (s->day < 128) {
        int al = 230 * (256 - s->day * 2) >> 8;
        for (int i = 0; i < 8; i++, n++) {
            int r = STARS[i][2] * 256 / 10;
            o[n] = (sky_op_t){ 0, STARS[i][0] * 256, STARS[i][1] * 256, r, r, 0, 0, 0, 0, al, { 255, 255, 255 } };
        }
    }
    if (s->sun) {
        o[n++] = (sky_op_t){ 0, s->sx, s->sy, 22 * 256, 22 * 256, 0, 0, 0, 0, 90, { 255, 244, 200 } };
        o[n++] = (sky_op_t){ 0, s->sx, s->sy, 13 * 256, 13 * 256, 0, 0, 0, 0, 256, { 255, 244, 194 } };
    } else {
        o[n++] = (sky_op_t){ 0, s->sx, s->sy, 20 * 256, 20 * 256, 0, 0, 0, 0, 46, { 255, 255, 230 } };
        o[n++] = (sky_op_t){ 0, s->sx, s->sy, 12 * 256, 12 * 256, 0, 0, 0, 0, 256, { 255, 246, 214 } };
        o[n++] = (sky_op_t){ 0, s->sx + 6 * 256, s->sy - 4 * 256, 10 * 256 + 128, 10 * 256 + 128, 0, 0, 0, 0, 256, { s->cut[0], s->cut[1], s->cut[2] } };
    }
    if (s->cloud) {
        int al = 217 * s->day >> 8;
        static const s8 CL[2][3] = { { 34, 38, 10 }, { 96, 84, 8 } };
        for (int i = 0; i < 2; i++, n++) {
            int sc = CL[i][2], x = CL[i][0] * 256, y = CL[i][1] * 256;
            o[n] = (sky_op_t){ 1, x, y, 18 * 256 * sc / 10, 7 * 256 * sc / 10, x + 8 * 256 * sc / 10, y - 6 * 256 * sc / 10, 9 * 256 * sc / 10, 7 * 256 * sc / 10, al, { 255, 255, 255 } };
        }
    }
    return n;
}
static int sky_op_row(const sky_op_t *p, int v) {
    int dv = v - p->cy;
    if (dv <= p->ry + 256 && dv >= -p->ry - 256) return 1;
    dv = v - p->cy2;
    return p->cloud && dv <= p->ry2 + 256 && dv >= -p->ry2 - 256;
}
static inline void sky_op_apply(const sky_op_t *p, int u, int v, int *c) {
    int cv;
    if (p->cloud) {
        cv = ell_cov(u - p->cx, v - p->cy, p->rx, p->ry);
        int c2 = ell_cov(u - p->cx2, v - p->cy2, p->rx2, p->ry2);
        if (c2 > cv) cv = c2;
    } else cv = disc_cov(u - p->cx, v - p->cy, p->rx);
    if (!cv) return;
    int a = cv * p->mul >> 8;
    for (int k = 0; k < 3; k++) c[k] += ((p->tgt[k] - c[k]) * a) >> 8;
}

static void sky(const img_t *M, const img_t *ST, int rv, int m, rect_t c) {
    rect_t r;
    if (!M || !clip_to(M, c, &r)) return;
    static struct { int m, n; sky_t s; sky_op_t ops[SKY_OPS]; } skc = { .m = -1 };
    const sky_op_t *act[SKY_OPS];
    if (skc.m != m) { sky_setup(&skc.s, m); skc.n = sky_ops(&skc.s, skc.ops); skc.m = m; }
    const sky_t *sk = &skc.s;
    const sky_op_t *ops = skc.ops;
    int nops = skc.n;
    const int *i = vi(rv);
    int dS = 16 * i[RI_SKY_IUX], vconst = i[RI_SKY_IVX] == 0;
    for (int y = r.y0; y < r.y1; y++) {
        const u8 *sa = img_alpha(M) + (y - M->y) * M->w - M->x;
        u8 *d = ACC(y, r.x0);
        int Y = y * 16 + 8 - i[RI_SKY_Y], X0 = r.x0 * 16 + 8 - i[RI_SKY_X];
        int Su = X0 * i[RI_SKY_IUX] + Y * i[RI_SKY_IUY];
        const u8 *fa_row = NULL; int fx0 = 0, fx1 = 0;
        if (ST && y >= ST->y && y < ST->y + ST->h) { fa_row = img_alpha(ST) + (y - ST->y) * ST->w - ST->x; fx0 = ST->x; fx1 = ST->x + ST->w; }
        int v = 0, nact = 0, flat[3] = { 0, 0, 0 }, c0[3] = { 0, 0, 0 };
        if (vconst) {
            v = (Y * i[RI_SKY_IVY]) >> 8;
            int t = iclamp(v, 0, 128 * 256);
            for (int k = 0; k < 3; k++) c0[k] = sk->top[k] + ((sk->bot[k] - sk->top[k]) * (t >> 4)) / (128 * 16);
            for (int n = 0; n < nops; n++) if (sky_op_row(&ops[n], v)) act[nact++] = &ops[n];
            for (int k = 0; k < 3; k++) flat[k] = clamp8(c0[k]);
        }
        for (int x = r.x0; x < r.x1; x++, d += 3, Su += dS) {
            int a = sa[x];
            if (!a) continue;
            if (fa_row && x >= fx0 && x < fx1) {
                int fa = fa_row[x];
                if (fa >= 255) continue;
                if (fa) a = imin(255, a * 255 / (255 - fa));
            }
            int col[3];
            if (vconst) {
                if (!nact) { col[0] = flat[0]; col[1] = flat[1]; col[2] = flat[2]; }
                else {
                    int u = Su >> 8, cc[3] = { c0[0], c0[1], c0[2] };
                    for (int n = 0; n < nact; n++) sky_op_apply(act[n], u, v, cc);
                    for (int k = 0; k < 3; k++) col[k] = clamp8(cc[k]);
                }
            } else {
                int X = x * 16 + 8 - i[RI_SKY_X];
                sky_px(sk, Su >> 8, (X * i[RI_SKY_IVX] + Y * i[RI_SKY_IVY]) >> 8, col);
            }
            over(d, col[0], col[1], col[2], a + (a >> 7));
        }
    }
}

static const u8 bay4[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
static inline u32 px565(const u8 *s, int br, int bg) {
    int r = s[0] + br, g = s[1] + bg, b = s[2] + br;
    return (u32)((((r >> 3) - (r >> 8)) << 11) | (((g >> 2) - (g >> 8)) << 5) | ((b >> 3) - (b >> 8)));
}
static void to565(u16 *dst, rect_t c) {
    for (int y = c.y0; y < c.y1; y++) {
        const u8 *s = ACC(y, c.x0);
        u16 *d = dst + y * SW;
        int br[4], bg[4];
        for (int k = 0; k < 4; k++) { int b = bay4[(y & 3) * 4 + k]; br[k] = b >> 1; bg[k] = b >> 2; }
        int x = c.x0;
        if (x & 1) { d[x] = (u16)px565(s, br[x & 3], bg[x & 3]); x++; s += 3; }
        for (; x + 1 < c.x1; x += 2, s += 6) {
            int k = x & 3;
            *(u32 *)(d + x) = px565(s, br[k], bg[k]) | px565(s + 3, br[k + 1], bg[k + 1]) << 16;
        }
        if (x < c.x1) d[x] = (u16)px565(s, br[x & 3], bg[x & 3]);
    }
}

static void to565z(u16 *dst, rect_t c, int rv) {
    int ar = room_art[rv];
    if (ar == rv) { to565(dst, c); return; }
    const int *iv = vi(rv), *ia = vi(ar);
    int inv = ia[RI_PX_UNIT] * 4096 / iv[RI_PX_UNIT];
    static u16 col[SW];
    for (int x = c.x0; x < c.x1; x++) col[x] = (u16)(iclamp(ia[RI_FEET_X] + (((x - iv[RI_FEET_X]) * inv) >> 12), 0, SW - 1) * 3);
    for (int y = c.y0; y < c.y1; y++) {
        int sy = iclamp(ia[RI_FEET_Y] + (((y - iv[RI_FEET_Y]) * inv) >> 12), 0, SH - 1);
        const u8 *row = acc + sy * SW * 3;
        u16 *d = dst + y * SW;
        int br[4], bg[4];
        for (int k = 0; k < 4; k++) { int b = bay4[(y & 3) * 4 + k]; br[k] = b >> 1; bg[k] = b >> 2; }
        for (int x = c.x0; x < c.x1; x++) d[x] = (u16)px565(row + col[x], br[x & 3], bg[x & 3]);
    }
}

static int lamp_mul(int m, int st) {
    int q = m / 15, f = m % 15;
    int day = room_sky[q][6] + ((room_sky[imin(q + 1, 96)][6] - room_sky[q][6]) * f) / 15;
    int x = (255 - day) * (st ? 230 : 256) >> 8;
    return 141 + (115 * x >> 8);
}

static struct { int ga, gb, pure, ok; s8 w[9]; } gkey;
static int compose_acc(int rv, int st, const lit_t *L, const s8 *eq, int m, rect_t c) {
    int fs = find_fix(rv), sa = find_lit(rv, L->a), sb = find_lit(rv, L->b), ar = room_art[rv];
    if (fs < 0 || sa < 0 || sb < 0) return 0;
    int pure = L->a == L->b;
    acc_y0 = ar == rv ? c.y0 : 0;
#define FX(i) assets_group_img(ASLOT_RFIX0 + fs, (i))
#define LA(i) assets_group_img(ASLOT_RLIT0 + sa, (i))
#define LB(i) (pure ? NULL : assets_group_img(ASLOT_RLIT0 + sb, (i)))
    int ga_id = assets_slot_group(ASLOT_RLIT0 + sa), gb_id = pure ? -1 : assets_slot_group(ASLOT_RLIT0 + sb);
    if (!gkey.ok || gkey.ga != ga_id || gkey.gb != gb_id || gkey.pure != pure || memcmp(gkey.w, L->w + 3, 9)) {
        for (int p = 0; p < 3; p++) {
            const u8 *ga = (const u8 *)(LA(RL_GAIN_WALL + p) + 1), *gb = pure ? ga : (const u8 *)(LB(RL_GAIN_WALL + p) + 1);
            const s8 *w = L->w + 3 + p * 3;
            for (int k = 0; k < GH * GW * 3; k += 3)
                for (int ch = 0; ch < 3; ch++) gains[p][k + ch] = (s16)(ga[k + ch] + (((gb[k + ch] - ga[k + ch]) * w[ch]) >> 5));
        }
        gkey.ga = ga_id; gkey.gb = gb_id; gkey.pure = pure; gkey.ok = 1;
        memcpy(gkey.w, L->w + 3, 9);
    }
    PROF("c_wall", 0, plane(FX(RF_WALL + eq[0]), gains[0], c));
    PROF("c_floor", 0, plane(FX(RF_FLOOR + eq[1]), gains[1], c));
    PROF("c_rug", 0, rug(FX(RF_RUG + eq[2]), gains[2], c));
    PROF("c_sky", 0, sky(FX(RF_SKY), LA(RL_STATICS), ar, m, c));
    PROF("c_statics", 0, layer(LA(RL_STATICS), LB(RL_STATICS), L->w, c));
    if (eq[3] >= 0) layer(LA(RL_PLANT + eq[3]), LB(RL_PLANT + eq[3]), L->w, c);
    if (eq[4] >= 0) layer(LA(RL_WALLIT + eq[4]), LB(RL_WALLIT + eq[4]), L->w, c);
    if (eq[5] >= 0) layer(LA(RL_FURN + eq[5]), LB(RL_FURN + eq[5]), L->w, c);
    if (eq[4] == 2) unlit(FX(RF_POSTER), 256, c);
    if (eq[4] == 0) unlit(FX(RF_CLOCK), 256, c);
    if (eq[4] == 1) unlit(FX(RF_CORD), 256, c);
    if (eq[5] == 0) {
        unlit(FX(RF_LAMP), lamp_mul(m, st), c);
        layer(LA(RL_GLASS), LB(RL_GLASS), L->w, c);
    }
#undef FX
#undef LA
#undef LB
    return 1;
}

#define ROOM_BAND_ROWS 6
static int compose(buf_t *b, int rv, int st, const lit_t *L, const s8 *eq, int m, rect_t c) {
    room_gen++;
    if (room_art[rv] != rv) {
        if (!compose_acc(rv, st, L, eq, m, c)) return 0;
        PROF("c_565", 0, to565z(b->px, c, rv));
        return 1;
    }
    for (int y = c.y0; y < c.y1; y += ROOM_BAND_ROWS) {
        rect_t s = { c.x0, y, c.x1, imin(y + ROOM_BAND_ROWS, c.y1) };
        if (!compose_acc(rv, st, L, eq, m, s)) return 0;
        PROF("c_565", 0, to565(b->px, s));
    }
    return 1;
}

static rect_t img_rect(const img_t *im) { rect_t r = { im->x, im->y, im->x + im->w, im->y + im->h }; return r; }

typedef struct {
    int on, buf, src, kind;
    int rv, st, m, skyq;
    lit_t L;
    s8 eq[6];
    int ph, y, nr, ri;
    rect_t rect[2];
    u32 id;
} job_t;
static job_t job;
static u32 job_ids, acc_owner;
static u32 noplan_f;
static struct { u32 sync_full, sync_sky, job_full, job_sky, job_sync_done, job_abort, steps; } rstat;
#define COPY_ROWS 48

static int eq_same(const s8 *a, const s8 *b) { for (int k = 0; k < 6; k++) if (a[k] != b[k]) return 0; return 1; }
static int job_key(const job_t *j, int rv, int st, const lit_t *L, const s8 *eq, int skyq) {
    return j->rv == rv && j->st == st && j->skyq == skyq && lit_eq(&j->L, L) && eq_same(j->eq, eq);
}
static void job_abort(void) { if (job.on) { job.on = 0; rstat.job_abort++; if (job.kind && job.buf == job.src) bufs[job.buf].valid = 0; ROOMTRACE("room: frame %u: job given up: view %d m %d\n", lag_frame, job.rv, job.m); } }

static void job_finish(void) {
    buf_t *b = &bufs[job.buf];
    b->valid = 1; b->view = job.rv; b->st = job.st; b->L = job.L; b->skyq = job.skyq; b->stamp = ++stamp_n; b->used = lag_frame;
    for (int k = 0; k < 6; k++) b->eq[k] = job.eq[k];
    room_gen++;
    if (job.kind) rstat.job_sky++; else rstat.job_full++;
    ROOMTRACE("room: frame %u: job done: view %d st %d m %d (%s) in buffer %d\n", lag_frame, job.rv, job.st, job.m, job.kind ? "sky" : "full", job.buf);
    job.on = 0;
}

static int job_step(void) {
    job_t *j = &job;
    buf_t *b = &bufs[j->buf];
    s8 eq[6];
    rstat.steps++;
    eq_of(eq);
    if (!eq_same(eq, j->eq)) { job_abort(); return 0; }
    if (j->ph == 2) {
        int n = imin(COPY_ROWS, SH - j->y);
        memcpy(b->px + j->y * SW, bufs[j->src].px + j->y * SW, n * SW * 2);
        j->y += n;
        if (j->y >= SH) { j->ph = 0; j->ri = 0; j->y = j->rect[0].y0; }
        return 1;
    }
    int aliased = room_art[j->rv] != j->rv;
    if (j->ph == 0) {
        const rect_t *rr = j->kind ? &j->rect[j->ri] : NULL;
        rect_t s = { 0, j->y, SW, imin(j->y + ROOM_BAND_ROWS, SH) };
        if (rr) { s.x0 = rr->x0; s.x1 = rr->x1; s.y1 = imin(j->y + ROOM_BAND_ROWS, rr->y1); }
        if (aliased && j->y > 0 && acc_owner != j->id) { j->y = 0; return 1; }
        if (!compose_acc(j->rv, j->st, &j->L, j->eq, j->m, s)) { job_abort(); return 0; }
        if (aliased) acc_owner = j->id; else PROF("c_565", 0, to565(b->px, s));
        j->y = s.y1;
        if (j->y >= (rr ? rr->y1 : SH)) {
            if (j->kind && j->ri + 1 < j->nr) { j->ri++; j->y = j->rect[j->ri].y0; return 1; }
            if (aliased) { j->ph = 1; j->y = 0; return 1; }
            job_finish();
            return 0;
        }
        return 1;
    }
    if (acc_owner != j->id) { j->ph = 0; j->y = 0; return 1; }
    rect_t s = { 0, j->y, SW, imin(j->y + ROOM_BAND_ROWS, SH) };
    to565z(b->px, s, j->rv);
    j->y = s.y1;
    if (j->y >= SH) { job_finish(); return 0; }
    return 1;
}

static void job_complete_now(void) {
    int more = 1;
    ROOMTRACE("room: frame %u: job for view %d m %d finished in the frame, at row %d\n", lag_frame, job.rv, job.m, job.y);
    while (job.on && more) more = job_step();
    rstat.job_sync_done++;
}

#define RQN 6
#define RQ_FRAMES 3
static struct { int rv, st; u32 f; } rq[RQN];
static void rq_note(int rv, int st) {
    int k = 0;
    for (int i = 0; i < RQN; i++) {
        if (rq[i].f && rq[i].rv == rv && rq[i].st == st) { k = i; break; }
        if (rq[i].f < rq[k].f) k = i;
    }
    rq[k].rv = rv; rq[k].st = st; rq[k].f = lag_frame + 1;
}

typedef struct { int rv, st, m, skyq; lit_t L; s8 eq[6]; int hit, src; } cand_t;
#define CANDN 10
static cand_t cand[CANDN];
static int ncand;

static int buf_same(const buf_t *b, const cand_t *c) { return b->valid && b->view == c->rv && b->st == c->st && lit_eq(&b->L, &c->L) && eq_same(b->eq, c->eq); }
static void cand_add(int rv, int st, int m) {
    if (rv < 0 || ncand >= CANDN) return;
    cand_t *c = &cand[ncand];
    c->rv = rv; c->st = vst(rv, st); c->m = m; c->skyq = m >> 2;
    for (int i = 0; i < ncand; i++) if (cand[i].rv == c->rv && cand[i].st == c->st && cand[i].m == c->m) return;
    light_of(m, c->st, &c->L);
    eq_of(c->eq);
    if (find_fix(rv) < 0 || find_lit(rv, c->L.a) < 0 || find_lit(rv, c->L.b) < 0) return;
    c->hit = 0; c->src = -1;
    for (int i = 0; i < NBUF; i++)
        if (buf_same(&bufs[i], c)) { if (bufs[i].skyq == c->skyq) c->hit = 1; else if (c->src < 0) c->src = i; }
    ncand++;
}
static void plan_cands(void) {
    int m = minute_now(), m1 = (m + 1) % 1440, st = s_q8 >= 128;
    ncand = 0;
    for (int i = 0; i < RQN; i++) if (rq[i].f && lag_frame + 1 - rq[i].f <= RQ_FRAMES) cand_add(rq[i].rv, rq[i].st, m1);
    if (to_rv < 0 && cur_rv >= 0 && cur_rv / 3 == ROOM_HOME && base_view == ROOM_HOME) cand_add(stage_rv(ROOM_SIDE), st, m);
    cand_add(stage_rv(ROOM_HOME), 0, m);
    cand_add(stage_rv(prefetch_view), prefetch_view == ROOM_BED ? 1 : prefetch_view == ROOM_HOME ? 0 : st, m);
    if (prefetch_view2 >= 0) cand_add(stage_rv(prefetch_view2), st, m);
    if (to_rv >= 0) cand_add(to_rv, G.has_pet && G.pet.asleep, m);
    if (to_rv < 0 && cur_rv >= 0 && (prefetch_view == ROOM_BED || cur_rv / 3 == ROOM_BED)) cand_add(cur_rv, !st, m);
}

static int pick_victim(int k, int src) {
    int v = -1;
    for (int i = 0; i < NBUF; i++) if (!bufs[i].valid) return i;
    for (int i = 0; i < NBUF; i++) {
        const buf_t *b = &bufs[i];
        if (i == last_buf || i == src || lag_frame - b->used < 8) continue;
        int wanted = 0;
        for (int j = 0; j < k; j++) if (buf_same(b, &cand[j])) wanted = 1;
        if (wanted) continue;
        if (v < 0 || b->stamp < bufs[v].stamp) v = i;
    }
    return v;
}

#define ROOM_COMPOSE_JOBS
static void job_begin(const cand_t *c, int v, int kind, int inplace) {
    job_t *j = &job;
    memset(j, 0, sizeof *j);
    j->on = 1; j->buf = v; j->src = kind ? c->src : -1; j->kind = kind; j->rv = c->rv; j->st = c->st; j->m = c->m; j->skyq = c->skyq; j->L = c->L;
    for (int i = 0; i < 6; i++) j->eq[i] = c->eq[i];
    j->id = ++job_ids;
    if (kind) {
        int fs = find_fix(c->rv);
        rect_t r = img_rect(assets_group_img(ASLOT_RFIX0 + fs, RF_SKY));
        r.x0 = imax(r.x0, 0); r.y0 = imax(r.y0, 0); r.x1 = imin(r.x1, SW); r.y1 = imin(r.y1, SH);
        j->rect[j->nr++] = r;
        if (c->eq[5] == 0) j->rect[j->nr++] = img_rect(assets_group_img(ASLOT_RFIX0 + fs, RF_LAMP));
        if (inplace) j->y = j->rect[0].y0; else j->ph = 2;
    }
    if (!inplace) bufs[v].valid = 0;
    ROOMTRACE("room: frame %u: job started: view %d st %d m %d (%s) into buffer %d\n", lag_frame, c->rv, c->st, c->m, kind ? (inplace ? "sky in place" : "sky") : "full", v);
}

static int job_plan(void) {
    plan_cands();
    for (int k = 0; k < ncand; k++) {
        const cand_t *c = &cand[k];
        if (c->hit) continue;
        int kind = c->src >= 0 && room_art[c->rv] == c->rv;
        int inplace = kind && c->src != last_buf && lag_frame - bufs[c->src].used >= 8;
        int v = inplace ? c->src : pick_victim(k, kind ? c->src : -1);
        if (v < 0) return 0;
        job_begin(c, v, kind, inplace);
        return 1;
    }
    return 0;
}

static int idle_compose(void) {
    if (!job.on) {
        if (noplan_f == lag_frame + 1) return 0;
        if (!job_plan()) { noplan_f = lag_frame + 1; return 0; }
    }
    job_step();
    return 1;
}

static buf_t *get_buf(int rv, int st, int m, const buf_t *pin) {
    lit_t L; s8 eq[6];
    st = vst(rv, st);
    light_of(m, st, &L);
    eq_of(eq);
    int skyq = m >> 2;
    rq_note(rv, st);
    if (job.on && job_key(&job, rv, st, &L, eq, skyq)) job_complete_now();
    int stale = -1;
    for (int i = 0; i < NBUF; i++) {
        buf_t *b = &bufs[i];
        if (!b->valid || (job.on && i == job.buf) || b->view != rv || b->st != st || !lit_eq(&b->L, &L) || !eq_same(b->eq, eq)) continue;
        if (b->skyq == skyq) { b->stamp = ++stamp_n; b->used = lag_frame; return b; }
        if (stale < 0) stale = i;
    }
    if (stale >= 0) {
        buf_t *b = &bufs[stale];
        int fs = find_fix(rv);
        if (fs < 0) return b;
        if (room_art[rv] != rv) goto recompose;
        rect_t r = img_rect(assets_group_img(ASLOT_RFIX0 + fs, RF_SKY));
        r.x0 = imax(r.x0, 0);
        r.y0 = imax(r.y0, 0);
        r.x1 = imin(r.x1, SW); r.y1 = imin(r.y1, SH);
        if (job.on && (job.src == stale || job.buf == stale)) {
            job_abort();
            if (!b->valid) goto recompose;
        }
        acc_owner = 0;
        if (compose(b, rv, st, &L, eq, m, r)) {
            if (eq[5] == 0) { rect_t lr = img_rect(assets_group_img(ASLOT_RFIX0 + fs, RF_LAMP)); compose(b, rv, st, &L, eq, m, lr); }
            b->skyq = skyq;
            rstat.sync_sky++;
            ROOMTRACE("room: frame %u: redid the sky of view %d st %d at m %d in the frame\n", lag_frame, rv, st, m);
        }
        b->stamp = ++stamp_n; b->used = lag_frame;
        return b;
    }
recompose:;
    buf_t *v = NULL;
    for (int i = 0; i < NBUF; i++) {
        buf_t *b = &bufs[i];
        if (b == pin || (job.on && (i == job.buf || (job.kind && i == job.src)))) continue;
        if (!v || !b->valid || (v->valid && b->stamp < v->stamp)) v = b;
        if (!b->valid) { v = b; break; }
    }
    rect_t full = { 0, 0, SW, SH };
    int ok;
    acc_owner = 0;
    PROF("compose", 0, ok = compose(v, rv, st, &L, eq, m, full));
    if (!ok) return NULL;
    rstat.sync_full++;
    ROOMTRACE("room: frame %u: composed view %d st %d m %d in the frame (buffer %d)\n", lag_frame, rv, st, m, (int)(v - bufs));
    v->valid = 1; v->view = rv; v->st = st; v->L = L; v->skyq = skyq; v->stamp = ++stamp_n; v->used = lag_frame;
    for (int k = 0; k < 6; k++) v->eq[k] = eq[k];
    return v;
}

#ifdef TAMA_HOST
static void stats_write(void) {
    const char *f = getenv("TAMA_SIM_STATS");
    FILE *o = f ? fopen(f, "a") : NULL;
    if (!o) return;
    fprintf(o, "room compose: sync_full=%u sync_sky=%u job_full=%u job_sky=%u job_finished_in_frame=%u job_abort=%u steps=%u\n", rstat.sync_full, rstat.sync_sky, rstat.job_full, rstat.job_sky, rstat.job_sync_done, rstat.job_abort, rstat.steps);
    fclose(o);
}
#endif

void room_init(void) {
    if (acc) return;
#ifdef TAMA_HOST
    if (getenv("TAMA_SIM_STATS")) atexit(stats_write);
#endif
    acc = assets_alloc(SW * SH * 3);
    for (int i = 0; i < NBUF; i++) bufs[i].px = i < NBUF_HEAP ? (u16 *)assets_alloc(SW * SH * 2) : bss_px[i - NBUF_HEAP];
    wc_px = (u16 *)assets_alloc(SW * SH * 2);
    for (int i = 0; i < ASLOT_COUNT; i++) slot_tag[i] = -1;
    base_view = ROOM_HOME; to_rv = -1; pan_q12 = 0;
    cur_rv = stage_rv(ROOM_HOME);
    s_q8 = G.has_pet && G.pet.asleep ? 256 : 0;
    s_init = 1;
    for (int i = 0; i < 64 && (nwf == 0 || busy || find_fix(cur_rv) < 0); i++) {
        service(0xFFFFFFFFu);
        if (find_fix(cur_rv) >= 0) {
            lit_t L; light_of(minute_now(), s_q8 >= 128, &L);
            if (find_lit(cur_rv, L.a) >= 0 && find_lit(cur_rv, L.b) >= 0) break;
        }
    }
}

void room_prefetch(int view, int view2) {
    ROOMTRACE("room: frame %u: prefetch %s %s\n", lag_frame, room_view_name[view], view2 >= 0 ? room_view_name[view2] : "-");
    if (!room_view_available(view)) view = ROOM_SIDE;
    if (view2 >= 0 && !room_view_available(view2)) view2 = -1;
    if (view != prefetch_view || view2 != prefetch_view2) LAGTRACE("lag: prefetch %s %s at frame %u\n", room_view_name[view], view2 >= 0 ? room_view_name[view2] : "-", lag_frame);
    prefetch_view = view; prefetch_view2 = view2 == view ? -1 : view2;
}
void room_pan(int pan) { pan_q12 = iclamp(pan * 4096 / 80, 0, 4096); }
void ui_room_side_view(int k) { pan_q12 = iclamp(k, 0, 4096); }
int room_view_now(void) { return (to_rv >= 0 ? to_rv : cur_rv) / 3; }

static int view_ready(int rv, int st, int m) {
    if (find_fix(rv) < 0) return 0;
    lit_t L;
    st = vst(rv, st);
    light_of(m, st, &L);
    return find_lit(rv, L.a) >= 0 && find_lit(rv, L.b) >= 0;
}

void room_update(int dt) {
    lag_frame++;
    clk += (u32)dt;
    int st = G.has_pet && G.pet.asleep;
    if (!s_init) s_q8 = st ? 256 : 0, s_init = 1;
    int rate = to_rv >= 0 && !vt_hold ? 8 : 3;
    int tgt = st ? 256 : 0, step = imax(1, imin(256, dt * rate * iabs(tgt - s_q8) / 1000 + 1));
    if (to_rv < 0 && cur_rv >= 0 && s_q8 != tgt && !view_ready(cur_rv, st, minute_now())) step = 0;
    s_q8 = s_q8 < tgt ? imin(tgt, s_q8 + step) : imax(tgt, s_q8 - step);
    if (to_rv >= 0) {
        int m = minute_now();
        int r1 = view_ready(to_rv, st, m);
        vt_hold = !view_ready(cur_rv, vt_st0, m) || (!r1 && !vt_out);
        if (r1 && !vt_r1on) { vt_r1on = 1; vt_r1 = clk; }
        if (vt_r1on && lag_view_pend) { lag_view_pend = 0; LAGTRACE("lag: view %s ready after %u frames\n", room_view_name[to_rv / 3], lag_frame - lag_view_f); }
        if (vt_hold) vt_t0 = clk;
        else if (r1 && clk - vt_t0 >= vt_dur && (!vt_out || clk - vt_r1 >= VT_FADE_MS)) { cur_rv = to_rv; to_rv = -1; }
    } else vt_hold = 0;
    if (to_rv < 0 && cur_rv / 3 == base_view && cur_rv != stage_rv(base_view)) cur_rv = stage_rv(base_view);
    if (cur_rv < 0) cur_rv = stage_rv(base_view);
    { static int pr_ok; int ok = to_rv < 0 && view_ready(stage_rv(prefetch_view), 0, minute_now()); if (ok != pr_ok) { pr_ok = ok; LAGTRACE("lag: prefetched view %s %s at frame %u\n", room_view_name[prefetch_view], ok ? "resident" : "gone", lag_frame); } }
    int waiting = vt_hold || (to_rv >= 0 && !vt_r1on) || pcam_want() || (cur_rv >= 0 && !view_ready(cur_rv, to_rv >= 0 ? vt_st0 : s_q8 >= 128, minute_now())) || (to_rv < 0 && cur_rv >= 0 && s_q8 != tgt && !view_ready(cur_rv, st, minute_now()));
#ifdef TAMA_HOST
    service(waiting ? 96 * 1024 : 24 * 1024);
#else
    service(waiting ? 48 * 1024 : 24 * 1024);
#endif
}

int room_idle(u32 budget) {
    if (!acc) return 0;
    service(budget);
    if (busy) return 1;
    return idle_compose();
}
int room_compose_idle(void) { return acc && !busy ? idle_compose() : 0; }

static void blit(const u16 *src) { if (!gfx_hidden()) memcpy(gfx_fb(), src, SW * SH * 2); }

static inline u16 mix5(u16 a, u16 b, u32 a5) {
    u32 dd = (a | ((u32)a << 16)) & 0x07E0F81Fu, ss = (b | ((u32)b << 16)) & 0x07E0F81Fu;
    u32 r = ((dd * (32 - a5) + ss * a5) >> 5) & 0x07E0F81Fu;
    return (u16)(r | (r >> 16));
}
static void fade(const u16 *a, const u16 *b, int t) {
    if (gfx_hidden()) return;
    u16 *d = gfx_fb();
    u32 a5 = (u32)(iclamp(t, 0, 256) + 4) >> 3;
    if (a5 == 0) { memcpy(d, a, SW * SH * 2); return; }
    if (a5 == 32) { memcpy(d, b, SW * SH * 2); return; }
    const u32 *a2 = (const u32 *)a, *b2 = (const u32 *)b;
    u32 *d2 = (u32 *)d;
    for (int i = 0; i < SW * SH / 2; i++) {
        u32 x = a2[i], y = b2[i];
        if (x == y) { d2[i] = x; continue; }
        d2[i] = mix5((u16)x, (u16)y, a5) | (u32)mix5((u16)(x >> 16), (u16)(y >> 16), a5) << 16;
    }
}

static int floor_pt_rv(int rv, int x_q8, int z_q8, int *sx_q4, int *sy_q4, int *k_q12);

static void anchor_of(int v0, int v1, int common, int *a0x, int *a0y, int *a1x, int *a1y, int *s12) {
    const int *i0 = vi(v0), *i1 = vi(v1);
    *a0x = i0[RI_FEET_X]; *a0y = i0[RI_FEET_Y]; *a1x = i1[RI_FEET_X]; *a1y = i1[RI_FEET_Y];
    *s12 = i1[RI_PX_UNIT] * 4096 / i0[RI_PX_UNIT];
    if (!common) return;
    int wx = (i0[RI_FP_X] + i1[RI_FP_X]) / 2, wz = (i0[RI_FP_Z] + i1[RI_FP_Z]) / 2, x0, y0, k0, x1, y1, k1;
    if (!floor_pt_rv(v0, wx, wz, &x0, &y0, &k0) || !floor_pt_rv(v1, wx, wz, &x1, &y1, &k1) || k0 <= 0 || k1 <= 0) return;
    int s = (int)(((s64)*s12 * k1) >> 12) * 4096 / k0;
    x0 = (x0 + 8) >> 4; y0 = (y0 + 8) >> 4; x1 = (x1 + 8) >> 4; y1 = (y1 + 8) >> 4;
    if (s < 1024 || s > 16384 || x0 < -SW / 2 || x0 > SW * 3 / 2 || x1 < -SW / 2 || x1 > SW * 3 / 2 || y0 < -SH / 2 || y0 > SH * 3 / 2 || y1 < -SH / 2 || y1 > SH * 3 / 2) return;
    *a0x = x0; *a0y = y0; *a1x = x1; *a1y = y1; *s12 = s;
}

static void warp(const buf_t *b0, const buf_t *b1, int v0, int v1, int t, int w1, int common) {
    if (gfx_hidden()) return;
    const int *i0 = vi(v0), *i1 = vi(v1);
    int fx0, fy0, fx1, fy1, s12;
    anchor_of(v0, v1, common, &fx0, &fy0, &fx1, &fy1, &s12);
    int sig = 4096 + (s12 - 4096) * t / 4096;
    int px = fx0 + (fx1 - fx0) * t / 4096, py = fy0 + (fy1 - fy0) * t / 4096;
    int inv0 = 16777216 / sig, inv1 = s12 * 4096 / sig;
    if (!b1) w1 = 0;
    u32 key[9] = { (u32)(b0 - bufs), b1 ? (u32)(b1 - bufs) : 99u, (u32)v0, (u32)v1, (u32)t, (u32)w1, (u32)common, room_gen, 1 };
    u16 *d = gfx_fb();
    if (wc_px && wc_ok && !memcmp(key, wc_key, sizeof key)) memcpy(d, wc_px, SW * SH * 2);
    else {
        int again = !memcmp(key, wc_key, sizeof key);
        static u16 cx0[SW], cx1[SW];
        static u8 cok[SW];
        static u32 cm[SW];
        for (int x = 0; x < SW; x++) {
            int x0 = fx0 + (((x - px) * inv0) >> 12), x1 = fx1 + (((x - px) * inv1) >> 12);
            cx0[x] = (u16)iclamp(x0, 0, SW - 1); cx1[x] = (u16)iclamp(x1, 0, SW - 1);
            cok[x] = (u8)((x0 >= 0 && x0 < SW) | (x1 >= 0 && x1 < SW) << 1);
            cm[x] = cx0[x] | (u32)cx1[x] << 9 | (u32)cok[x] << 18;
        }
        u32 a5 = (u32)(iclamp(w1, 0, 256) + 4) >> 3;
        for (int y = 0; y < SH; y++) {
            int y0 = fy0 + (((y - py) * inv0) >> 12), y1 = fy1 + (((y - py) * inv1) >> 12);
            int ok0y = y0 >= 0 && y0 < SH, ok1y = b1 && y1 >= 0 && y1 < SH;
            const u16 *r0 = b0->px + iclamp(y0, 0, SH - 1) * SW, *r1 = b1 ? b1->px + iclamp(y1, 0, SH - 1) * SW : r0;
            u16 *o = d + y * SW;
            if (!ok1y) { for (int x = 0; x < SW; x++) o[x] = r0[cx0[x]]; continue; }
            if (!ok0y || a5 == 32) { for (int x = 0; x < SW; x++) o[x] = cok[x] & 2 ? r1[cx1[x]] : r0[cx0[x]]; continue; }
            if (a5 == 0) { for (int x = 0; x < SW; x++) o[x] = cok[x] == 2 ? r1[cx1[x]] : r0[cx0[x]]; continue; }
            const u32 *m = cm;
            for (int x = 0; x < SW; x++) {
                u32 q = m[x], k = q >> 18;
                u16 a = r0[q & 511];
                if (k == 3) { u16 c = r1[(q >> 9) & 511]; o[x] = a == c ? a : mix5(a, c, a5); }
                else o[x] = k == 2 ? r1[(q >> 9) & 511] : a;
            }
        }
        memcpy(wc_key, key, sizeof key);
        wc_ok = 0;
        if (again && wc_px) { memcpy(wc_px, d, SW * SH * 2); wc_ok = 1; }
    }
    w_px = px + (i0[RI_FEET_X] - fx0) * sig / 4096; w_py = py + (i0[RI_FEET_Y] - fy0) * sig / 4096; w_sig = sig;
    w1_sig = (int)((s64)sig * 4096 / s12);
    w1_px = px + (i1[RI_FEET_X] - fx1) * w1_sig / 4096; w1_py = py + (i1[RI_FEET_Y] - fy1) * w1_sig / 4096;
    w_v1 = v1; w_w1 = w1;
}

int room_bench_warp(int i) {
    int m = minute_now(), st = s_q8 >= 128, v1 = stage_rv(ROOM_SIDE);
    buf_t *b0 = get_buf(cur_rv, st, m, NULL), *b1 = b0 ? get_buf(v1, st, m, b0) : NULL;
    if (!b0 || !b1) return 0;
    int t = 1000 + i * 300;
    warp(b0, b1, cur_rv, v1, t, t >> 4, 0);
    return 1;
}

static void hand(const int *i, int turns1024, int hw, int y0, int y1) {
    int sn = isin(turns1024), cs = icos(turns1024);
    int px[4], py[4], k = 0;
    for (int e = 0; e < 4; e++) {
        int X = (e & 1) ? hw : -hw, Y = (e & 2) ? y1 : y0;
        int rx = (X * cs + Y * sn) >> 12, ry = (-X * sn + Y * cs) >> 12;
        px[k] = i[RI_CLOCK_X] + ((rx * (i[RI_CLOCK_AX] >> 4) + ry * (i[RI_CLOCK_BX] >> 4)) >> 16);
        py[k] = i[RI_CLOCK_Y] + ((rx * (i[RI_CLOCK_AY] >> 4) + ry * (i[RI_CLOCK_BY] >> 4)) >> 16);
        k++;
    }
    u16 col = RGB(0x5B3A1E);
    gfx_tri(px[0], py[0], px[1], py[1], px[2], py[2], col, 256);
    gfx_tri(px[1], py[1], px[3], py[3], px[2], py[2], col, 256);
}

static void overlays(int rv) {
    s8 eq[6];
    eq_of(eq);
    int fs = find_fix(rv);
    if (fs < 0) return;
    if (eq[4] == 1) {
        for (int k = 0; k < ROOM_BULBS; k++) {
            int ang = (int)(clk % 3142 * 1024 / 3142) + (room_bulb_phase[k] * 653 >> 10);
            int f = 179 + (77 * isin(ang) >> 12);
            u16 tint[3] = { (u16)f, (u16)f, (u16)f };
            gfx_img_tint(assets_group_img(ASLOT_RFIX0 + fs, RF_BULB + k), 0, 0, 256, tint);
        }
    }
    if (eq[4] == 0) {
        u32 t = game_now() % 86400u;
        int h = (int)(t % 43200u), mi = (int)(t % 3600u);
        const int *i = vi(rv);
        hand(i, h * 1024 / 43200, 72, -61, 635);
        hand(i, mi * 1024 / 3600, 49, -61, 963);
    }
}

static int tint_calc(u16 *t) {
    int m = minute_now();
    u16 a[3], b[3];
    for (int st = 0; st < 2; st++) {
        lit_t L;
        light_of(m, st, &L);
        u16 *o = st ? b : a;
        for (int c = 0; c < 3; c++) o[c] = (u16)(room_tint[L.a][c] + (((room_tint[L.b][c] - room_tint[L.a][c]) * L.w[c]) >> 5));
    }
    int plain = 1;
    for (int c = 0; c < 3; c++) {
        t[c] = (u16)(a[c] + (((b[c] - a[c]) * s_q8) >> 8));
        if (iabs(t[c] - 256) > 3) plain = 0;
    }
    return !plain;
}
int room_sprite_tint(u16 t[3]) { return tint_calc(t); }

static int bed_mode(void) { return G.has_pet && G.pet.asleep; }
static void xf_of(int baked, int bed, int *fx, int *fy, int *dx, int *dy, int *sq8) {
    const int *b = vi(baked), *c = vi(w_v0);
    int ax = bed ? b[RI_BED_X] : b[RI_FEET_X], ay = bed ? b[RI_BED_Y] : b[RI_FEET_Y];
    int cx = bed ? c[RI_BED_X] : c[RI_FEET_X], cy = bed ? c[RI_BED_Y] : c[RI_FEET_Y];
    int r12 = bed ? c[RI_BED_UNIT] * 4096 / b[RI_BED_UNIT] : c[RI_PX_UNIT] * 4096 / b[RI_PX_UNIT];
    int destx = w_px + (cx - c[RI_FEET_X]) * w_sig / 4096, desty = w_py + (cy - c[RI_FEET_Y]) * w_sig / 4096;
    *fx = ax; *fy = ay; *dx = destx - ax; *dy = desty - ay;
    *sq8 = (r12 * (w_sig >> 4)) >> 12;
}
void room_pet_xf(int *fx, int *fy, int *dx, int *dy, int *sq8) { xf_of(stage_rv(ROOM_HOME), bed_mode(), fx, fy, dx, dy, sq8); }
void room_pet_xf_at(int bed, int *fx, int *fy, int *dx, int *dy, int *sq8) { xf_of(stage_rv(ROOM_HOME), bed, fx, fy, dx, dy, sq8); }
int room_cam_bed(void) { return cur_rv / 3 == ROOM_BED || (to_rv >= 0 && to_rv / 3 == ROOM_BED); }

static int art_ok(int rv) {
    int a = room_art[rv];
    if (room_fix_group[a] < 0 || !assets_group_available(room_fix_group[a])) return 0;
    for (int k = 0; k < RKF_COUNT; k++) if (room_lit_group[a][k] >= 0 && !assets_group_available(room_lit_group[a][k])) return 0;
    return 1;
}
int room_view_available(int view) {
    if (view < 0 || view >= ROOM_VIEWS) return 0;
    if (!(room_view_flags[view] & RVF_EXT)) return 1;
    return art_ok(stage_rv(view));
}
static int move_t(void) {
    int el = imax(0, (int)(clk - vt_t0));
    if (!vt_out) return ease_inout(prog((int)clk, (int)vt_t0, (int)vt_dur));
    if (el >= (int)vt_dur) return 4096;
    int e = ease_k(el / 2, 9), e1 = ease_k((int)vt_dur / 2, 9);
    return imin(4096, e * 4096 / imax(1, e1));
}
static int view_go(int view, int ms, int out) {
    if (!room_view_available(view)) view = ROOM_HOME;
    base_view = view;
    int rv = stage_rv(view);
    if (rv == to_rv && ms > 0) return view;
    if (to_rv >= 0 && vt_r1on && !vt_hold && move_t() >= 2048) cur_rv = to_rv;
    ROOMTRACE("room: frame %u: camera to %s over %d ms (from %d)\n", lag_frame, room_view_name[view], ms, cur_rv);
    if (rv == cur_rv) { to_rv = -1; return view; }
    if (ms <= 0) { cur_rv = rv; to_rv = -1; return view; }
    to_rv = rv; vt_t0 = clk; vt_dur = (u32)ms; vt_st0 = s_q8 >= 128; vt_out = out; vt_r1on = 0;
    lag_view_f = lag_frame; lag_view_pend = 1;
    return view;
}
int room_view(int view, int ms) { return view_go(view, ms, 0); }
int room_view_out(int view, int ms) { return view_go(view, ms, 1); }
const char *room_view_label(int view) { return view >= 0 && view < ROOM_VIEWS ? room_view_name[view] : "?"; }

int room_floor_fp(int view, int *x_q8, int *z_q8) {
    if (view < 0 || view >= ROOM_VIEWS) return 0;
    const int *v = vi(stage_rv(view));
    *x_q8 = v[RI_FP_X]; *z_q8 = v[RI_FP_Z];
    return 1;
}
static int floor_pt_rv(int rv, int x_q8, int z_q8, int *sx_q4, int *sy_q4, int *k_q12) {
    const int *v = vi(rv);
    s64 x = x_q8, z = z_q8;
    s64 w = ((s64)v[RI_G_G] * x + (s64)v[RI_G_H] * z) + ((s64)1 << 24);
    s64 w0 = ((s64)v[RI_G_G] * v[RI_FP_X] + (s64)v[RI_G_H] * v[RI_FP_Z]) + ((s64)1 << 24);
    if (w <= 0) return 0;
    s64 nx = (s64)v[RI_G_A] * x + (s64)v[RI_G_B] * z + ((s64)v[RI_G_C] << 8);
    s64 ny = (s64)v[RI_G_D] * x + (s64)v[RI_G_E] * z + ((s64)v[RI_G_F] << 8);
    int wq = (int)(w >> 8);
    *sx_q4 = (int)(nx >> 8) * 16 / wq; *sy_q4 = (int)(ny >> 8) * 16 / wq;
    *k_q12 = (int)(w0 >> 8) * 4096 / wq;
    return 1;
}
int room_floor_pt(int view, int x_q8, int z_q8, int *sx_q4, int *sy_q4, int *k_q12) {
    if (view < 0 || view >= ROOM_VIEWS) return 0;
    return floor_pt_rv(stage_rv(view), x_q8, z_q8, sx_q4, sy_q4, k_q12);
}

int room_pet_xf_floor(int view, int x_q8, int z_q8, int *fx, int *fy, int *dx, int *dy, int *sq8) {
    int sx, sy, k;
    if (view < 0 || view >= ROOM_VIEWS || !room_floor_pt(view, x_q8, z_q8, &sx, &sy, &k)) return 0;
    const int *b = vi(stage_rv(ROOM_HOME)), *c = vi(stage_rv(view));
    *fx = b[RI_FEET_X]; *fy = b[RI_FEET_Y];
    *dx = ((sx + 8) >> 4) - *fx; *dy = ((sy + 8) >> 4) - *fy;
    *sq8 = c[RI_PX_UNIT] * k / b[RI_PX_UNIT] >> 4;
    return 1;
}

int room_pet_xf_floor_now(int x_q8, int z_q8, int *fx, int *fy, int *dx, int *dy, int *sq8) {
    const int *b = vi(stage_rv(ROOM_HOME));
    int sx0, sy0, k0;
    if (w_v0 < 0 || !floor_pt_rv(w_v0, x_q8, z_q8, &sx0, &sy0, &k0)) return 0;
    const int *i0 = vi(w_v0);
    int px16 = w_px * 16, py16 = w_py * 16;
    int ax = px16 + (int)((s64)(sx0 - i0[RI_FEET_X] * 16) * w_sig >> 12), ay = py16 + (int)((s64)(sy0 - i0[RI_FEET_Y] * 16) * w_sig >> 12);
    int sq = (int)((s64)(i0[RI_PX_UNIT] * k0 / b[RI_PX_UNIT]) * w_sig >> 12);
    if (w_v1 >= 0) {
        int sx1, sy1, k1;
        const int *i1 = vi(w_v1);
        if (floor_pt_rv(w_v1, x_q8, z_q8, &sx1, &sy1, &k1)) {
            int sg1 = w1_sig;
            int bx = w1_px * 16 + (int)((s64)(sx1 - i1[RI_FEET_X] * 16) * sg1 >> 12), by = w1_py * 16 + (int)((s64)(sy1 - i1[RI_FEET_Y] * 16) * sg1 >> 12);
            int sq1 = (int)((s64)(i1[RI_PX_UNIT] * k1 / b[RI_PX_UNIT]) * sg1 >> 12);
            ax += (bx - ax) * w_w1 >> 8; ay += (by - ay) * w_w1 >> 8; sq += (sq1 - sq) * w_w1 >> 8;
        }
    }
    *fx = b[RI_FEET_X]; *fy = b[RI_FEET_Y];
    *dx = ((ax + 8) >> 4) - *fx; *dy = ((ay + 8) >> 4) - *fy;
    *sq8 = sq >> 4;
    return 1;
}
int room_view_from(void) { return cur_rv < 0 ? ROOM_HOME : cur_rv / 3; }

static int pc_g;
static int view_pcam(int view) {
    switch (view) {
    case ROOM_BED: return PCAM_BED;
    case ROOM_WCLOTHES: case ROOM_WACC: case ROOM_SCLOTHES: case ROOM_SACC: return PCAM_STOP;
    case ROOM_NAME: return PCAM_NAME;
    case ROOM_CLOSE: return PCAM_CLOSE;
    case ROOM_INTRO: return PCAM_INTRO;
    default: return -1;
    }
}
static int pcam_group_of(int view, int species, int coat, int stage) {
    int c = view_pcam(view);
    if (c < 0 || species < 0 || species >= PET_SPECIES || stage < 0 || stage >= PET_STAGES) return 0;
    if (coat < 0 || coat >= pet_coat_count[species]) coat = 0;
    int g = pcam_group[c][species][coat][stage];
    return g && assets_group_available(g) ? g : 0;
}
static int pcam_want(void) { return pc_g > 0 && assets_slot_group(ASLOT_PCAM) != pc_g ? pc_g : 0; }
void room_prefetch_pet(int view, int species, int coat, int stage) {
    int g = pcam_group_of(view, species, coat, stage);
    if (g) pc_g = g;
}
int room_view_pet(int view, int species, int coat, int stage, int pose, room_pet_art_t *o) {
    int c = view_pcam(view), g = pcam_group_of(view, species, coat, stage);
    if (!g) return 0;
    if (pc_g != g || lag_pet_g != g) { lag_pet_g = g; lag_pet_f = lag_frame; lag_pet_pend = 1; LAGTRACE("lag: pet sprites of %s asked for (frame %u, slot holds group %d)\n", room_view_name[view], lag_frame, assets_slot_group(ASLOT_PCAM)); }
    pc_g = g;
    if (assets_slot_group(ASLOT_PCAM) != g) return 0;
    if (cur_rv < 0 || to_rv >= 0 || cur_rv != rv_of(view, stage)) return 0;
    if (pose < 0 || pose >= VP_MAX || pcam_pose[c][pose] == 255) return 0;
    int idx = pcam_pose[c][pose];
    const img_t *im = assets_group_img(ASLOT_PCAM, idx);
    if (!im) return 0;
    if (lag_pet_pend) { lag_pet_pend = 0; LAGTRACE("lag: pet sprites of %s ready after %u frames\n", room_view_name[view], lag_frame - lag_pet_f); }
    const int *v = vi(cur_rv);
    int fx = c == PCAM_BED ? v[RI_BED_X] : v[RI_FEET_X], fy = c == PCAM_BED ? v[RI_BED_Y] : v[RI_FEET_Y];
    o->im = im;
    o->dx = fx - ((pcam_feet[c][stage][0] + 8) >> 4);
    o->dy = fy - ((pcam_feet[c][stage][1] + 8) >> 4);
    o->foot_x = fx; o->foot_y = fy;
    o->head_x = pcam_head[c][species * PET_STAGES + stage][idx][0] + o->dx;
    o->head_y = pcam_head[c][species * PET_STAGES + stage][idx][1] + o->dy;
    o->wear_pose = WEAR_VIEW + wear_cam_off[c] + idx;
    return 1;
}

const img_t *room_basket_img(int part) {
    if (cur_rv < 0 || cur_rv / 3 != ROOM_INTRO || part < 0 || part > 2) return NULL;
    lit_t L;
    light_of(minute_now(), 0, &L);
    int kf = L.a != L.b && L.w[0] >= 16 ? L.b : L.a;
    int ls = find_lit(cur_rv, kf);
    return ls < 0 ? NULL : assets_group_img(ASLOT_RLIT0 + ls, RL_BASKET_BACK + part);
}

void room_mess_xf(int *fx, int *fy, int *dx, int *dy, int *sq8) { xf_of(room_art[w_v0], 0, fx, fy, dx, dy, sq8); }
const img_t *room_mess(int i) {
    int fs = find_fix(w_v0);
    return fs < 0 ? NULL : assets_group_img(ASLOT_RFIX0 + fs, RF_MESS + i);
}

const u16 *room_flat(void) {
    buf_t *b = get_buf(cur_rv, s_q8 >= 128, minute_now(), NULL);
    return b ? b->px : NULL;
}

void room_draw(void) {
    int m = minute_now();
    int v0 = cur_rv, v1 = -1, t = 0;
    w_v0 = v0; w_px = vi(v0)[RI_FEET_X]; w_py = vi(v0)[RI_FEET_Y]; w_sig = 4096; w_v1 = -1;
    int w1 = -1;
    if (to_rv >= 0 && !vt_hold && (vt_out || find_fix(to_rv) >= 0)) {
        v1 = to_rv; t = move_t();
        if (vt_out) {
            w1 = vt_r1on ? iclamp((t - 1024) * 256 / 2048, 0, 256) : 0;
            if (vt_r1on) w1 = imin(w1, (int)(clk - vt_r1) * 256 / VT_FADE_MS);
        }
    }
    else if (to_rv < 0 && pan_q12 > 0 && base_view == ROOM_HOME) { v1 = stage_rv(ROOM_SIDE); t = pan_q12; }
    int st = s_q8 >= 128;
    buf_t *b = NULL;
    if (v1 >= 0) {
        int s0 = to_rv >= 0 ? vt_st0 : st, s1 = to_rv >= 0 ? (G.has_pet && G.pet.asleep) : st;
        buf_t *b0 = get_buf(v0, s0, m, NULL), *b1 = b0 && (to_rv < 0 || vt_r1on) ? get_buf(v1, s1, m, b0) : NULL;
        if (b0 && (b1 || w1 >= 0)) { warp(b0, b1, v0, v1, t, w1 >= 0 ? w1 : t >> 4, to_rv >= 0 && vt_out); last_buf = -2; return; }
    } else if (to_rv >= 0) {
        b = get_buf(v0, vt_st0, m, NULL);
    } else if (lq() > 0 && lq() < 256) {
        buf_t *ba = get_buf(v0, 0, m, NULL), *bb = ba ? get_buf(v0, 1, m, ba) : NULL;
        if (ba && bb) { fade(ba->px, bb->px, lq()); overlays(v0); return; }
    } else b = get_buf(v0, st, m, NULL);
    if (b) { blit(b->px); last_buf = (int)(b - bufs); overlays(v0); }
    else if (last_buf >= 0) blit(bufs[last_buf].px);
    else if (!gfx_hidden()) gfx_keep();
}
