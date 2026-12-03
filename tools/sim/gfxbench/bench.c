#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "gfx.h"
#include "assets.h"
#include "os.h"

static u32 rs = 12345;
static u32 rnd32(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static int rr(int a, int b) { return a + (int)(rnd32() % (u32)(b - a + 1)); }

static u64 hash_fb(void) {
    u64 h = 1469598103934665603ull;
    const u8 *p = (const u8 *)gfx_fb();
    for (int i = 0; i < SW * SH * 2; i++) { h ^= p[i]; h *= 1099511628211ull; }
    return h;
}
static void noise_bg(void) {
    u16 *f = gfx_fb();
    for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) f[y * SW + x] = (u16)(((x * 7 + y * 3) & 31) << 11 | ((x + y * 5) & 63) << 5 | ((x * 3 + y) & 31));
}
static void rand_state(int xmode) {
    gfx_xf_reset(); gfx_noclip(); gfx_alpha(256); gfx_offset(0, 0);
    if (rr(0, 3) == 0) gfx_clip(rr(0, 150), rr(0, 100), rr(20, 300), rr(20, 200));
    if (rr(0, 4) == 0) gfx_offset(rr(-20, 20), rr(-20, 20));
    if (rr(0, 4) == 0) gfx_alpha(rr(0, 256));
    switch (xmode) {
    case 1: gfx_xf_translate(rr(-300, 300), rr(-300, 300)); break;
    case 2: gfx_xform(rr(0, 5000), rr(0, 3800), rr(1500, 8000), 0); { int s = rr(1500, 8000); gfx_xf_reset(); gfx_xform(rr(0, 5000), rr(0, 3800), s, s); } break;
    case 3: gfx_xform_rot(rr(0, 5000), rr(0, 3800), rr(1500, 8000), rr(1500, 8000), rr(0, 1023)); break;
    case 4: gfx_xform_rot(rr(0, 5000), rr(0, 3800), rr(1500, 8000), rr(1500, 8000), 0); break;
    case 5: { int s = rr(1500, 8000); gfx_xform_rot(rr(0, 5000), rr(0, 3800), s, s, rr(0, 1023)); } break;
    default: break;
    }
}
static int ra(void) { int k = rr(0, 5); return k == 0 ? 256 : k == 1 ? 255 : k == 2 ? rr(1, 20) : rr(1, 256); }
static u16 rc(void) { return (u16)rnd32(); }

static int geom_big(void) { return rr(0, 3) == 0 ? rr(-3000, 6000) : rr(0, 5000); }

static void case_rrect(int xm) {
    rand_state(xm);
    int n = rr(1, 3);
    for (int i = 0; i < n; i++) {
        int w = rr(0, 3) == 0 ? rr(1, 40) : rr(1, 2400), h = rr(0, 3) == 0 ? rr(1, 40) : rr(1, 1600);
        int r = rr(0, 3) == 0 ? rr(0, 3000) : rr(0, imin(w, h) / 2 + 20);
        gfx_rrect(geom_big() - 1000, geom_big() - 1000, w, h, r, rc(), ra());
    }
}
static void case_circle(int xm) {
    rand_state(xm);
    gfx_circle(geom_big() - 500, geom_big() - 500, rr(0, 1200), rc(), ra());
}
static void case_ring(int xm) {
    rand_state(xm);
    int r = rr(0, 2) ? rr(0, 1200) : rr(0, 100);
    gfx_ring(geom_big() - 500, geom_big() - 500, r, rr(0, 3) ? rr(1, 300) : rr(1, 1500), rc(), ra());
}
static void case_tri(int xm) {
    rand_state(xm);
    int s = rr(0, 2) ? 800 : 6000;
    int x = geom_big() - 500, y = geom_big() - 500;
    gfx_tri(x + rr(-s, s), y + rr(-s, s), x + rr(-s, s), y + rr(-s, s), x + rr(-s, s), y + rr(-s, s), rc(), ra());
}
static void case_panel(int xm) {
    rand_state(xm);
    int w = rr(0, 3) == 0 ? rr(1, 80) : rr(30, 2400), h = rr(0, 3) == 0 ? rr(1, 80) : rr(30, 1500);
    if (rr(0, 1)) gfx_panel(geom_big() - 1000, geom_big() - 1000, w, h, rr(0, 400), rc(), rc(), rr(0, 1));
    else gfx_chip(geom_big() - 1000, geom_big() - 1000, w, h, rr(0, 3) ? -1 : rr(0, 300), rc(), rr(0, 1), rr(0, 1));
}
static int dbg_on;
static void case_ellipse(int xm) {
    rand_state(xm);
    int cx = geom_big() - 500, cy = geom_big() - 500, rx = rr(1, 1000), ry = rr(1, 600), rot = rr(0, 1023);
    u16 col = rc(); int al = ra();
    if (dbg_on) { int a, b, cc, d, tx, ty; (void)a; printf("ellipse %d %d %d %d %d col %x a %d galpha %d ident %d\n", cx, cy, rx, ry, rot, col, al, gfx_get_alpha(), gfx_xf_is_identity()); }
    gfx_ellipse(cx, cy, rx, ry, rot, col, al);
}
static void case_poly(int xm) {
    rand_state(xm);
    int n = rr(1, 6), p[40];
    int x = geom_big() - 500, y = geom_big() - 500, s = rr(0, 2) ? 600 : 3000;
    for (int i = 0; i < n; i++) { p[2 * i] = x + rr(-s, s); p[2 * i + 1] = y + rr(-s, s); }
    if (rr(0, 3) == 0) gfx_arc(x, y, rr(1, 800), rr(0, 1023), rr(0, 2047), rr(1, 200), rc(), ra());
    else gfx_polyline(p, n, rr(1, 300), rc(), ra());
}
static const char *strs[] = { "Hello", "GotchiPod", "WWW Qgjy", "a", "Feed me now please", "ABC xyz 123", "iiiiii", "" };
static const int fonts[] = { A_F900_8, A_F900_12, A_F900_16, A_F900_24, A_F800_10, A_F700_10 };
static void case_text(int xm, int stroke) {
    rand_state(xm);
    const font_t *f = FONT(fonts[rr(0, 5)]);
    const char *s = strs[rr(0, 6)];
    if (stroke) {
        int sw2 = rr(0, 4) == 0 ? rr(1, 12) : rr(0, 1) ? 6 : 8;
        text_stroke_q(f, s, rr(-100, 5000), rr(-100, 3900), rc(), rc(), sw2, ra(), rr(0, 3) ? 0 : rr(-16, 40));
    } else if (rr(0, 1)) text_outline(f, s, rr(-20, 330), rr(-20, 250), rc(), rc(), rr(0, 2), ra());
    else text(f, s, rr(-20, 330), rr(-20, 250), rc(), rr(0, 2), ra(), rr(0, 3) ? 0 : rr(-16, 40));
}

static void case_fill(int xm) {
    rand_state(xm);
    int k = rr(0, 3);
    if (k == 0) gfx_fill(rr(-30, 330), rr(-30, 250), rr(-5, 340), rr(-5, 260), rc(), ra());
    else if (k == 1) gfx_flash(rc(), ra());
    else if (k == 2) gfx_vgrad(rr(-30, 330), rr(-30, 250), rr(-5, 340), rr(-5, 260), rc(), rc(), ra());
    else gfx_letterbox(rr(-10, 900), rc(), ra());
}
typedef void (*case_fn)(int);
static void c_text0(int xm) { case_text(xm, 0); }
static void c_text1(int xm) { case_text(xm, 1); }
static const struct { const char *name; case_fn fn; int xmodes; } cases[] = {
    { "rrect", case_rrect, 6 }, { "circle", case_circle, 6 }, { "ring", case_ring, 6 }, { "tri", case_tri, 6 },
    { "panel", case_panel, 6 }, { "ellipse", case_ellipse, 6 }, { "poly", case_poly, 6 },
    { "fill", case_fill, 3 }, { "text", c_text0, 6 }, { "stroke", c_text1, 6 },
};
#define NCASE (int)(sizeof cases / sizeof cases[0])

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static double bench(void (*fn)(void), int reps) {
    double best = 1e30;
    for (int k = 0; k < 7; k++) {
        double t0 = now();
        for (int i = 0; i < reps; i++) fn();
        double t = (now() - t0) / reps;
        if (t < best) best = t;
    }
    return best * 1000;
}
static void b_rrect_big(void) { gfx_rrect(Q(60), Q(100), Q(200), Q(40), Q(10), RGB(0xFF8A3D), 256); }
static void b_rrect_bigA(void) { gfx_rrect(Q(60), Q(100), Q(200), Q(40), Q(10), RGB(0xFF8A3D), 100); }
static void b_rrect_small(void) { gfx_rrect(Q(100), Q(100), Q(60), Q(30), Q(8), RGB(0xFF8A3D), 256); }
static void b_panel(void) { gfx_panel(Q(50), Q(100), Q(220), Q(60), Q(12), RGB(0xFFF2D8), RGB(0x5B3A1E), 1); }
static void b_fillfull(void) { gfx_fill(0, 0, 320, 240, RGB(0x2A1F3D), 77); }
static void b_fillopaque(void) { gfx_fill(0, 0, 320, 240, RGB(0x2A1F3D), 256); }
static void b_vgrad(void) { gfx_vgrad(0, 0, 320, 240, RGB(0x2A1F3D), RGB(0xFFAA33), 200); }
static void b_circle(void) { gfx_circle(Q(160), Q(120), Q(30), RGB(0xFF8A3D), 256); }
static void b_ring(void) { gfx_ring(Q(160), Q(120), Q(30), Q(4), RGB(0xFFFFFF), 256); }
static void b_tri(void) { gfx_tri(Q(100), Q(80), Q(142), Q(90), Q(110), Q(122), RGB(0xFF6B9A), 256); }
static void b_stroke(void) { text_stroke_q(FONT(A_F900_24), "Hello GotchiPod 12345", Q(10), Q(100), RGB(0xFFFFFF), RGB(0x5B3A1E), 4, 256, 0); }
static void b_stroke8(void) { text_stroke_q(FONT(A_F900_24), "Hello GotchiPod 12345", Q(10), Q(100), RGB(0xFFFFFF), RGB(0x5B3A1E), 8, 256, 0); }
static void b_outline(void) { text_outline(FONT(A_F900_24), "Hello GotchiPod 12345", 10, 100, RGB(0xFFFFFF), RGB(0x5B3A1E), AL_LEFT, 256); }
#ifdef NEWGFX
static void b_flush(void) { gfx_outline_flush(); }
static void b_stroke_cold(void) { gfx_outline_flush(); b_stroke(); }
static void b_stroke8_cold(void) { gfx_outline_flush(); b_stroke8(); }
static void b_outline_cold(void) { gfx_outline_flush(); b_outline(); }
#endif
static void b_text(void) { text(FONT(A_F900_24), "Hello GotchiPod 12345", 10, 100, RGB(0xFFFFFF), AL_LEFT, 256, 0); }
static void b_rrect_rot(void) { gfx_xf_push(); gfx_xform_rot(Q(130), Q(120), 4096, 4096, 100); gfx_rrect(Q(-45), Q(-20), Q(90), Q(40), Q(10), RGB(0x2FB5A0), 256); gfx_xf_pop(); }
static void b_rrect_ns(void) { gfx_xf_push(); gfx_xform(Q(130), Q(120), 4096, 2800); gfx_rrect(Q(-45), Q(-20), Q(90), Q(40), Q(10), RGB(0x2FB5A0), 256); gfx_xf_pop(); }
static void b_line(void) { gfx_line(Q(20), Q(30), Q(260), Q(200), Q(4), RGB(0xFF0000), 256); }
static void b_poly(void) { int p[] = { Q(20), Q(30), Q(120), Q(60), Q(200), Q(200), Q(300), Q(100) }; gfx_polyline(p, 4, Q(3), RGB(0xFF0000), 256); }
static void b_arc(void) { gfx_arc(Q(160), Q(120), Q(60), 0, 700, Q(5), RGB(0xFF0000), 256); }
static void b_ellipse(void) { gfx_ellipse(Q(160), Q(120), Q(30), Q(14), 80, RGB(0xFF0000), 256); }
static void b_stroke_scaled(void) { gfx_xf_push(); gfx_xform(Q(10), Q(100), 3600, 3600); text_stroke_q(FONT(A_F900_16), "Hello toast", 0, 0, RGB(0xFFFFFF), RGB(0x5B3A1E), 6, 256, 0); gfx_xf_pop(); }

int main(int argc, char **argv) {
    if (!os_init()) { fprintf(stderr, "os_init failed\n"); return 1; }
    if (argc > 1 && !strcmp(argv[1], "verify")) {
        rs = (u32)atoi(argv[2]) * 2654435761u + 1; int n = atoi(argv[3]);
        for (int c = 0; c < NCASE; c++) {
            if (argc > 4 && strcmp(argv[4], cases[c].name)) continue;
            for (int xm = 0; xm < cases[c].xmodes; xm++) {
                for (int i = 0; i < n; i++) {
                    noise_bg();
                    dbg_on = getenv("DBGCASE") && atoi(getenv("DBGCASE")) == i && xm == 0;
                    cases[c].fn(xm);
                    printf("%s %d %d %016llx\n", cases[c].name, xm, i, (unsigned long long)hash_fb());
                }
            }
        }
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "dump")) {
        rs = (u32)atoi(argv[2]) * 2654435761u + 1; int n = atoi(argv[3]);
        FILE *f = fopen(argv[5], "wb");
        for (int c = 0; c < NCASE; c++) {
            if (strcmp(argv[4], cases[c].name)) continue;
            for (int xm = 0; xm < cases[c].xmodes; xm++)
                for (int i = 0; i < n; i++) { noise_bg(); cases[c].fn(xm); fwrite(gfx_fb(), 2, SW * SH, f); }
        }
        fclose(f);
        return 0;
    }
    gfx_xf_reset(); gfx_noclip(); gfx_alpha(256); gfx_offset(0, 0);
    noise_bg();
    struct { const char *n; void (*fn)(void); int reps; } b[] = {
        { "rrect 200x40 r10 (a=256)", b_rrect_big, 2000 }, { "rrect 200x40 r10 (a=100)", b_rrect_bigA, 2000 },
        { "rrect 60x30 r8", b_rrect_small, 4000 },
        { "panel 220x60", b_panel, 1000 }, { "fill 320x240 a=77", b_fillfull, 200 }, { "fill 320x240 a=256", b_fillopaque, 400 }, { "vgrad 320x240 a=200", b_vgrad, 200 }, { "circle r30px", b_circle, 3000 }, { "ring r30px w4px", b_ring, 3000 },
        { "tri ~40px", b_tri, 4000 },
        { "text_stroke_q 22ch f900_24 sw2=4", b_stroke, 50 }, { "text_stroke_q sw2=8", b_stroke8, 50 },
        { "text_outline 22ch f900_24", b_outline, 50 }, { "text (plain) 22ch f900_24", b_text, 500 },
        { "text_stroke_q scaled 0.88x", b_stroke_scaled, 20 },
        { "rrect rotated 90x40", b_rrect_rot, 500 }, { "rrect per-axis scale 90x40", b_rrect_ns, 500 },
        { "line diagonal 250px w4", b_line, 1000 }, { "polyline 3 seg", b_poly, 1000 }, { "arc r60 w5", b_arc, 1000 }, { "ellipse rot 30x14", b_ellipse, 2000 },
    };
#ifdef NEWGFX
    { double fl = bench(b_flush, 200);
      printf("%-36s %9.1f us (flush alone %.1f)\n", "text_stroke_q sw2=4 COLD cache", bench(b_stroke_cold, 30) - fl, fl);
      printf("%-36s %9.1f us\n", "text_stroke_q sw2=8 COLD cache", bench(b_stroke8_cold, 30) - fl);
      printf("%-36s %9.1f us\n", "text_outline COLD cache", bench(b_outline_cold, 30) - fl); }
#endif
    for (unsigned i = 0; i < sizeof b / sizeof b[0]; i++) printf("%-36s %9.1f us\n", b[i].n, bench(b[i].fn, b[i].reps));
    return 0;
}
