#include "ui_int.h"
#include "audio.h"
#include "petart.h"
#ifdef TAMA_HOST
#include <stdio.h>
#endif
#include "dbgcmd.h"

#define DUR 30000
enum { PH_INTRO, PH_PLAY, PH_FINISH, PH_RESULT };
enum { K_APPLE, K_DONUT, K_STAR };
typedef struct { int vis, kind; s32 x, y, vy, rz, rzv, ry; } treat_t;
static treat_t pool[10];

static struct {
    int phase, pt, time, score, tx, x, spawn_t, cnt, frac, stars;
    int walk, lean, squash, beat_t, fin_t, anim_t, warmed;
} C;

static void treat_kind_init(void) { for (int i = 0; i < 10; i++) { pool[i].vis = 0; pool[i].kind = i < 8 ? (i & 1) : K_STAR; } }

void catch_start(void) {
    memset(&C, 0, sizeof C);
    treat_kind_init();
    C.phase = PH_INTRO; C.spawn_t = 300; C.cnt = -1; C.beat_t = 9000; C.squash = 4096;
    pet_place_rug();
    stage_enter(0);
    stage_warm(P_JOY); stage_warm(stage_idle_pose());
    stage_game_art(0);
}

static void catch_shadows(void) {
    for (int i = 0; i < 10; i++) {
        const treat_t *d = &pool[i];
        if (!d->vis) continue;
        int h = iclamp(d->y, 0, 24 * 1024 - 1), k = h >> 10, f = h & 1023;
        int sy = game_shadow[k][0] + ((game_shadow[k + 1][0] - game_shadow[k][0]) * f >> 10);
        int u = game_shadow[k][1] + ((game_shadow[k + 1][1] - game_shadow[k][1]) * f >> 10);
        int dx = game_shadow[k][2] + ((game_shadow[k + 1][2] - game_shadow[k][2]) * f >> 10);
        int sx = Q(160) + (int)((s64)d->x * u >> 12) + dx;
        int rx = u / 4;
        gfx_ellipse(sx, sy, rx, rx * 55 / 100, 0, 0, 40);
    }
}

static void spawn(void) {
    int star = rnd_range(0, 100) < 12;
    treat_t *d = NULL;
    for (int i = 0; i < 10 && !d; i++) if (!pool[i].vis && (pool[i].kind == K_STAR) == star) d = &pool[i];
    for (int i = 0; i < 10 && !d; i++) if (!pool[i].vis) d = &pool[i];
    if (!d) return;
    d->vis = 1;
    d->x = rnd_range(-10240, 10240);
    d->y = 22118;
    d->vy = 7782 + C.time * 143 / 1000 + rnd_range(0, 1638);
    d->rzv = rnd_range(-326, 327);
    d->rz = 0; d->ry = 0;
}

static void pet_pose(int dt, int v) {
    C.anim_t += dt; C.beat_t = imin(C.beat_t + dt, 9000);
    if (C.phase == PH_FINISH && C.fin_t < 1200) { stage_pose_joy(C.fin_t); stage_x = C.x; C.fin_t += dt; return; }
    if (C.phase >= PH_FINISH) { stage_pose_idle(C.anim_t); return; }
    int av = iabs(v), k = imin(4096, av * 13 / 16);
    C.walk += dt * (978 + av * 199 / 1000) / 1000;
    int target = (int)((s64)v * 15 >> 12) << 8;
    C.lean += (int)((s64)(target - C.lean) * exp_decay(11, dt) >> 12);
    int tq = C.beat_t < 300 ? 4424 : 4096 + (isin(C.anim_t * 342 / 1000) * 57 >> 12);
    C.squash += (int)((s64)(tq - C.squash) * exp_decay(30, dt) >> 12);
    stage_pet.pose = P_JOY;
    stage_pet.ov = -1;
    int lean_u = C.lean >> 8;
    int lean_res = lean_u;
    if (stage_game_art(0)) {
        int sn = (int)((s64)isin(C.walk) * k >> 12), as = iabs(sn);
        int ph = as < 1434 ? 0 : as < 3481 ? (sn > 0 ? 1 : 3) : (sn > 0 ? 2 : 4);
        int ov;
        if (!C.warmed) {
            C.warmed = 1;
            for (int l = 1; l < 4; l++) for (int p = 0; p < 5; p++) stage_warm(PA_GM(PG_RUN(l % 3, p, 0)));
            for (int p = 0; p < 5; p++) stage_warm(PA_GM(PG_RUN(1, p, 1)));
        }
        int id = petart_run(lean_u * 279, ph, C.beat_t < 300, &ov);
        if (id >= 0) {
            stage_pet.pose = id; stage_pet.ov = ov;
            lean_res = lean_u - (lean_u > 37 ? 73 : lean_u < -37 ? -73 : 0);
        }
    }
    stage_pet.dx = 0;
    stage_pet.hop = (int)((s64)stage_bake_pxu() * ((iabs(isin(C.walk)) * 205 >> 12) * k >> 12) >> 16);
    stage_pet.sy = C.squash >> 4;
    stage_pet.lean = iabs(lean_res) < 4 ? 0 : lean_res;
}

static void catch_update(scr_t *s, int dt) {
    (void)s;
    stage_update();
    C.pt += dt;
    int prev = C.x;
    C.x += (int)((s64)(C.tx - C.x) * exp_decay(13, dt) >> 12);
    int v = dt > 0 ? (int)((s64)(C.x - prev) * 1000 / dt) : 0;
    stage_x = C.x;
    if (C.phase == PH_INTRO) {
        int n = C.pt / 600;
        if (n != C.cnt && n < 3) { C.cnt = n; sfx(SFX_COUNT); }
        if (C.pt >= 1800) { C.phase = PH_PLAY; C.pt = 0; sfx(SFX_GO); }
    } else if (C.phase == PH_PLAY) {
        C.time += dt;
        C.spawn_t -= dt;
        if (C.spawn_t <= 0) {
            C.spawn_t = imax(420, 850 - C.time * 14 / 1000);
            spawn();
        }
        int cy = pet_height_q12() * 95 / 100;
        for (int i = 0; i < 10; i++) {
            treat_t *d = &pool[i];
            if (!d->vis) continue;
            d->y -= d->vy * dt / 1000;
            d->rz += d->rzv * dt / 1000; d->ry += 326 * dt / 1000;
            int dx = iabs(d->x - C.x);
            int sx = game_x16(d->x) >> 4, sy = game_y16(d->y, 0) >> 4;
            if (d->y < cy + 1229 && d->y > cy - 1843 && dx < 2458) {
                int star = d->kind == K_STAR;
                C.score += star ? 3 : 1;
                fx_sparks(sx, sy, star ? 12 : 6, star ? RGB(0xFFE08A) : WHITE);
                if (star) fx_text(sx, sy - 8, "+3", WHITE, RGB(0xE99A00), TY_HEAD);
                else fx_text(sx, sy - 8, "+1", WHITE, RGB(0xE0566B), TY_BODY);
                sfx(star ? SFX_STAR : SFX_CATCH);
                C.beat_t = 0;
                d->vis = 0;
            } else if (d->y < 614) {
                fx_ring(sx, sy, WHITE, 10);
                d->vis = 0;
            }
        }
        if (C.time >= DUR) {
            C.phase = PH_FINISH; C.pt = 0; sfx(SFX_GO);
            for (int i = 0; i < 10; i++) pool[i].vis = 0;
            C.fin_t = 0; C.anim_t = 0;
        }
    } else if (C.phase == PH_FINISH && C.pt > 1200) {
        C.phase = PH_RESULT; C.pt = 0;
        C.stars = C.score >= 30 ? 3 : C.score >= 18 ? 2 : C.score >= 8 ? 1 : 0;
        C.frac = imin(4096, C.score * 4096 / 32);
        sfx(SFX_FANFARE);
        if (C.stars) fx_confetti(30 + C.stars * 15);
        dbg_note("[game] catch score %d stars %d reward %d/4096", C.score, C.stars, C.frac);
    }
    pet_pose(dt, v);
}

static void draw_treat(const treat_t *d) {
    static const int IDS[3] = { A_G_APPLE, A_G_DONUT, A_G_STAR };
    int X = game_x16(d->x), Y = game_y16(d->y, 0);
    if (Y > Q(260) || Y < -Q(40)) return;
    gfx_xf_push();
    gfx_xf_translate(X, Y);
    if (d->kind == K_STAR) { gfx_xf_scale(imax(iabs(icos(d->ry)), 500), 4096); gfx_xf_rotate(d->rz); }
    else if (d->kind == K_DONUT) gfx_xf_scale(imax(iabs(icos(d->ry)), 1600), 4096);
    else gfx_xf_rotate(d->rz);
    gfx_img(IMG(IDS[d->kind]), 0, 0, 256);
    gfx_xf_pop();
}

static void catch_draw(scr_t *s, int v) {
    (void)s;
    stage_under = catch_shadows;
    for (int i = 0; i < 10; i++) if (pool[i].vis) draw_treat(&pool[i]);
    game_hud(v, C.time * 4096 / DUR, C.score, A_G_APPLE14);
    if (C.phase == PH_INTRO) { int n = C.pt / 600; if (n < 3) game_bigword(GW_3 + n, C.pt - n * 600); }
    else if (C.phase == PH_PLAY && C.pt < 600) game_bigword(GW_GO, C.pt);
    else if (C.phase == PH_FINISH) game_bigword(GW_FINISH, imin(C.pt, 400));
}
static void catch_draw_top(scr_t *s, int v) {
    (void)s; (void)v;
    if (C.phase == PH_RESULT) game_result(C.pt, C.score, C.stars, "Caught");
}

static void catch_wheel(scr_t *s, int d) {
    (void)s;
    if (C.phase == PH_RESULT) return;
    C.tx = iclamp(C.tx + d * 1152, -11059, 11059);
}
static void catch_button(scr_t *s, int b) {
    (void)s;
    if (C.phase == PH_RESULT) {
        if ((b == UI_CENTER || b == UI_MENU) && C.pt > 1300) { sfx(SFX_SELECT); game_exit(C.frac); }
        return;
    }
    if (b == UI_MENU) { sfx(SFX_BACK); game_exit(-1); }
}
static int catch_hints(scr_t *s, hint_t *h) {
    (void)s;
    int n = 0;
    if (C.phase == PH_RESULT) HINT(G_CENTER, "Continue");
    else { HINT(G_WHEEL, "Move"); HINT(G_MENU, "Quit"); }
    return n;
}

#if TAMA_DBG
int catch_host_wheel(int mode) {
    if (!is_top(SC_CATCH) || C.phase == PH_RESULT || mode == 2) return 0;
    int cy = pet_height_q12() * 95 / 100, best = -1;
    for (int i = 0; i < 10; i++) if (pool[i].vis && pool[i].y > cy && (best < 0 || pool[i].y < pool[best].y)) best = i;
    if (best < 0) return 0;
    int diff = pool[best].x - C.tx;
    return diff > 600 ? 1 : diff < -600 ? -1 : 0;
}
#endif

static const screen_def_t catch_def = { .input_wheel = catch_wheel, .input_button = catch_button, .update = catch_update,
                                        .draw = catch_draw, .draw_top = catch_draw_top, .hints = catch_hints, .keep_awake = 1 };

static void seq_played(int t) {
    if (seq_step == 0) {
        if (seq_opt >= 0) act_played(seq_opt);
        pet_place_rug();
        pet_play(PA_JOY, 1200, 0);
        sfx(SFX_HAPPY);
        seq_step = 1;
    }
    if (seq_step == 1 && t >= 300) { fx_hearts(head_x(), head_y(), 5); seq_step = 2; }
    if (seq_step == 2 && t >= 1200) seq = SEQ_NONE;
}

void ui_catch_register(void) {
    ui_screen_register(SC_CATCH, &catch_def);
    ui_seq_register(SEQ_PLAYED, seq_played);
}
