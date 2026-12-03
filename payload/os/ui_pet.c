#include "ui_int.h"
#include "plat.h"
#include "dbgcmd.h"
#include "room.h"
#include "wear.h"
#include "petart.h"
#include "catalog.h"
#ifdef TAMA_HOST
#include <stdio.h>
#include <stdlib.h>
#endif

pact_t pq[4];
int npq;
static u32 blink_next, blink_end;
int pet_alpha = 256, pet_bed;
static int pet_loaded = -1;

static int turned_side = -1;
void pet_play(int act, int dur, int opt) {
    pq[0].act = act; pq[0].t0 = T; pq[0].dur = (u32)dur; pq[0].opt = opt; npq = 1;
    turned_side = act == PA_HUFF ? (opt < 0 ? 1 : 0) : -1;
}
void pet_then(int act, int dur, int opt) {
    if (npq >= 4) return;
    pq[npq].act = act; pq[npq].dur = (u32)dur; pq[npq].opt = opt; npq++;
}
int pet_act(void) { return npq ? pq[0].act : PA_IDLE; }
void pet_end_action(void) {
    if (!npq) return;
    for (int i = 1; i < npq; i++) pq[i - 1] = pq[i];
    npq--;
    if (npq) pq[0].t0 = T;
}
static void pet_step(void) {
    while (npq && pq[0].dur && T - pq[0].t0 >= pq[0].dur) {
        u32 end = pq[0].t0 + pq[0].dur;
        for (int i = 1; i < npq; i++) pq[i - 1] = pq[i];
        npq--;
        if (npq) pq[0].t0 = end;
    }
    if (T >= blink_next) { blink_end = T + 130; blink_next = T + 1800 + (u32)rnd_range(0, 3500); }
}

#define ISW(id) (!PA_IS(id) && ((id) & 0x100))
typedef struct {
    int p0;
    int p1, a1;
    int ice;
    int hop;
    int sy;
    int dx;
    int pop;
} pframe_t;
static pframe_t cur;
static int look_k, ear_k;

static const img_t *pose_img(int id) { return PA_IS(id) ? petart_img(id) : ISW(id) ? PWALK(id & 255) : PET(id); }
static int is_blink(int id) { return id == P_BLINK || id == P_SMILE_BLINK || id == P_SAD_BLINK || id == P_TIRED_BLINK || id == P_SICK_BLINK; }
static int ice_of(int p) {
    switch (p) {
    case P_GULP: return P_ICE_GULP;
    case P_STROKE_A: return P_ICE_STROKE_A; case P_STROKE_B: return P_ICE_STROKE_B;
    case P_EAT_A: return P_ICE_EAT_A; case P_EAT_B: return P_ICE_EAT_B;
    case P_BATH_A: return P_ICE_BATH_A; case P_BATH_B: return P_ICE_BATH_B;
    case P_REFUSE_A: return P_ICE_REFUSE_A; case P_REFUSE_B: return P_ICE_REFUSE_B;
    case P_SHOCK: return P_ICE_SHOCK; case P_SHOCK_AIR: return P_ICE_SHOCK_AIR;
    case P_WOW: return P_ICE_WOW;
    }
    return -1;
}
static int expr_of_mood(int mood) { return mood == MOOD_HAPPY ? 1 : (mood == MOOD_SAD || mood == MOOD_HUNGRY) ? 2 : mood == MOOD_TIRED ? 3 : 0; }
static int mood_x(int mood) { return mood == MOOD_SICK ? 4 : expr_of_mood(mood); }
static int hopS(int q12, int S) { return q12 * S >> 12; }

static pframe_t pet_frame(void) {
    pframe_t f = { P_IDLE, -1, 0, -1, 0, 256, 0, 4096 };
    int blink = T < blink_end;
    int act = pet_act();
    int a = npq ? (int)(T - pq[0].t0) : (int)T;
    int mood = pet_mood();
    int S = pet_S();
    int slow = mood == MOOD_SAD || mood == MOOD_TIRED || mood == MOOD_SICK || mood == MOOD_HUNGRY;
    f.sy = 256 + (wave(T, slow ? 4987 : 2992) * 14 >> 12) * 256 / 1000;
    if (pet_bed && act != PA_STIR) act = PA_SLEEP;
    switch (act) {
    case PA_IDLE:
        if (turned_side >= 0 && !pet_bed) {
            int body, ov;
            if (petart_turn(G.pet.species, G.pet.coat, pet_dstage(), turned_side, mood_x(mood), blink, &body, &ov)) { f.p0 = body; f.p1 = ov; f.a1 = 256; }
            else f.p0 = turned_side ? P_HUFF_L : P_HUFF_R;
        } else if (mood == MOOD_HAPPY) {
            u32 ph = T % 5500;
            if (ph < 900) { f.p0 = P_HOP_ARMS; f.hop = hopS(iabs(isin((int)(ph * 512 / 450))) * 13 / 100, S); }
            else f.p0 = blink ? P_SMILE_BLINK : P_SMILE;
        } else if (mood == MOOD_SAD || mood == MOOD_HUNGRY) f.p0 = blink ? P_SAD_BLINK : P_SAD;
        else if (mood == MOOD_TIRED) f.p0 = (T % 6500) < 1300 ? P_YAWN : (blink ? P_TIRED_BLINK : P_TIRED);
        else if (mood == MOOD_SICK) f.p0 = blink ? P_SICK_BLINK : P_SICK;
        else f.p0 = blink ? P_BLINK : P_IDLE;
        break;
    case PA_SMILE: f.p0 = blink ? P_SMILE_BLINK : P_SMILE; break;
    case PA_WALK: {
        int body, fov, ice;
        if (petart_walk(G.pet.species, G.pet.coat, pet_dstage(), pet_face, walk_phase(), mood_x(mood), blink, &body, &fov, &ice)) {
            f.p0 = body; f.p1 = fov; f.a1 = 256; f.ice = ice;
        } else if (mood == MOOD_SICK) f.p0 = blink ? P_SICK_BLINK : P_SICK;
        else {
            int front;
            f.p0 = walk_pose(expr_of_mood(mood), &front);
            if (front) f.dx = walk_sin() >> 12;
        }
        f.hop = iabs(walk_sin()) * 5 / 100;
        break;
    }
    case PA_STROKE:
        f.p0 = isin(a * 1141 / 1000) >= 0 ? P_STROKE_A : P_STROKE_B;
        f.sy = 246 + (isin(a * 1141 / 1000) * 4 >> 12);
        break;
    case PA_JOY: {
        int dur = (int)pq[0].dur;
        int fade = imax(0, 4096 - a * 4096 / (dur * 12 / 10));
        f.p0 = P_JOY;
        f.hop = hopS((iabs(isin(a * 1178 / 1000)) * 34 / 100) * fade >> 12, S);
        f.sy = 256 + (isin(a * 2355 / 1000) * 6 / 100 >> 4);
        break;
    }
    case PA_POP: {
        f.p0 = P_JOY;
        f.pop = ease_back(prog(a, 0, 550));
        f.hop = isin(prog(a, 0, 700) >> 3) / 2;
        break;
    }
    case PA_EAT: f.p0 = isin(a * 1548 / 1000) > 0 ? P_EAT_A : P_EAT_B; break;
    case PA_BATH: f.p0 = (a % 420) < 210 ? P_BATH_A : P_BATH_B; f.sy = 256 + (wave((u32)a, 785) * 3 / 100 >> 4); break;
    case PA_GULP:
        if (a < 600) f.p0 = P_GULP;
        else { f.p0 = P_WOW; f.sy = 240; f.dx = isin(a * 6519 / 1000) >> 12; }
        break;
    case PA_WOW: f.p0 = P_WOW; break;
    case PA_REFUSE: f.p0 = isin(a * 2118 / 1000) >= 0 ? P_REFUSE_A : P_REFUSE_B; break;
    case PA_STARTLE: {
        int big = pq[0].opt ? pq[0].opt : 4096;
        if (a < 90) { f.p0 = P_SHOCK; f.sy = 215; }
        else if (a < 560) {
            int k = (a - 90) * 4096 / 470;
            f.p0 = P_SHOCK_AIR; f.hop = hopS((isin(k >> 3) * 42 / 100) * big >> 12, S); f.sy = k < 2048 ? 287 : 264;
        } else if (a < 680) { f.p0 = P_SHOCK; f.sy = 215; }
        else { f.p0 = P_SHOCK; f.dx = isin(a * 6845 / 1000) * 2 >> 12; }
        break;
    }
    case PA_COWER: if (a < 1150) { f.p0 = P_COWER; f.dx = isin(a * 6519 / 1000) * 2 >> 12; } else f.p0 = P_PEEK; break;
    case PA_LAUGH: f.p0 = isin(a * 3422 / 1000) < 0 ? P_LAUGH_A : P_LAUGH_B; f.hop = hopS(iabs(isin(a * 1711 / 1000)) * 3 / 100, S); break;
    case PA_ROFL: f.p0 = isin(a * 896 / 1000) < 0 ? P_ROFL_A : P_ROFL_B; break;
    case PA_HUFF:
        f.p0 = a < 130 ? P_HUFF : pq[0].opt < 0 ? P_HUFF_L : P_HUFF_R;
        if (a < 300) f.sy = 256 + (isin(a * 512 / 300) * 9 / 100 >> 4);
        if (a < 500) f.hop = hopS(iabs(isin(a * 2048 / 1000)) * 4 / 100, S);
        if (turned_side >= 0) { int b, o; petart_turn(G.pet.species, G.pet.coat, pet_dstage(), turned_side, mood_x(mood), 0, &b, &o); }
        break;
    case PA_WAVE: {
        int s = isin(a * 1467 / 1000);
        f.p0 = s > 1640 ? P_WAVE_A : s > -2900 ? P_WAVE_B : P_WAVE_C;
        break;
    }
    case PA_PRAY: {
        int body;
        f.p0 = petart_spirit(G.pet.species, G.pet.coat, pet_dstage(), 0, &body) ? body : P_SMILE;
        f.sy = 256 + (wave(T, 5027) * 2 / 100 >> 4);
        break;
    }
    case PA_READ: {
        int body;
        f.p0 = petart_spirit(G.pet.species, G.pet.coat, pet_dstage(), 1, &body) ? body : P_SMILE;
        f.sy = 256 + (wave(T, 4488) * 15 / 1000 >> 4);
        break;
    }
    case PA_SLEEP: f.p0 = P_SLEEP; f.sy = 256 + (wave(T, 5027) * 3 / 100 >> 4); break;
    case PA_STIR: f.p0 = a < 1100 ? P_STIR : P_SLEEP; if (a < 120) f.sy = 238; break;
    }
    if (G.pet.sick && !pet_bed && f.ice < 0) {
        f.ice = ice_of(f.p0);
        if (f.p0 == P_JOY) f.ice = petart_ice_joy(G.pet.species, G.pet.coat, pet_dstage());
        else if (act == PA_IDLE && turned_side < 0) petart_ice_joy(G.pet.species, G.pet.coat, pet_dstage());
    }
    if (act == PA_IDLE && !blink && !pet_bed && (f.p0 == P_IDLE || f.p0 == P_SMILE) && f.hop == 0) {
        int sm = f.p0 == P_SMILE;
        if (ear_k > 2048) f.p0 = sm ? P_SMILE_EAR : P_IDLE_EAR;
        else if (iabs(look_k) > 2300) f.p0 = look_k > 0 ? (sm ? P_SMILE_LOOK_R : P_IDLE_LOOK_R) : (sm ? P_SMILE_LOOK_L : P_IDLE_LOOK_L);
    }
    if (act == PA_IDLE && !pet_bed && turned_side < 0 && f.hop == 0) {
        int pm = f.p0 == P_IDLE ? 0 : f.p0 == P_SMILE ? 1 : f.p0 == P_SAD ? 2 : f.p0 == P_TIRED ? 3 : -1;
        if (pm >= 0) {
            int tq = isin((int)((s64)T * (slow ? 235 : 391) / 1000)) * pe_tail_amp_q12[pm] >> 12;
            int id = petart_tail(G.pet.species, G.pet.coat, pet_dstage(), pm, tq);
            if (id >= 0) f.p0 = id;
        }
    }
    return f;
}

typedef struct {
    int tx, ty;
    int hop;
    int kx, ky;
    int exact;
    int dx;
} ptf_t;
static ptf_t tf;
static int rug_fy_q4(void) { return home_ground[pet_dstage()][1].floor_y_q4; }
static int rug_oy(void) { return (rug_fy_q4() + 8) >> 4; }

typedef struct { int fx, fy, ax, ay, k, id; } rs_t;
static rs_t rs = { 160, 120, 160, 120, 256, 1 };
static int fl_on;
static int floor_view(void) { return room_view_from() >= ROOM_WROOM || room_view_now() >= ROOM_WROOM; }
static void rs_update(void) {
    int fx, fy, dx, dy, k;
    fl_on = 0;
    if (!pet_bed && floor_view() && room_pet_xf_floor_now(pet_wx >> 4, pet_wz >> 4, &fx, &fy, &dx, &dy, &k)) fl_on = 1;
    else room_pet_xf_at(pet_bed || room_cam_bed(), &fx, &fy, &dx, &dy, &k);
    rs.fx = fx; rs.fy = fy; rs.ax = fx + dx; rs.ay = fy + dy; rs.k = k;
    rs.id = dx == 0 && dy == 0 && k == 256;
}
static void rs_pt(int x, int y, int *ox, int *oy) {
    if (rs.id) { *ox = x; *oy = y; return; }
    *ox = rs.ax + ((x - rs.fx) * rs.k >> 8);
    *oy = rs.ay + ((y - rs.fy) * rs.k >> 8);
}
static void rs_push(void) {
    gfx_xf_push();
    if (!rs.id) gfx_xform(Q(rs.ax) - rs.fx * rs.k / 16, Q(rs.ay) - rs.fy * rs.k / 16, rs.k * 16, rs.k * 16);
}
static void rs_pop(void) { gfx_xf_pop(); }

static void make_tf(const pframe_t *f) {
    rs_update();
    int k = pet_bed || fl_on ? 4096 : pet_k12();
    int sx = 256 - (f->sy - 256) / 2;
    tf.dx = f->dx;
    tf.kx = (int)((s64)k * sx >> 8) * f->pop >> 12;
    tf.ky = (int)((s64)k * f->sy >> 8) * f->pop >> 12;
    if (pet_bed) { tf.tx = tf.ty = 0; tf.hop = 0; }
    else if (fl_on) { tf.tx = tf.ty = 0; tf.hop = (int)((s64)f->hop * gnd_pxu(614) * 250 >> 24); }
    else {
        tf.tx = (int)((s64)pet_wx * gnd_pxu(pet_wz) >> 16);
        tf.ty = gnd_y(pet_wz) - rug_fy_q4();
        tf.hop = (int)((s64)f->hop * gnd_pxu(pet_wz) * 250 >> 24);
    }
    if (!rs.id) {
        int cy = rug_oy(), kk = rs.k;
        tf.tx = (rs.ax - 160 + ((160 - rs.fx) * kk >> 8)) * 16 + (int)((s64)(tf.tx + tf.dx * 16) * kk >> 8);
        tf.dx = 0;
        tf.ty = (rs.ay - cy + ((cy - rs.fy) * kk >> 8)) * 16 + (int)((s64)tf.ty * kk >> 8);
        tf.hop = (int)((s64)tf.hop * kk >> 8);
        tf.kx = (int)((s64)tf.kx * kk >> 8);
        tf.ky = (int)((s64)tf.ky * kk >> 8);
    }
    tf.exact = tf.kx == 4096 && tf.ky == 4096;
}
static void tf_pt(int px, int py, int *ox, int *oy) {
    int cy = rug_oy();
    *ox = 160 + (int)((s64)(px - 160) * tf.kx >> 12) + ((tf.tx + 8) >> 4) + tf.dx;
    *oy = cy + (int)((s64)(py - cy) * tf.ky >> 12) + ((tf.ty - tf.hop + 8) >> 4);
}

static const short *anchor(void) { return pet_anchor[G.pet.species * PET_STAGES + pet_dstage()]; }
static void pose_head(int id, int *x, int *y) {
    int i = G.pet.species * PET_STAGES + pet_dstage();
    if (PA_IS(id)) { if (!petart_head(id, G.pet.species, pet_dstage(), x, y)) { *x = anchor()[0]; *y = anchor()[1]; } }
    else if (ISW(id)) { *x = pet_head_walk[i][id & 255][0]; *y = pet_head_walk[i][id & 255][1]; }
    else if ((id & 255) < 58) { *x = pet_head_base[i][id][0]; *y = pet_head_base[i][id][1]; }
    else { *x = anchor()[0]; *y = anchor()[1]; }
}
static void head_pt(int *x, int *y) {
    if (pet_bed) { rs_pt(anchor()[4], anchor()[5], x, y); return; }
    int hx, hy;
    pose_head(cur.p0, &hx, &hy);
    tf_pt(hx, hy, x, y);
}
static void body_pt(int *x, int *y) {
    if (pet_bed) rs_pt(anchor()[2], anchor()[3], x, y);
    else tf_pt(anchor()[2], anchor()[3], x, y);
}
int head_x(void) { int x, y; head_pt(&x, &y); return x; }
int head_y(void) { int x, y; head_pt(&x, &y); return y; }
int body_x(void) { int x, y; body_pt(&x, &y); return x; }
int body_y(void) { int x, y; body_pt(&x, &y); return y; }
void pet_foot(int *x, int *y) { tf_pt(160, rug_oy(), x, y); }

static int last_p0 = -1, last_ice = -1, last_p1 = -1, last_bed, prev_p0 = -1, prev_ice = -1, prev_p1 = -1;
static u32 diss_t0;
#define DISS_MS 90
static int osc_group(int id) {
    switch (id) {
    case P_EAT_A: case P_EAT_B: return 1;
    case P_STROKE_A: case P_STROKE_B: return 2;
    case P_BATH_A: case P_BATH_B: return 3;
    case P_REFUSE_A: case P_REFUSE_B: return 4;
    case P_LAUGH_A: case P_LAUGH_B: return 5;
    case P_ROFL_A: case P_ROFL_B: return 6;
    case P_WAVE_A: case P_WAVE_B: case P_WAVE_C: return 7;
    case P_SHOCK: case P_SHOCK_AIR: return 8;
    case P_HUFF_L: case P_HUFF_R: return 9;
    }
    return 0;
}
static int diss_ok(int a, int b) {
    if (is_blink(a) || is_blink(b)) return 0;
    if (!ISW(a) && !ISW(b) && osc_group(a) && osc_group(a) == osc_group(b)) return 0;
    if (petart_same_walk(a, b)) return 0;
    return 1;
}
static void note_frame(const pframe_t *f) {
    if (pet_bed != last_bed) { last_bed = pet_bed; last_p0 = -1; prev_p0 = -1; }
    if (f->p0 != last_p0) {
        if (last_p0 >= 0 && diss_ok(last_p0, f->p0)) { prev_p0 = last_p0; prev_ice = last_ice; prev_p1 = last_p1; diss_t0 = T; }
        last_p0 = f->p0;
    }
    last_ice = f->ice; last_p1 = f->p1;
}

int food_kind = -1, food_prog;
static int bath_on, bath_k;
void pet_bath(int on) { bath_on = on; }

static void draw_food(const u16 *tint) {
    if (food_kind < 0) return;
    int sp = G.pet.species, st = pet_dstage();
    int s = imax(82, 4096 - food_prog);
    const short (*pt)[2] = pet_food_pt[sp * PET_STAGES + st];
    const img_t *bowl = FOOD(sp, st, FOOD_BOWL);
    if (!bowl) return;
    if (food_kind == 0) {
        gfx_img_tint(bowl, 0, 0, 256, tint);
        gfx_img_smooth(FOOD(sp, st, FOOD_MOUND), 0, 0, pt[1][0], pt[1][1], (2048 + s / 2) >> 4, s >> 4, 256, tint);
    } else gfx_img_smooth(FOOD(sp, st, FOOD_DONUT), 0, 0, pt[2][0], pt[2][1], s >> 4, s >> 4, 256, tint);
}

static void draw_bubbles(int front, const u16 *tint) {
    if (bath_k < 82) return;
    const img_t *im = IMG(A_I_BUBBLE3D);
    int S = pet_S();
    int adult_pxu = home_ground[2][1].pxu_q8;
    for (int i = 0; i < 16; i++) {
        int an = i * 64 + (i & 1) * 33, r = 1720 + (i % 3) * 410;
        int ux = icos(an) * r >> 12, uz = (isin(an) * r >> 12) * 9 / 10 + 410;
        if ((uz > 0) != front) continue;
        int uy = 492 + (i % 4) * 532, ur = 532 + (i % 3) * 164;
        u32 t = ut();
        int pulse = 4096 + (isin((int)(t * 815 / 1000) + i * 163) * 12 / 100);
        int bob = isin((int)(t * 489 / 1000) + i * 163) * 3 / 100;
        int rr = (int)((s64)ur * bath_k >> 12) * pulse >> 12;
        rr = rr * S >> 12;
        int wx = pet_wx + (ux * S >> 12), wy = (uy + bob) * S >> 12, wz = pet_wz + (uz * S >> 12);
        int sx, sy;
        world_xy(wx, wy, wz, &sx, &sy);
        int rpx = (int)((s64)rr * gnd_pxu(wz) >> 16);
        int base_q4 = (int)((s64)983 * adult_pxu >> 16);
        int sc = (int)((s64)rpx * 4096 / base_q4);
        if (sc < 80) continue;
        gfx_xf_push();
        gfx_xform(sx, sy, sc, sc);
        gfx_img_tint(im, 0, 0, 256, tint);
        gfx_xf_pop();
    }
}

int dbg_frames[8], dbg_nframes, dbg_bg = -1, dbg_dx;
static void draw_debug_frames(int pan) {
    gfx_offset(-pan, 0);
    int sp = G.pet.species, st = G.pet.stage, coat = G.pet.coat;
    assets_load_pwalk(sp, coat, st);
    assets_load_food();
    assets_load_portraits();
    for (int i = 0; i < dbg_nframes; i++) {
        int kind = dbg_frames[i] >> 8, idx = dbg_frames[i] & 255;
        const img_t *im = kind == 0 ? PET(idx) : kind == 1 ? PWALK(idx) : kind == 2 ? FOOD(sp, st, idx) : PORTRAIT(sp, coat, st);
        if (!im) continue;
        if (kind == 3) { gfx_img(im, 160 + dbg_dx, 120, 256); continue; }
        int px = im->x + im->w / 2 + dbg_dx, py = im->y + im->h - 5;
        gfx_sprite(im, dbg_dx, 0, px, py, 256, 256, 256, NULL, 2);
        gfx_sprite(im, dbg_dx, 0, px, py, 256, 256, 256, NULL, 1);
    }
    gfx_offset(0, 0);
}

static int wpose_of(int id) { return petart_wear_pose(id); }
static void put(const img_t *im, int mode, int a, const u16 *tint, int hop, int squash, int wpose) {
    if (!im || a <= 0) return;
    int kx = tf.kx, ky = tf.ky, h = hop ? tf.hop : 0;
    if (!squash) { kx = ky = (int)((s64)(pet_bed ? 4096 : pet_k12()) * cur.pop >> 12); if (!rs.id) kx = ky = (int)((s64)kx * rs.k >> 8); }
    int oy = rug_oy();
    if (tf.exact) {
        int dx = ((tf.tx + 8) >> 4) + tf.dx, dy = ((tf.ty - h + 8) >> 4);
        gfx_sprite(im, dx, dy, 160 + dx, oy + dy, kx >> 4, ky >> 4, a, tint, mode);
        if (wpose >= 0) wear_draw(wpose, dx, dy, 160 + dx, oy + dy, kx >> 4, ky >> 4, a, tint);
    } else {
        gfx_xf_push();
        gfx_xform(Q(160) + tf.tx + tf.dx * 16, Q(oy) + tf.ty - h, kx, ky);
        gfx_sprite(im, -160, -oy, 0, 0, 256, 256, a, tint, mode);
        if (wpose >= 0) wear_draw(wpose, -160, -oy, 0, 0, 256, 256, a, tint);
        gfx_xf_pop();
    }
}

int pet_hidden;
static int vp_get(int id, room_pet_art_t *o, int *vs) {
    if (ISW(id) || PA_IS(id) || dbg_nframes || !G.has_pet) return 0;
    int view = room_view_now(), sp = G.pet.species, coat = G.pet.coat, st = pet_dstage();
    if (view != room_view_from()) {
        if (view != ROOM_INTRO) room_prefetch_pet(view, sp, coat, st);
        return 0;
    }
    if (view == ROOM_BED) {
        if (!pet_bed || (id != P_SLEEP && id != P_STIR)) return 0;
        int pose = G.pet.sick ? (id == P_SLEEP ? VP_SICK_SLEEP : VP_SICK_STIR) : id;
        *vs = 256;
        return room_view_pet(ROOM_BED, sp, coat, st, pose, o);
    }
    if (pet_bed || view < ROOM_WCLOTHES || view == ROOM_INTRO) return 0;
    int fx, fz;
    if (!room_floor_fp(view, &fx, &fz) || iabs((pet_wx >> 4) - fx) > 10 || iabs((pet_wz >> 4) - fz) > 10) return 0;
    {   int a, b, c, d, k;
        if (!room_pet_xf_floor(view, fx, fz, &a, &b, &c, &d, &k)) return 0;
        *vs = k;
    }
    if (id == P_JOY && pet_act() == PA_POP && room_view_pet(view, sp, coat, st, VP_POP, o)) return 1;
    return room_view_pet(view, sp, coat, st, id, o);
}
static void put_view(const room_pet_art_t *o, int vs, int mode, int a, const u16 *tint, int hop, int squash, int wpose) {
    if (a <= 0) return;
    int kx = 4096, ky = 4096;
    if (squash) { kx = (256 - (cur.sy - 256) / 2) * 16; ky = cur.sy * 16; }
    kx = (int)((s64)kx * cur.pop >> 12); ky = (int)((s64)ky * cur.pop >> 12);
    int h = hop ? (tf.hop + 8) >> 4 : 0, jx = cur.dx * vs >> 8;
    int x = o->dx + jx, y = o->dy - h, px = o->foot_x + jx, py = o->foot_y - h;
    gfx_sprite(o->im, x, y, px, py, kx >> 4, ky >> 4, a, tint, mode);
    if (wpose >= 0) wear_draw(o->wear_pose, x, y, px, py, kx >> 4, ky >> 4, a, tint);
}
static void put_id(int id, int mode, int a, const u16 *tint, int hop, int squash, int wear) {
    room_pet_art_t o; int vs;
    if (vp_get(id, &o, &vs)) put_view(&o, vs, mode, a, tint, hop, squash, wear ? 0 : -1);
    else put(pose_img(id), mode, a, tint, hop, squash, wear ? wpose_of(id) : -1);
}

int pet_draw_view(int view, int pose, int hop_q4, int piv_up, int kx, int ky, int a, int shadow) {
    room_pet_art_t o;
    if (!G.has_pet || a <= 0 || !room_view_pet(view, G.pet.species, G.pet.coat, pet_dstage(), pose, &o)) return 0;
    u16 tb[3];
    const u16 *tint = room_sprite_tint(tb) ? tb : NULL;
    wear_load(G.pet.species, pet_dstage(), G.equip);
    wear_set_sick(G.pet.sick);
    int h = (hop_q4 + 8) >> 4, x = o.dx, y = o.dy - h, px = o.foot_x, py = o.foot_y - piv_up - h;
    if (shadow) gfx_sprite(o.im, o.dx, o.dy, o.foot_x, o.foot_y, kx >> 4, kx >> 4, a, NULL, 2);
    gfx_sprite(o.im, x, y, px, py, kx >> 4, ky >> 4, a, tint, 1);
    wear_draw(o.wear_pose, x, y, px, py, kx >> 4, ky >> 4, a, tint);
    return 1;
}

static void draw_layers(const u16 *btint) {
    const img_t *im = pose_img(cur.p0);
    if (!im || cur.pop <= 40) return;
    int sh = (pet_alpha * imax(110, 256 - (tf.hop >> 4) * 5)) >> 8;
    wear_load(G.pet.species, pet_dstage(), G.equip);
    wear_set_sick(G.pet.sick);
    room_pet_art_t o; int vs;
    int baked = vp_get(cur.p0, &o, &vs);
    put_id(cur.p0, 2, sh, NULL, 0, 0, 0);
    put_id(cur.p0, 1, pet_alpha, btint, 1, 1, 1);
    int k = prev_p0 >= 0 ? prog((int)(T - diss_t0), 0, DISS_MS) : 4096;
    if (k < 4096) {
        if (cur.p1 >= 0 && !baked) put(pose_img(cur.p1), 1, cur.a1 * pet_alpha >> 8, btint, 1, 1, -1);
        if (cur.ice >= 0 && !baked) put(pose_img(cur.ice), 1, pet_alpha, btint, 1, 1, -1);
        int a = (256 - (k >> 4)) * pet_alpha >> 8;
        put_id(prev_p0, 1, a, btint, 1, 1, 1);
        if (prev_p1 >= 0 && !baked) put(pose_img(prev_p1), 1, a, btint, 1, 1, -1);
        if (prev_ice >= 0 && !baked) put(pose_img(prev_ice), 1, a, btint, 1, 1, -1);
        return;
    }
    prev_p0 = -1;
    if (cur.p1 >= 0 && !baked) put(pose_img(cur.p1), 1, cur.a1 * pet_alpha >> 8, btint, 1, 1, -1);
    if (cur.ice >= 0 && !baked) put(pose_img(cur.ice), 1, pet_alpha, btint, 1, 1, -1);
}

static void draw_pet(int pan) {
    if (dbg_nframes) { draw_debug_frames(pan); return; }
    if (pet_hidden) return;
    u16 tb[3];
    const u16 *tint = room_sprite_tint(tb) ? tb : NULL;
    make_tf(&cur);
    int fx, fy, dx, dy, k;
    room_mess_xf(&fx, &fy, &dx, &dy, &k);
    gfx_offset(dx, dy);
    for (int i = 0; i < G.pet.messes; i++) gfx_img_scaled(room_mess(i), 0, 0, fx, fy, k, k, 256, tint);
    gfx_offset(0, 0);
    rs_push(); draw_bubbles(0, tint); rs_pop();
    draw_layers(tint);
    rs_push(); draw_food(tint); rs_pop();
    rs_push(); draw_bubbles(1, tint); rs_pop();
}

void load_pet_art(void) {
    int key = (G.pet.species * PET_MAX_COATS + G.pet.coat) * PET_STAGES + pet_dstage();
    if (key != pet_loaded) {
        assets_load_pet(G.pet.species, G.pet.coat, pet_dstage());
        assets_load_pwalk(G.pet.species, G.pet.coat, pet_dstage());
        assets_load_food();
        pet_loaded = key;
    }
}

#define BED_GLIDE_MS 600
static int view_last = ROOM_HOME;
static void follow_bed(int cut) {
    int want = pet_bed ? ROOM_BED : ROOM_HOME;
    if (want == view_last) return;
    view_last = want;
    room_view(want, cut ? 0 : BED_GLIDE_MS);
}
void pet_bed_cut(void) { follow_bed(1); }

static void prefetch_views(void) {
    static int cur = ROOM_SIDE, cur2 = -1, want = ROOM_SIDE, want2 = -1;
    static u32 since;
    int v = ROOM_SROOM, v2 = ROOM_WROOM, urgent = 0, lv = life_prefetch_view(), ca, cb;
    if (lv >= 0) v = lv, v2 = -1, urgent = 1;
    else if (cat_cam_next_views(&ca, &cb)) v = ca, v2 = cb, urgent = 1;
    else if (pet_bed) v = ROOM_HOME, v2 = ROOM_SROOM, urgent = 1;
    else if (G.has_pet && G.pet.asleep) v = ROOM_BED, v2 = ROOM_SROOM, urgent = 1;
    else if (is_top(SC_RING) && top()->sel == 6) v = ROOM_BED, v2 = ROOM_SIDE;
    else if (is_top(SC_RING) || is_top(SC_MENU)) v = ROOM_SIDE, v2 = ROOM_SROOM;
    if (v != want || v2 != want2) { want = v; want2 = v2; since = T; }
    if ((want != cur || want2 != cur2) && (urgent || T - since >= 400)) { cur = want; cur2 = want2; room_prefetch(cur, cur2); }
    if (G.has_pet && ((is_top(SC_RING) && top()->sel == 5) || is_top(SC_SPIRIT))) { int b; petart_spirit(G.pet.species, G.pet.coat, pet_dstage(), 0, &b); }
    if (want == ROOM_BED) room_prefetch_pet(ROOM_BED, G.pet.species, G.pet.coat, pet_dstage());
}

static void pet_hook_init(void) { blink_next = T + 2000; room_init(); }
static void pet_hook_update(int dt) {
    pet_step();
    petart_pump();
    int walking = npq && pq[0].act == PA_WALK;
    if (walk_update(dt, walking)) pet_end_action();
    int tl = isin((int)(T * 603 / 10000) + 163), te = isin((int)(T * 212 / 1000)) > 3891 ? 4096 : 0;
    int k11 = ease_k(dt, 11);
    look_k += (tl - look_k) * k11 >> 12;
    ear_k += (te - ear_k) * k11 >> 12;
    bath_k += ((bath_on ? 4096 : 0) - bath_k) * ease_k(dt, 7) >> 12;
    if (!bath_on && bath_k < 82) bath_k = 0;
    if (G.has_pet) follow_bed(0);
    prefetch_views();
    room_update(dt);
    if (G.has_pet && !stage_on) {
        cur = pet_frame();
        note_frame(&cur);
        make_tf(&cur);
#ifdef TAMA_HOST
        if (getenv("TAMA_PET")) fprintf(stderr, "pet T=%u act=%d face=%d p0=%#x p1=%#x ice=%#x\n", (unsigned)T, pet_act(), pet_face, cur.p0, cur.p1, cur.ice);
#endif
    }
}
static void pet_hook_draw(int pan) {
    if (stage_on) { stage_draw(); return; }
    room_pan(pan);
    if (dbg_bg >= 0) gfx_fill(0, 0, SW, SH, (u16)dbg_bg, 256); else PROF("room", 0, room_draw());
    if (G.has_pet) PROF("pet", 0, draw_pet(pan));
}
static const ui_hook_t pet_hook = { .init = pet_hook_init, .update = pet_hook_update, .draw_base = pet_hook_draw };

void ui_pet_register(void) { ui_hook_add(&pet_hook); }

void pet_anchor_head(int *x, int *y) { *x = anchor()[0]; *y = anchor()[1]; }
int pet_cur_frame(int *hop, int *sy, int *dx) { pframe_t f = pet_frame(); *hop = f.hop; *sy = f.sy; *dx = f.dx; return f.p0; }
void pet_draw_xf(void) { draw_pet(0); }
const u16 *pet_room_flat(void) { return room_flat(); }
const u16 *pet_tint(void) { static u16 t[3]; return room_sprite_tint(t) ? t : NULL; }
