#define GFX_IMPL
#include "gfx.h"
#include "plat.h"
#include "assets_gen.h"
#include "dbgcmd.h"

static u16 *fb, *front;
static int galpha = 256;
static int cx0, cy0, cx1 = SW, cy1 = SH;
static int ox, oy;
static u32 rcp24[1024];

static inline u16 blend(u16 d, u16 s, int a) {
    u32 a5 = (u32)(a + 4) >> 3;
    u32 dd = (d | ((u32)d << 16)) & 0x07E0F81Fu;
    u32 ss = (s | ((u32)s << 16)) & 0x07E0F81Fu;
    u32 r = ((dd * (32 - a5) + ss * a5) >> 5) & 0x07E0F81Fu;
    return (u16)(r | (r >> 16));
}
u16 mix565(u16 a, u16 b, int t) { return blend(a, b, iclamp(t, 0, 256)); }

static inline void put(int x, int y, u16 c, int a) {
    u16 *p = &fb[y * SW + x];
    *p = a >= 256 ? c : blend(*p, c, a);
}

typedef u32 __attribute__((may_alias)) u32a;
static inline void fill16(u16 *p, int n, u16 c) {
    if (n <= 0) return;
    if ((unsigned long)p & 2) { *p++ = c; n--; }
    u32 cc = c | ((u32)c << 16);
    u32a *w = (u32a *)p;
    for (; n >= 2; n -= 2) *w++ = cc;
    if (n) *(u16 *)w = c;
}
static inline u32 bl1(u32 d, u32 ia, u32 ss) {
    u32 dd = (d | (d << 16)) & 0x07E0F81Fu;
    u32 r = ((dd * ia + ss) >> 5) & 0x07E0F81Fu;
    return r | (r >> 16);
}
static u32 bt_r[2][32], bt_g[2][64], bt_b[2][32];
static u16 bt_c, bt1_c;
static int bt_a = -1, bt1_a = -1;
static u16 bt_t1[2048];
static u8 bt_t2[32];
static void blend_prep(u16 c, int a, int big) {
    if (a <= 0 || a >= 256) return;
    if (bt_a != a || bt_c != c) {
        u32 a5 = (u32)(a + 4) >> 3, ia = 32 - a5, sr = c >> 11, sg = (c >> 5) & 63, sb = c & 31;
        for (u32 v = 0; v < 32; v++) {
            u32 r = (v * ia + sr * a5) >> 5, b = (v * ia + sb * a5) >> 5;
            bt_r[0][v] = r << 11; bt_r[1][v] = r << 27; bt_b[0][v] = b; bt_b[1][v] = b << 16; bt_t2[v] = (u8)b;
        }
        for (u32 v = 0; v < 64; v++) { u32 g = (v * ia + sg * a5) >> 5; bt_g[0][v] = g << 5; bt_g[1][v] = g << 21; }
        bt_c = c; bt_a = a; bt1_a = -1;
    }
    if (big && bt1_a != a) {
        for (int i = 0; i < 2048; i++) bt_t1[i] = (u16)(bt_r[0][i >> 6] | bt_g[0][i & 63]);
        bt1_a = a; bt1_c = c;
    }
}
#define BT2(x) (bt_r[0][((x) >> 11) & 31] | bt_g[0][((x) >> 5) & 63] | bt_b[0][(x) & 31] | \
                bt_r[1][(x) >> 27] | bt_g[1][((x) >> 21) & 63] | bt_b[1][((x) >> 16) & 31])
#define BT3(x) ((u32)bt_t1[((x) >> 5) & 2047] | (u32)bt_t2[(x) & 31] | (((u32)bt_t1[(x) >> 21] | (u32)bt_t2[((x) >> 16) & 31]) << 16))
static inline void blend_run(u16 *p, int n, u16 c, int a) {
    u32 a5 = (u32)(a + 4) >> 3, ia = 32 - a5;
    u32 ss = ((c | ((u32)c << 16)) & 0x07E0F81Fu) * a5;
    if (n < 8 || bt_a != a || bt_c != c) { for (; n > 0; n--, p++) *p = (u16)bl1(*p, ia, ss); return; }
    if ((unsigned long)p & 2) { *p = (u16)bl1(*p, ia, ss); p++; n--; }
    u32a *w = (u32a *)p;
    if (bt1_a == a && bt1_c == c) {
        for (; n >= 4; n -= 4, w += 2) { u32 x = w[0], y = w[1]; w[0] = BT3(x); w[1] = BT3(y); }
        if (n >= 2) { u32 x = *w; *w++ = BT3(x); n -= 2; }
    } else {
        for (; n >= 4; n -= 4, w += 2) { u32 x = w[0], y = w[1]; w[0] = BT2(x); w[1] = BT2(y); }
        if (n >= 2) { u32 x = *w; *w++ = BT2(x); n -= 2; }
    }
    if (n) { u16 *q = (u16 *)w; *q = (u16)bl1(*q, ia, ss); }
}
static inline void run_a(u16 *p, int n, u16 c, int a) {
    if (a >= 256) fill16(p, n, c);
    else if (a > 0) blend_run(p, n, c, a);
}

static void span(int x0, int x1, int y, u16 c, int a) {
    if (y < cy0 || y >= cy1) return;
    if (x0 < cx0) x0 = cx0;
    if (x1 > cx1) x1 = cx1;
    if (x1 > x0) run_a(&fb[y * SW + x0], x1 - x0, c, a);
}

static inline s64 fdiv(s64 a, u32 b) {
    if (b == 0) return 0;
    int sh = 22 - __builtin_clz(b);
    if (sh < 0) sh = 0;
    u32 i = b >> sh;
    return (a * (s64)rcp24[i]) >> (24 + sh);
}

static u32 hyp(s64 x, s64 y) {
    if (x < 0) x = -x;
    if (y < 0) y = -y;
    s64 m = x > y ? x : y;
    int sh = 0;
    while ((m >> sh) > 46000) sh++;
    u32 xx = (u32)(x >> sh), yy = (u32)(y >> sh);
    return isqrt(xx * xx + yy * yy) << sh;
}

void gfx_init(u16 *back, u16 *fr) {
    fb = back; front = fr;
    memset(fb, 0, SW * SH * 2);
    memset(front, 0xFF, SW * SH * 2);
    rcp24[0] = 1u << 24;
    for (int i = 1; i < 1024; i++) rcp24[i] = (1u << 24) / (u32)i;
    gfx_xf_reset();
}
const u16 *gfx_front(void) { return front; }
u16 *gfx_fb(void) { return fb; }
void gfx_alpha(int a) { galpha = iclamp(a, 0, 256); }
int gfx_get_alpha(void) { return galpha; }
static int hidden;
void gfx_clip(int x, int y, int w, int h) {
    if (hidden) { cx0 = cy0 = cx1 = cy1 = 0; return; }
    cx0 = imax(0, x); cy0 = imax(0, y); cx1 = imin(SW, x + w); cy1 = imin(SH, y + h);
}
void gfx_noclip(void) {
    if (hidden) { cx0 = cy0 = cx1 = cy1 = 0; return; }
    cx0 = 0; cy0 = 0; cx1 = SW; cy1 = SH;
}
void gfx_hide(int on) { hidden = on; gfx_noclip(); }
int gfx_hidden(void) { return hidden; }
void gfx_offset(int dx, int dy) { ox = dx; oy = dy; }

static void fill_raw(int x, int y, int w, int h, u16 c, int a) {
    a = a * galpha >> 8;
    if (a <= 0) return;
    x += ox; y += oy;
    int aw = imin(x + w, cx1) - imax(x, cx0), ah = imin(y + h, cy1) - imax(y, cy0);
    if (aw > 0 && ah > 0 && aw * ah >= 1024) blend_prep(c, a, aw * ah >= 4096);
    for (int j = imax(y, cy0); j < imin(y + h, cy1); j++) span(x, x + w, j, c, a);
}

typedef struct {
    int left, right, top, bot, r, px0, px1, py0, py1;
    u32 U[16];
} rr_t;
typedef struct {
    int lA0, lA1, lS0, lS1, rS0, rS1, rA0, rA1;
    int qy, mc, h0, h1;
    int A, B;
} rr_row_t;

static int rr_setup(rr_t *g, int x, int y, int w, int h, int r) {
    if (w <= 0 || h <= 0) return 0;
    x += ox * 16; y += oy * 16;
    r = imax(0, imin(r, imin(w, h) / 2));
    g->r = r;
    g->left = x + r; g->right = x + w - r; g->top = y + r; g->bot = y + h - r;
    g->px0 = imax(cx0, x >> 4); g->px1 = imin(cx1, (x + w + 15) >> 4);
    g->py0 = imax(cy0, y >> 4); g->py1 = imin(cy1, (y + h + 15) >> 4);
    for (int k = 0; k < 16; k++) { int t = imax(0, r - 7 + k); g->U[k] = (u32)(t * t); }
    return 1;
}

static int rr_row(const rr_t *g, int py, rr_row_t *z) {
    if (py < g->py0 || py >= g->py1) return 0;
    int r = g->r, cy = py * 16 + 8;
    int qy = imax(g->top - cy, cy - g->bot);
    int qE, qF;
    if (qy > 0) {
        if (qy >= r + 8) return 0;
        qE = (int)isqrt((u32)((r + 8) * (r + 8) - qy * qy - 1)) + 1;
        qF = 0;
        if (r >= 8) { int M = (r - 7) * (r - 7) - 1 - qy * qy; if (M >= 0) qF = (int)isqrt((u32)M); }
    } else { qE = r + 8; qF = imax(r - 8, qy); }
    z->qy = qy;
    z->mc = iclamp(8 + r - qy, 0, 16);
    int A = g->left - 8, B = g->right - 8, pm = ((g->left + g->right - 16) >> 5) + 1;
    z->A = A; z->B = B;
    int lh1 = imin(pm, g->px1), rh0 = imax(pm, g->px0);
    int pe = ((A - qE) >> 4) + 1, pf = (A - qF + 15) >> 4;
    int ef = ((B + qF) >> 4) + 1, ee = ((B + qE - 1) >> 4) + 1;
    z->lA0 = imax(pe, g->px0); z->lA1 = imin(pf, lh1);
    z->lS0 = imax(pf, g->px0); z->lS1 = lh1;
    z->rS0 = rh0; z->rS1 = imin(ef, g->px1);
    z->rA0 = imax(ef, rh0); z->rA1 = imin(ee, g->px1);
    z->h0 = z->h1 = 1 << 30;
    if (z->mc == 16) {
        int l = z->lS0 < z->lS1, rt = z->rS0 < z->rS1;
        if (l && rt) { z->h0 = z->lS0; z->h1 = z->rS1; }
        else if (l) { z->h0 = z->lS0; z->h1 = z->lS1; }
        else if (rt) { z->h0 = z->rS0; z->h1 = z->rS1; }
    }
    return 1;
}

static void rr_row_draw(const rr_t *g, const rr_row_t *z, u16 c, int a, int h0, int h1, u16 *row);
static void rr_draw(const rr_t *g, u16 c, int a, const rr_t *hole) {
    int area = (g->px1 - g->px0) * (g->py1 - g->py0);
    if (area >= 1024) blend_prep(c, a, area >= 4096);
    for (int py = g->py0; py < g->py1; py++) {
        rr_row_t z;
        if (!rr_row(g, py, &z)) continue;
        int h0 = 1 << 30, h1 = 1 << 30;
        if (hole) { rr_row_t zh; if (rr_row(hole, py, &zh)) { h0 = zh.h0; h1 = zh.h1; } }
        rr_row_draw(g, &z, c, a, h0, h1, &fb[py * SW]);
    }
}

#define CT_MAX 3
static u32 ct_r[2][32], ct_g[2][64], ct_b[2][32];
static u16 ct_t1[2048];
static u8 ct_t2[32];
static u16 ct_key_c[CT_MAX];
static int ct_key_a[CT_MAX], ct_key_n = -1, ct_big;
static int ct_map(int v, int sh, int bits, const u16 *c, const int *a, int n) {
    for (int i = 0; i < n; i++) {
        if (a[i] <= 0) continue;
        int s = (c[i] >> sh) & ((1 << bits) - 1);
        if (a[i] >= 256) { v = s; continue; }
        int a5 = (a[i] + 4) >> 3;
        v = (v * (32 - a5) + s * a5) >> 5;
    }
    return v;
}
static void ct_prep(const u16 *c, const int *a, int n, int big) {
    int same = ct_key_n == n;
    for (int i = 0; same && i < n; i++) same = ct_key_c[i] == c[i] && ct_key_a[i] == a[i];
    if (!same) {
        for (u32 v = 0; v < 32; v++) {
            u32 r = (u32)ct_map((int)v, 11, 5, c, a, n), b = (u32)ct_map((int)v, 0, 5, c, a, n);
            ct_r[0][v] = r << 11; ct_r[1][v] = r << 27; ct_b[0][v] = b; ct_b[1][v] = b << 16; ct_t2[v] = (u8)b;
        }
        for (u32 v = 0; v < 64; v++) { u32 g = (u32)ct_map((int)v, 5, 6, c, a, n); ct_g[0][v] = g << 5; ct_g[1][v] = g << 21; }
        for (int i = 0; i < n; i++) { ct_key_c[i] = c[i]; ct_key_a[i] = a[i]; }
        ct_key_n = n; ct_big = 0;
    }
    if (big && !ct_big) { for (int i = 0; i < 2048; i++) ct_t1[i] = (u16)(ct_r[0][i >> 6] | ct_g[0][i & 63]); ct_big = 1; }
}
#define CT1(x) (ct_r[0][((x) >> 11) & 31] | ct_g[0][((x) >> 5) & 63] | ct_b[0][(x) & 31])
#define CT2(x) (ct_r[0][((x) >> 11) & 31] | ct_g[0][((x) >> 5) & 63] | ct_b[0][(x) & 31] | \
                ct_r[1][(x) >> 27] | ct_g[1][((x) >> 21) & 63] | ct_b[1][((x) >> 16) & 31])
#define CT3(x) ((u32)ct_t1[((x) >> 5) & 2047] | (u32)ct_t2[(x) & 31] | (((u32)ct_t1[(x) >> 21] | (u32)ct_t2[((x) >> 16) & 31]) << 16))
static void ct_run(u16 *p, int n) {
    if (n <= 0) return;
    if ((unsigned long)p & 2) { u32 x = *p; *p++ = (u16)CT1(x); n--; }
    u32a *w = (u32a *)p;
    if (ct_big) for (; n >= 2; n -= 2, w++) { u32 x = *w; *w = CT3(x); }
    else for (; n >= 2; n -= 2, w++) { u32 x = *w; *w = CT2(x); }
    if (n) { u16 *q = (u16 *)w; u32 x = *q; *q = (u16)CT1(x); }
}
static void rr_draw_stack(const rr_t *g, const u16 *c, const int *a, int n) {
    int y0 = 1 << 30, y1 = -(1 << 30), wmax = 0;
    for (int i = 0; i < n; i++) {
        if (a[i] <= 0) continue;
        y0 = imin(y0, g[i].py0); y1 = imax(y1, g[i].py1);
        wmax = imax(wmax, (g[i].px1 - g[i].px0) * (g[i].py1 - g[i].py0));
    }
    if (y0 >= y1) return;
    ct_prep(c, a, n, wmax >= 8192);
    for (int py = y0; py < y1; py++) {
        rr_row_t z[CT_MAX];
        int has[CT_MAX], I0 = -(1 << 30), I1 = 1 << 30, all = 1;
        for (int i = 0; i < n; i++) {
            has[i] = a[i] > 0 && rr_row(&g[i], py, &z[i]);
            if (a[i] > 0 && (!has[i] || z[i].mc != 16 || z[i].h0 >= z[i].h1)) all = 0;
            if (has[i] && z[i].mc == 16 && z[i].h0 < z[i].h1) { I0 = imax(I0, z[i].h0); I1 = imin(I1, z[i].h1); }
        }
        u16 *row = &fb[py * SW];
        if (!all || I1 - I0 < 8) { I0 = I1 = 1 << 30; all = 0; }
        for (int i = 0; i < n; i++) if (has[i]) rr_row_draw(&g[i], &z[i], c[i], a[i], I0, I1, row);
        if (all) ct_run(row + I0, I1 - I0);
    }
}

static void rr_row_draw(const rr_t *g, const rr_row_t *zp, u16 c, int a, int h0, int h1, u16 *row) {
    int r = g->r;
    const rr_row_t z = *zp;
    {
        int qy = z.qy, A = z.A, B = z.B, am = a * z.mc >> 4;
        for (int side = 0; side < 2; side++) {
            int s0 = side ? z.rS0 : z.lS0, s1 = side ? z.rS1 : z.lS1;
            int a0 = side ? z.rA0 : z.lA0, a1 = side ? z.rA1 : z.lA1;
            if (s0 < s1 && am > 0) {
                if (s0 < h0) run_a(row + s0, imin(s1, h0) - s0, c, am);
                if (s1 > h1) { int t = imax(s0, h1); run_a(row + t, s1 - t, c, am); }
            }
            for (int px = a0; px < a1; px++) {
                if (px >= h0 && px < h1) continue;
                int qx = side ? 16 * px - B : A - 16 * px, cov;
                if (qy > 0) {
                    u32 v = (u32)(qx * qx + qy * qy), n = 0;
                    if (v >= g->U[7]) n = 8;
                    if (v >= g->U[n + 3]) n += 4;
                    if (v >= g->U[n + 1]) n += 2;
                    if (v >= g->U[n]) n += 1;
                    cov = 16 - (int)n;
                } else cov = iclamp(8 + r - qx, 0, 16);
                int ab = a * cov >> 4;
                if (ab) row[px] = ab >= 256 ? c : blend(row[px], c, ab);
            }
        }
    }
}

static void rrect_raw(int x, int y, int w, int h, int r, u16 c, int a) {
    a = a * galpha >> 8;
    rr_t g;
    if (a <= 0 || !rr_setup(&g, x, y, w, h, r)) return;
    rr_draw(&g, c, a, NULL);
}

#define RING_TAB 640
static u32 ring_sq[RING_TAB];

static void ring_raw(int cx, int cy, int r, int width, u16 c, int a) {
    a = a * galpha >> 8;
    if (a <= 0) return;
    cx += ox * 16; cy += oy * 16;
    int ro = r + width / 2, ri = r - width / 2;
    int px0 = imax(cx0, (cx - ro) >> 4), px1 = imin(cx1, ((cx + ro) >> 4) + 1);
    int py0 = imax(cy0, (cy - ro) >> 4), py1 = imin(cy1, ((cy + ro) >> 4) + 1);
    int dhi = ro + 7, dlo = imax(0, ri - 7);
    if (dhi < dlo || px0 >= px1) return;
    int n = dhi - dlo, tab = n <= RING_TAB;
    if (tab) for (int k = 0; k < n; k++) ring_sq[k] = (u32)((dlo + 1 + k) * (dlo + 1 + k));
    int fa = imax(0, ri + 8), fb_ = ro - 8, hasf = fa <= fb_;
    int pm = ((cx - 8) >> 4) + 1;
    for (int py = py0; py < py1; py++) {
        int dy = py * 16 + 8 - cy, dy2 = dy * dy;
        int K = (dhi + 1) * (dhi + 1) - 1 - dy2;
        if (K < 0) continue;
        int Xo = (int)isqrt((u32)K), Xi = -1, Xfo = -1, Xfi = -1;
        if (dlo > 0) { int K2 = dlo * dlo - 1 - dy2; if (K2 >= 0) Xi = (int)isqrt((u32)K2); }
        if (hasf) {
            int K3 = (fb_ + 1) * (fb_ + 1) - 1 - dy2;
            if (K3 >= 0) Xfo = (int)isqrt((u32)K3);
            if (fa > 0) { int K4 = fa * fa - 1 - dy2; if (K4 >= 0) Xfi = (int)isqrt((u32)K4); }
        }
        u16 *row = &fb[py * SW];
        int za[3] = { Xi, Xfi, Xfo }, zb[3] = { hasf ? Xfi : Xo, hasf ? Xfo : -2, hasf ? Xo : -2 };
        for (int z = 0; z < 3; z++) {
            int Xa = za[z], Xb = zb[z];
            if (Xb == -2 || Xb <= Xa) continue;
            int s = z == 1;
            int l0 = imax((cx + 7 - Xb) >> 4, px0), l1 = imin(imin((cx + 7 - Xa) >> 4, pm), px1);
            int r0 = imax(imax(((cx - 8 + Xa) >> 4) + 1, pm), px0), r1 = imin(((cx - 8 + Xb) >> 4) + 1, px1);
            if (s) {
                if (l0 < l1) run_a(row + l0, l1 - l0, c, a);
                if (r0 < r1) run_a(row + r0, r1 - r0, c, a);
                continue;
            }
            for (int half = 0; half < 2; half++) {
                int p0 = half ? r0 : l0, p1 = half ? r1 : l1;
                for (int px = p0; px < p1; px++) {
                    int dx = px * 16 + 8 - cx;
                    u32 v = (u32)(dx * dx + dy2);
                    int d;
                    if (tab) {
                        int lo = 0, hi = n;
                        while (lo < hi) { int mid = (lo + hi) >> 1; if (v >= ring_sq[mid]) lo = mid + 1; else hi = mid; }
                        d = dlo + lo;
                    } else d = (int)isqrt(v);
                    int cov = iclamp(8 + ro - d, 0, 16) - iclamp(8 + ri - d, 0, 16);
                    if (cov > 0) { int ab = a * cov >> 4; row[px] = ab >= 256 ? c : blend(row[px], c, ab); }
                }
            }
        }
    }
}

static inline int first_ge(s64 E0, s64 T, int S, u32 rS, int n) {
    s64 diff = T - E0;
    if (diff <= 0) return 0;
    if (diff > ((s64)1 << 36)) return n;
    s64 q = (diff * rS) >> 30;
    int k = q > n ? n : (int)q;
    while (k > 0 && E0 + (s64)S * (k - 1) >= T) k--;
    while (k < n && E0 + (s64)S * k < T) k++;
    return k;
}
static inline void edge_range(s64 E0, s64 T, int Sp, u32 rS, int n, int *k0, int *k1) {
    if (Sp > 0) { *k0 = first_ge(E0, T, Sp, rS, n); *k1 = n; }
    else if (Sp < 0) { *k0 = 0; *k1 = first_ge(-E0, 1 - T, -Sp, rS, n); }
    else { if (E0 >= T) { *k0 = 0; *k1 = n; } else { *k0 = n; *k1 = n; } }
}

static void tri_raw(int x0, int y0, int x1, int y1, int x2, int y2, u16 c, int a) {
    a = a * galpha >> 8;
    if (a <= 0) return;
    x0 += ox * 16; x1 += ox * 16; x2 += ox * 16; y0 += oy * 16; y1 += oy * 16; y2 += oy * 16;
    int area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
    if (!area) return;
    if (area < 0) { int t = x1; x1 = x2; x2 = t; t = y1; y1 = y2; y2 = t; }
    int ex[3] = { x0, x1, x2 }, ey[3] = { y0, y1, y2 };
    int inv[3], edx[3], edy[3], Sp[3];
    s64 T8[3], Tn[3];
    u32 rS[3];
    for (int i = 0; i < 3; i++) {
        int dx = ex[(i + 1) % 3] - ex[i], dy = ey[(i + 1) % 3] - ey[i];
        inv[i] = (int)((1 << 20) / imax(1, (int)isqrt((u32)(dx * dx + dy * dy))));
        edx[i] = dx; edy[i] = dy; Sp[i] = -dy * 16;
        T8[i] = ((s64)8 << 20) / inv[i] + (((s64)8 << 20) % inv[i] != 0);
        Tn[i] = -(((s64)7 << 20) / inv[i]);
        rS[i] = Sp[i] ? (u32)(((u32)1 << 30) / (u32)iabs(Sp[i])) : 0;
    }
    int bx0 = imax(cx0, imin(x0, imin(x1, x2)) >> 4), bx1 = imin(cx1, (imax(x0, imax(x1, x2)) >> 4) + 1);
    int by0 = imax(cy0, imin(y0, imin(y1, y2)) >> 4), by1 = imin(cy1, (imax(y0, imax(y1, y2)) >> 4) + 1);
    int n = bx1 - bx0;
    if (n <= 0) return;
    for (int py = by0; py < by1; py++) {
        int Y = py * 16 + 8, X0 = bx0 * 16 + 8;
        s64 E0[3];
        int F0 = 0, F1 = n, N0 = 0, N1 = n;
        for (int i = 0; i < 3; i++) {
            E0[i] = (s64)edx[i] * (Y - ey[i]) - (s64)edy[i] * (X0 - ex[i]);
            int k0, k1;
            edge_range(E0[i], T8[i], Sp[i], rS[i], n, &k0, &k1);
            F0 = imax(F0, k0); F1 = imin(F1, k1);
            edge_range(E0[i], Tn[i], Sp[i], rS[i], n, &k0, &k1);
            N0 = imax(N0, k0); N1 = imin(N1, k1);
        }
        if (N0 >= N1) continue;
        if (F0 >= F1) { F0 = F1 = N1; }
        u16 *row = &fb[py * SW];
        for (int pass = 0; pass < 2; pass++) {
            int k0 = pass ? F1 : N0, k1 = pass ? N1 : F0;
            for (int k = k0; k < k1; k++) {
                int dmin = 1 << 30;
                for (int i = 0; i < 3; i++) {
                    s64 e = E0[i] + (s64)Sp[i] * k;
                    int d = (int)((e * inv[i]) >> 20);
                    if (d < dmin) dmin = d;
                }
                int cov = iclamp(8 + dmin, 0, 16);
                if (cov) { int ab = a * cov >> 4; row[bx0 + k] = ab >= 256 ? c : blend(row[bx0 + k], c, ab); }
            }
        }
        if (F0 < F1) run_a(row + bx0 + F0, F1 - F0, c, a);
    }
}

static inline u16 tint565(u16 c, const u16 *t) {
    u32 r = ((c >> 11) * t[0]) >> 8, g = (((c >> 5) & 63) * t[1]) >> 8, b = ((c & 31) * t[2]) >> 8;
    if (r > 31) r = 31;
    if (g > 63) g = 63;
    if (b > 31) b = 31;
    return (u16)((r << 11) | (g << 5) | b);
}

typedef struct { u16 r[32], g[64], b[32]; } tint_tab_t;
static void tint_tab(tint_tab_t *tt, const u16 *t) {
    for (u32 v = 0; v < 32; v++) { u32 r = (v * t[0]) >> 8, b = (v * t[2]) >> 8; tt->r[v] = (u16)((r > 31 ? 31 : r) << 11); tt->b[v] = (u16)(b > 31 ? 31 : b); }
    for (u32 v = 0; v < 64; v++) { u32 g = (v * t[1]) >> 8; tt->g[v] = (u16)((g > 63 ? 63 : g) << 5); }
}
static inline __attribute__((always_inline)) void spr_row(u16 *d, int n, const u16 *sp, const u8 *sa, const short *ut, int a,
                                                           const int mode, const int csrc, const tint_tab_t *tt, u16 sc) {
    for (int i = 0; i < n; i++) {
        int u = ut ? ut[i] : i;
        int k = sa[u];
        if (!k) continue;
        u16 c0 = csrc == 2 && mode == 0 ? 0 : sp[u];
        if ((mode == 1 && !c0) || (mode == 2 && c0)) continue;
        k += k >> 7;
        if (a < 256) k = k * a >> 8;
        u16 c = csrc == 2 ? sc : csrc == 1 && c0 ? (u16)(tt->r[c0 >> 11] | tt->g[(c0 >> 5) & 63] | tt->b[c0 & 31]) : c0;
        d[i] = k >= 256 ? c : blend(d[i], c, k);
    }
}
#define SPR_ROW(UT, M, C) spr_row(d, n, sp, sa, UT, a, M, C, tt, sc)
static void spr_row_any(u16 *d, int n, const u16 *sp, const u8 *sa, const short *ut, int a, int mode, int csrc, const tint_tab_t *tt, u16 sc) {
    int sel = (ut ? 9 : 0) + mode * 3 + csrc;
    switch (sel) {
    case 0: SPR_ROW(NULL, 0, 0); break; case 1: SPR_ROW(NULL, 0, 1); break; case 2: SPR_ROW(NULL, 0, 2); break;
    case 3: SPR_ROW(NULL, 1, 0); break; case 4: SPR_ROW(NULL, 1, 1); break; case 5: SPR_ROW(NULL, 1, 2); break;
    case 6: SPR_ROW(NULL, 2, 0); break; case 7: SPR_ROW(NULL, 2, 1); break; case 8: SPR_ROW(NULL, 2, 2); break;
    case 9: SPR_ROW(ut, 0, 0); break; case 10: SPR_ROW(ut, 0, 1); break; case 11: SPR_ROW(ut, 0, 2); break;
    case 12: SPR_ROW(ut, 1, 0); break; case 13: SPR_ROW(ut, 1, 1); break; case 14: SPR_ROW(ut, 1, 2); break;
    case 15: SPR_ROW(ut, 2, 0); break; case 16: SPR_ROW(ut, 2, 1); break; default: SPR_ROW(ut, 2, 2); break;
    }
}

static void img_draw(const img_t *im, int x, int y, int a, const u16 *tint, int solid, u16 sc, int mode) {
    a = a * galpha >> 8;
    if (a <= 0 || !im) return;
    int X = x + im->x + ox, Y = y + im->y + oy, w = im->w, h = im->h;
    const u16 *px = img_px(im);
    const u8 *al = img_alpha(im);
    int x0 = imax(X, cx0), x1 = imin(X + w, cx1), y0 = imax(Y, cy0), y1 = imin(Y + h, cy1);
    if (x0 >= x1) return;
    if (mode != 1 && mode != 2) mode = 0;
    tint_tab_t tab, *tt = NULL;
    int csrc = solid ? 2 : tint ? 1 : 0;
    if (csrc == 1) { tint_tab(&tab, tint); tt = &tab; }
    for (int j = y0; j < y1; j++)
        spr_row_any(&fb[j * SW + x0], x1 - x0, px + (j - Y) * w + (x0 - X), al + (j - Y) * w + (x0 - X), NULL, a, mode, csrc, tt, sc);
}

static void mask_draw(const img_t *im, int x, int y, int a, u16 sc) {
    a = a * galpha >> 8;
    if (a <= 0 || !im) return;
    int X = x + im->x + ox, Y = y + im->y + oy, w = im->w, h = im->h;
    const u8 *al = img_alpha(im);
    int x0 = imax(X, cx0), x1 = imin(X + w, cx1), y0 = imax(Y, cy0), y1 = imin(Y + h, cy1);
    for (int j = y0; j < y1; j++) {
        const u8 *sa = al + (j - Y) * w - X;
        u16 *d = &fb[j * SW];
        for (int i = x0; i < x1; i++) {
            int k = sa[i];
            if (!k) continue;
            k += k >> 7;
            if (a < 256) k = k * a >> 8;
            d[i] = k >= 256 ? sc : blend(d[i], sc, k);
        }
    }
}

static void duo_draw(const img_t *im, int x, int y, int a, u16 cA, u16 cB) {
    a = a * galpha >> 8;
    if (a <= 0 || !im) return;
    int X = x + im->x + ox, Y = y + im->y + oy, w = im->w, h = im->h;
    const u8 *al = (const u8 *)(im + 1), *mx = al + w * h;
    int x0 = imax(X, cx0), x1 = imin(X + w, cx1), y0 = imax(Y, cy0), y1 = imin(Y + h, cy1);
    for (int j = y0; j < y1; j++) {
        const u8 *sa = al + (j - Y) * w - X, *sm = mx + (j - Y) * w - X;
        u16 *d = &fb[j * SW];
        for (int i = x0; i < x1; i++) {
            int k = sa[i];
            if (!k) continue;
            k += k >> 7;
            if (a < 256) k = k * a >> 8;
            int m = sm[i];
            u16 c = m >= 255 ? cA : m == 0 ? cB : blend(cB, cA, m + (m >> 7));
            d[i] = k >= 256 ? c : blend(d[i], c, k);
        }
    }
}

static void img_scaled(const img_t *im, int x, int y, int px, int py, int sx, int sy, int a, const u16 *tint, int solid, u16 sc, int mode) {
    if (sx == 256 && sy == 256) { img_draw(im, x, y, a, tint, solid, sc, mode); return; }
    a = a * galpha >> 8;
    if (a <= 0 || !im || sx <= 0 || sy <= 0) return;
    int X = x + im->x + ox, Y = y + im->y + oy, w = im->w, h = im->h;
    px += ox; py += oy;
    int dx0 = px + (int)(((s64)(X - px) * sx) >> 8), dx1 = px + (int)(((s64)(X + w - px) * sx + 255) >> 8);
    int dy0 = py + (int)(((s64)(Y - py) * sy) >> 8), dy1 = py + (int)(((s64)(Y + h - py) * sy + 255) >> 8);
    int ix = (256 << 16) / sx, iy = (256 << 16) / sy;
    const u16 *sp = img_px(im);
    const u8 *sa = img_alpha(im);
    if (mode != 1 && mode != 2) mode = 0;
    static short ut[SW];
    int i0 = imax(dx0, cx0), i1 = imin(dx1, cx1), n = 0, f0 = -1;
    for (int i = i0; i < i1; i++) {
        int u = px - X + (int)(((s64)(i - px) * ix + (ix >> 1)) >> 16);
        if (u < 0 || u >= w) { if (f0 >= 0) break; continue; }
        if (f0 < 0) f0 = i;
        ut[n++] = (short)u;
    }
    if (!n) return;
    tint_tab_t tab, *tt = NULL;
    int csrc = solid ? 2 : tint ? 1 : 0;
    if (csrc == 1) { tint_tab(&tab, tint); tt = &tab; }
    for (int j = imax(dy0, cy0); j < imin(dy1, cy1); j++) {
        int v = py - Y + (int)(((s64)(j - py) * iy + (iy >> 1)) >> 16);
        if (v < 0 || v >= h) continue;
        spr_row_any(&fb[j * SW + f0], n, sp + v * w, sa + v * w, ut, a, mode, csrc, tt, sc);
    }
}

typedef struct { u16 adv; s8 ox, oy; u8 w, h; u16 pad; u32 off; } glyph_t;

static u32 utf8_next(const char **ps) {
    const u8 *s = (const u8 *)*ps;
    u32 c = *s++;
    if (c >= 0xE0 && s[0] && s[1]) { c = ((c & 15) << 12) | ((s[0] & 63u) << 6) | (s[1] & 63u); s += 2; }
    else if (c >= 0xC0 && s[0]) { c = ((c & 31) << 6) | (s[0] & 63u); s += 1; }
    *ps = (const char *)s;
    return c;
}
static const glyph_t *glyph_of(const font_t *f, u32 c, int phase) {
    int i = -1;
    if (c >= 32 && c < 127) i = (int)c - 32;
    else for (int k = 0; k < FONT_EXTRA_COUNT; k++) if (font_extra_cp[k] == c) i = 95 + k;
    if (i < 0 || i >= f->count) i = '?' - 32;
    return (const glyph_t *)((const u8 *)f + 12 + (i * 4 + phase) * 12);
}

int text_w(const font_t *f, const char *s, int ls) {
    int w = 0, n = 0;
    while (*s) { w += glyph_of(f, utf8_next(&s), 0)->adv + ls; n++; }
    return n ? w - ls : 0;
}

static void text_at(const font_t *f, const char *s, int x, int y, u16 c, int align, int a, int ls, int dx, int dy, int penq) {
    int pen = x * 16;
    if (align == AL_CENTER) pen -= text_w(f, s, ls) / 2;
    else if (align == AL_RIGHT) pen -= text_w(f, s, ls);
    x += ox; y += oy;
    pen += ox * 16 + penq;
    while (*s) {
        int pp = pen + 2;
        const glyph_t *g = glyph_of(f, utf8_next(&s), (pp & 15) >> 2);
        int gx = (pp >> 4) + g->ox + dx, gy = y + g->oy + dy;
        const u8 *bits = (const u8 *)f + g->off;
        for (int j = imax(gy, cy0); j < imin(gy + g->h, cy1); j++) {
            const u8 *b = bits + (j - gy) * g->w - gx;
            u16 *d = &fb[j * SW];
            int i1 = imin(gx + g->w, cx1);
            if (a >= 256) {
                for (int i = imax(gx, cx0); i < i1; i++) {
                    int k = b[i];
                    if (!k) continue;
                    k += k >> 7;
                    d[i] = k >= 256 ? c : blend(d[i], c, k);
                }
                continue;
            }
            for (int i = imax(gx, cx0); i < i1; i++) {
                int k = b[i];
                if (!k) continue;
                k = (k + (k >> 7)) * a >> 8;
                d[i] = k >= 256 ? c : blend(d[i], c, k);
            }
        }
        pen += g->adv + ls;
    }
}

typedef struct { int a, b, c, d, tx, ty; } xf_t;
enum { XC_ID, XC_TRANS, XC_SCALE, XC_FULL };
#define XF_DEPTH 8
static xf_t xf = { 65536, 0, 0, 65536, 0, 0 };
static xf_t xfst[XF_DEPTH];
static int xfn, xcls;
static xf_t xinv;
static int xinv_ok, xinv_valid;

static void xf_classify(void) {
    if (xf.b == 0 && xf.c == 0) {
        if (xf.a == 65536 && xf.d == 65536) xcls = (xf.tx | xf.ty) ? XC_TRANS : XC_ID;
        else xcls = XC_SCALE;
    } else xcls = XC_FULL;
    xinv_ok = 0;
}
void gfx_xf_reset(void) { xf.a = xf.d = 65536; xf.b = xf.c = xf.tx = xf.ty = 0; xfn = 0; xf_classify(); }
void gfx_xf_push(void) { if (xfn < XF_DEPTH) xfst[xfn++] = xf; }
void gfx_xf_pop(void) { if (xfn > 0) { xf = xfst[--xfn]; xf_classify(); } }
int gfx_xf_is_identity(void) { return xcls == XC_ID; }

static void xf_translate(xf_t *m, int tx, int ty) {
    m->tx += (int)(((s64)m->a * tx + (s64)m->c * ty + 32768) >> 16);
    m->ty += (int)(((s64)m->b * tx + (s64)m->d * ty + 32768) >> 16);
}
static void xf_scale16(xf_t *m, int sx, int sy) {
    if (sx != 65536) { m->a = (int)(((s64)m->a * sx) >> 16); m->b = (int)(((s64)m->b * sx) >> 16); }
    if (sy != 65536) { m->c = (int)(((s64)m->c * sy) >> 16); m->d = (int)(((s64)m->d * sy) >> 16); }
}
static void xf_rotate(xf_t *m, int ang) {
    int s = isin(ang), c = icos(ang);
    if (!(ang & 1023)) return;
    int a = (int)(((s64)m->a * c + (s64)m->c * s) >> 12);
    int b = (int)(((s64)m->b * c + (s64)m->d * s) >> 12);
    int cc = (int)(((s64)m->c * c - (s64)m->a * s) >> 12);
    int d = (int)(((s64)m->d * c - (s64)m->b * s) >> 12);
    m->a = a; m->b = b; m->c = cc; m->d = d;
}
void gfx_xf_translate(int tx, int ty) { xf_translate(&xf, tx, ty); xf_classify(); }
void gfx_xf_scale(int sx, int sy) { xf_scale16(&xf, sx * 16, sy * 16); xf_classify(); }
void gfx_xf_rotate(int ang) { xf_rotate(&xf, ang); xf_classify(); }
void gfx_xform(int tx, int ty, int sx, int sy) { xf_translate(&xf, tx, ty); xf_scale16(&xf, sx * 16, sy * 16); xf_classify(); }
void gfx_xform_rot(int tx, int ty, int sx, int sy, int ang) {
    xf_translate(&xf, tx, ty); xf_rotate(&xf, ang); xf_scale16(&xf, sx * 16, sy * 16); xf_classify();
}

static inline void xmap(const xf_t *m, int x, int y, int *dx, int *dy) {
    *dx = (int)(((s64)m->a * x + (s64)m->c * y + 32768) >> 16) + m->tx;
    *dy = (int)(((s64)m->b * x + (s64)m->d * y + 32768) >> 16) + m->ty;
}
static int inv_of(const xf_t *m, xf_t *r) {
    s64 det = ((s64)m->a * m->d - (s64)m->b * m->c) >> 16;
    if (det > -64 && det < 64) return 0;
    r->a = (int)(((s64)m->d << 16) / det);
    r->c = (int)(-((s64)m->c << 16) / det);
    r->b = (int)(-((s64)m->b << 16) / det);
    r->d = (int)(((s64)m->a << 16) / det);
    r->tx = r->ty = 0;
    return 1;
}
static int xf_getinv(void) {
    if (!xinv_ok) { xinv_valid = inv_of(&xf, &xinv); xinv_ok = 1; }
    return xinv_valid;
}
static inline int xf_sim(const xf_t *m) { return m->a == m->d && m->b == -m->c; }
static int xf_simscale(const xf_t *m) { return (int)hyp(m->a, m->b); }
static int xf_meanscale(void) {
    if (xf_sim(&xf)) return xf_simscale(&xf);
    s64 det = ((s64)xf.a * xf.d - (s64)xf.b * xf.c) >> 16;
    if (det < 0) det = -det;
    return (int)(isqrt(det > 0x7FFFFFFF ? 0x7FFFFFFFu : (u32)det) << 8);
}

static int seg_xr(int ax, int ay, int bx, int by, int ylo, int yhi, int *xl, int *xh) {
    int y0 = imin(ay, by), y1 = imax(ay, by);
    if (yhi < y0 || ylo > y1) return 0;
    if (ay == by) { *xl = imin(ax, bx); *xh = imax(ax, bx); return 1; }
    s64 sl = ((s64)(bx - ax) << 16) / (by - ay);
    int ya = imax(ylo, y0), yb = imin(yhi, y1);
    int xa = ax + (int)(((s64)(ya - ay) * sl) >> 16), xb = ax + (int)(((s64)(yb - ay) * sl) >> 16);
    *xl = imin(xa, xb) - 2; *xh = imax(xa, xb) + 2;
    return 1;
}

typedef struct { int ring; int l, r, t, b, rad, hw, cx, cy; } shp_t;

static void sdf_raster(const xf_t *m, const shp_t *s, u16 c, int a) {
    a = a * galpha >> 8;
    if (a <= 0) return;
    xf_t mi;
    if (!inv_of(m, &mi)) return;
    int lx0, ly0, lx1, ly1;
    if (s->ring) { int e = s->rad + s->hw; lx0 = s->cx - e; lx1 = s->cx + e; ly0 = s->cy - e; ly1 = s->cy + e; }
    else { lx0 = s->l - s->rad; lx1 = s->r + s->rad; ly0 = s->t - s->rad; ly1 = s->b + s->rad; }
    int dxs[4], dys[4];
    xmap(m, lx0, ly0, &dxs[0], &dys[0]); xmap(m, lx1, ly0, &dxs[1], &dys[1]);
    xmap(m, lx0, ly1, &dxs[2], &dys[2]); xmap(m, lx1, ly1, &dxs[3], &dys[3]);
    int bx0 = dxs[0], bx1 = dxs[0], by0 = dys[0], by1 = dys[0];
    for (int i = 1; i < 4; i++) { bx0 = imin(bx0, dxs[i]); bx1 = imax(bx1, dxs[i]); by0 = imin(by0, dys[i]); by1 = imax(by1, dys[i]); }
    int px0 = imax(cx0, (bx0 >> 4) - 1), px1 = imin(cx1, (bx1 >> 4) + 2);
    int py0 = imax(cy0, (by0 >> 4) - 1), py1 = imin(cy1, (by1 >> 4) + 2);
    if (px0 >= px1 || py0 >= py1) return;

    int sim = xf_sim(m);
    int sc = sim ? xf_simscale(m) : 0;
    int ha = (int)hyp(mi.a, mi.c), hb = (int)hyp(mi.b, mi.d);
    int thr = (int)((8 * (s64)hyp(ha, hb)) >> 16) + 2;
    int Dout, Din;
    if (sim && sc > 0) { Dout = (int)((524288 + (s64)sc - 1) / sc); Din = -(int)((458753 + (s64)sc - 1) / sc); }
    else { Dout = thr + 1; Din = -thr - 1; }
    u32 outSq = (u32)((s->ring ? s->rad + s->hw : s->rad) + Dout);
    outSq *= outSq;
    int inR = (s->ring ? s->rad - s->hw - Dout : s->rad + Din);
    u32 inSq = inR >= 0 ? (u32)(inR + 1) * (u32)(inR + 1) : 0;
    int bad = sim && sc <= 0;
    int pad = 16;
    if (!sim) pad += (int)(((s64)thr * ((s64)hyp(m->a, m->b) + (s64)hyp(m->c, m->d))) >> 16);
    for (int py = py0; py < py1; py++) {
        int xl = 1 << 30, xh = -(1 << 30);
        for (int e = 0; e < 4; e++) {
            static const int ea[4] = { 0, 1, 3, 2 }, eb[4] = { 1, 3, 2, 0 };
            int a_, b_;
            if (seg_xr(dxs[ea[e]], dys[ea[e]], dxs[eb[e]], dys[eb[e]], py * 16 - pad, py * 16 + 16 + pad, &a_, &b_)) { xl = imin(xl, a_); xh = imax(xh, b_); }
        }
        if (xl > xh) continue;
        int rx0 = imax(px0, (xl - 16 - pad) >> 4), rx1 = imin(px1, ((xh + 16 + pad) >> 4) + 1);
        if (rx0 >= rx1) continue;
        int Py = py * 16 + 8 - m->ty;
        s64 lx = (s64)mi.a * (rx0 * 16 + 8 - m->tx) + (s64)mi.c * Py;
        s64 ly = (s64)mi.b * (rx0 * 16 + 8 - m->tx) + (s64)mi.d * Py;
        for (int px = rx0; px < rx1; px++, lx += (s64)mi.a * 16, ly += (s64)mi.b * 16) {
            s64 lxs = lx >> 16, lys = ly >> 16;
            int X = lxs < -40000 ? -40000 : lxs > 40000 ? 40000 : (int)lxs;
            int Y = lys < -40000 ? -40000 : lys > 40000 ? 40000 : (int)lys;
            int d, axis = -1, qx = 0, qy = 0, len = 1;
            if (!s->ring) {
                qx = imax(s->l - X, X - s->r); qy = imax(s->t - Y, Y - s->b);
                if (qx > 0 && qy > 0) {
                    u32 v = (u32)(qx * qx + qy * qy);
                    if (!bad) {
                        if (v >= outSq) continue;
                        if (v < inSq) { put(px, py, c, a); continue; }
                    }
                    len = (int)isqrt(v);
                    d = len - s->rad;
                    if (X < s->cx) qx = -qx;
                    if (Y < s->cy) qy = -qy;
                } else if (qx > qy) { d = qx - s->rad; axis = 0; }
                else { d = qy - s->rad; axis = 1; }
            } else {
                qx = X - s->cx; qy = Y - s->cy;
                u32 v = (u32)(qx * qx + qy * qy);
                if (!bad) {
                    if (v >= outSq) continue;
                    if (v < inSq) continue;
                }
                len = (int)isqrt(v);
                d = iabs(len - s->rad) - s->hw;
                if (len == 0) { qx = 1; len = 1; }
            }
            int dd;
            if (sim) dd = (int)(((s64)d * sc) >> 16);
            else {
                if (d < -thr) dd = -16;
                else if (d > thr) continue;
                else if (axis == 0) dd = (int)fdiv((s64)d << 16, (u32)ha);
                else if (axis == 1) dd = (int)fdiv((s64)d << 16, (u32)hb);
                else {
                    s64 vx = ((s64)mi.a * qx + (s64)mi.b * qy) >> 8, vy = ((s64)mi.c * qx + (s64)mi.d * qy) >> 8;
                    dd = (int)fdiv((s64)d * len * 256, hyp(vx, vy));
                }
            }
            int cov = iclamp(8 - dd, 0, 16);
            if (cov) put(px, py, c, a * cov >> 4);
        }
    }
}

#define COV_ROWS 48
static u8 covbuf[SW * COV_ROWS];

static void poly_raster(const int *p, int n, int hw, u16 c, int a) {
    a = a * galpha >> 8;
    if (a <= 0 || n < 1) return;
    int minx = p[0], maxx = p[0], miny = p[1], maxy = p[1];
    for (int i = 1; i < n; i++) {
        minx = imin(minx, p[2 * i]); maxx = imax(maxx, p[2 * i]);
        miny = imin(miny, p[2 * i + 1]); maxy = imax(maxy, p[2 * i + 1]);
    }
    int pad = hw + 16;
    int X0 = imax(cx0, (minx - pad) >> 4), X1 = imin(cx1, ((maxx + pad) >> 4) + 1);
    int Y0 = imax(cy0, (miny - pad) >> 4), Y1 = imin(cy1, ((maxy + pad) >> 4) + 1);
    if (X0 >= X1 || Y0 >= Y1) return;
    int outer = hw + 8, outer2 = outer * outer;
    int inner = hw - 8, inner2 = inner > 0 ? inner * inner : -1;
    for (int by = Y0; by < Y1; by += COV_ROWS) {
        int bh = imin(COV_ROWS, Y1 - by);
        memset(covbuf, 0, (unsigned)(bh * SW));
        int segs = n > 1 ? n - 1 : 1;
        for (int i = 0; i < segs; i++) {
            int ax = p[2 * i], ay = p[2 * i + 1];
            int bx = n > 1 ? p[2 * i + 2] : ax, by_ = n > 1 ? p[2 * i + 3] : ay;
            int sx0 = imax(X0, (imin(ax, bx) - pad) >> 4), sx1 = imin(X1, ((imax(ax, bx) + pad) >> 4) + 1);
            int sy0 = imax(by, (imin(ay, by_) - pad) >> 4), sy1 = imin(by + bh, ((imax(ay, by_) + pad) >> 4) + 1);
            if (sx0 >= sx1 || sy0 >= sy1) continue;
            int vx = bx - ax, vy = by_ - ay;
            s64 len2 = (s64)vx * vx + (s64)vy * vy;
            u64 inv = len2 ? ((u64)1 << 40) / (u64)len2 : 0;
            for (int py = sy0; py < sy1; py++) {
                u8 *row = &covbuf[(py - by) * SW];
                int wy = py * 16 + 8 - ay;
                int rx0 = sx0, rx1 = sx1, xl, xh;
                if (!seg_xr(ax, ay, bx, by_, py * 16 + 8 - outer, py * 16 + 8 + outer, &xl, &xh)) continue;
                rx0 = imax(sx0, (xl - outer - 8) >> 4); rx1 = imin(sx1, ((xh + outer - 8) >> 4) + 2);
                for (int px = rx0; px < rx1; px++) {
                    int wx = px * 16 + 8 - ax;
                    int ex = wx, ey = wy;
                    if (len2) {
                        s64 dot = (s64)wx * vx + (s64)wy * vy;
                        int t16 = dot <= 0 ? 0 : dot >= len2 ? 65536 : (int)(((u64)dot * inv) >> 24);
                        ex = wx - (int)(((s64)vx * t16) >> 16);
                        ey = wy - (int)(((s64)vy * t16) >> 16);
                    }
                    s64 d2 = (s64)ex * ex + (s64)ey * ey;
                    int cov;
                    if (d2 >= outer2) continue;
                    if (d2 <= inner2) cov = 16;
                    else cov = iclamp(8 - ((int)isqrt((u32)d2) - hw), 0, 16);
                    if (cov > row[px]) row[px] = (u8)cov;
                }
            }
        }
        for (int py = by; py < by + bh; py++) {
            u8 *row = &covbuf[(py - by) * SW];
            for (int px = X0; px < X1; px++) if (row[px]) put(px, py, c, a * row[px] >> 4);
        }
    }
}

void gfx_fill(int x, int y, int w, int h, u16 c, int a) {
    if (xcls == XC_ID) { fill_raw(x, y, w, h, c, a); return; }
    if (xcls == XC_TRANS) { fill_raw(x + ((xf.tx + 8) >> 4), y + ((xf.ty + 8) >> 4), w, h, c, a); return; }
    gfx_rrect(x * 16, y * 16, w * 16, h * 16, 0, c, a);
}

static int rr_map(int x, int y, int w, int h, int r, int *dx, int *dy, int *dw, int *dh, int *dr) {
    if (xcls == XC_ID) { *dx = x; *dy = y; *dw = w; *dh = h; *dr = r; return 1; }
    if (xcls == XC_TRANS) { *dx = x + xf.tx; *dy = y + xf.ty; *dw = w; *dh = h; *dr = r; return 1; }
    if (w <= 0 || h <= 0) { *dx = *dy = *dr = 0; *dw = *dh = 0; return 1; }
    r = imax(0, imin(r, imin(w, h) / 2));
    if (xcls == XC_SCALE && xf.a > 0 && xf.d > 0 && xf.a == xf.d) {
        int x1, y1;
        xmap(&xf, x, y, dx, dy); xmap(&xf, x + w, y + h, &x1, &y1);
        *dw = x1 - *dx; *dh = y1 - *dy; *dr = (int)(((s64)r * xf.a + 32768) >> 16);
        return 1;
    }
    return 0;
}

void gfx_rrect(int x, int y, int w, int h, int r, u16 c, int a) {
    int dx, dy, dw, dh, dr;
    if (rr_map(x, y, w, h, r, &dx, &dy, &dw, &dh, &dr)) { rrect_raw(dx, dy, dw, dh, dr, c, a); return; }
    r = imax(0, imin(r, imin(w, h) / 2));
    shp_t s = { 0, x + r, x + w - r, y + r, y + h - r, r, 0, x + w / 2, y + h / 2 };
    xf_t m = xf; m.tx += ox * 16; m.ty += oy * 16;
    sdf_raster(&m, &s, c, a);
}

void gfx_circle(int cx, int cy, int r, u16 c, int a) {
    if (xcls <= XC_TRANS) { gfx_rrect(cx - r, cy - r, 2 * r, 2 * r, r, c, a); return; }
    if (xf_sim(&xf)) {
        int x, y, sc = xf_simscale(&xf), rr = (int)(((s64)r * sc + 32768) >> 16);
        xmap(&xf, cx, cy, &x, &y);
        rrect_raw(x - rr, y - rr, 2 * rr, 2 * rr, rr, c, a);
        return;
    }
    shp_t s = { 0, cx, cx, cy, cy, r, 0, cx, cy };
    xf_t m = xf; m.tx += ox * 16; m.ty += oy * 16;
    sdf_raster(&m, &s, c, a);
}

void gfx_ring(int cx, int cy, int r, int width, u16 c, int a) {
    if (xcls == XC_ID) { ring_raw(cx, cy, r, width, c, a); return; }
    if (xcls == XC_TRANS) { ring_raw(cx + xf.tx, cy + xf.ty, r, width, c, a); return; }
    if (xf_sim(&xf)) {
        int x, y, sc = xf_simscale(&xf);
        xmap(&xf, cx, cy, &x, &y);
        ring_raw(x, y, (int)(((s64)r * sc + 32768) >> 16), (int)(((s64)width * sc + 32768) >> 16), c, a);
        return;
    }
    shp_t s = { 1, 0, 0, 0, 0, r, width / 2, cx, cy };
    xf_t m = xf; m.tx += ox * 16; m.ty += oy * 16;
    sdf_raster(&m, &s, c, a);
}

void gfx_ellipse(int cx, int cy, int rx, int ry, int rot, u16 c, int a) {
    if (rx <= 0 || ry <= 0) return;
    if (rx == ry) { gfx_circle(cx, cy, rx, c, a); return; }
    int R = imax(rx, ry);
    xf_t m = xf;
    xf_translate(&m, cx, cy); xf_rotate(&m, rot); xf_scale16(&m, (int)((s64)rx * 65536 / R), (int)((s64)ry * 65536 / R));
    m.tx += ox * 16; m.ty += oy * 16;
    shp_t s = { 0, 0, 0, 0, 0, R, 0, 0, 0 };
    sdf_raster(&m, &s, c, a);
}

void gfx_tri(int x0, int y0, int x1, int y1, int x2, int y2, u16 c, int a) {
    if (xcls == XC_ID) { tri_raw(x0, y0, x1, y1, x2, y2, c, a); return; }
    if (xcls == XC_TRANS) { tri_raw(x0 + xf.tx, y0 + xf.ty, x1 + xf.tx, y1 + xf.ty, x2 + xf.tx, y2 + xf.ty, c, a); return; }
    int X0, Y0, X1, Y1, X2, Y2;
    xmap(&xf, x0, y0, &X0, &Y0); xmap(&xf, x1, y1, &X1, &Y1); xmap(&xf, x2, y2, &X2, &Y2);
    tri_raw(X0, Y0, X1, Y1, X2, Y2, c, a);
}

#define POLY_MAX 128
void gfx_polyline(const int *pts, int n, int w, u16 c, int a) {
    if (n < 1 || n > POLY_MAX || w <= 0) return;
    int dev[POLY_MAX * 2];
    int hw = w / 2;
    if (xcls == XC_ID) { for (int i = 0; i < n * 2; i += 2) { dev[i] = pts[i] + ox * 16; dev[i + 1] = pts[i + 1] + oy * 16; } }
    else {
        for (int i = 0; i < n * 2; i += 2) { xmap(&xf, pts[i], pts[i + 1], &dev[i], &dev[i + 1]); dev[i] += ox * 16; dev[i + 1] += oy * 16; }
        if (xcls >= XC_SCALE) hw = (int)(((s64)hw * xf_meanscale() + 32768) >> 16);
    }
    poly_raster(dev, n, hw, c, a);
}
void gfx_line(int x0, int y0, int x1, int y1, int w, u16 c, int a) {
    int p[4] = { x0, y0, x1, y1 };
    gfx_polyline(p, 2, w, c, a);
}
void gfx_arc(int cx, int cy, int r, int a0, int a1, int w, u16 c, int a) {
    int span_ = iabs(a1 - a0);
    int steps = iclamp((int)(((s64)span_ * r) / 2608 / 3) + 2, 3, 100);
    int p[(100 + 1) * 2];
    for (int i = 0; i <= steps; i++) {
        int ang = a0 + (int)(((s64)(a1 - a0) * i) / steps);
        p[2 * i] = cx + (int)(((s64)r * icos(ang)) >> 12);
        p[2 * i + 1] = cy + (int)(((s64)r * isin(ang)) >> 12);
    }
    gfx_polyline(p, steps + 1, w, c, a);
}

void gfx_panel(int x, int y, int w, int h, int r, u16 fill, u16 edge, int shadow) { gfx_panel_s(x, y, w, h, r, fill, edge, RGB(0x5B3A1E), shadow ? 72 : 0); }
void gfx_panel_s(int x, int y, int w, int h, int r, u16 fill, u16 edge, u16 sc, int sa) {
    int shadow = sa > 0;
    int e[3][5], ok = 1;
    ok = ok && rr_map(x, y + Q(3), w, h, r, &e[0][0], &e[0][1], &e[0][2], &e[0][3], &e[0][4]);
    ok = ok && rr_map(x, y, w, h, r, &e[1][0], &e[1][1], &e[1][2], &e[1][3], &e[1][4]);
    ok = ok && rr_map(x + Q(1.5), y + Q(1.5), w - Q(3), h - Q(4.5), imax(Q(1), r - Q(1.5)), &e[2][0], &e[2][1], &e[2][2], &e[2][3], &e[2][4]);
    if (ok && galpha < 256) {
        rr_t g[3];
        u16 c[3] = { sc, edge, fill };
        int a[3] = { shadow ? sa * galpha >> 8 : 0, 256 * galpha >> 8, 256 * galpha >> 8 };
        for (int i = 0; i < 3; i++) if (a[i] > 0 && !rr_setup(&g[i], e[i][0], e[i][1], e[i][2], e[i][3], e[i][4])) a[i] = 0;
        rr_draw_stack(g, c, a, 3);
        return;
    }
    if (!ok) {
        if (shadow) gfx_rrect(x, y + Q(3), w, h, r, sc, sa);
        gfx_rrect(x, y, w, h, r, edge, 256);
        gfx_rrect(x + Q(1.5), y + Q(1.5), w - Q(3), h - Q(4.5), imax(Q(1), r - Q(1.5)), fill, 256);
        return;
    }
    rr_t g[3];
    int v[3];
    for (int i = 0; i < 3; i++) v[i] = rr_setup(&g[i], e[i][0], e[i][1], e[i][2], e[i][3], e[i][4]);
    if (shadow && v[0]) rr_draw(&g[0], sc, sa, v[1] ? &g[1] : NULL);
    if (v[1]) rr_draw(&g[1], edge, 256, v[2] ? &g[2] : NULL);
    if (v[2]) rr_draw(&g[2], fill, 256, NULL);
}

void gfx_chip(int x, int y, int w, int h, int r, u16 fill, int shadow, int gloss) { gfx_chip_s(x, y, w, h, r, fill, RGB(0x5B3A1E), shadow ? 72 : 0, gloss); }
void gfx_chip_s(int x, int y, int w, int h, int r, u16 fill, u16 sc, int sa, int gloss) {
    int shadow = sa > 0;
    if (r < 0) r = h / 2;
    int e[2][5], ok = 1;
    ok = ok && rr_map(x, y + Q(1.5), w, h, r, &e[0][0], &e[0][1], &e[0][2], &e[0][3], &e[0][4]);
    ok = ok && rr_map(x, y, w, h, r, &e[1][0], &e[1][1], &e[1][2], &e[1][3], &e[1][4]);
    if (ok && galpha < 256) {
        rr_t g[2];
        u16 c[2] = { sc, fill };
        int a[2] = { shadow ? sa * galpha >> 8 : 0, 256 * galpha >> 8 };
        for (int i = 0; i < 2; i++) if (a[i] > 0 && !rr_setup(&g[i], e[i][0], e[i][1], e[i][2], e[i][3], e[i][4])) a[i] = 0;
        rr_draw_stack(g, c, a, 2);
    } else if (!ok) {
        if (shadow) gfx_rrect(x, y + Q(1.5), w, h, r, sc, sa);
        gfx_rrect(x, y, w, h, r, fill, 256);
    } else {
        rr_t g[2];
        int v0 = rr_setup(&g[0], e[0][0], e[0][1], e[0][2], e[0][3], e[0][4]);
        int v1 = rr_setup(&g[1], e[1][0], e[1][1], e[1][2], e[1][3], e[1][4]);
        if (shadow && v0) rr_draw(&g[0], sc, sa, v1 ? &g[1] : NULL);
        if (v1) rr_draw(&g[1], fill, 256, NULL);
    }
    if (gloss) gfx_rrect(x + Q(2.5), y + Q(1.5), w - Q(5), h * 36 / 100, r, 0xFFFF, 51);
}

typedef struct {
    const u16 *col;
    const u8 *al;
    const u8 *mx;
    int w, h;
    int X, Y;
    u16 c0, c1;
    const u16 *tint;
    int mode;
    int off;
} bsrc_t;

typedef struct { u32 A, At, R, G, B; } acc_t;

static inline void bil_tap(const bsrc_t *s, int u, int v, acc_t *q) {
    u -= 32768; v -= 32768;
    int i0 = u >> 16, j0 = v >> 16;
    int fx = (u >> 8) & 255, fy = (v >> 8) & 255;
    int wgt[4];
    wgt[0] = ((256 - fx) * (256 - fy)) >> 8;
    wgt[1] = (fx * (256 - fy)) >> 8;
    wgt[2] = ((256 - fx) * fy) >> 8;
    wgt[3] = 256 - wgt[0] - wgt[1] - wgt[2];
    for (int k = 0; k < 4; k++) {
        int i = i0 + (k & 1), j = j0 + (k >> 1);
        if ((unsigned)i >= (unsigned)s->w || (unsigned)j >= (unsigned)s->h) continue;
        int idx = j * s->w + i;
        u32 al = s->al[idx];
        if (!al) continue;
        u32 wa = (u32)wgt[k] * al;
        if (s->col) {
            u16 cc = s->col[idx];
            if ((s->mode == 1 && !cc) || (s->mode == 2 && cc)) continue;
            q->R += wa * (u32)(cc >> 11); q->G += wa * (u32)((cc >> 5) & 63); q->B += wa * (u32)(cc & 31);
        } else if (s->mx) q->At += wa * s->mx[idx];
        q->A += wa;
    }
}

#define SEP_MAXW 512
#define SEP_SLOTS 8
#ifdef TAMA_HOST
int gfx_sep_off;
#define SEP_ON (!gfx_sep_off)
#else
#define SEP_ON 1
#endif

typedef struct { s16 lo, hi; s16 i[4]; u16 w[4]; u8 n; } sepcol_t;
typedef struct { u32 w0, w1; } seppx_t;
typedef struct { int n, i[4], w[4]; } taps_t;
typedef struct { u8 tr[32], tg[64], tb[32]; u32 c0rb, c0g, c1rb, c1g; int tinted; } sepk_t;

static sepcol_t sep_col[SW];
static u32 sep_p0[SEP_MAXW], sep_p1[SEP_MAXW];
static seppx_t sep_h[SEP_SLOTS][SW];
static sepk_t sep_k;

static inline u32 div255_2(u32 x) { x += 0x00800080u; return ((x + ((x >> 8) & 0x00FF00FFu)) >> 8) & 0x00FF00FFu; }
static inline u32 div255_1(u32 x) { x += 128; return (x + (x >> 8)) >> 8; }
static inline u32 sep_rb(u32 c) { return ((c >> 8) & 0xF8) | ((c << 19) & 0xF80000); }
static inline u32 sep_g(u32 c) { return (c >> 3) & 0xFC; }

static inline void taps_add(taps_t *t, int i, int w, int lim) {
    if ((unsigned)i >= (unsigned)lim || !w) return;
    for (int k = 0; k < t->n; k++) if (t->i[k] == i) { t->w[k] += w; return; }
    t->i[t->n] = i; t->w[t->n++] = w;
}
static void taps_make(taps_t *t, int pos, int td0, int td1, int nt, int lim, int a, int sa) {
    t->n = 0;
    for (int s = 0; s < (nt == 4 ? 2 : 1); s++) {
        int u = pos + (nt == 4 ? (s ? td1 : td0) : 0) - 32768;
        int i0 = u >> 16, f = (u >> 8) & 255;
        taps_add(t, i0, 256 - f, lim);
        taps_add(t, i0 + 1, f, lim);
    }
    int S = 0, prev = 0, n = 0;
    for (int k = 0; k < t->n; k++) {
        S += t->w[k];
        int cum = (S * a + (1 << (sa - 1))) >> sa;
        int w = cum - prev; prev = cum;
        if (w > 0) { t->i[n] = t->i[k]; t->w[n] = w; n++; }
    }
    t->n = n;
}

static inline void sep_emit(int o, u32 rb, u32 g, u32 al) {
    if (al == 255) { sep_p0[o] = rb; sep_p1[o] = g | (255u << 16); }
    else { sep_p0[o] = div255_2(rb * al); sep_p1[o] = div255_1(g * al) | (al << 16); }
}

typedef u32 __attribute__((may_alias)) u32a;
#define SEP_TEXELS(...) \
    for (int i = lo; i <= hi; i++) { \
        if (!((unsigned long)(al + i) & 3) && i + 3 <= hi && !*(const u32a *)(al + i)) { i += 3; continue; } \
        u32 a = al[i]; \
        if (!a) continue; \
        __VA_ARGS__ \
    }
#define SEP_PUT(RB, G) { \
    if (e0 < 0) e0 = i; \
    e1 = i; \
    if (a == 255) { o0[i] = (RB); o1[i] = (G) | (255u << 16); } \
    else { o0[i] = div255_2((RB) * a); o1[i] = div255_1((G) * a) | (a << 16); } }
static __attribute__((noinline)) int sep_conv(const bsrc_t *s, int j, int lo, int hi, int *pe0, int *pe1) {
    const sepk_t *k = &sep_k;
    int base = j * s->w, e0 = -1, e1 = -1;
    const u8 *al = s->al + base;
    u32 *o0 = sep_p0 - lo, *o1 = sep_p1 - lo;
    if (s->col) {
        const u16 *col = s->col + base;
        int m1 = s->mode == 1, m2 = s->mode == 2;
        if (k->tinted) {
            const u8 *tr = k->tr, *tg = k->tg, *tb = k->tb;
            SEP_TEXELS(
                u32 c = col[i];
                if (c ? m2 : m1) continue;
                u32 rb = tr[c >> 11] | ((u32)tb[c & 31] << 16), g = tg[(c >> 5) & 63];
                SEP_PUT(rb, g))
        } else {
            SEP_TEXELS(
                u32 c = col[i];
                if (c ? m2 : m1) continue;
                u32 rb = sep_rb(c), g = sep_g(c);
                SEP_PUT(rb, g))
        }
    } else if (s->mx) {
        const u8 *mx = s->mx + base;
        u32 c0rb = k->c0rb, c0g = k->c0g, c1rb = k->c1rb, c1g = k->c1g;
        SEP_TEXELS(
            u32 t = mx[i]; t += t >> 7;
            u32 rb = ((c0rb * (256 - t) + c1rb * t + 0x00800080u) >> 8) & 0x00FF00FFu;
            u32 g = (c0g * (256 - t) + c1g * t + 128) >> 8;
            SEP_PUT(rb, g))
    } else {
        u32 rb = k->c0rb, g = k->c0g;
        SEP_TEXELS(SEP_PUT(rb, g))
    }
    *pe0 = e0; *pe1 = e1;
    return e0 >= 0;
}
static inline void sep_unconv(int lo, int e0, int e1) {
    memset(sep_p0 + (e0 - lo), 0, (e1 - e0 + 1) * sizeof(u32));
    memset(sep_p1 + (e0 - lo), 0, (e1 - e0 + 1) * sizeof(u32));
}

static __attribute__((noinline)) void sep_hrow(seppx_t *h, int ncols, int nm, int e0, int e1, int *pa, int *pb) {
    int ca = 0, cb = ncols;
    while (ca < cb && !(sep_col[ca].hi >= e0 && sep_col[ca].lo <= e1)) ca++;
    while (cb > ca && !(sep_col[cb - 1].hi >= e0 && sep_col[cb - 1].lo <= e1)) cb--;
    if (ca) memset(h, 0, ca * sizeof(seppx_t));
    if (cb < ncols) memset(&h[cb], 0, (ncols - cb) * sizeof(seppx_t));
    const u32 *p0 = sep_p0, *p1 = sep_p1;
    const sepcol_t *q = &sep_col[ca];
    seppx_t *o = &h[ca];
    if (nm == 2) {
        for (int c = ca; c < cb; c++, q++, o++) {
            u32 a0 = q->w[0] * p0[q->i[0]] + q->w[1] * p0[q->i[1]];
            u32 a1 = q->w[0] * p1[q->i[0]] + q->w[1] * p1[q->i[1]];
            o->w0 = ((a0 + 0x00800080u) >> 8) & 0x00FF00FFu;
            o->w1 = ((a1 + 0x00800080u) >> 8) & 0x00FF00FFu;
        }
    } else if (nm == 3) {
        for (int c = ca; c < cb; c++, q++, o++) {
            u32 a0 = q->w[0] * p0[q->i[0]] + q->w[1] * p0[q->i[1]] + q->w[2] * p0[q->i[2]];
            u32 a1 = q->w[0] * p1[q->i[0]] + q->w[1] * p1[q->i[1]] + q->w[2] * p1[q->i[2]];
            o->w0 = ((a0 + 0x00800080u) >> 8) & 0x00FF00FFu;
            o->w1 = ((a1 + 0x00800080u) >> 8) & 0x00FF00FFu;
        }
    } else {
        for (int c = ca; c < cb; c++, q++, o++) {
            u32 a0 = q->w[0] * p0[q->i[0]] + q->w[1] * p0[q->i[1]] + q->w[2] * p0[q->i[2]] + q->w[3] * p0[q->i[3]];
            u32 a1 = q->w[0] * p1[q->i[0]] + q->w[1] * p1[q->i[1]] + q->w[2] * p1[q->i[2]] + q->w[3] * p1[q->i[3]];
            o->w0 = ((a0 + 0x00800080u) >> 8) & 0x00FF00FFu;
            o->w1 = ((a1 + 0x00800080u) >> 8) & 0x00FF00FFu;
        }
    }
    *pa = ca; *pb = cb;
}

static inline u32 sep_pack(u32 a0, u32 a1) {
    u32 w0 = ((a0 + 0x00800080u) >> 8) & 0x00FF00FFu;
    u32 w1 = ((a1 + 0x00800080u) >> 8) & 0x00FF00FFu;
    return w0 | ((w1 & 0xFFu) << 8) | ((w1 >> 16) << 24);
}
static inline void sep_comp(u16 *dp, u32 p) {
    u32 w0 = p & 0x00FF00FFu;
    u32 A = p >> 24;
    if (!A) return;
    u32 g = (p >> 8) & 0xFF, k = A + (A >> 7), t0, tg;
    if (k >= 256) { t0 = (w0 << 8) + 0x04000400u; tg = (g << 8) + 512; }
    else {
        u32 d = *dp, ik = 256 - k;
        t0 = sep_rb(d) * ik + (w0 << 8) + 0x04000400u;
        tg = sep_g(d) * ik + (g << 8) + 512;
    }
    u32 g6 = tg >> 10;
    if (g6 > 63) g6 = 63;
    *dp = (u16)((t0 & 0xF800) | (g6 << 5) | (t0 >> 27));
}

typedef struct { const seppx_t *h[4]; u32 w[4]; } sepv_t;
static __attribute__((noinline)) void sep_v1(u32 *o, int ca, int cb, const sepv_t *v) {
    const seppx_t *h0 = v->h[0] + ca;
    u32 w0 = v->w[0];
    for (o += ca; ca < cb; ca++, o++, h0++) *o = sep_pack(w0 * h0->w0, w0 * h0->w1);
}
static __attribute__((noinline)) void sep_v2(u32 *o, int ca, int cb, const sepv_t *v) {
    const seppx_t *h0 = v->h[0] + ca, *h1 = v->h[1] + ca;
    u32 w0 = v->w[0], w1 = v->w[1];
    for (o += ca; ca < cb; ca++, o++, h0++, h1++) *o = sep_pack(w0 * h0->w0 + w1 * h1->w0, w0 * h0->w1 + w1 * h1->w1);
}
static __attribute__((noinline)) void sep_v3(u32 *o, int ca, int cb, const sepv_t *v) {
    const seppx_t *h0 = v->h[0] + ca, *h1 = v->h[1] + ca, *h2 = v->h[2] + ca;
    u32 w0 = v->w[0], w1 = v->w[1], w2 = v->w[2];
    for (o += ca; ca < cb; ca++, o++, h0++, h1++, h2++)
        *o = sep_pack(w0 * h0->w0 + w1 * h1->w0 + w2 * h2->w0, w0 * h0->w1 + w1 * h1->w1 + w2 * h2->w1);
}
static __attribute__((noinline)) void sep_v4(u32 *o, int ca, int cb, const sepv_t *v) {
    const seppx_t *h0 = v->h[0] + ca, *h1 = v->h[1] + ca, *h2 = v->h[2] + ca, *h3 = v->h[3] + ca;
    u32 w0 = v->w[0], w1 = v->w[1], w2 = v->w[2], w3 = v->w[3];
    for (o += ca; ca < cb; ca++, o++, h0++, h1++, h2++, h3++)
        *o = sep_pack(w0 * h0->w0 + w1 * h1->w0 + w2 * h2->w0 + w3 * h3->w0, w0 * h0->w1 + w1 * h1->w1 + w2 * h2->w1 + w3 * h3->w1);
}
static void sep_put(u16 *d, const u32 *o, int n) { for (int c = 0; c < n; c++) sep_comp(d + c, o[c]); }

#define SC_WORDS (64 * 1024)
#define SC_ENTS 24
#define SC_KEYN 26
#define SC_MAXPX 40000
typedef struct { u32 key[SC_KEYN]; u32 off, len, stamp; int ok; } scent_t;
static u32 sc_mem[SC_WORDS];
static scent_t sc_ent[SC_ENTS];
static u32 sc_next, sc_tick, sc_gen;
static u32 sc_hits, sc_miss;
void gfx_img_changed(void) { sc_gen++; for (int i = 0; i < SC_ENTS; i++) sc_ent[i].ok = 0; }
void gfx_sprite_cache_stats(u32 *hits, u32 *miss) { *hits = sc_hits; *miss = sc_miss; sc_hits = sc_miss = 0; }
static u32 *sc_take(u32 n, u32 *off) {
    if (n > SC_WORDS) return NULL;
    if (sc_next + n > SC_WORDS) sc_next = 0;
    u32 a = sc_next, b = a + n;
    for (int i = 0; i < SC_ENTS; i++) if (sc_ent[i].ok && sc_ent[i].off < b && a < sc_ent[i].off + sc_ent[i].len) sc_ent[i].ok = 0;
    *off = a;
    return sc_mem + a;
}

static void blit_sep(const bsrc_t *s, int a, int px0, int px1, int py0, int py1, int tx, int ty, int nt,
                     const int *tdu, const int *tdv) {
    const xf_t *mi = &xinv;
    int sa = nt == 4 ? 9 : 8, ncols = px1 - px0;
    if (a > 256) a = 256;
    u32 key[SC_KEYN];
    scent_t *rec = NULL;
    u32 *rows = NULL, *put = NULL;
    int nrows = py1 - py0;
    if (s->col && ncols * nrows <= SC_MAXPX) {
        u32 k0[SC_KEYN] = { (u32)(unsigned long)s->col, (u32)(unsigned long)s->al, (u32)s->w, (u32)s->h, (u32)s->X, (u32)s->Y,
                            s->tint ? 1u + s->tint[0] + ((u32)s->tint[1] << 10) + ((u32)s->tint[2] << 20) : 0u, (u32)s->mode, (u32)a,
                            (u32)px0, (u32)px1, (u32)py0, (u32)py1, (u32)tx, (u32)ty, (u32)nt, (u32)tdu[0], (u32)tdu[1],
                            (u32)tdv[0], (u32)tdv[2], (u32)mi->a, (u32)mi->d, sc_gen, (u32)(unsigned long)s->mx, s->c0 | ((u32)s->c1 << 16), 1 };
        memcpy(key, k0, sizeof key);
        scent_t *old = &sc_ent[0];
        for (int i = 0; i < SC_ENTS; i++) {
            scent_t *e = &sc_ent[i];
            if (e->ok && !memcmp(e->key, key, sizeof key)) {
                e->stamp = ++sc_tick; sc_hits++;
                const u32 *rt = sc_mem + e->off, *px = rt + nrows;
                for (int r = 0; r < nrows; r++) {
                    int ca = (int)(rt[r] & 0xFFFF), cb = (int)(rt[r] >> 16);
                    if (cb > ca) { sep_put(&fb[(py0 + r) * SW + px0 + ca], px, cb - ca); px += cb - ca; }
                }
                return;
            }
            if (!e->ok || e->stamp < old->stamp) old = e;
        }
        sc_miss++;
        u32 off;
        if ((rows = sc_take((u32)(nrows + ncols * nrows), &off)) != NULL) {
            rec = old; rec->ok = 0; rec->off = off; put = rows + nrows;
            for (int r = 0; r < nrows; r++) rows[r] = 0;
        }
    }
    static u32 orow[SW];
    sepk_t *k = &sep_k;
    k->tinted = 0;
    if (s->col) {
        if (s->tint) {
            const u16 *t = s->tint;
            for (int i = 0; i < 32; i++) { int r = (i * t[0]) >> 8, b = (i * t[2]) >> 8; k->tr[i] = (u8)(imin(r, 31) << 3); k->tb[i] = (u8)(imin(b, 31) << 3); }
            for (int i = 0; i < 64; i++) { int g = (i * t[1]) >> 8; k->tg[i] = (u8)(imin(g, 63) << 2); }
            k->tinted = 1;
        }
    } else {
        k->c0rb = sep_rb(s->c0); k->c0g = sep_g(s->c0);
        k->c1rb = sep_rb(s->c1); k->c1g = sep_g(s->c1);
    }
    s64 Px = px0 * 16 + 8 - tx;
    s64 us = (((s64)mi->a * Px) >> 4) - ((s64)s->X << 16);
    if (us < -(1 << 29)) us = -(1 << 29);
    if (us > (1 << 29)) us = 1 << 29;
    int u = (int)us, Lo = 32767, Hi = -1, nm = 2;
    for (int c = 0; c < ncols; c++, u += mi->a) {
        taps_t t;
        taps_make(&t, u, tdu[0], tdu[1], nt, s->w, 256, sa);
        sepcol_t *q = &sep_col[c];
        q->n = (u8)t.n; q->lo = 32767; q->hi = -1;
        for (int m = 0; m < t.n; m++) {
            q->i[m] = (s16)t.i[m]; q->w[m] = (u16)t.w[m];
            if (t.i[m] < q->lo) q->lo = (s16)t.i[m];
            if (t.i[m] > q->hi) q->hi = (s16)t.i[m];
        }
        if (t.n > nm) nm = t.n;
        if (q->lo < Lo) Lo = q->lo;
        if (q->hi > Hi) Hi = q->hi;
    }
    if (Hi < 0) return;
    for (int c = 0; c < ncols; c++) {
        sepcol_t *q = &sep_col[c];
        int m = 0;
        for (; m < q->n; m++) q->i[m] -= (s16)Lo;
        for (; m < nm; m++) { q->i[m] = 0; q->w[m] = 0; }
    }
    s64 Py0 = py0 * 16 + 8 - ty;
    s64 vs0 = (((s64)mi->d * Py0) >> 4) - ((s64)s->Y << 16);
    int hid[SEP_SLOTS], hc0[SEP_SLOTS], hc1[SEP_SLOTS], rr = 0;
    for (int m = 0; m < SEP_SLOTS; m++) { hid[m] = -1; hc0[m] = hc1[m] = 0; }
    for (int py = py0; py < py1; py++) {
        s64 vv = vs0 + (s64)(py - py0) * mi->d;
        if (vv < -(1 << 29)) vv = -(1 << 29);
        if (vv > (1 << 29)) vv = 1 << 29;
        taps_t t;
        taps_make(&t, (int)vv, tdv[0], tdv[2], nt, s->h, a, sa);
        if (!t.n) continue;
        sepv_t v;
        int n = 0, ca = ncols, cb = 0;
        for (int m = 0; m < t.n; m++) {
            int j = t.i[m], sl = -1;
            for (int q = 0; q < SEP_SLOTS; q++) if (hid[q] == j) { sl = q; break; }
            if (sl < 0) {
                for (;;) {
                    sl = rr; rr = (rr + 1) & (SEP_SLOTS - 1);
                    int busy = 0;
                    for (int q = 0; q < t.n; q++) if (hid[sl] == t.i[q]) busy = 1;
                    if (!busy) break;
                }
                int e0, e1, c0 = 0, c1 = 0;
                if (sep_conv(s, j, Lo, Hi, &e0, &e1)) { sep_hrow(sep_h[sl], ncols, nm, e0, e1, &c0, &c1); sep_unconv(Lo, e0, e1); }
                hid[sl] = j; hc0[sl] = c0; hc1[sl] = c1;
            }
            if (hc1[sl] <= hc0[sl]) continue;
            v.h[n] = sep_h[sl]; v.w[n] = (u32)t.w[m]; n++;
            if (hc0[sl] < ca) ca = hc0[sl];
            if (hc1[sl] > cb) cb = hc1[sl];
        }
        if (!n || cb <= ca) continue;
        u32 *o = put ? put - ca : orow;
        switch (n) {
        case 1: sep_v1(o, ca, cb, &v); break;
        case 2: sep_v2(o, ca, cb, &v); break;
        case 3: sep_v3(o, ca, cb, &v); break;
        default: sep_v4(o, ca, cb, &v);
        }
        sep_put(&fb[py * SW + px0 + ca], o + ca, cb - ca);
        if (put) { rows[py - py0] = (u32)ca | ((u32)cb << 16); put += cb - ca; }
    }
    if (rec) {
        memcpy(rec->key, key, sizeof key);
        rec->len = (u32)(put - rows); rec->stamp = ++sc_tick; rec->ok = 1;
        sc_next = rec->off + rec->len;
    }
}

static void blit_xf(const bsrc_t *s, int a) {
    if (a <= 0 || s->w <= 0 || s->h <= 0) return;
    if (!xf_getinv()) return;
    const xf_t *mi = &xinv;
    int tx = xf.tx + (s->off ? ox * 16 : 0), ty = xf.ty + (s->off ? oy * 16 : 0);
    int dxs[4], dys[4];
    int X0 = s->X * 16, Y0 = s->Y * 16, X1 = (s->X + s->w) * 16, Y1 = (s->Y + s->h) * 16;
    xmap(&xf, X0, Y0, &dxs[0], &dys[0]); xmap(&xf, X1, Y0, &dxs[1], &dys[1]);
    xmap(&xf, X0, Y1, &dxs[2], &dys[2]); xmap(&xf, X1, Y1, &dxs[3], &dys[3]);
    int bx0 = dxs[0], bx1 = dxs[0], by0 = dys[0], by1 = dys[0];
    for (int i = 1; i < 4; i++) { bx0 = imin(bx0, dxs[i]); bx1 = imax(bx1, dxs[i]); by0 = imin(by0, dys[i]); by1 = imax(by1, dys[i]); }
    bx0 += tx - xf.tx; bx1 += tx - xf.tx; by0 += ty - xf.ty; by1 += ty - xf.ty;
    int px0 = imax(cx0, (bx0 >> 4) - 1), px1 = imin(cx1, (bx1 >> 4) + 2);
    int py0 = imax(cy0, (by0 >> 4) - 1), py1 = imin(cy1, (by1 >> 4) + 2);
    if (px0 >= px1 || py0 >= py1) return;

    int foot = (int)imax((int)hyp(mi->a, mi->b), (int)hyp(mi->c, mi->d));
    int nt = foot > 85000 ? 4 : 1;
    int tdu[4] = { 0, 0, 0, 0 }, tdv[4] = { 0, 0, 0, 0 };
    if (nt == 4) {
        for (int k = 0; k < 4; k++) {
            int ddx = (k & 1) ? 4 : -4, ddy = (k & 2) ? 4 : -4;
            tdu[k] = (int)(((s64)mi->a * ddx + (s64)mi->c * ddy) >> 4);
            tdv[k] = (int)(((s64)mi->b * ddx + (s64)mi->d * ddy) >> 4);
        }
    }
    if (mi->b == 0 && mi->c == 0 && s->w <= SEP_MAXW && SEP_ON) { blit_sep(s, a, px0, px1, py0, py1, tx, ty, nt, tdu, tdv); return; }
    int lg = nt == 4 ? 2 : 0;
    int margin = 98304 + imax(iabs(mi->a) + iabs(mi->c), iabs(mi->b) + iabs(mi->d)) / 4;
    int umax = (s->w << 16) + margin, vmax = (s->h << 16) + margin;
    int sh = 6 + lg;
    int kround = 128 << lg;
    for (int py = py0; py < py1; py++) {
        s64 Py = py * 16 + 8 - ty, Px = px0 * 16 + 8 - tx;
        s64 us = (((s64)mi->a * Px + (s64)mi->c * Py) >> 4) - ((s64)s->X << 16);
        s64 vs = (((s64)mi->b * Px + (s64)mi->d * Py) >> 4) - ((s64)s->Y << 16);
        if (us < -(1 << 29)) us = -(1 << 29);
        if (us > (1 << 29)) us = 1 << 29;
        if (vs < -(1 << 29)) vs = -(1 << 29);
        if (vs > (1 << 29)) vs = 1 << 29;
        int u = (int)us, v = (int)vs;
        u16 *d = &fb[py * SW];
        for (int px = px0; px < px1; px++, u += mi->a, v += mi->b) {
            if (u < -margin || v < -margin || u > umax || v > vmax) continue;
            acc_t q = { 0, 0, 0, 0, 0 };
            if (nt == 1) bil_tap(s, u, v, &q);
            else for (int k = 0; k < 4; k++) bil_tap(s, u + tdu[k], v + tdv[k], &q);
            int k = (int)((q.A + (u32)kround) >> (8 + lg));
            if (k <= 0) continue;
            if (k > 255) k = 255;
            k += k >> 7;
            if (a < 256) k = k * a >> 8;
            if (!k) continue;
            u16 c;
            if (s->col) {
                u32 Ai = q.A >> sh;
                if (!Ai) continue;
                u32 inv = rcp24[Ai > 1023 ? 1023 : Ai];
                u32 r = (u32)(((u64)(q.R >> sh) * inv + (1u << 23)) >> 24);
                u32 g = (u32)(((u64)(q.G >> sh) * inv + (1u << 23)) >> 24);
                u32 b = (u32)(((u64)(q.B >> sh) * inv + (1u << 23)) >> 24);
                if (r > 31) r = 31;
                if (g > 63) g = 63;
                if (b > 31) b = 31;
                c = (u16)((r << 11) | (g << 5) | b);
                if (s->tint && c) c = tint565(c, s->tint);
            } else if (s->mx) {
                u32 Ai = q.A >> sh;
                if (!Ai) continue;
                u32 inv = rcp24[Ai > 1023 ? 1023 : Ai];
                u32 t = (u32)(((u64)(q.At >> sh) * inv + (1u << 23)) >> 24);
                if (t > 255) t = 255;
                c = t >= 255 ? s->c1 : t == 0 ? s->c0 : blend(s->c0, s->c1, (int)(t + (t >> 7)));
            } else c = s->c0;
            d[px] = k >= 256 ? c : blend(d[px], c, k);
        }
    }
}

enum { IK_IMG, IK_SOLID, IK_DUO };

static void img_gen(const img_t *im, int x, int y, int px, int py, int sx, int sy, int a,
                    const u16 *tint, int kind, u16 cA, u16 cB, int mode, int smooth) {
    if (!im || sx <= 0 || sy <= 0) return;
    int sc1 = sx == 256 && sy == 256;
    if (kind != IK_DUO ? (im->type != IMG_RGBA && im->type != IMG_MASK) : im->type != IMG_DUO) return;
    if (im->type == IMG_MASK && kind == IK_IMG) return;
    if (im->type == IMG_DUO && kind != IK_DUO) return;
    int general = xcls >= XC_SCALE || ((smooth || im->type == IMG_MASK) && !sc1);
    if (!general) {
        int dx = 0, dy = 0;
        if (xcls == XC_TRANS) { dx = (xf.tx + 8) >> 4; dy = (xf.ty + 8) >> 4; }
        x += dx; y += dy; px += dx; py += dy;
        if (kind == IK_DUO) duo_draw(im, x, y, a, cA, cB);
        else if (im->type == IMG_MASK) mask_draw(im, x, y, a, cA);
        else img_scaled(im, x, y, px, py, sx, sy, a, tint, kind == IK_SOLID, cA, mode);
        return;
    }
    a = a * galpha >> 8;
    if (a <= 0) return;
    gfx_xf_push();
    if (!sc1) { gfx_xf_translate(px * 16, py * 16); gfx_xf_scale(sx * 16, sy * 16); gfx_xf_translate(-px * 16, -py * 16); }
    bsrc_t b;
    b.w = im->w; b.h = im->h; b.X = x + im->x; b.Y = y + im->y;
    b.tint = tint; b.mode = mode; b.off = 1; b.c0 = cA; b.c1 = cA;
    b.al = img_alpha(im); b.mx = NULL; b.col = NULL;
    if (kind == IK_DUO) { b.mx = img_duo_mix(im); b.al = (const u8 *)(im + 1); b.c0 = cB; b.c1 = cA; }
    else if (kind == IK_IMG) { b.col = img_px(im); b.tint = tint; }
    blit_xf(&b, a);
    gfx_xf_pop();
}

void gfx_img(const img_t *im, int x, int y, int a) { img_gen(im, x, y, x, y, 256, 256, a, NULL, IK_IMG, 0, 0, 0, 0); }
void gfx_img_tint(const img_t *im, int x, int y, int a, const u16 *tint) { img_gen(im, x, y, x, y, 256, 256, a, tint, IK_IMG, 0, 0, 0, 0); }
void gfx_img_color(const img_t *im, int x, int y, u16 c, int a) { img_gen(im, x, y, x, y, 256, 256, a, NULL, IK_SOLID, c, 0, 0, 0); }
void gfx_img_duo(const img_t *im, int x, int y, u16 colA, u16 colB, int a) { img_gen(im, x, y, x, y, 256, 256, a, NULL, IK_DUO, colA, colB, 0, 0); }
void gfx_img_scaled(const img_t *im, int x, int y, int px, int py, int sx, int sy, int a, const u16 *tint) {
    img_gen(im, x, y, px, py, sx, sy, a, tint, IK_IMG, 0, 0, 0, 0);
}
void gfx_img_smooth(const img_t *im, int x, int y, int px, int py, int sx, int sy, int a, const u16 *tint) {
    img_gen(im, x, y, px, py, sx, sy, a, tint, IK_IMG, 0, 0, 0, 1);
}
void gfx_sprite(const img_t *im, int x, int y, int px, int py, int sx, int sy, int a, const u16 *tint, int mode) {
    img_gen(im, x, y, px, py, sx, sy, a, tint, IK_IMG, 0, 0, mode, 0);
}
void gfx_img_scaled_color(const img_t *im, int x, int y, int sx, int sy, u16 c, int a) {
    img_gen(im, x, y, x, y, sx, sy, a, NULL, IK_SOLID, c, 0, 0, 0);
}
void gfx_img_rot(const img_t *im, int x, int y, int ang, int s12, int a, const u16 *tint) {
    gfx_xf_push(); gfx_xform_rot(x, y, s12, s12, ang);
    img_gen(im, 0, 0, 0, 0, 256, 256, a, tint, IK_IMG, 0, 0, 0, 0);
    gfx_xf_pop();
}
void gfx_img_rot_color(const img_t *im, int x, int y, int ang, int s12, u16 c, int a) {
    gfx_xf_push(); gfx_xform_rot(x, y, s12, s12, ang);
    img_gen(im, 0, 0, 0, 0, 256, 256, a, NULL, IK_SOLID, c, 0, 0, 0);
    gfx_xf_pop();
}
void gfx_img_rot_duo(const img_t *im, int x, int y, int ang, int s12, u16 colA, u16 colB, int a) {
    gfx_xf_push(); gfx_xform_rot(x, y, s12, s12, ang);
    img_gen(im, 0, 0, 0, 0, 256, 256, a, NULL, IK_DUO, colA, colB, 0, 0);
    gfx_xf_pop();
}

void gfx_plate(const img_t *bg, int sx) {
    sx = iclamp(sx, 0, bg->w - SW);
    const u16 *p = img_px(bg);
    for (int j = 0; j < SH; j++) memcpy(&fb[j * SW], p + j * bg->w + sx, SW * 2);
}

static void text_xf(const font_t *f, const char *s, int x, int y, u16 c, int align, int a, int ls, int dx, int dy) {
    int pen = x * 16;
    if (align == AL_CENTER) pen -= text_w(f, s, ls) / 2;
    else if (align == AL_RIGHT) pen -= text_w(f, s, ls);
    while (*s) {
        int pp = pen + 2;
        const glyph_t *g = glyph_of(f, utf8_next(&s), (pp & 15) >> 2);
        if (g->w && g->h) {
            bsrc_t b;
            b.col = NULL; b.mx = NULL; b.al = (const u8 *)f + g->off;
            b.w = g->w; b.h = g->h; b.X = (pp >> 4) + g->ox + dx; b.Y = y + g->oy + dy;
            b.c0 = b.c1 = c; b.tint = NULL; b.mode = 0; b.off = 0;
            blit_xf(&b, a);
        }
        pen += g->adv + ls;
    }
}

static void text_gen(const font_t *f, const char *s, int x, int y, u16 c, int align, int a, int ls, int dx, int dy) {
    if (xcls >= XC_SCALE) text_xf(f, s, x, y, c, align, a, ls, dx, dy);
    else if (xcls == XC_TRANS) text_at(f, s, x - ox, y - oy + ((xf.ty + 8) >> 4), c, align, a, ls, dx, dy, xf.tx);
    else text_at(f, s, x - ox, y - oy, c, align, a, ls, dx, dy, 0);
}

void text(const font_t *f, const char *s, int x, int y, u16 c, int align, int a, int ls) {
    a = a * galpha >> 8;
    if (a <= 0 || !f) return;
    text_gen(f, s, x, y, c, align, a, ls, 0, 0);
}

typedef struct { s8 dx, dy; u8 k; } stamp_t;
#define ST_MAX 48
#define GO_SLOTS 128
#define GO_PX 1280
#define GO_NZ 4096
typedef struct { const glyph_t *g; int var; u8 px[GO_PX]; } go_t;
static go_t go_cache[GO_SLOTS];
static u16 go_idx[GO_NZ];
static u8 go_val[GO_NZ];

static int stamps_stroke(int sw2, stamp_t *st, int *R) {
    int r4 = sw2 * 4, n = 0;
    *R = 0;
    for (int dy = -3; dy <= 3; dy++) for (int dx = -3; dx <= 3; dx++) {
        if (!dx && !dy) continue;
        int d = (int)isqrt((u32)((dx * dx + dy * dy) * 256));
        int k = r4 + 8 - d;
        if (k <= 0) continue;
        st[n].dx = (s8)dx; st[n].dy = (s8)dy; st[n].k = (u8)(k >= 16 ? 16 : k); n++;
        *R = imax(*R, imax(iabs(dx), iabs(dy)));
    }
    return n;
}
static int stamps_outline(stamp_t *st, int *R) {
    static const s8 off[][2] = { {-2,0},{2,0},{0,-2},{0,2},{-1,-1},{1,-1},{-1,1},{1,1},{-2,-1},{2,-1},{-2,1},{2,1},{-1,-2},{1,-2},{-1,2},{1,2} };
    for (int i = 0; i < 16; i++) { st[i].dx = off[i][0]; st[i].dy = off[i][1]; st[i].k = 16; }
    *R = 2;
    return 16;
}

static const u8 *go_get(const glyph_t *g, const u8 *bits, int var, const stamp_t *st, int ns, int R, int *mw, int *mh) {
    int w = g->w, h = g->h, W = w + 2 * R, H = h + 2 * R, n = W * H;
    if (w * h > GO_NZ) return NULL;
    go_t *e = &go_cache[((((u32)(unsigned long)g >> 3) * 2654435761u + (u32)var * 40503u) >> 25) & (GO_SLOTS - 1)];
    *mw = W; *mh = H;
    if (e->g == g && e->var == var) return e->px;
    u8 *m;
    if (n <= GO_PX) { e->g = g; e->var = var; m = e->px; }
    else if (n <= (int)sizeof covbuf) m = covbuf;
    else return NULL;
    memset(m, 0, (unsigned)n);
    int nz = 0;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        int k = bits[j * w + i];
        if (k) { go_idx[nz] = (u16)((j + R) * W + i + R); go_val[nz] = (u8)k; nz++; }
    }
    for (int t = 0; t < ns; t++) {
        int off = st[t].dy * W + st[t].dx, kk = st[t].k;
        for (int q = 0; q < nz; q++) {
            int k = go_val[q], al = ((k + (k >> 7)) * kk) >> 4;
            u8 *px = m + go_idx[q] + off;
            int cv = *px;
            *px = (u8)(cv + (((255 - cv) * al + 128) >> 8));
        }
    }
    return m;
}

#ifdef TAMA_HOST
void gfx_outline_flush(void) { memset(go_cache, 0, sizeof go_cache); }
#endif

static void gm_draw(const u8 *m, int mw, int mh, int X, int Y, u16 c, int a) {
    for (int j = imax(Y, cy0); j < imin(Y + mh, cy1); j++) {
        const u8 *b = m + (j - Y) * mw - X;
        u16 *d = &fb[j * SW];
        for (int i = imax(X, cx0); i < imin(X + mw, cx1); i++) {
            int k = b[i];
            if (!k) continue;
            k = (k + (k >> 7)) * a >> 8;
            d[i] = k >= 256 ? c : blend(d[i], c, k);
        }
    }
}

static void outline_str(const font_t *f, const char *s, int pen, int y, int ls, const stamp_t *st, int ns, int R, int var,
                        u16 oc, int a, int dev) {
    if (!ns) return;
    while (*s) {
        int pp = pen + 2;
        const glyph_t *g = glyph_of(f, utf8_next(&s), (pp & 15) >> 2);
        if (g->w && g->h) {
            int mw, mh;
            const u8 *m = go_get(g, (const u8 *)f + g->off, var, st, ns, R, &mw, &mh);
            int X = (pp >> 4) + g->ox - R, Y = y + g->oy - R;
            if (m && dev) gm_draw(m, mw, mh, X, Y, oc, a);
            else if (m) {
                bsrc_t b;
                b.col = NULL; b.mx = NULL; b.al = m;
                b.w = mw; b.h = mh; b.X = X; b.Y = Y;
                b.c0 = b.c1 = oc; b.tint = NULL; b.mode = 0; b.off = 0;
                blit_xf(&b, a);
            }
        }
        pen += g->adv + ls;
    }
}

void text_outline(const font_t *f, const char *s, int x, int y, u16 c, u16 oc, int align, int a) {
    a = a * galpha >> 8;
    if (a <= 0 || !f) return;
    stamp_t st[ST_MAX];
    int R, ns = stamps_outline(st, &R);
    int pen = x * 16;
    if (align == AL_CENTER) pen -= text_w(f, s, 0) / 2;
    else if (align == AL_RIGHT) pen -= text_w(f, s, 0);
    if (xcls >= XC_SCALE) outline_str(f, s, pen, y, 0, st, ns, R, 200, oc, a, 0);
    else if (xcls == XC_TRANS) outline_str(f, s, pen + xf.tx, y + ((xf.ty + 8) >> 4), 0, st, ns, R, 200, oc, a, 1);
    else outline_str(f, s, pen, y, 0, st, ns, R, 200, oc, a, 1);
    text_gen(f, s, x, y, c, align, a, 0, 0, 0);
}

void text_q(const font_t *f, const char *s, int xq, int yq, u16 c, int a, int ls) {
    a = a * galpha >> 8;
    if (a <= 0 || !f) return;
    if (xcls <= XC_TRANS) {
        int pen = xq + xf.tx, y = (yq + xf.ty + 8) >> 4;
        text_at(f, s, -ox, y - oy, c, AL_LEFT, a, ls, 0, 0, pen);
    } else {
        xf_t save = xf;
        xf_translate(&xf, xq & 15, yq & 15); xf_classify();
        text_xf(f, s, xq >> 4, yq >> 4, c, AL_LEFT, a, ls, 0, 0);
        xf = save; xf_classify();
    }
}
void text_stroke_q(const font_t *f, const char *s, int xq, int yq, u16 c, u16 oc, int sw2, int a, int ls) {
    a = a * galpha >> 8;
    if (a <= 0 || !f) return;
    stamp_t st[ST_MAX];
    int R, ns = stamps_stroke(sw2, st, &R);
    if (xcls <= XC_TRANS) outline_str(f, s, xq + xf.tx, ((yq + xf.ty + 8) >> 4), ls, st, ns, R, 1 + sw2, oc, a, 1);
    else {
        xf_t save = xf;
        xf_translate(&xf, xq & 15, yq & 15); xf_classify();
        outline_str(f, s, (xq >> 4) * 16, yq >> 4, ls, st, ns, R, 1 + sw2, oc, a, 0);
        xf = save; xf_classify();
    }
    int ga = galpha; galpha = 256; text_q(f, s, xq, yq, c, a, ls); galpha = ga;
}
int gfx_xf_snap(int *xq, int *yq) {
    if (xcls == XC_FULL || xf.a <= 0 || xf.d <= 0) return 0;
    if (xcls <= XC_TRANS) {
        int dx = *xq + xf.tx, dy = *yq + xf.ty;
        *xq += ((dx + 8) & ~15) - dx; *yq += ((dy + 8) & ~15) - dy;
        return 1;
    }
    int dx = (int)(((s64)xf.a * *xq + 32768) >> 16) + xf.tx, dy = (int)(((s64)xf.d * *yq + 32768) >> 16) + xf.ty;
    *xq = (int)(((s64)(((dx + 8) & ~15) - xf.tx) << 16) / xf.a);
    *yq = (int)(((s64)(((dy + 8) & ~15) - xf.ty) << 16) / xf.d);
    return 1;
}

#define PS_MAX 24
#define PS_ROWS 160
static const img_t *ps_tile;
static u8 ps_n[PS_ROWS];
static u8 ps_s[PS_ROWS][PS_MAX], ps_l[PS_ROWS][PS_MAX];
static int ps_prep(const img_t *tile) {
    if (ps_tile == tile) return 1;
    int tw = tile->w, th = tile->h;
    if (th > PS_ROWS || tw > 255) return 0;
    const u8 *cov = (const u8 *)(tile + 1);
    for (int y = 0; y < th; y++) {
        const u8 *r = cov + y * tw;
        int n = 0;
        for (int x = 0; x < tw;) {
            if (!r[x]) { x++; continue; }
            int x1 = x + 1;
            while (x1 < tw && r[x1]) x1++;
            if (n == PS_MAX) { n = 255; break; }
            ps_s[y][n] = (u8)x; ps_l[y][n] = (u8)(x1 - x); n++;
            x = x1;
        }
        ps_n[y] = (u8)n;
    }
    ps_tile = tile;
    return 1;
}

void gfx_pattern(const img_t *tile, int px, int py, u16 patA, u16 patB, int a) {
    a = a * galpha >> 8;
    if (a <= 0 || !tile || tile->type != IMG_MASK || tile->w <= 0 || tile->h <= 0) return;
    int tw = tile->w, th = tile->h;
    const u8 *cov = (const u8 *)(tile + 1);
    int tx0 = (cx0 - px) % tw; if (tx0 < 0) tx0 += tw;
    int ty = (cy0 - py) % th; if (ty < 0) ty += th;
    if (a >= 256) {
        u16 lut[256];
        for (int k = 0; k < 256; k++) lut[k] = k == 0 ? patA : k == 255 ? patB : blend(patA, patB, k + (k >> 7));
        for (int y = cy0; y < cy1; y++) {
            const u8 *row = cov + ty * tw;
            u16 *d = &fb[y * SW];
            for (int x = cx0, tx = tx0; x < cx1; tx = 0) {
                int run = imin(tw - tx, cx1 - x);
                const u8 *r = row + tx;
                for (int i = 0; i < run; i++) d[x + i] = lut[r[i]];
                x += run;
            }
            if (++ty >= th) ty = 0;
        }
        return;
    }
    u32 sb = (patB | ((u32)patB << 16)) & 0x07E0F81Fu;
    u8 k5t[256];
    for (int k = 0; k < 256; k++) { int kk = k ? (k + (k >> 7)) * a >> 8 : 0; k5t[k] = (u8)(kk ? (kk + 4) >> 3 : 0); }
    u32 sbk[33];
    for (int k = 0; k <= 32; k++) sbk[k] = sb * (u32)k;
    blend_prep(patA, a, cx1 - cx0 >= 64);
    int spans = ps_prep(tile);
#define PAT2(q, kk) do { u32 k5 = k5t[kk]; if (k5) { u32 v = *(q), p = (v | (v << 16)) & 0x07E0F81Fu; \
                         p = ((p * (32 - k5) + sbk[k5]) >> 5) & 0x07E0F81Fu; *(q) = (u16)(p | (p >> 16)); } } while (0)
    for (int y = cy0; y < cy1; y++) {
        const u8 *row = cov + ty * tw;
        u16 *d = &fb[y * SW];
        if (cx1 > cx0) blend_run(d + cx0, cx1 - cx0, patA, a);
        if (spans && ps_n[ty] != 255) {
            int n = ps_n[ty];
            for (int X = cx0 - tx0; X < cx1; X += tw)
                for (int k = 0; k < n; k++) {
                    int s0 = X + ps_s[ty][k], s1 = s0 + ps_l[ty][k];
                    if (s0 < cx0) s0 = cx0;
                    if (s1 > cx1) s1 = cx1;
                    const u8 *r = row - X;
                    for (int i = s0; i < s1; i++) PAT2(d + i, r[i]);
                }
            if (++ty >= th) ty = 0;
            continue;
        }
        for (int x = cx0, tx = tx0; x < cx1; tx = 0) {
            int run = imin(tw - tx, cx1 - x);
            const u8 *r = row + tx;
            u16 *q = d + x;
            for (int i = 0; i < run; i++) if (r[i]) PAT2(q + i, r[i]);
            x += run;
        }
        if (++ty >= th) ty = 0;
    }
#undef PAT2
}

void gfx_vgrad(int x, int y, int w, int h, u16 c0, u16 c1, int a) {
    a = a * galpha >> 8;
    if (a <= 0 || h <= 0) return;
    for (int j = imax(y, cy0); j < imin(y + h, cy1); j++) {
        int t = h > 1 ? (j - y) * 256 / (h - 1) : 0;
        u16 c = blend(c0, c1, iclamp(t, 0, 256));
        span(x, x + w, j, c, a);
    }
}

void gfx_letterbox(int h_q4, u16 c, int a) {
    if (h_q4 <= 0) return;
    rrect_raw(0, 0, Q(SW), h_q4, 0, c, a);
    rrect_raw(0, Q(SH) - h_q4, Q(SW), h_q4, 0, c, a);
}
void gfx_flash(u16 c, int a) { fill_raw(0, 0, SW, SH, c, a); }

#ifdef TAMA_HOST
#define PRESENT_CALL_PX 64
#else
#define PRESENT_CALL_PX 1024
#endif
#define PR_MAXRUNS 6
#define PR_MAXOPEN 32
typedef struct { int x0, x1, y0, y1, hot; } prect_t;

#define PR_MAXRECTS 64
static u16 pr_list[PR_MAXRECTS][4];
static int pr_n;

static int emit_rect(const prect_t *r) {
    int x0 = r->x0, y0 = r->y0, x1 = r->x1, y1 = r->y1;
    if (pr_n == PR_MAXRECTS) {
        u16 *l = pr_list[pr_n - 1];
        x0 = imin(x0, l[0]); y0 = imin(y0, l[1]); x1 = imax(x1, l[0] + l[2]); y1 = imax(y1, l[1] + l[3]);
        pr_n--;
    }
    int w = x1 - x0, h = y1 - y0;
    for (int j = y0; j < y1; j++) memcpy(&front[j * SW + x0], &fb[j * SW + x0], (unsigned)w * 2);
    pr_list[pr_n][0] = (u16)x0; pr_list[pr_n][1] = (u16)y0; pr_list[pr_n][2] = (u16)w; pr_list[pr_n][3] = (u16)h;
    pr_n++;
    return r->x1 - r->x0 > 0 ? (r->x1 - r->x0) * (r->y1 - r->y0) : 0;
}

#ifndef TAMA_HOST
#define PRESENT_FLIP 1
#endif

void gfx_keep(void) {
#ifdef PRESENT_FLIP
    memcpy(fb, front, SW * SH * 2);
#endif
}

int gfx_present(int force) {
    int sent = 0, nopen = 0;
    PROF("pres_wait", 0, plat_present_wait());
#ifdef PRESENT_FLIP
    (void)force; (void)nopen; (void)sent;
    { u16 *t = fb; fb = front; front = t; }
    pr_list[0][0] = 0; pr_list[0][1] = 0; pr_list[0][2] = SW; pr_list[0][3] = SH; pr_n = 1;
    PROF("pres_kick", 0, plat_present_rects(front, (const u16 (*)[4])pr_list, pr_n));
    return SW * SH;
#endif
    pr_n = 0;
#if TAMA_DBG
    u32 pt0 = plat_us();
#endif
    prect_t open[PR_MAXOPEN];
    for (int by = 0; by <= SH; by += 8) {
        int run[PR_MAXRUNS][2], nr = 0;
        if (by < SH) {
            u64 mask = 0;
            if (force) mask = ((u64)1 << (SW / 8)) - 1;
            else {
                for (int j = by; j < by + 8; j++) {
                    const u32 *a = (const u32 *)&fb[j * SW], *b = (const u32 *)&front[j * SW];
                    for (int t = 0; t < SW / 8; t++) {
                        if ((mask >> t) & 1) continue;
                        const u32 *pa = a + t * 4, *pb = b + t * 4;
                        if ((pa[0] ^ pb[0]) | (pa[1] ^ pb[1]) | (pa[2] ^ pb[2]) | (pa[3] ^ pb[3])) mask |= (u64)1 << t;
                    }
                }
            }
            int t = 0, ntl = SW / 8;
            while (t < ntl) {
                if (!((mask >> t) & 1)) { t++; continue; }
                int s0 = t;
                while (t < ntl && ((mask >> t) & 1)) t++;
                int e = t;
                if (nr > 0 && (s0 - run[nr - 1][1]) * 8 * 8 <= PRESENT_CALL_PX) run[nr - 1][1] = e;
                else if (nr < PR_MAXRUNS) { run[nr][0] = s0; run[nr][1] = e; nr++; }
                else run[nr - 1][1] = e;
            }
        }
        for (int i = 0; i < nopen; i++) open[i].hot = 0;
        for (int r = 0; r < nr; r++) {
            int rx0 = run[r][0] * 8, rx1 = run[r][1] * 8, hit = -1;
            for (int i = 0; i < nopen && hit < 0; i++) {
                prect_t *o = &open[i];
                if (o->hot || o->y1 != by) continue;
                if (o->x0 == rx0 && o->x1 == rx1) hit = i;
                else if (rx0 < o->x1 && o->x0 < rx1) {
                    int ux0 = imin(o->x0, rx0), ux1 = imax(o->x1, rx1);
                    int extra = (ux1 - ux0) * (o->y1 - o->y0 + 8) - (o->x1 - o->x0) * (o->y1 - o->y0) - (rx1 - rx0) * 8;
                    if (extra <= PRESENT_CALL_PX) { o->x0 = ux0; o->x1 = ux1; hit = i; }
                }
            }
            if (hit >= 0) { open[hit].y1 = by + 8; open[hit].hot = 1; }
            else if (nopen < PR_MAXOPEN) { open[nopen].x0 = rx0; open[nopen].x1 = rx1; open[nopen].y0 = by; open[nopen].y1 = by + 8; open[nopen].hot = 1; nopen++; }
        }
        int k = 0;
        for (int i = 0; i < nopen; i++) {
            if (open[i].hot) open[k++] = open[i];
            else sent += emit_rect(&open[i]);
        }
        nopen = k;
    }
#ifndef TAMA_HOST
    if (pr_n > 1) {
        int x0 = SW, y0 = SH, x1 = 0, y1 = 0;
        for (int i = 0; i < pr_n; i++) {
            x0 = imin(x0, pr_list[i][0]); y0 = imin(y0, pr_list[i][1]);
            x1 = imax(x1, pr_list[i][0] + pr_list[i][2]); y1 = imax(y1, pr_list[i][1] + pr_list[i][3]);
        }
        pr_list[0][0] = (u16)x0; pr_list[0][1] = (u16)y0; pr_list[0][2] = (u16)(x1 - x0); pr_list[0][3] = (u16)(y1 - y0);
        pr_n = 1;
    }
#endif
    dbg_prof("pres_cmp", 0, plat_us() - pt0);
    PROF("pres_kick", 0, plat_present_rects(front, (const u16 (*)[4])pr_list, pr_n));
    return sent;
}

#ifdef TAMA_HOST
#define BAND 8
int gfx_present_legacy(int force) {
    int sent = 0;
    int run_y0 = -1, run_x0 = SW, run_x1 = 0;
    for (int by = 0; by <= SH; by += BAND) {
        int bx0 = SW, bx1 = 0;
        if (by < SH) {
            for (int j = by; j < by + BAND; j++) {
                const u32 *a = (const u32 *)&fb[j * SW], *b = (const u32 *)&front[j * SW];
                if (force) { bx0 = 0; bx1 = SW; break; }
                int l = 0, r = SW / 2 - 1;
                while (l <= r && a[l] == b[l]) l++;
                if (l > r) continue;
                while (a[r] == b[r]) r--;
                if (l * 2 < bx0) bx0 = l * 2;
                if (r * 2 + 2 > bx1) bx1 = r * 2 + 2;
            }
        }
        if (bx1 > bx0) {
            if (run_y0 < 0) run_y0 = by;
            if (bx0 < run_x0) run_x0 = bx0;
            if (bx1 > run_x1) run_x1 = bx1;
        } else if (run_y0 >= 0) {
            int h = by - run_y0, w = run_x1 - run_x0;
            plat_present(fb, run_x0, run_y0, w, h);
            for (int j = run_y0; j < by; j++) memcpy(&front[j * SW + run_x0], &fb[j * SW + run_x0], w * 2);
            sent += w * h;
            run_y0 = -1; run_x0 = SW; run_x1 = 0;
        }
    }
    return sent;
}
#endif
