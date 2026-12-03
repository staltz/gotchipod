#include "ui_int.h"
#include "catalog.h"
#include "room.h"

#define Z 4096

typedef struct { int z, tx, ty; } cam_t;
static cam_t cam = { Z, 0, 0 }, tgt = { Z, 0, 0 };
static int on, cur_shop, cur_stop = CS_ROOM, cur_closeup = CZ_NONE;
static u16 *scr;
static int last_view = -1;
static int baked;

static int view_of(int shop, int stop, int closeup) {
    static const u8 STOP_VIEW[2][CS_STOPS] = { { ROOM_WROOM, ROOM_WCLOTHES, ROOM_WACC, ROOM_WHUD }, { ROOM_SROOM, ROOM_SCLOTHES, ROOM_SACC, ROOM_SHUD } };
    if (closeup != CZ_NONE) return ROOM_WPLANT + shop * 3 + (closeup - CZ_PLANT);
    return STOP_VIEW[shop][stop];
}
#define GLIDE_MS 800

static const short STOP_SHIFT[CS_STOPS] = { 98, 120, 165, 0 };
static const short PET_FEET_X[2][CS_STOPS] = { { 0, 267, 282, 0 }, { 0, 53, 53, 0 } };
static const short CLOSE_AT[4][2] = { { 0, 0 }, { 302, 128 }, { 225, 48 }, { 30, 110 } };
static const short THEME_AT[2][2] = { { 60, 100 }, { 260, 100 } };

static cam_t target_of(int shop, int stop, int closeup) {
    int sd = shop ? -1 : 1;
    cam_t c = { Z, 0, 0 };
    int z = Z, px = 160, py = 120, tx_s = 160, ty_s = 120;
    if (closeup != CZ_NONE) { z = 8192; px = CLOSE_AT[closeup][0]; py = CLOSE_AT[closeup][1]; tx_s = 160 + sd * 96; }
    else if (stop == CS_HUD) { z = 6963; px = THEME_AT[shop][0]; py = THEME_AT[shop][1]; tx_s = 160 + sd * 96; }
    else tx_s = 160 + sd * STOP_SHIFT[stop];
    c.z = z;
    c.tx = Q(tx_s) - (int)((s64)Q(px) * z >> 12);
    c.ty = Q(ty_s) - (int)((s64)Q(py) * z >> 12);
    if (z != Z) {
        int lo = Q(SW) - (int)((s64)Q(SW) * z >> 12);
        if (sd > 0) c.tx = imax(c.tx, lo); else c.tx = imin(c.tx, 0);
        int ylo = Q(SH) - (int)((s64)Q(SH) * z >> 12);
        c.ty = iclamp(c.ty, ylo, 0);
    }
    return c;
}

void cat_cam_goto(int shop, int stop, int closeup) {
    on = 1; cur_shop = shop; cur_stop = stop; cur_closeup = closeup;
    int v = view_of(shop, stop, closeup);
    if (baked && v == last_view) return;
    baked = room_view_out(v, GLIDE_MS) == v; last_view = v;
    if (baked) { cam.z = tgt.z = Z; cam.tx = cam.ty = tgt.tx = tgt.ty = 0; return; }
    tgt = target_of(shop, stop, closeup);
}
void cat_cam_reset(void) {
    on = 0; cam.z = tgt.z = Z; cam.tx = cam.ty = tgt.tx = tgt.ty = 0; cur_closeup = CZ_NONE;
    if (baked) room_view(ROOM_HOME, 0);
    baked = 0; last_view = -1;
}
void cat_cam_home(void) {
    on = 0; tgt.z = Z; tgt.tx = tgt.ty = 0; cur_closeup = CZ_NONE;
    if (baked) room_view_out(ROOM_HOME, GLIDE_MS);
    baked = 0; last_view = -1;
}

static int chase(int v, int to, int k) {
    int d = to - v, st = (int)((s64)d * k >> 12);
    if (!st && d) st = d > 0 ? 1 : -1;
    return v + st;
}
void cat_cam_update(int dt) {
    int k = ease_k(dt * 9 / 2, 1);
    cam.z = chase(cam.z, tgt.z, k); cam.tx = chase(cam.tx, tgt.tx, k); cam.ty = chase(cam.ty, tgt.ty, k);
}
int cat_cam_next_views(int *a, int *b) {
    if (!on || !baked) return 0;
    int out = cur_stop + 1 < CS_STOPS ? view_of(cur_shop, cur_stop + 1, CZ_NONE) : -1;
    int in = cur_stop > 0 ? view_of(cur_shop, cur_stop - 1, CZ_NONE) : ROOM_HOME;
    if (cur_closeup != CZ_NONE) { *a = view_of(cur_shop, cur_stop, CZ_NONE); *b = out >= 0 ? out : in; }
    else if (out >= 0) { *a = out; *b = in; }
    else { *a = in; *b = -1; }
    return 1;
}
int cat_cam_active(void) { return !baked && (on || cam.z != Z || cam.tx || cam.ty); }

int cat_cam_pet_visible(void) { return !on || (cur_closeup == CZ_NONE && cur_stop != CS_HUD); }

int cat_cam_pet_spot(int shop, int stop, int *x, int *z) {
    if (stop != CS_CLOTHES && stop != CS_ACC) return 0;
    if (room_view_available(view_of(shop, stop, CZ_NONE))) {
        int fx, fz;
        if (room_floor_fp(view_of(shop, stop, CZ_NONE), &fx, &fz)) { *x = fx * 16; *z = fz * 16; return 1; }
    }
    int sd = shop ? -1 : 1;
    int zz = 614;
    int u = gnd_pxu(zz);
    int dx = PET_FEET_X[shop][stop] - 160 - sd * STOP_SHIFT[stop];
    *x = (int)(((s64)dx << 20) / u);
    *z = zz;
    return 1;
}

void cat_cam_point(int *x, int *y) {
    if (baked) return;
    *x = (int)(((s64)*x * cam.z >> 12) + ((cam.tx + 8) >> 4));
    *y = (int)(((s64)*y * cam.z >> 12) + ((cam.ty + 8) >> 4));
}

static int refl(int v, int n) {
    int p = 2 * (n - 1);
    v %= p; if (v < 0) v += p;
    return v > n - 1 ? p - v : v;
}
static u32 spread(u16 c) { u32 x = c; return (x | x << 16) & 0x07E0F81Fu; }
static u32 mix32(u32 a, u32 b, int k) { return ((a * (u32)(32 - k) + b * (u32)k) >> 5) & 0x07E0F81Fu; }

void cat_cam_draw_bg(void) {
    if (baked) return;
    if (!scr) scr = (u16 *)assets_alloc(SW * SH * 2);
    room_draw();
    u16 *fb = gfx_fb();
    if (cam.z == Z && !cam.tx && !cam.ty) return;
    memcpy(scr, fb, SW * SH * 2);
    static short xi0[SW], xi1[SW]; static u8 xf[SW];
    if (cam.z == Z) {
        int dx = (cam.tx + 8) >> 4, dy = (cam.ty + 8) >> 4;
        for (int i = 0; i < SW; i++) xi0[i] = (short)refl(i - dx, SW);
        for (int j = 0; j < SH; j++) {
            const u16 *r = scr + refl(j - dy, SH) * SW;
            u16 *d = fb + j * SW;
            for (int i = 0; i < SW; i++) d[i] = r[xi0[i]];
        }
        return;
    }
    for (int i = 0; i < SW; i++) {
        int q = (int)(((s64)(i * 16 + 8 - cam.tx) << 12) / cam.z) - 8;
        int x0 = q >> 4;
        xi0[i] = (short)refl(x0, SW); xi1[i] = (short)refl(x0 + 1, SW); xf[i] = (u8)((q & 15) * 2);
    }
    for (int j = 0; j < SH; j++) {
        int q = (int)(((s64)(j * 16 + 8 - cam.ty) << 12) / cam.z) - 8;
        int y0 = q >> 4, fy = (q & 15) * 2;
        const u16 *r0 = scr + refl(y0, SH) * SW, *r1 = scr + refl(y0 + 1, SH) * SW;
        u16 *d = fb + j * SW;
        for (int i = 0; i < SW; i++) {
            int a0 = xi0[i], a1 = xi1[i], fx = xf[i];
            u32 a = mix32(spread(r0[a0]), spread(r0[a1]), fx), b = mix32(spread(r1[a0]), spread(r1[a1]), fx);
            u32 m = mix32(a, b, fy);
            d[i] = (u16)((m | m >> 16) & 0xFFFF);
        }
    }
}

void cat_cam_draw_pet(void) {
    if (baked || !G.has_pet || !cat_cam_pet_visible()) return;
    gfx_xf_push();
    gfx_xform(cam.tx, cam.ty, cam.z, cam.z);
    pet_draw_xf();
    gfx_xf_pop();
}
