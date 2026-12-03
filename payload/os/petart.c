#include "petart.h"
#include "wear.h"
#include "items.h"
#include "base.h"

#define PA_STEP 16384u

_Static_assert(PW_PHASE_COUNT == PX_PHASES, "walk phases of the image and of the external art must agree");
_Static_assert(PE_FRAMES < 0x1000 && PG_FRAMES < 0x1000 && PX_NFRAMES < 0x1000, "pose id spaces");

static int ld_g = -1, ld_slot = -1;
static u32 tick;

static void pump(void) {
    if (ld_g < 0) return;
    if (assets_slot_group(ld_slot) == ld_g) { ld_g = -1; return; }
    int r = assets_group_step(PA_STEP);
    if (r != 0) ld_g = -1;
}
void petart_pump(void) { pump(); }
int petart_idle(void) { pump(); return ld_g >= 0; }

static int group_ok(int g) { return g > 0 && g < GROUP_COUNT; }

static int req(int g, int slot) {
    if (!group_ok(g)) return 0;
    if (assets_slot_group(slot) == g) return 1;
    pump();
    if (assets_slot_group(slot) == g) return 1;
    if (ld_g >= 0) return 0;
    if (assets_group_wait()) return 0;
    if (!assets_group_available(g)) return 0;
    int r = assets_group_begin(g, slot);
    if (r == 1) return 1;
    if (r == 2) { ld_g = g; ld_slot = slot; }
    return 0;
}

static int cp_sp, cp_coat, cp_st;
static void set_pet(int sp, int coat, int st) {
    cp_sp = iclamp(sp, 0, PET_SPECIES - 1);
    cp_st = iclamp(st, 0, PET_STAGES - 1);
    cp_coat = (coat < 0 || coat >= pet_coat_count[cp_sp]) ? 0 : coat;
}

static int wrap(int a) { a &= 1023; return a > 512 ? a - 1024 : a; }

static u32 wx_use[2];

static int wx_find(int g) {
    for (int i = 0; i < 2; i++) if (assets_slot_group(ASLOT_PWX0 + i) == g) return i;
    return -1;
}
static int wx_get(int g) {
    int s = wx_find(g);
    if (s >= 0) { wx_use[s] = ++tick; return s; }
    int v = wx_use[0] <= wx_use[1] ? 0 : 1;
    if (req(g, ASLOT_PWX0 + v)) wx_use[v] = ++tick;
    else if (ld_g == g) wx_use[v] = ++tick;
    return -1;
}
static int pw_index_of_deg(int deg) {
    for (int i = 0; i < PW_YAW_COUNT; i++) if (pw_yaw_deg[i] == deg) return i;
    return -1;
}
static int wy_group(int y) { return px_group[cp_sp][cp_coat][cp_st][y]; }

int petart_walk_available(int species, int coat, int stage) {
    set_pet(species, coat, stage);
    for (int y = 0; y < PX_YAWS; y++) if (px_walk[y][0] != PX_NONE && group_ok(wy_group(y)) && assets_group_available(wy_group(y))) return 1;
    return 0;
}

int petart_walk(int species, int coat, int stage, int face, int ph, int mood, int blink, int *body, int *face_ov, int *ice) {
    set_pet(species, coat, stage);
    pump();
    ph = iclamp(ph, 0, PX_PHASES - 1);
    mood = iclamp(mood, 0, PX_EXPRS - 1);
    int best = -1, bd = 1 << 20, bestr = -1, bdr = 1 << 20;
    for (int y = 0; y < PX_YAWS; y++) {
        int internal = px_walk[y][ph] == PX_NONE;
        int g = wy_group(y), ok, ready;
        if (internal) { ok = ready = pw_index_of_deg(px_yaw_deg[y]) >= 0; }
        else { ok = group_ok(g) && assets_group_available(g); ready = ok && wx_find(g) >= 0; }
        if (!ok) continue;
        int d = iabs(wrap(face - px_yaw_deg[y] * 1024 / 360));
        if (d < bd) { bd = d; best = y; }
        if (ready && d < bdr) { bdr = d; bestr = y; }
    }
    if (best < 0) return 0;
    if (best != bestr && px_walk[best][ph] != PX_NONE) wx_get(wy_group(best));
    if (bestr < 0) return 0;
    if (bdr > 170 && iabs(face) < 256) return 0;
    int y = bestr, g = wy_group(y), internal = px_walk[y][ph] == PX_NONE;
    int slot = group_ok(g) ? wx_find(g) : -1;
    int em = mood == 4 ? 0 : mood;
    int pwi = internal ? pw_index_of_deg(px_yaw_deg[y]) : -1;
    int iexpr = internal && em && pw_walk[pwi][ph][em] != pw_walk[pwi][ph][0];
    if (slot < 0 && internal && best == bestr && (blink || mood == 4 || (em && !iexpr)) && group_ok(g)) wx_get(g);
    if (slot >= 0) wx_use[slot] = ++tick;
    if (internal) *body = 0x100 | pw_walk[pwi][ph][slot >= 0 && !iexpr ? 0 : em];
    else *body = PA_WX(px_walk[y][ph]);
    int o = PX_NONE;
    if (slot >= 0) {
        if (mood == 4) o = px_face[y][ph][4][0];
        else if (blink) o = px_face[y][ph][mood][1];
        else if (!internal || !iexpr) o = px_face[y][ph][mood][0];
    }
    *face_ov = o == PX_NONE ? -1 : PA_WX(o);
    *ice = (mood == 4 && slot >= 0 && px_ice[y][ph] != PX_NONE) ? PA_WX(px_ice[y][ph]) : -1;
    return 1;
}

static int run_group(void) { return pgame_group[cp_sp][cp_coat][cp_st][0]; }
static int dance_group(void) { return pgame_group[cp_sp][cp_coat][cp_st][1]; }

const img_t *petart_img(int id) {
    int i = id & 0xFFF;
    switch (id >> 12) {
    case 1: {
        if (i >= PX_NFRAMES) return NULL;
        int s = wx_find(wy_group(px_frame_yaw[i]));
        return s < 0 ? NULL : assets_group_img(ASLOT_PWX0 + s, px_frame_idx[i]);
    }
    case 2:
        if (i >= PE_FRAMES) return NULL;
        if (i >= PE_SPIRIT_BASE) {
            int s = wx_find(spirit_group[cp_sp][cp_coat][cp_st]);
            return s < 0 ? NULL : assets_group_img(ASLOT_PWX0 + s, i - PE_SPIRIT_BASE);
        }
        if (assets_slot_group(ASLOT_PXTRA) != pextra_group[cp_sp][cp_coat][cp_st]) return NULL;
        return assets_group_img(ASLOT_PXTRA, i);
    case 3:
        if (i >= PG_FRAMES) return NULL;
        if (i < PG_DANCE_BASE) return assets_slot_group(ASLOT_PXTRA) == run_group() ? assets_group_img(ASLOT_PXTRA, i - PG_RUN_BASE) : NULL;
        return assets_slot_group(ASLOT_PXTRA) == dance_group() ? assets_group_img(ASLOT_PXTRA, i - PG_DANCE_BASE) : NULL;
    }
    return NULL;
}

static int game_full(int i) { return i < PG_DANCE_BASE ? !(i & 1) : (i - PG_DANCE_BASE) / 9 != 2; }

int petart_wear_pose(int id) {
    int i = id & 0xFFF;
    switch (id >> 12) {
    case 1: return i < PX_NFRAMES && px_frame_full[i] ? WEAR_WX + i : -1;
    case 2: return i < PE_FRAMES && pe_frame_full[i] ? WEAR_E + i : -1;
    case 3: return i < PG_FRAMES && game_full(i) ? WEAR_G + i : -1;
    }
    return (id & 0x100) ? WEAR_WALK_POSE(id & 255) : id;
}

int petart_head(int id, int species, int stage, int *x, int *y) {
    int i = id & 0xFFF, k = species * PET_STAGES + stage;
    if (species < 0 || species >= PET_SPECIES || stage < 0 || stage >= PET_STAGES) return 0;
    switch (id >> 12) {
    case 1:
        if (i >= PX_NFRAMES || !px_frame_full[i]) return 0;
        *x = pet_head_yaw[k][px_frame_yaw[i]][px_frame_phase[i]][0];
        *y = pet_head_yaw[k][px_frame_yaw[i]][px_frame_phase[i]][1];
        return 1;
    case 2:
        if (i >= PE_FRAMES || !pe_frame_full[i]) return 0;
        *x = pet_head_extra[k][i][0]; *y = pet_head_extra[k][i][1];
        return 1;
    }
    return 0;
}

static int walk_yaw(int id) {
    if (id >> 12 == 1) return (id & 0xFFF) < PX_NFRAMES ? px_frame_yaw[id & 0xFFF] : -1;
    if (id >= 0x100 && id < 0x1000 && (id & 0x100)) {
        int idx = id & 255;
        for (int y = 0; y < PW_YAW_COUNT; y++) for (int p = 0; p < PW_PHASE_COUNT; p++) for (int e = 0; e < 4; e++) if (pw_walk[y][p][e] == idx) {
            for (int q = 0; q < PX_YAWS; q++) if (px_yaw_deg[q] == pw_yaw_deg[y]) return q;
            return -1;
        }
    }
    return -1;
}
int petart_same_walk(int a, int b) {
    int ya = walk_yaw(a), yb = walk_yaw(b);
    return ya >= 0 && ya == yb;
}

static int ex_ready(int species, int coat, int stage) {
    set_pet(species, coat, stage);
    return req(pextra_group[cp_sp][cp_coat][cp_st], ASLOT_PXTRA);
}

int petart_turn(int species, int coat, int stage, int side, int mood, int blink, int *body, int *ov) {
    if (!ex_ready(species, coat, stage)) return 0;
    mood = iclamp(mood, 0, 4);
    if (mood == 4) blink = 0;
    int b = pe_turn[side & 1][mood][blink & 1][0], o = pe_turn[side & 1][mood][blink & 1][1];
    if (b == 255) return 0;
    *body = PA_EX(b);
    *ov = o == 255 ? -1 : PA_EX(o);
    return 1;
}

int petart_tail(int species, int coat, int stage, int mood, int tail_q12) {
    mood = iclamp(mood, 0, 3);
    if (!ex_ready(species, coat, stage)) return -1;
    int A = pe_tail_amp_q12[mood];
    int best = -1, bd = iabs(tail_q12 - pe_tail_base_q12[mood]);
    static const signed char sgn[3] = { -1, 0, 1 };
    for (int k = 0; k < 3; k++) {
        int f = pe_tail[mood][k];
        if (f == 255) continue;
        int d = iabs(tail_q12 - sgn[k] * A);
        if (d < bd) { bd = d; best = PA_EX(f); }
    }
    return best;
}

int petart_ice_joy(int species, int coat, int stage) {
    if (!ex_ready(species, coat, stage)) return -1;
    return PA_EX(PE_ICE_JOY);
}

int petart_spirit(int species, int coat, int stage, int read, int *body) {
    set_pet(species, coat, stage);
    if (!group_ok(spirit_group[cp_sp][cp_coat][cp_st]) || wx_get(spirit_group[cp_sp][cp_coat][cp_st]) < 0) return 0;
    *body = PA_EX(read ? PE_READ_C : PE_PRAY);
    return 1;
}

int petart_game_ready(int species, int coat, int stage, int kind) {
    set_pet(species, coat, stage);
    return req(pgame_group[cp_sp][cp_coat][cp_st][kind != 0], ASLOT_PXTRA);
}

int petart_run(int vx_q12, int ph, int eat, int *ov) {
    if (assets_slot_group(ASLOT_PXTRA) != run_group()) return -1;
    int lean_q12 = -(int)((s64)vx_q12 * 369 >> 12);
    int l = lean_q12 > 922 ? 0 : lean_q12 < -922 ? 2 : 1;
    ph = iclamp(ph, 0, PX_PHASES - 1);
    *ov = eat ? PA_GM(PG_RUN(l, ph, 1)) : -1;
    return PA_GM(PG_RUN(l, ph, 0));
}

int petart_dance(int up, int roll, int tail, int smile, int *ov) {
    if (assets_slot_group(ASLOT_PXTRA) != dance_group()) return -1;
    int r = iclamp(roll, -1, 1) + 1, t = iclamp(tail, -1, 1) + 1;
    *ov = (!up && smile) ? PA_GM(PG_DANCE(2, r, t)) : -1;
    return PA_GM(PG_DANCE(up ? 0 : 1, r, t));
}

#define PC_N 10
#define PW 80
typedef struct { u32 key, stamp; u32 buf[(sizeof(img_t) + PW * PW * 3 + 3) / 4]; } pcache_t;
static pcache_t pcache[PC_N];

static inline int up5(int c) { return (c << 3) | (c >> 2); }
static inline int up6(int c) { return (c << 2) | (c >> 4); }

static void blend(u16 *px, u8 *al, int i, u16 c, int oa) {
    int ba = al[i];
    if (oa >= 255 || ba == 0) { px[i] = c; al[i] = (u8)oa; return; }
    int t = ba * (255 - oa);
    int ao = oa + (t + 127) / 255;
    if (ao <= 0) return;
    int den = ao * 255, d = px[i];
    int r = (up5(c >> 11) * oa * 255 + up5(d >> 11) * t) / den;
    int g = (up6((c >> 5) & 63) * oa * 255 + up6((d >> 5) & 63) * t) / den;
    int b = (up5(c & 31) * oa * 255 + up5(d & 31) * t) / den;
    px[i] = (u16)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
    al[i] = (u8)ao;
}

int petart_portrait_loaded(int species, int stage) {
    species = iclamp(species, 0, PET_SPECIES - 1);
    stage = iclamp(stage, 0, PET_STAGES - 1);
    return assets_slot_group(ASLOT_PWEAR) == pwear_group[species][stage];
}

const img_t *petart_portrait(int species, int coat, int stage, const s8 wear[4]) {
    static const u8 order[4] = { SLOT_OUTFIT, SLOT_NECK, SLOT_FACE, SLOT_HAT };
    int it[4], n = 0;
    species = iclamp(species, 0, PET_SPECIES - 1);
    stage = iclamp(stage, 0, PET_STAGES - 1);
    if (coat < 0 || coat >= pet_coat_count[species]) coat = 0;
    u32 key = 0x80000000u | (u32)species | (u32)coat << 3 | (u32)stage << 6;
    for (int k = 0; k < 4; k++) {
        int s = order[k], w = wear ? wear[s] : -1;
        it[k] = -1;
        if (w >= 0 && w < PWEAR_ITEMS && ITEMS[w].slot == s) { it[k] = w; n++; key |= (u32)(w + 1) << (8 + 5 * k); }
    }
    if (!n) return NULL;
    pump();
    pcache_t *old = &pcache[0];
    for (int i = 0; i < PC_N; i++) {
        if (pcache[i].key == key) { pcache[i].stamp = ++tick; return (const img_t *)pcache[i].buf; }
        if (pcache[i].stamp < old->stamp) old = &pcache[i];
    }
    const img_t *base = PORTRAIT(species, coat, stage);
    if (!base || base->type != IMG_RGBA) return NULL;
    if (!req(pwear_group[species][stage], ASLOT_PWEAR)) return NULL;
    img_t *o = (img_t *)old->buf;
    gfx_img_changed();
    o->type = IMG_RGBA; o->w = PW; o->h = PW; o->x = -PW / 2; o->y = -PW / 2; o->flags = 0;
    u16 *px = (u16 *)(o + 1);
    u8 *al = (u8 *)(px + PW * PW);
    for (int i = 0; i < PW * PW; i++) { px[i] = 0; al[i] = 0; }
    const u16 *bp = img_px(base); const u8 *ba = img_alpha(base);
    for (int y = 0; y < base->h; y++) for (int x = 0; x < base->w; x++) {
        int dx = x + base->x + PW / 2, dy = y + base->y + PW / 2;
        if (dx < 0 || dy < 0 || dx >= PW || dy >= PW) continue;
        px[dy * PW + dx] = bp[y * base->w + x]; al[dy * PW + dx] = ba[y * base->w + x];
    }
    for (int k = 0; k < 4; k++) {
        if (it[k] < 0) continue;
        const img_t *im = assets_group_img(ASLOT_PWEAR, it[k]);
        if (!im || im->type != IMG_RGBA) continue;
        const u16 *ip = img_px(im); const u8 *ia = img_alpha(im);
        for (int y = 0; y < im->h; y++) for (int x = 0; x < im->w; x++) {
            int oa = ia[y * im->w + x];
            if (!oa) continue;
            int dx = x + im->x + PW / 2, dy = y + im->y + PW / 2;
            if (dx < 0 || dy < 0 || dx >= PW || dy >= PW) continue;
            blend(px, al, dy * PW + dx, ip[y * im->w + x], oa);
        }
    }
    old->key = key; old->stamp = ++tick;
    return o;
}
