#include "ui_int.h"
#include "room.h"

#define Z 4096

typedef struct { int z, tx, ty; } cam_t;
static cam_t cam = { Z, 0, 0 }, bcam = { Z, 0, 0 };
static int cam_to = RV_HOME;

static cam_t about(int z, int px, int py, int sx, int sy) {
    cam_t c = { z, (int)((s64)Q(px) * (Z - z) >> 12) + Q(sx), (int)((s64)Q(py) * (Z - z) >> 12) + Q(sy) };
    return c;
}
static void view_target(int rv, cam_t *c, cam_t *b) {
    static const short name_up[3] = { 62, 78, 92 };
    switch (rv) {
    case RV_INTRO: *c = about(6144, 160, 190, 0, 0); *b = (cam_t){ Z, 0, 0 }; break;
    case RV_CLOSE: *c = about(5530, 160, 120, 0, 0); *b = about(5120, 160, 117, 0, 18); break;
    case RV_NAME: *c = about(4874, 160, 120, 0, -name_up[G.has_pet ? iclamp(G.pet.stage, 0, 2) : 0]); *b = about(5120, 160, 117, 0, 18); break;
    default: *c = (cam_t){ Z, 0, 0 }; *b = about(5120, 160, 117, 0, 18); break;
    }
}
static int want_name = 1;
static int lv_baked;
#define LIFE_GLIDE_MS 600
static int view_of_rv(int rv) { return rv == RV_INTRO ? ROOM_INTRO : rv == RV_CLOSE ? ROOM_CLOSE : rv == RV_NAME ? ROOM_NAME : ROOM_HOME; }
void life_view(int rv, int snap) {
    int v = view_of_rv(rv);
    if (v == ROOM_HOME && lv_baked && snap == 0 && room_view_now() == ROOM_INTRO && G.has_pet && want_name && !G.pet.name[0]) return;
    if (v == ROOM_HOME && lv_baked) {
        room_view_out(ROOM_HOME, snap ? 0 : LIFE_GLIDE_MS);
        lv_baked = 0; cam_to = RV_HOME;
        return;
    }
    if (v != ROOM_HOME && room_view_out(v, snap ? 0 : LIFE_GLIDE_MS) == v) {
        lv_baked = 1; cam_to = RV_HOME;
        cam = (cam_t){ Z, 0, 0 }; bcam = (cam_t){ Z, 0, 0 };
        return;
    }
    cam_to = rv;
    if (snap) view_target(rv, &cam, &bcam);
}
static int cam_home(void) { return cam_to == RV_HOME && cam.z == Z && !cam.tx && !cam.ty; }
static int chase(int v, int to, int k) {
    int d = to - v, st = (int)((s64)d * k >> 12);
    if (!st && d) st = d > 0 ? 1 : -1;
    return v + st;
}
static void cam_update(int dt) {
    cam_t ct, bt;
    view_target(cam_to, &ct, &bt);
    int k = ease_k(dt * 9 / 2, 1);
    cam.z = chase(cam.z, ct.z, k); cam.tx = chase(cam.tx, ct.tx, k); cam.ty = chase(cam.ty, ct.ty, k);
    bcam.z = chase(bcam.z, bt.z, k); bcam.tx = chase(bcam.tx, bt.tx, k); bcam.ty = chase(bcam.ty, bt.ty, k);
}
void life_view_point(int *x, int *y) {
    *x = (int)(((s64)*x * cam.z >> 12) + ((cam.tx + 8) >> 4));
    *y = (int)(((s64)*y * cam.z >> 12) + ((cam.ty + 8) >> 4));
}

static u32 spread(u16 c) { u32 x = c; return (x | x << 16) & 0x07E0F81Fu; }
static u32 mix32(u32 a, u32 b, int k) { return ((a * (u32)(32 - k) + b * (u32)k) >> 5) & 0x07E0F81Fu; }
static void plate_cam(const u16 *src, const cam_t *c) {
    if (!src) { gfx_keep(); return; }
    u16 *fb = gfx_fb();
    if (c->z == Z && !c->tx && !c->ty) { memcpy(fb, src, SW * SH * 2); return; }
    static short xi[SW]; static u8 xf[SW];
    int W = SW, H = SH;
    for (int i = 0; i < SW; i++) {
        int q = (int)(((s64)(i * 16 + 8 - c->tx) << 12) / c->z) - 8;
        if (q < 0) q = 0; if (q > (W - 2) * 16) q = (W - 2) * 16;
        xi[i] = (short)(q >> 4); xf[i] = (u8)((q & 15) * 2);
    }
    for (int j = 0; j < SH; j++) {
        int q = (int)(((s64)(j * 16 + 8 - c->ty) << 12) / c->z) - 8;
        if (q < 0) q = 0; if (q > (H - 2) * 16) q = (H - 2) * 16;
        int y0 = q >> 4, fy = (q & 15) * 2;
        const u16 *r0 = src + y0 * W, *r1 = r0 + W;
        u16 *d = fb + j * SW;
        for (int i = 0; i < SW; i++) {
            int x0 = xi[i], fx = xf[i];
            u32 a = mix32(spread(r0[x0]), spread(r0[x0 + 1]), fx), b = mix32(spread(r1[x0]), spread(r1[x0 + 1]), fx);
            u32 m = mix32(a, b, fy);
            d[i] = (u16)((m | m >> 16) & 0xFFFF);
        }
    }
}
static void cam_push(const cam_t *c) { gfx_xf_push(); gfx_xform(c->tx, c->ty, c->z, c->z); }

static void draw_pose(int pose, int hop, int sy, int a, int shadow) {
    const img_t *im = PET(pose);
    if (!im) return;
    int px = im->x + im->w / 2, py = im->y + im->h - 5, sx = 256 - (sy - 256) / 2;
    if (shadow) gfx_sprite(im, 0, 0, px, py, 256, 256, (a * imax(110, 256 - hop * 5)) >> 8, NULL, 2);
    gfx_sprite(im, 0, -hop, px, py - hop, sx, sy, a, pet_tint(), 1);
}

static int wave_pose(int a_ms) {
    int s = isin((int)((s64)a_ms * 1467 / 1000));
    return s > 1640 ? P_WAVE_A : s > -2900 ? P_WAVE_B : P_WAVE_C;
}

static void draw_splash(scr_t *s, int v) {
    int t = (int)(T - s->t0), a = s->leaving ? v >> 4 : 256;
    gfx_alpha(a);
    pattern_bg(Z);
    int k = ease_back(prog(t, 150, 450));
    if (k > 20) {
        gfx_xf_push(); gfx_xform(Q(160), Q(104), k, k);
        gfx_circle(0, Q(4), Q(34), SHADE, SHADE_A);
        gfx_circle(0, 0, Q(34), ACC, 256);
        gfx_ellipse(0, Q(-15), Q(24), Q(13), 0, WHITE, 56);
        icon_f(A_I_PAW_SPLASH, 0, Q(1));
        gfx_xf_pop();
    }
    int k2 = ease_out(prog(t, 450, 400)), rise = ((Z - k2) * 8 * 16) >> 12;
    gfx_alpha(a * (k2 >> 4) >> 8);
    int cw = ((TWq(TY_HEAD, "Pod") + 8) & ~15) + Q(10), cx = Q(160) + Q(5.5) - (cw + Q(7)) / 2;
    tx(TY_BIG, "Gotchi", cx, Q(162) + rise, INK, AL_CENTER);
    int ox = cx + TWq(TY_BIG, "Gotchi") / 2 + Q(7);
    chip_q(ox, Q(150) + rise, cw, Q(24), Q(8), ACC2, 0, 1);
    tx_on(TY_HEAD, "Pod", ox + cw / 2, Q(162.5) + rise, ACC2, AL_CENTER, 0);
    gfx_alpha(256);
}
static void splash_update(scr_t *s, int dt) { (void)dt; if (T - s->t0 > 2100) pop(); }
static void splash_button(scr_t *s, int b) { (void)b; if (T - s->t0 > 500) pop(); }
static const screen_def_t splash_def = { .input_button = splash_button, .update = splash_update, .draw = draw_splash, .keep_awake = 1, .opaque = 1 };

enum { AR_IDLE, AR_INTRO, AR_WAIT, AR_SHAKE, AR_POPPED, AR_WAVE };
static struct {
    int step;
    u32 t0, press, pop;
    int basket, blanket, caption;
    int pop2;
} A;

int life_scene_active(void) { return !cam_home() || A.basket; }

static void arrival_begin(void) {
    memset(&A, 0, sizeof A);
    A.step = AR_INTRO;
    seq_start(SEQ_ARRIVE, 0);
}
void new_pet(void) { arrival_begin(); }

static void basket_shape(int blanket, int front, int shake_ms) {
    int rot = 0, lift = 0;
    if (shake_ms > 0) {
        int amp = imin(Z, shake_ms * 2 * 4096 / 1000);
        rot = (int)(((s64)isin((int)((s64)shake_ms * 5541 / 1000) & 1023) * amp >> 12) * 15 >> 12);
        lift = (int)((s64)iabs(isin((int)((s64)shake_ms * 2770 / 1000) & 1023)) * 4 >> 12);
    }
    gfx_xf_push();
    gfx_xform_rot(Q(160), Q(172 - lift), Z, Z, rot);
    static const u16 WOOD = RGB(0xC98F4F), WOOD_D = RGB(0xA8723A), RIM = RGB(0xB5753A), RIM_D = RGB(0x8B5A2B), INSIDE = RGB(0x6B4423);
    if (!front) {
        gfx_ellipse(Q(8), Q(2), Q(80), Q(14), 0, 0, 56);
        gfx_ellipse(0, Q(-55), Q(68), Q(17), 0, RIM_D, 256);
        gfx_ellipse(0, Q(-56), Q(62), Q(13), 0, INSIDE, 256);
        if (blanket) {
            gfx_ellipse(0, Q(-60), Q(57), Q(15), 0, RGB(0xF7A5BC), 256);
            gfx_ellipse(Q(-14), Q(-66), Q(26), Q(5), 0, RGB(0xFFD2DE), 150);
        }
    } else {
        enum { N = 14 };
        int xs[N + 1], ys[N + 1], yb[N + 1];
        for (int i = 0; i <= N; i++) {
            int x = -68 + i * 136 / N;
            int xr = x * 4096 / 68;
            int h = (int)isqrt((u32)(4096 * 4096 - xr * xr));
            xs[i] = Q(x); ys[i] = Q(-55) + (int)((s64)Q(17) * h >> 12);
            yb[i] = Q(-3) + (int)((s64)Q(10) * h >> 12);
        }
        for (int i = 0; i < N; i++) {
            int bx0 = xs[i] * 48 / 68, bx1 = xs[i + 1] * 48 / 68;
            u16 col = i & 1 ? WOOD : RGB(0xD39A58);
            gfx_tri(xs[i], ys[i], xs[i + 1], ys[i + 1], bx0, yb[i], col, 256);
            gfx_tri(xs[i + 1], ys[i + 1], bx1, yb[i + 1], bx0, yb[i], col, 256);
        }
        for (int r = 1; r <= 2; r++) {
            int pts[2 * (N + 1)];
            for (int i = 0; i <= N; i++) {
                int w = 68 * 16 - (68 - 48) * 16 * r / 3;
                pts[2 * i] = (int)((s64)xs[i] * w / (68 * 16));
                pts[2 * i + 1] = ys[i] + (yb[i] - ys[i]) * r / 3;
            }
            gfx_polyline(pts, N + 1, Q(1.2), WOOD_D, 200);
        }
        for (int i = 1; i < N; i += 2) gfx_line(xs[i], ys[i], xs[i] * 48 / 68, yb[i], Q(1), WOOD_D, 120);
        int rim[2 * (N + 1)];
        for (int i = 0; i <= N; i++) { rim[2 * i] = xs[i]; rim[2 * i + 1] = ys[i] - Q(1); }
        gfx_polyline(rim, N + 1, Q(6), RIM, 256);
        for (int i = 0; i <= N; i++) rim[2 * i + 1] = ys[i] + Q(3);
        gfx_polyline(rim, N + 1, Q(2), RIM_D, 140);
        gfx_ellipse(Q(-10), Q(-28), Q(11), Q(7), 60, RGB(0xF04E6E), 256);
        gfx_ellipse(Q(10), Q(-28), Q(11), Q(7), -60, RGB(0xF04E6E), 256);
        gfx_circle(0, Q(-28), Q(4.5), RGB(0xC93454), 256);
    }
    gfx_xf_pop();
}

static void basket_pet(int t_pop) {
    if (t_pop < 0 || !G.has_pet) return;
    int pose, hop = 0, sc = Z;
    if (t_pop < 1100) {
        pose = P_JOY;
        int k = imin(Z, t_pop * 4096 / 550);
        sc = ease_back(k);
        hop = (int)((s64)isin(imin(Z, t_pop * 4096 / 700) * 512 >> 12) * 40 >> 12);
        if (sc < 30) return;
    } else if (t_pop >= 1500 && t_pop < 3100) pose = wave_pose(t_pop - 1500);
    else pose = P_SMILE;
    gfx_xf_push();
    gfx_xform(Q(160), Q(86 + 40), sc, sc);
    int ax, ay; pet_anchor_head(&ax, &ay);
    gfx_xf_translate(-Q(ax), -Q(ay + 40));
    draw_pose(pose, hop, 256, 256, 0);
    gfx_xf_pop();
}

static void arrival_draw_scene(int t_pop) {
    gfx_xf_push();
    gfx_xform(bcam.tx, bcam.ty, bcam.z, bcam.z);
    int shake_ms = 0;
    if (A.step == AR_SHAKE) shake_ms = imax(0, 1300 - (int)(T - A.press));
    basket_shape(A.blanket, 0, shake_ms);
    basket_pet(t_pop);
    basket_shape(A.blanket, 1, shake_ms);
    gfx_xf_pop();
}

static int basket_at(int *px, int *py, int *pxu) {
    int fx, fz, a, b, c, d, k, sq;
    if (!room_floor_fp(ROOM_INTRO, &fx, &fz) || !room_floor_pt(ROOM_INTRO, fx, fz, px, py, &k) || !room_pet_xf_floor(ROOM_INTRO, fx, fz, &a, &b, &c, &d, &sq)) return 0;
    *pxu = (int)((s64)home_ground[G.has_pet ? pet_dstage() : 2][1].pxu_q8 * sq >> 8);
    return 1;
}
static int h_q4(int units_q12, int pxu) { return (int)((s64)units_q12 * pxu * 250 >> 24); }

static void basket_pet_baked(int t_pop, int pxu) {
    if (t_pop < 0 || !G.has_pet) return;
    int pose, hop = 0, sc = Z;
    if (t_pop < 1100) {
        pose = VP_POP;
        sc = ease_back(imin(Z, t_pop * 4096 / 550));
        hop = isin(imin(Z, t_pop * 4096 / 700) * 512 >> 12) / 2;
        if (sc < 30) return;
    } else if (t_pop >= 1500 && t_pop < 3100) pose = wave_pose(t_pop - 1500);
    else pose = (T % 4300) < 130 ? P_SMILE_BLINK : P_SMILE;
    pet_draw_view(ROOM_INTRO, pose, h_q4(hop, pxu), (h_q4(491, pxu) + 8) >> 4, sc, sc, 256, 0);
}

static void arrival_draw_baked(int t_pop) {
    int px, py, pxu;
    if (!basket_at(&px, &py, &pxu)) return;
    int shake_ms = A.step == AR_SHAKE ? imax(0, 1300 - (int)(T - A.press)) : 0, rot = 0, lift = 0;
    if (shake_ms > 0) {
        int amp = imin(Z, shake_ms * 2 * 4096 / 1000);
        rot = (int)(((s64)isin((int)((s64)shake_ms * 5541 / 1000) & 1023) * amp >> 12) * 15 >> 12);
        lift = h_q4(iabs(isin((int)((s64)shake_ms * 2770 / 1000) & 1023)) * 205 >> 12, pxu);
    }
    gfx_xf_push();
    if (rot || lift) { gfx_xform_rot(px, py - lift, Z, Z, rot); gfx_xf_translate(-px, -py); }
    if (room_basket_img(0)) gfx_img(room_basket_img(0), 0, 0, 256);
    basket_pet_baked(t_pop, pxu);
    if (A.blanket && room_basket_img(1)) gfx_img(room_basket_img(1), 0, 0, 256);
    if (room_basket_img(2)) gfx_img(room_basket_img(2), 0, 0, 256);
    gfx_xf_pop();
}

static void arrival_press(void) {
    A.step = AR_SHAKE; A.press = T; A.caption = 0; A.pop2 = 0;
    sfx(SFX_SELECT);
    sfx(SFX_POP);
}
static void basket_button(scr_t *s, int b) {
    if (b != UI_CENTER || A.step != AR_WAIT) return;
    (void)s;
    arrival_press();
    pop();
}
static int basket_hints(scr_t *s, hint_t *h) { (void)s; int n = 0; HINT(G_CENTER, "Open"); return n; }
static const screen_def_t basket_def = { .input_button = basket_button, .hints = basket_hints, .keep_awake = 1 };

static void seq_arrive(int t) {
    switch (A.step) {
    case AR_INTRO:
        ui_letterbox(1);
        life_view(RV_INTRO, 1);
        A.basket = A.blanket = A.caption = 1;
        A.step = AR_WAIT; A.t0 = T;
        pet_alpha = 256;
        break;
    default: break;
    }
    if (A.step == AR_WAIT && t >= 600 && !find(SC_BASKET)) {
        scr_t *s = push(SC_BASKET);
        s->t0 = T - 220;
    }
    if (A.step == AR_SHAKE) {
        int tp = (int)(T - A.press);
        if (tp >= 500 && !A.pop2) { A.pop2 = 1; sfx(SFX_POP); }
        if (tp >= 1300) {
            pet_new(-1);
            load_pet_art();
            pet_bed = 0; pet_alpha = 256; food_kind = -1;
            pet_place_rug();
            pet_play(PA_IDLE, 0, 0);
            A.blanket = 0; A.pop = T; A.step = AR_POPPED;
            ui_flash(2867);
            fx_confetti(70);
            sfx(SFX_FANFARE);
            const char *baby = TR(SPECIES_BABY[G.pet.species]);
            banner(TRF("A {baby} arrived!", "baby", baby, "Baby", str_cap(baby)), TRF("Generation {n}", "n", TI(G.pet.gen)), 3400);
        }
    }
    if (A.step == AR_POPPED || A.step == AR_WAVE) {
        int tq = (int)(T - A.pop);
        if (A.step == AR_POPPED && tq >= 1500) { if (!lv_baked) life_view(RV_CLOSE, 0); A.step = AR_WAVE; }
        if (tq >= 3400) {
            int x = (int)((s64)160 * bcam.z >> 12) + ((bcam.tx + 8) >> 4), y = (int)((s64)117 * bcam.z >> 12) + ((bcam.ty + 8) >> 4);
            if (lv_baked) { int bx, by, u; if (basket_at(&bx, &by, &u)) x = (bx + 8) >> 4, y = (by + 8) >> 4; }
            fx_sparks(x, y - 8, 12, RGB(0xFFE9A8));
            A.basket = 0; A.step = AR_IDLE;
            ui_letterbox(0);
            life_view(RV_HOME, 0);
            seq = SEQ_NONE;
            game_save();
        }
    }
}

enum { FW_IDLE, FW_DIALOG, FW_WALK, FW_WAVE, FW_GONE };
static struct { int step; u32 t0; int hearts; lineage_t entry; } F;

void ui_start_farewell(void) {
    if (!G.has_pet) return;
    G.pet.retire_ready = 0;
    F.step = FW_DIALOG;
    seq_start(SEQ_FAREWELL, 0);
    open_dialog(DLG_RETIRE, TR("Time to say goodbye"), TRF("{name} has grown up happy and is ready to join the Family Tree.", "name", pname()));
}
void ui_farewell_go(void) {
    if (F.step == FW_DIALOG) { F.step = FW_WALK; pet_walk_to_rug(); }
}

static void seq_farewell(int t) {
    (void)t;
    if (F.step == FW_WALK && !pet_walking()) {
        F.step = FW_WAVE; F.t0 = T; F.hearts = 0;
        pet_play(PA_WAVE, 3200, 0);
        life_view(RV_CLOSE, 0);
        ui_letterbox(1);
        sfx(SFX_BYE);
    }
    if (F.step == FW_WAVE) {
        int tw = (int)(T - F.t0);
        while (F.hearts < 6 && tw >= F.hearts * 500) {
            int hx = head_x(), hy = head_y();
            life_view_point(&hx, &hy);
            fx_hearts(hx, hy, 2);
            F.hearts++;
        }
        if (tw >= 3000) {
            int bx = body_x(), by = body_y();
            life_view_point(&bx, &by);
            fx_sparks(bx, by, 22, RGB(0xFFE9A8));
            ui_flash(3686);
            sfx(SFX_SPARKLE);
            const lineage_t *e = pet_retire();
            if (e) F.entry = *e;
            F.step = FW_GONE; F.t0 = T;
        }
    }
    if (F.step == FW_GONE && T - F.t0 >= 500) {
        ui_letterbox(0);
        life_view(RV_HOME, 0);
        F.step = FW_IDLE;
        seq = SEQ_NONE;
        scr_t *s = push(SC_FAREWELL);
        *SCR_PRIV(s, lineage_t) = F.entry;
        fx_confetti(40);
    }
}

static void draw_farewell(scr_t *s, int v) {
    const lineage_t *e = SCR_PRIV(s, lineage_t);
    pattern_bg(v);
    int k = ease_back(imin(Z, v)), sc = 2867 + (k * 1229 >> 12);
    pop_begin(Q(160), Q(118), sc, sc);
    gfx_alpha(v >> 4);
    panel(-112, -96, 224, 192, 16);
    ribbon(0, -110, TR("Family Tree"), TY_HEAD, 24, 130);
    const int r = 30, py = -54;
    gfx_circle(0, Q(py), Q(r + 4), ACC, 256);
    gfx_circle(0, Q(py), Q(r + 1.5), PANEL, 256);
    portrait_draw(e->species, e->coat, 2, e->wear, 0, Q(py), Q(r));
    tx(TY_TITLE, e->name[0] ? e->name : "???", 0, Q(-8), INK, AL_CENTER);
    tx(TY_SMALL, TRF("{species} · Generation {n}", "species", TR(SPECIES_NAME[iclamp(e->species, 0, SP_COUNT - 1)]), "n", TI(e->gen)), 0, Q(12), SOFT, AL_CENTER);
    hearts_s(Q(-40), Q(33), (e->bond + 10) / 20, 14);
    int days = imax(1, (int)((e->retired - e->born + DAY_S / 2) / DAY_S));
    tx(TY_SMALL, TRN(days, "{n} day together", "{n} days together"), 0, Q(54), INK, AL_CENTER);
    tx(TY_SMALL, TRF("{n} perfect", "n", TI(e->perfect_days)), 0, Q(73), INK, AL_CENTER);
    gfx_alpha(256);
    pop_end();
}
static void farewell_button(scr_t *s, int b) { (void)s; if (b == UI_CENTER) { sfx(SFX_SELECT); pop(); } }
static int farewell_hints(scr_t *s, hint_t *h) { (void)s; int n = 0; HINT(G_CENTER, "Continue"); return n; }
static const screen_def_t farewell_def = { .input_button = farewell_button, .draw = draw_farewell, .hints = farewell_hints, .opaque = 1 };

static void life_init(void) { push(SC_SPLASH); }

int life_prefetch_view(void) {
    if (!G.has_pet && !A.basket && (find(SC_SPLASH) || find(SC_FAREWELL))) return ROOM_INTRO;
    if (A.basket || find(SC_NAME) || (G.has_pet && want_name && !G.pet.name[0])) return ROOM_NAME;
    if (F.step == FW_DIALOG || F.step == FW_WALK || F.step == FW_WAVE || (seq == SEQ_GROW && G.pet.grew)) return ROOM_CLOSE;
    return -1;
}

static void life_update(int dt) {
    cam_update(dt);
    pet_hidden = lv_baked && A.basket;
    if (G.has_pet) {
        if (F.step == FW_DIALOG || F.step == FW_WALK || (seq == SEQ_GROW && G.pet.grew && seq_step < 8)) room_prefetch_pet(ROOM_CLOSE, G.pet.species, G.pet.coat, pet_dstage());
        else if (seq == SEQ_GROW && G.pet.grew) room_prefetch_pet(ROOM_CLOSE, G.pet.species, G.pet.coat, G.pet.stage);
    }
    if (is_top(SC_HOME) && !busy()) {
        if (!G.has_pet) { arrival_begin(); want_name = 1; }
        else if (want_name) { want_name = 0; if (!G.pet.name[0]) ui_open_name_entry(1); }
    }
}

static void life_draw_base(int pan) {
    (void)pan;
    if (stage_on || !life_scene_active()) return;
    int t_pop = A.basket ? (A.step == AR_POPPED || A.step == AR_WAVE ? (int)(T - A.pop) : -1) : -1;
    if (lv_baked) {
        if (A.basket) arrival_draw_baked(t_pop);
    } else {
    plate_cam(pet_room_flat(), &cam);
    if (A.basket) arrival_draw_scene(t_pop);
    else if (G.has_pet) {
        cam_push(&cam);
        pet_draw_xf();
        gfx_xf_pop();
    }
    }
    if (A.caption) {
        char ln[3][48];
        int n = wrap_n(TY_BODY, TR(G.nline ? "A new basket has arrived…" : "Someone left a basket at your door…"), 296, ln, 3);
        for (int i = 0; i < n; i++) tx_st(TY_BODY, ln[i], Q(160), Q(205 - (n - 1 - i) * 18), WHITE, RGB(0x28180E), 8, AL_CENTER);
    }
}

static const ui_hook_t life_hook = { .init = life_init, .update = life_update, .draw_base = life_draw_base };

void ui_life_register(void) {
    ui_screen_register(SC_SPLASH, &splash_def);
    ui_screen_register(SC_BASKET, &basket_def);
    ui_screen_register(SC_FAREWELL, &farewell_def);
    ui_seq_register(SEQ_ARRIVE, seq_arrive);
    ui_seq_register(SEQ_FAREWELL, seq_farewell);
    ui_name_register();
    ui_hook_add(&life_hook);
}
