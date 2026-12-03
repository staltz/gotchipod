#include "ui_int.h"
#include "petart.h"

#define RUG_Z 614
int pet_wx, pet_wz = RUG_Z;
int pet_face;
static int tgt_x, tgt_z, walk_ph, tgt_speed = 3482;
int wander_on = 1;

static const short ST_S[3] = { 2949, 3523, 4096 };
static const short SP_S[PET_SPECIES][3] = {
    { 4096, 4096, 4096 },
    { 3891, 3891, 3891 },
    { 4096, 3932, 3686 },
    { 3809, 3809, 3809 },
    { 4014, 4014, 4014 },
    { 3686, 3686, 3686 },
    { 4014, 4014, 4014 },
    { 4096, 4096, 4096 },
};

int pet_dstage(void) { return iclamp(G.pet.stage - (G.pet.grew ? 1 : 0), 0, 2); }
int pet_S(void) { return ST_S[pet_dstage()] * SP_S[G.pet.species][pet_dstage()] >> 12; }

static int seg_of(int st, int z) {
    int i = 0;
    while (i < 2 && (z >> 4) > home_ground[st][i + 1].z_q8) i++;
    return i;
}
int gnd_y(int z) {
    int st = pet_dstage(), i = seg_of(st, z);
    int z0 = home_ground[st][i].z_q8 << 4, z1 = home_ground[st][i + 1].z_q8 << 4;
    int y0 = home_ground[st][i].floor_y_q4, y1 = home_ground[st][i + 1].floor_y_q4;
    return y0 + (int)((s64)(y1 - y0) * (z - z0) / (z1 - z0));
}
int gnd_pxu(int z) {
    int st = pet_dstage(), i = seg_of(st, z);
    int z0 = home_ground[st][i].z_q8 << 4, z1 = home_ground[st][i + 1].z_q8 << 4;
    int u0 = home_ground[st][i].pxu_q8, u1 = home_ground[st][i + 1].pxu_q8;
    return u0 + (int)((s64)(u1 - u0) * (z - z0) / (z1 - z0));
}
void world_xy(int wx, int wy, int wz, int *sx, int *sy) {
    int u = gnd_pxu(wz);
    *sx = Q(160) + (int)((s64)wx * u >> 16);
    *sy = gnd_y(wz) - (int)((s64)wy * u * 250 >> 24);
}
int pet_k12(void) { return (int)((s64)gnd_pxu(pet_wz) * 4096 / gnd_pxu(RUG_Z)); }

static int iatan2(int y, int x) {
    int ax = iabs(x), ay = iabs(y);
    if (!ax && !ay) return 0;
    int hi = imax(ax, ay), lo = imin(ax, ay);
    int r = (int)((s64)lo * 4096 / hi);
    int r2 = r * r >> 12;
    int a = (int)((s64)r * (3983 - (786 * r2 >> 12)) >> 12);
    a = a * 163 >> 12;
    if (ay > ax) a = 256 - a;
    if (x < 0) a = 512 - a;
    return y < 0 ? -a : a;
}
static int wrap_a(int a) { a &= 1023; return a > 512 ? a - 1024 : a; }

void pet_place(int x, int z) { pet_wx = x; pet_wz = z; }
void pet_place_rug(void) { pet_wx = 0; pet_wz = RUG_Z; pet_face = 0; }
int pet_at_rug(void) { return iabs(pet_wx) < 164 && iabs(pet_wz - RUG_Z) < 164; }
void pet_walk_to_speed(int x, int z, int speed) { pet_play(PA_WALK, 0, 0); tgt_x = x; tgt_z = z; tgt_speed = speed; }
void pet_walk_to(int x, int z) { pet_walk_to_speed(x, z, 3482); }
int pet_walking(void) { return pet_act() == PA_WALK; }
void pet_walk_to_rug(void) { pet_walk_to(0, RUG_Z); }

void pet_walk_prefetch(int x, int z) {
    int dx = x - pet_wx, dz = z - pet_wz, b, f, i;
    if (dx * dx + dz * dz < 164 * 164) return;
    petart_walk(G.pet.species, G.pet.coat, pet_dstage(), iatan2(dx, dz), 0, 0, 0, &b, &f, &i);
}

int walk_update(int dt, int walking) {
    int arrived = 0, tf = 0;
    if (walking) {
        int dx = tgt_x - pet_wx, dz = tgt_z - pet_wz;
        int dist = (int)isqrt((u32)(dx * dx + dz * dz));
        if (dist < 164) { arrived = 1; pet_wx = tgt_x; pet_wz = tgt_z; }
        else {
            int sp = (int)((s64)tgt_speed * pet_S() >> 12) + 819;
            int step = imin(dist, sp * dt / 1000);
            pet_wx += (int)((s64)dx * step / dist);
            pet_wz += (int)((s64)dz * step / dist);
            tf = iatan2(dx, dz);
            walk_ph += (int)((s64)dt * 1792 / 1000 * (tgt_speed > 3482 ? isqrt((u32)tgt_speed * 4096 / 3482 << 12) : 4096) >> 12);
        }
        if (!arrived) pet_face += wrap_a(tf - pet_face) * ease_k(dt, 9) >> 12;
    }
    if (!walking || arrived) pet_face += wrap_a(0 - pet_face) * ease_k(dt, 9) >> 12;
    pet_face = wrap_a(pet_face);
    return arrived;
}

int walk_sin(void) { return isin(walk_ph); }

int walk_phase(void) {
    int s = walk_sin(), as = iabs(s);
    return as < 1434 ? 0 : as < 3481 ? (s > 0 ? 1 : 3) : (s > 0 ? 2 : 4);
}

int walk_pose(int expr, int *front) {
    int ph = walk_phase();
    int best = 0, bd = 1 << 20;
    for (int i = 0; i < PW_YAW_COUNT; i++) {
        int d = iabs(wrap_a(pet_face - pw_yaw_deg[i] * 1024 / 360));
        if (d < bd) { bd = d; best = i; }
    }
    if (bd > 170 && iabs(pet_face) < 256) {
        static const unsigned char stand[4] = { P_IDLE, P_SMILE, P_SAD, P_TIRED };
        *front = 1;
        return stand[expr];
    }
    *front = 0;
    return 0x100 | pw_walk[best][ph][expr];
}
int pw_yaw_of(int idx) {
    for (int y = 0; y < PW_YAW_COUNT; y++) for (int p = 0; p < PW_PHASE_COUNT; p++) for (int e = 0; e < 4; e++) if (pw_walk[y][p][e] == idx) return y;
    return -1;
}
