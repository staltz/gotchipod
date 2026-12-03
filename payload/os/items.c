#include "game.h"

#include "assets_gen.h"
#define ITEMS_TABLES
#include "items_gen.h"

_Static_assert(PET_SPECIES == SP_COUNT && SP_PARROT == SP_COUNT - 1 && SP_DOG == 0, "species order");

const int DEFAULT_OWNED_COUNT = (int)sizeof DEFAULT_OWNED / (int)sizeof DEFAULT_OWNED[0];

int slot_optional(int slot) { return (OPTIONAL_SLOT_MASK >> slot) & 1; }

const hud_theme_t *hud_theme_of(int item) {
    return item >= HUD_FIRST && item < HUD_FIRST + HUD_COUNT ? &HUD_THEMES[item - HUD_FIRST] : NULL;
}

const char *species_random_name(int species) { return SPECIES[species].names[game_pick(SPECIES[species].nnames)]; }
int species_random_coat(int species) { return game_pick(SPECIES[species].ncoat); }

int item_owned(int it) { return it >= 0 && it < IT_COUNT && G.owned[it]; }
int equipped(int slot) { return slot >= 0 && slot < SLOT_COUNT ? G.equip[slot] : -1; }
int item_worn(int it) { return it >= 0 && it < IT_COUNT && G.equip[ITEMS[it].slot] == it; }

int buy_item(int it) {
    if (it < 0 || it >= IT_COUNT || G.owned[it] || G.coins < ITEMS[it].price) return 0;
    G.coins -= ITEMS[it].price;
    G.owned[it] = 1;
    G.equip[ITEMS[it].slot] = (s8)it;
    game_save();
    return 1;
}

void equip(int slot, int it) {
    if (slot < 0 || slot >= SLOT_COUNT) return;
    if (it < 0) { if (!slot_optional(slot)) return; G.equip[slot] = -1; }
    else {
        if (it >= IT_COUNT || ITEMS[it].slot != slot || !G.owned[it]) return;
        G.equip[slot] = (s8)it;
    }
    game_save();
}

int items_in_cat(int cat, int shop, int *out) {
    int n = 0;
    for (int i = 0; i < IT_COUNT; i++)
        if (ITEMS[i].cat == cat && (shop ? ITEMS[i].price > 0 : G.owned[i])) out[n++] = i;
    return n;
}
