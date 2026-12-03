#ifndef TAMA_ITEMS_H
#define TAMA_ITEMS_H
#include "base.h"
#include "items_gen.h"

#define NO_COLOR (-1)

typedef struct {
    const char *id;
    const char *name;
    u8 cat, slot;
    u16 price;
    s32 sw;
    s32 c, c2;
    u8 pat;
} item_t;

typedef struct {
    u32 panel, edge, ink, soft, accent, accent_ink, accent2, track, pat_a, pat_b;
    u8 pat;
    u32 shade;
    u16 shade_a;
} hud_theme_t;

typedef struct {
    const char *id, *name, *baby;
    u32 bg;
    u8 ncoat;
    const char *coat[3];
    u8 nnames;
    const char *names[5];
} species_t;

typedef struct { const char *label; int days, manual; const char *id; } lifespan_t;

extern const item_t ITEMS[IT_COUNT];
extern const char *const CAT_ID[CAT_COUNT], *const CAT_LABEL[CAT_COUNT], *const CAT_ICON[CAT_COUNT];
extern const char *const SLOT_ID[SLOT_COUNT], *const SLOT_LABEL[SLOT_COUNT];
extern const hud_theme_t HUD_THEMES[HUD_COUNT];
extern const species_t SPECIES[SP_COUNT];
extern const char *const SPECIES_NAME[SP_COUNT];
extern const char *const SPECIES_BABY[SP_COUNT];
extern const char *const STAGE_LABEL[3];
extern const char *const NEED_LABEL[6];
extern const char *const NEED_ICON[6];
extern const u32 NEED_COLOR[6];
extern const lifespan_t LIFESPANS[4];
extern const s8 DEFAULT_EQUIP[SLOT_COUNT];
extern const u8 DEFAULT_OWNED[];
extern const int DEFAULT_OWNED_COUNT;

int slot_optional(int slot);
const hud_theme_t *hud_theme_of(int item);

const char *species_random_name(int species);
int species_random_coat(int species);

int item_owned(int it);
int item_worn(int it);
int buy_item(int it);
void equip(int slot, int it);
int equipped(int slot);
int items_in_cat(int cat, int shop, int *out);

#endif
