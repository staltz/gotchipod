#include "ui_int.h"
#include "audio.h"
#include "petart.h"
#ifdef TAMA_HOST
#include <stdio.h>
#endif
#include "dbgcmd.h"

#define BEAT_US 576923
#define BEAT_MS(n) ((int)((s64)(n) * BEAT_US / 1000))
#define HALF_MS(n2) ((int)((s64)(n2) * (BEAT_US / 2) / 1000))
#define SPEED 118
#define TX 62
#define TY 196
#define NMAX 64
enum { PH_PLAY, PH_RESULT };
enum { H_NONE, H_PERFECT, H_GOOD, H_MISS };
typedef struct { int t, hz, hit, ht; } note_t;

static const int SCALE[7] = { 523, 587, 659, 784, 880, 1047, 1175 };
static const u8 BARS[6][4] = { {1,0,1,0}, {1,0,1,1}, {1,1,0,1}, {1,1,1,0}, {1,0,1,1}, {1,1,1,1} };

static note_t notes[NMAX];
static int nnotes, END;
static struct {
    int phase, pt, time, beat_i, points, combo, pulse, frac, stars, jt, judge;
    int beat_t, squash, anim_t, warmed;
} R;

static void make_chart(void) {
    int deg = 2;
    nnotes = 0;
    for (int bar = 0; bar < 12; bar++) {
        int idx = imin(5, (bar * 500 + rnd_range(0, 1500)) / 1000);
        for (int i = 0; i < 4; i++) {
            if (!BARS[idx][i]) continue;
            deg = iclamp(deg + rnd_range(0, 5) - 2, 0, 6);
            notes[nnotes++] = (note_t){ HALF_MS(2 * (4 + bar * 4 + i)), SCALE[deg], H_NONE, 0 };
            if (bar >= 6 && i == 1 && rnd_range(0, 100) < 35)
                notes[nnotes++] = (note_t){ HALF_MS(2 * (4 + bar * 4 + i) + 1), SCALE[iclamp(deg + 1, 0, 6)], H_NONE, 0 };
        }
    }
    END = notes[nnotes - 1].t + BEAT_MS(2);
}

void rhythm_start(void) {
    memset(&R, 0, sizeof R);
    make_chart();
    R.phase = PH_PLAY; R.time = -400; R.jt = 9000; R.beat_t = 9000; R.squash = 4096;
    pet_place_rug();
    stage_enter(1);
    stage_warm(P_SMILE); stage_warm(P_JOY); stage_warm(P_HAPPY); stage_warm(stage_idle_pose());
    stage_game_art(1);
}

static void pet_pose(int dt) {
    R.anim_t += dt; R.beat_t = imin(R.beat_t + dt, 9000);
    if (R.phase == PH_RESULT) { if (R.pt < 1200) stage_pose_joy(R.pt); else stage_pose_idle(R.anim_t); return; }
    int b = R.beat_t, tq;
    stage_pet.dx = 0; stage_pet.lean = 0; stage_pet.hop = 0; stage_pet.ov = -1;
    if (b < 360) {
        stage_pet.pose = P_JOY;
        stage_pet.hop = stage_hop_px(isin(b * 512 / 360) * 30 / 100);
        tq = 4301;
    } else {
        stage_pet.pose = b < 500 ? P_HAPPY : P_SMILE;
        tq = 4096 - imax(0, 328 - (b - 360) * 1638 / 1000);
    }
    if (stage_game_art(1)) {
        int roll = isin(R.anim_t * 847 / 1000), tail = isin(R.anim_t * 1304 / 1000);
        if (!R.warmed) {
            R.warmed = 1;
            for (int u = 1; u >= 0; u--) for (int r = 0; r < 3; r++) for (int t = 0; t < 3; t++) stage_warm(PA_GM(PG_DANCE(u, r, t)));
            for (int r = 0; r < 3; r++) for (int t = 0; t < 3; t++) stage_warm(PA_GM(PG_DANCE(2, r, t)));
        }
        int ov, id = petart_dance(b < 360, roll > 2048 ? 1 : roll < -2048 ? -1 : 0, tail > 2048 ? 1 : tail < -2048 ? -1 : 0, b >= 500, &ov);
        if (id >= 0) { stage_pet.pose = id; stage_pet.ov = ov; }
    }
    R.squash += (int)((s64)(tq - R.squash) * exp_decay(30, dt) >> 12);
    stage_pet.sy = R.squash >> 4;
}

static void rhythm_update(scr_t *s, int dt) {
    (void)s;
    stage_update();
    R.pt += dt; R.jt += dt;
    R.pulse = imax(0, R.pulse - dt * 4 * 4096 / 1000);
    for (int i = 0; i < nnotes; i++) if (notes[i].hit) notes[i].ht += dt;
    if (R.phase == PH_PLAY) {
        R.time += dt;
        while (R.time >= BEAT_MS(R.beat_i)) {
            sfx(R.beat_i & 1 ? SFX_HAT : SFX_KICK); R.pulse = 4096;
            if (R.beat_i < 4) sfx(SFX_COUNT);
            R.beat_i++;
        }
        for (int i = 0; i < nnotes; i++) if (!notes[i].hit && R.time - notes[i].t > 170) { notes[i].hit = H_MISS; notes[i].ht = 0; R.combo = 0; }
        if (R.time >= END) {
            R.phase = PH_RESULT; R.pt = 0;
            R.frac = imin(4096, R.points * 4096 / (nnotes * 3));
            R.stars = R.points * 5 >= nnotes * 12 ? 3 : R.points * 2 >= nnotes * 3 ? 2 : R.points * 5 >= nnotes * 3 ? 1 : 0;
            sfx(SFX_FANFARE);
            if (R.stars) fx_confetti(30 + R.stars * 15);
            dbg_note("[game] rhythm points %d of %d, stars %d reward %d/4096", R.points, nnotes * 3, R.stars, R.frac);
        }
    }
    pet_pose(dt);
}

static void hit(void) {
    int now = R.time + iclamp((int)(plat_ms() - T), 0, 50);
    int best = -1, bd = 9000;
    for (int i = 0; i < nnotes; i++) { if (notes[i].hit) continue; int d = iabs(notes[i].t - now); if (d < bd) { bd = d; best = i; } }
    if (best < 0 || bd > 170) { sfx(SFX_HAT); return; }
    int perfect = bd < 70;
    notes[best].hit = perfect ? H_PERFECT : H_GOOD; notes[best].ht = 0;
    R.points += perfect ? 3 : 1; R.combo++;
    sfx_note(notes[best].hz, 220);
    R.beat_t = 0;
    R.judge = perfect; R.jt = 0;
    fx_ring(TX, TY, perfect ? RGB(0xFFE08A) : WHITE, 16);
    if (perfect) fx_sparks(TX, TY, 6, RGB(0xFFE08A));
    static const u16 nc[4] = { RGB(0xFF6B9A), RGB(0x8E7CF0), RGB(0x3DB8F5), RGB(0xFFB01F) };
    int hy = game_y16(pet_height_q12() * 11 / 10, 1) >> 4;
    fx_t *p = fx_add(FX_NOTE, 160 + rnd_range(-20, 20), hy, rnd_range(-15, 15), -40, 13, 900);
    p->grow = 1; p->color = nc[R.combo % 4];
}

static void rhythm_draw(scr_t *s, int v) {
    (void)s;
    game_hud(v, imin(4096, imax(0, R.time) * 4096 / END), R.points, A_G_NOTE14);
    if (R.phase != PH_PLAY) return;
    int k = ease_out(v);
    gfx_xf_push();
    gfx_xf_translate(0, ((4096 - imin(k, 4096)) * Q(60)) >> 12);
    gfx_rrect(Q(14), Q(TY - 17), Q(292), Q(34), Q(17), RGB(0x28180E), 140);
    gfx_rrect(Q(16), Q(TY - 15), Q(288), Q(30), Q(15), WHITE, 31);
    int b = R.time <= 0 ? 0 : (int)((s64)R.time * 1000 / BEAT_US);
    while (BEAT_MS(b) < R.time) b++;
    for (; BEAT_MS(b) < R.time + BEAT_MS(3); b++) {
        int x16 = Q(TX) + (BEAT_MS(b) - R.time) * (SPEED * 16) / 1000;
        if (x16 > Q(20) && x16 < Q(298)) gfx_rrect(x16 - Q(0.6), Q(TY - 8), Q(1.2), Q(16), 0, WHITE, 56);
    }
    int pr = Q(13) + (R.pulse * Q(2.5) >> 12);
    gfx_ring(Q(TX), Q(TY), pr, Q(2.6), WHITE, 256);
    gfx_circle(Q(TX), Q(TY), pr - Q(2.5), WHITE, 51);
    for (int i = 0; i < nnotes; i++) {
        const note_t *n = &notes[i];
        int x16 = Q(TX) + (n->t - R.time) * (SPEED * 16) / 1000;
        if (x16 > Q(312) || x16 < Q(10)) continue;
        if (n->hit == H_PERFECT || n->hit == H_GOOD) {
            int kk = prog(n->ht, 0, 250);
            if (kk >= 4096) continue;
            gfx_circle(Q(TX), Q(TY), Q(11) + (Q(12) * kk >> 12), n->hit == H_PERFECT ? RGB(0xFFE08A) : WHITE, (4096 - kk) >> 4);
            continue;
        }
        int a = n->hit == H_MISS ? imax(0, (500 - n->ht) * 256 / 1000) : iclamp((Q(304) - x16) * 256 / Q(20), 0, 256);
        if (a <= 0) continue;
        gfx_circle(x16, Q(TY + 2), Q(10.5), 0, a * 64 / 256);
        gfx_circle(x16, Q(TY), Q(10.5), n->hit == H_MISS ? RGB(0xB9B2C9) : ACC, a);
        gfx_ellipse(x16, Q(TY - 4.5), Q(7), Q(3.6), 0, WHITE, a * 72 / 256);
        gfx_alpha(a);
        gfx_img(IMG(A_G_NOTE11), (x16 + 8) >> 4, TY, 256);
        gfx_alpha(256);
    }
    if (R.jt < 500) {
        int kk = ease_back(prog(R.jt, 0, 180));
        int a = 256 - (prog(R.jt, 350, 150) >> 4);
        if (kk > 0 && a > 0) {
            gfx_xf_push();
            gfx_xform(Q(TX + 6), Q(TY - 30) - R.jt * 16 / 100, kk, kk);
            gfx_alpha(a);
            tx_st(TY_HEAD, TR(R.judge ? "Perfect!" : "Good"), 0, 0, R.judge ? RGB(0xFFE08A) : WHITE, RGB(0x5B3A1E), 8, AL_CENTER);
            gfx_alpha(256);
            gfx_xf_pop();
        }
    }
    if (R.combo >= 3) tx_st(TY_BODY, TRF("{n} combo", "n", TI(R.combo)), Q(298), Q(TY - 27), WHITE, RGB(0x5B3A1E), 7, AL_RIGHT);
    gfx_xf_pop();
    if (R.time >= 0 && R.time < BEAT_MS(4)) {
        int c = (int)((s64)R.time * 1000 / BEAT_US);
        if (c < 4) game_bigword(c < 3 ? GW_3 + c : GW_GO, R.time - BEAT_MS(c));
    }
}
static void rhythm_draw_top(scr_t *s, int v) {
    (void)s; (void)v;
    if (R.phase == PH_RESULT) game_result(R.pt, R.points, R.stars, "Score");
}

static void rhythm_button(scr_t *s, int b) {
    (void)s;
    if (R.phase == PH_RESULT) {
        if ((b == UI_CENTER || b == UI_MENU) && R.pt > 1300) { sfx(SFX_SELECT); game_exit(R.frac); }
        return;
    }
    if (b == UI_MENU) { sfx(SFX_BACK); game_exit(-1); return; }
    if (b == UI_CENTER) hit();
}
static int rhythm_hints(scr_t *s, hint_t *h) {
    (void)s;
    int n = 0;
    if (R.phase == PH_RESULT) HINT(G_CENTER, "Continue");
    else { HINT(G_CENTER, "Tap on the beat"); HINT(G_MENU, "Quit"); }
    return n;
}

#if TAMA_DBG
int rhythm_host_tap(int mode) {
    if (!is_top(SC_RHYTHM) || R.phase != PH_PLAY || mode == 4) return 0;
    int now = R.time + (int)(plat_ms() - T) + 33;
    for (int i = 0; i < nnotes; i++) {
        if (notes[i].hit) continue;
        if (mode == 3 && i % 4 == 3) continue;
        int late = mode == 2 || (mode == 3 && (i & 1)) ? 100 : 0;
        return now - (notes[i].t + late) >= -16 && now - notes[i].t < 170;
    }
    return 0;
}
#endif

static const screen_def_t rhythm_def = { .input_button = rhythm_button, .update = rhythm_update, .draw = rhythm_draw,
                                         .draw_top = rhythm_draw_top, .hints = rhythm_hints, .keep_awake = 1 };
void ui_rhythm_register(void) { ui_screen_register(SC_RHYTHM, &rhythm_def); }
