#include "wear.h"
#include "assets.h"
#include "items.h"

#define NW 4

typedef struct {
    int group;
    const u8 *blob;
    int cpose;
} wslot_t;
static int hat_hidden;
static wslot_t ws[NW] = { { -1, 0, -1 }, { -1, 0, -1 }, { -1, 0, -1 }, { -1, 0, -1 } };

#define SCRATCH_BYTES (12 + WEAR_MAX_PX * 3 + 8)
static u32 scratch[NW][(SCRATCH_BYTES + 3) / 4];

static inline u16 rd16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }
static inline u32 rd32(const u8 *p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }

int wear_available(int it, int species, int stage) {
    if (it < 0 || it >= WEAR_ITEMS || species < 0 || species >= PET_SPECIES || stage < 0 || stage >= PET_STAGES) return 0;
    return assets_group_available(wear_group[it][species][stage]);
}

void wear_load(int species, int stage, const s8 *equip) {
    for (int s = 0; s < NW; s++) {
        int it = equip[s];
        int g = -1;
        if (it >= 0 && it < WEAR_ITEMS && ITEMS[it].slot == s && species >= 0 && species < PET_SPECIES && stage >= 0 && stage < PET_STAGES)
            g = wear_group[it][species][stage];
        if (g == ws[s].group && (g < 0 || assets_slot_group(ASLOT_WEAR_OUTFIT + s) == g)) continue;
        ws[s].group = g;
        ws[s].blob = NULL;
        ws[s].cpose = -1;
        if (g >= 0 && assets_group_load(g, ASLOT_WEAR_OUTFIT + s)) ws[s].blob = (const u8 *)assets_group_img(ASLOT_WEAR_OUTFIT + s, 0);
    }
}

static const img_t *expand(int s, int pose) {
    const u8 *b = ws[s].blob;
    if (!b || pose < 0 || pose >= rd16(b)) return NULL;
    int ncol = rd16(b + 2);
    const u8 *pal = b + 4;
    u32 off = rd32(b + 4 + ((ncol * 2 + 3) & ~3) + pose * 4);
    if (!off) return NULL;
    img_t *im = (img_t *)scratch[s];
    if (ws[s].cpose == pose) return im;
    gfx_img_changed();
    const u8 *h = b + off;
    int w = rd16(h + 4), ht = rd16(h + 6), n = w * ht;
    if (n > WEAR_MAX_PX) return NULL;
    im->type = 1; im->w = (u16)w; im->h = (u16)ht; im->x = (s16)rd16(h); im->y = (s16)rd16(h + 2); im->flags = 0;
    u16 *px = (u16 *)(im + 1);
    u8 *al = (u8 *)(px + n);
    const u8 *sym = h + 8, *part = sym + n;
    for (int i = 0; i < n; i++) {
        int c = sym[i];
        if (!c) { px[i] = 0; al[i] = 0; continue; }
        int a;
        if (c <= 32) { c -= 1; a = 255; }
        else { c -= 33; a = *part++ * 8; if (a > 255) a = 255; }
        px[i] = rd16(pal + c * 2);
        al[i] = (u8)a;
    }
    ws[s].cpose = pose;
    return im;
}

void wear_set_sick(int sick) { hat_hidden = sick != 0; }

void wear_draw(int pose, int x, int y, int px, int py, int sx, int sy, int a, const u16 *tint) {
    static const u8 order[NW] = { SLOT_OUTFIT, SLOT_NECK, SLOT_FACE, SLOT_HAT };
    for (int k = 0; k < NW; k++) {
        if (order[k] == SLOT_HAT && hat_hidden) continue;
        const img_t *im = expand(order[k], pose);
        if (im) gfx_sprite(im, x, y, px, py, sx, sy, a, tint, 1);
    }
}
