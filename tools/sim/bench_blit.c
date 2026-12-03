#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include "../../payload/os/gfx.c"

void plat_present(const u16 *p, int x, int y, int w, int h) { (void)p; (void)x; (void)y; (void)w; (void)h; }
void plat_present_rects(const u16 *fb, const u16 (*r)[4], int n) { (void)fb; (void)r; (void)n; }
void plat_present_wait(void) {}
u32 plat_us(void) { return (u32)(clock() * (1000000.0 / CLOCKS_PER_SEC)); }
void dbg_prof(const char *name, int idx, u32 us) { (void)name; (void)idx; (void)us; }

static u16 fbA[SW * SH], fbB[SW * SH], bgfb[SW * SH];
static u32 sprbuf[(sizeof(img_t) + 130 * 150 * 3 + 8) / 4 + 1], maskbuf[1024], duobuf[1024];

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static double ideal_store[SW * SH * 3], idbg[SW * SH * 3];
static int ptx = Q(160.3), pty = Q(200.6);
static u32 rng = 12345;
static u32 brnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

static img_t *make_sprite(void) {
    img_t *im = (img_t *)sprbuf;
    int w = 130, h = 150;
    im->type = IMG_RGBA; im->w = w; im->h = h; im->x = -65; im->y = -140; im->flags = 0;
    u16 *px = (u16 *)(im + 1);
    u8 *al = (u8 *)(px + w * h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        double dx = (x - 65) / 55.0, dy = (y - 72) / 62.0, r = sqrt(dx * dx + dy * dy);
        double sx = (x - 65) / 60.0, sy = (y - 140) / 8.0, sr = sqrt(sx * sx + sy * sy);
        u16 c = 0; int a = 0;
        if (r < 1.0) {
            a = r > 0.93 ? (int)((1.0 - r) / 0.07 * 255) : 255;
            int rr = 20 + (int)(200 * (1 - r)) + (brnd() & 7), gg = 90 + (y >> 1) + (brnd() & 7), bb = 60 + (x >> 1);
            c = (u16)(((rr & 255) >> 3 << 11) | ((gg & 255) >> 2 << 5) | ((bb & 255) >> 3));
            if (r > 0.9) c = (u16)(0x2104 + ((x & 3) << 5));
            if ((x / 6 + y / 6) % 11 == 0) c = (u16)(brnd() | 1);
        } else if (sr < 1.0) { a = (int)((1.0 - sr) * 110); c = 0; }
        px[y * w + x] = c; al[y * w + x] = (u8)a;
    }
    return im;
}
static img_t *make_mask(void) {
    img_t *im = (img_t *)maskbuf;
    im->type = IMG_MASK; im->w = 10; im->h = 12; im->x = 0; im->y = 0; im->flags = 0;
    u8 *al = (u8 *)(im + 1);
    for (int y = 0; y < 12; y++) for (int x = 0; x < 10; x++) {
        double d = fabs(sqrt((x - 4.5) * (x - 4.5) / 16.0 + (y - 5.5) * (y - 5.5) / 25.0) - 0.8);
        int a = (int)(255 * (1 - d * 2.2)); al[y * 10 + x] = (u8)(a < 0 ? 0 : a > 255 ? 255 : a);
    }
    return im;
}
static img_t *make_duo(void) {
    img_t *im = (img_t *)duobuf;
    im->type = IMG_DUO; im->w = 32; im->h = 32; im->x = -16; im->y = -16; im->flags = 0;
    u8 *al = (u8 *)(im + 1), *mx = al + 32 * 32;
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
        double r = sqrt((x - 15.5) * (x - 15.5) + (y - 15.5) * (y - 15.5));
        int a = (int)((13 - r) * 200); al[y * 32 + x] = (u8)(a < 0 ? 0 : a > 255 ? 255 : a);
        mx[y * 32 + x] = (u8)(x * 8);
    }
    return im;
}

typedef struct { const char *name; int kind; img_t *im; int sx, sy; int mode; int tint; int a; int x, y; u16 col; } cs_t;
static const u16 tintv[3] = { 230, 256, 300 };

static void draw(const cs_t *c) {
    gfx_xf_reset();
    gfx_xform(ptx, pty, c->sx, c->sy);
    switch (c->kind) {
    case 0: gfx_sprite(c->im, 0, 0, 0, 0, 256, 256, c->a, c->tint ? tintv : NULL, c->mode); break;
    case 1: gfx_img_color(c->im, c->x, c->y, c->col ? c->col : RGB(0x203040), c->a); break;
    case 2: gfx_img_duo(c->im, c->x, c->y, RGB(0xFFC040), RGB(0x2060A0), c->a); break;
    }
    gfx_xf_reset();
}

static void ideal(const cs_t *c, u16 *out) {
    gfx_xf_push();
    gfx_xf_reset();
    gfx_xform(ptx, pty, c->sx, c->sy);
    xf_getinv();
    const xf_t *mi = &xinv;
    const img_t *im = c->im;
    int w = im->w, h = im->h, X = im->x + c->x, Y = im->y + c->y;
    const u16 *col = im->type == IMG_RGBA ? img_px(im) : NULL;
    const u8 *al = im->type == IMG_DUO ? (const u8 *)(im + 1) : img_alpha(im), *mx = im->type == IMG_DUO ? img_duo_mix(im) : NULL;
    int foot = (int)imax((int)hyp(mi->a, mi->b), (int)hyp(mi->c, mi->d));
    int nt = foot > 85000 ? 4 : 1;
    u16 solid = c->col ? c->col : RGB(0x203040), cA = RGB(0xFFC040), cB = RGB(0x2060A0);
    for (int py = 0; py < SH; py++) for (int px = 0; px < SW; px++) {
        double u0 = ((double)mi->a * (px * 16 + 8 - xf.tx) / 16.0 - (double)X * 65536) / 65536.0;
        double v0 = ((double)mi->d * (py * 16 + 8 - xf.ty) / 16.0 - (double)Y * 65536) / 65536.0;
        double du = mi->a / 65536.0 / 4, dv = mi->d / 65536.0 / 4;
        double A = 0, P[3] = { 0, 0, 0 };
        int ns = nt == 4 ? 4 : 1;
        for (int s = 0; s < ns; s++) {
            double u = u0 - 0.5 + (nt == 4 ? ((s & 1) ? du : -du) : 0), v = v0 - 0.5 + (nt == 4 ? ((s & 2) ? dv : -dv) : 0);
            int i0 = (int)floor(u), j0 = (int)floor(v);
            double fx = u - i0, fy = v - j0;
            for (int q = 0; q < 4; q++) {
                int i = i0 + (q & 1), j = j0 + (q >> 1);
                double wgt = ((q & 1) ? fx : 1 - fx) * ((q >> 1) ? fy : 1 - fy);
                if (i < 0 || i >= w || j < 0 || j >= h) continue;
                int idx = j * w + i;
                double a = al[idx] / 255.0;
                if (!a) continue;
                double cc[3];
                if (col) {
                    u16 p = col[idx];
                    if ((c->mode == 1 && !p) || (c->mode == 2 && p)) continue;
                    double r = p >> 11, g = (p >> 5) & 63, b = p & 31;
                    if (c->tint) { r = imin((int)(r * tintv[0]) >> 8, 31); g = imin((int)(g * tintv[1]) >> 8, 63); b = imin((int)(b * tintv[2]) >> 8, 31); }
                    cc[0] = r; cc[1] = g; cc[2] = b;
                } else {
                    u16 c0 = mx ? cB : solid, c1 = cA;
                    double t = mx ? mx[idx] / 255.0 : 0;
                    double r0 = c0 >> 11, g0 = (c0 >> 5) & 63, b0 = c0 & 31, r1 = c1 >> 11, g1 = (c1 >> 5) & 63, b1 = c1 & 31;
                    cc[0] = r0 + (r1 - r0) * t; cc[1] = g0 + (g1 - g0) * t; cc[2] = b0 + (b1 - b0) * t;
                }
                A += wgt * a;
                for (int k = 0; k < 3; k++) P[k] += wgt * a * cc[k];
            }
        }
        A /= ns; for (int k = 0; k < 3; k++) P[k] /= ns;
        double f = c->a / 256.0, kap = A * f;
        double *dc = &idbg[(py * SW + px) * 3], o[3];
        for (int k = 0; k < 3; k++) o[k] = dc[k] * (1 - kap) + P[k] * f;
        for (int k = 0; k < 3; k++) ideal_store[(py * SW + px) * 3 + k] = o[k];
        out[py * SW + px] = (u16)(((int)(o[0] + 0.5) << 11) | ((int)(o[1] + 0.5) << 5) | (int)(o[2] + 0.5));
    }
    gfx_xf_pop();
}
static void bg_init(void) {
    for (int i = 0; i < SW * SH; i++) {
        u16 v = (u16)(((i * 7) & 31) << 11 | ((i * 13 + (i >> 8)) & 63) << 5 | ((i * 5) & 31));
        bgfb[i] = v;
        idbg[i * 3] = v >> 11; idbg[i * 3 + 1] = (v >> 5) & 63; idbg[i * 3 + 2] = v & 31;
    }
}
typedef struct { long n; double mx[3], sum[3], sg[3]; } err_t;
static void err_add(err_t *e, const double *ideal_px, u16 out) {
    int o[3] = { out >> 11, (out >> 5) & 63, out & 31 };
    e->n++;
    for (int k = 0; k < 3; k++) { double d = o[k] - ideal_px[k]; if (fabs(d) > e->mx[k]) e->mx[k] = fabs(d); e->sum[k] += fabs(d); e->sg[k] += d; }
}
static void err_print(const char *tag, const err_t *e) {
    long n = e->n ? e->n : 1;
    printf("   %-4s vs exact %6ld px  max err R%.2f G%.2f B%.2f  mean|err| R%.3f G%.3f B%.3f  mean signed R%+.3f G%+.3f B%+.3f\n", tag, e->n,
           e->mx[0], e->mx[1], e->mx[2], e->sum[0] / n, e->sum[1] / n, e->sum[2] / n, e->sg[0] / n, e->sg[1] / n, e->sg[2] / n);
}
static void accuracy(const cs_t *c, int sep, err_t *e) {
    bg_init();
    u16 tmp[SW * SH];
    ideal(c, tmp);
    memcpy(fb, bgfb, sizeof bgfb);
    gfx_sep_off = !sep;
    draw(c);
    memset(e, 0, sizeof *e);
    for (int i = 0; i < SW * SH; i++)
        if (fb[i] != bgfb[i] || fabs(ideal_store[i * 3] - (bgfb[i] >> 11)) > 1e-9 || fabs(ideal_store[i * 3 + 1] - ((bgfb[i] >> 5) & 63)) > 1e-9) err_add(e, &ideal_store[i * 3], fb[i]);
}

static void chain_accuracy(void) {
    static const int off[][2] = { {-2,0},{2,0},{0,-2},{0,2},{-1,-1},{1,-1},{-1,1},{1,1},{-2,-1},{2,-1},{-2,1},{2,1},{-1,-2},{1,-2},{-1,2},{1,2},{0,0} };
    img_t *m = make_mask();
    printf("outlined glyph, 17 blended passes @1.5\n");
    for (int sep = 0; sep < 2; sep++) {
        bg_init();
        memcpy(fb, bgfb, sizeof bgfb);
        gfx_sep_off = !sep;
        u16 tmp[SW * SH];
        for (int p = 0; p < 17; p++) {
            cs_t c = { "chain", 1, m, XF_S(1.5), XF_S(1.5), 0, 0, 256, off[p][0], off[p][1], p == 16 ? RGB(0xFFFFFF) : RGB(0x5B3A1E) };
            ideal(&c, tmp);
            memcpy(idbg, ideal_store, sizeof idbg);
            draw(&c);
        }
        err_t e = { 0 };
        for (int i = 0; i < SW * SH; i++) if (fb[i] != bgfb[i]) err_add(&e, &ideal_store[i * 3], fb[i]);
        err_print(sep ? "new" : "old", &e);
    }
}

static u32 frng = 99;
static u32 fr(void) { frng ^= frng << 13; frng ^= frng >> 17; frng ^= frng << 5; return frng; }
static img_t *fuzz_img(int kind, int w, int h) {
    static u32 buf[(sizeof(img_t) + 512 * 200 * 3 + 64) / 4];
    img_t *im = (img_t *)buf;
    memset(buf, 0, sizeof buf);
    im->type = kind == 0 ? IMG_RGBA : kind == 1 ? IMG_MASK : IMG_DUO; im->w = (u16)w; im->h = (u16)h; im->x = (s16)(-(int)(fr() % 40)); im->y = (s16)(-(int)(fr() % 40)); im->flags = 0;
    u8 *p = (u8 *)(im + 1);
    int n = w * h;
    if (kind == 0) { u16 *c = (u16 *)p; u8 *a = (u8 *)(c + n); for (int i = 0; i < n; i++) { c[i] = (fr() & 7) ? (u16)fr() : 0; u32 r = fr(); a[i] = (u8)(r & 3 ? (r >> 8) : (r & 4 ? 255 : 0)); } }
    else if (kind == 1) { for (int i = 0; i < n; i++) { u32 r = fr(); p[i] = (u8)(r & 3 ? (r >> 8) : 0); } }
    else { for (int i = 0; i < 2 * n; i++) { u32 r = fr(); p[i] = (u8)(r & 3 ? (r >> 8) : (r & 4 ? 255 : 0)); } }
    return im;
}
static void fuzz(int rounds) {
    static u16 ref[SW * SH];
    int hist[8] = { 0 }, worst = 0, bad = 0;
    long diffpx = 0;
    double exact_worst[2] = { 0, 0 }, exact_sum[2] = { 0, 0 };
    int exact_n[2] = { 0, 0 };
    for (int r = 0; r < rounds; r++) {
        int kind = (int)(fr() % 3), w = 1 + (int)(fr() % (fr() & 1 ? 40 : 200)), h = 1 + (int)(fr() % (fr() & 1 ? 40 : 190));
        if (fr() % 50 == 0) w = 512;
        img_t *im = fuzz_img(kind, w, h);
        int sx = (int)(fr() % 9000) + 200, sy = (int)(fr() % 9000) + 200;
        if (fr() & 1) sx = -sx;
        if (fr() & 1) sy = -sy;
        if (!(fr() % 8)) { sx = sx / 40; sy = sy / 40; if (!sx) sx = 3; if (!sy) sy = 3; }
        cs_t c = { "fuzz", kind == 0 ? 0 : kind == 1 ? 1 : 2, im, sx, sy, (int)(fr() % 3), (int)(fr() & 1), 40 + (int)(fr() % 217), (int)(fr() % 50) - 25, (int)(fr() % 50) - 25, (u16)(fr() | 1) };
        int clip = fr() % 3 == 0, cxx = (int)(fr() % 200), cyy = (int)(fr() % 150), cw = 10 + (int)(fr() % 200), ch = 10 + (int)(fr() % 150);
        int offx = !(fr() % 4) ? (int)(fr() % 41) - 20 : 0, offy = !(fr() % 4) ? (int)(fr() % 41) - 20 : 0;
        bg_init();
        ptx = Q(30 + (int)(fr() % 260)) + (int)(fr() % 16); pty = Q(20 + (int)(fr() % 200)) + (int)(fr() % 16);
        int plain = !clip && !offx && !offy && r < 600 && abs(sx) >= 400 && abs(sy) >= 400;
        if (plain) { u16 tmp[SW * SH]; ideal(&c, tmp); }
        for (int sep = 0; sep < 2; sep++) {
            memcpy(fb, bgfb, sizeof bgfb);
            gfx_sep_off = !sep;
            if (clip) gfx_clip(cxx, cyy, cw, ch); else gfx_noclip();
            gfx_offset(offx, offy);
            gfx_xf_reset();
            gfx_xform(ptx, pty, c.sx, c.sy);
            if (c.kind == 0) gfx_sprite(c.im, c.x, c.y, 0, 0, 256, 256, c.a, c.tint ? tintv : NULL, c.mode);
            else if (c.kind == 1) gfx_img_color(c.im, c.x, c.y, c.col, c.a);
            else gfx_img_duo(c.im, c.x, c.y, RGB(0xFFC040), RGB(0x2060A0), c.a);
            gfx_xf_reset(); gfx_noclip(); gfx_offset(0, 0);
            if (!sep) memcpy(ref, fb, sizeof ref);
            if (plain) {
                double m = 0;
                for (int i = 0; i < SW * SH; i++) for (int k = 0; k < 3; k++) {
                    int o = k == 0 ? fb[i] >> 11 : k == 1 ? (fb[i] >> 5) & 63 : fb[i] & 31;
                    double d = fabs(o - ideal_store[i * 3 + k]);
                    if (d > m) m = d;
                }
                if (m > exact_worst[sep]) { exact_worst[sep] = m; if (m > 5) printf("   exact worst %s %.1f: round %d kind %d %dx%d scale %d,%d mode %d tint %d a %d\n", sep ? "new" : "old", m, r, kind, w, h, sx, sy, c.mode, c.tint, c.a); }
                exact_sum[sep] += m; exact_n[sep]++;
            }
        }
        int mx = 0;
        for (int i = 0; i < SW * SH; i++) {
            int d0 = abs((ref[i] >> 11) - (fb[i] >> 11)), d1 = abs(((ref[i] >> 5) & 63) - ((fb[i] >> 5) & 63)), d2 = abs((ref[i] & 31) - (fb[i] & 31));
            int d = imax(d0, imax(d1, d2));
            if (d > mx) mx = d;
            if (d) diffpx++;
            if (clip) { int x = i % SW, y = i / SW; if ((x < cxx || x >= cxx + cw || y < cyy || y >= cyy + ch) && fb[i] != bgfb[i]) bad++; }
        }
        hist[mx > 7 ? 7 : mx]++;
        if (mx > worst) { worst = mx; printf("   new worst: round %d kind %d %dx%d scale %d,%d mode %d tint %d a %d -> max diff %d\n", r, kind, w, h, sx, sy, c.mode, c.tint, c.a, mx); }
    }
    gfx_sep_off = 0;
    printf("fuzz vs exact evaluation (%d unclipped draws): worst error  old %.2f  new %.2f;  mean of the per-draw worst  old %.2f  new %.2f\n", exact_n[0],
           exact_worst[0], exact_worst[1], exact_sum[0] / (exact_n[0] ? exact_n[0] : 1), exact_sum[1] / (exact_n[1] ? exact_n[1] : 1));
    printf("fuzz: %d random draws, max |new - old| per draw: ", rounds);
    for (int i = 0; i < 8; i++) printf("%s%d:%d", i ? "  " : "", i, hist[i]);
    printf("  (draws by their largest difference, in 565 units); pixels outside the clip touched: %d\n", bad);
}

int main(int argc, char **argv) {
    int acc_only = argc > 1 && argv[1][0] == 'a';
    gfx_init(fbA, fbB);
    img_t *spr = make_sprite(), *mask = make_mask(), *duo = make_duo();
    cs_t cases[] = {
        { "sprite 130x150 @0.6  tint mode1 (2x2)",  0, spr,  XF_S(0.6), XF_S(0.6), 1, 1, 256, 0, 0, 0 },
        { "sprite 130x150 @1.1  tint mode1 (1 tap)", 0, spr, XF_S(1.1), XF_S(1.1), 1, 1, 256, 0, 0, 0 },
        { "sprite 130x150 @0.6  mode2 (shadow)",    0, spr,  XF_S(0.6), XF_S(0.6), 2, 0, 256, 0, 0, 0 },
        { "sprite 130x150 @0.62x0.58 mode0 a=140",  0, spr,  XF_S(0.62), XF_S(0.58), 0, 0, 140, 0, 0, 0 },
        { "sprite 130x150 @-0.6 x flipped mode1",   0, spr,  XF_S(-0.6), XF_S(0.6), 1, 0, 256, 0, 0, 0 },
        { "sprite 130x150 @0.2  (heavy shrink)",    0, spr,  XF_S(0.2), XF_S(0.2), 0, 0, 256, 0, 0, 0 },
        { "glyph mask 10x12 @0.8",                  1, mask, XF_S(0.8), XF_S(0.8), 0, 0, 256, 0, 0, 0 },
        { "glyph mask 10x12 @1.5 a=200",            1, mask, XF_S(1.5), XF_S(1.5), 0, 0, 200, 0, 0, 0 },
        { "duo icon 32x32 @0.8",                    2, duo,  XF_S(0.8), XF_S(0.8), 0, 0, 256, 0, 0, 0 },
    };
    int nc = (int)(sizeof cases / sizeof cases[0]);
    for (int i = 0; i < nc; i++) {
        const cs_t *c = &cases[i];
        printf("%s\n", c->name);
        err_t e;
        accuracy(c, 0, &e); err_print("old", &e);
        accuracy(c, 1, &e); err_print("new", &e);
        if (acc_only) continue;
        int iters = c->kind == 0 ? 40 : 2000;
        double best[2] = { 1e9, 1e9 };
        for (int sep = 0; sep < 2; sep++) {
            gfx_sep_off = !sep;
            for (int pass = 0; pass < 10; pass++) {
                double t0 = now();
                for (int n = 0; n < iters; n++) draw(c);
                double dt = (now() - t0) / iters;
                if (pass && dt < best[sep]) best[sep] = dt;
            }
        }
        printf("   time: old %8.1f us   new %8.1f us   speed-up %.1fx\n", best[0] * 1e6, best[1] * 1e6, best[0] / best[1]);
    }
    gfx_sep_off = 0;
    chain_accuracy();
    fuzz(argc > 2 ? atoi(argv[2]) : 3000);
    return 0;
}
