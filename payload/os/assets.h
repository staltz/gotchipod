#ifndef TAMA_ASSETS_H
#define TAMA_ASSETS_H
#include "gfx.h"
#include "assets_gen.h"

int assets_init(u8 *heap, u32 size);

const img_t *IMG(int id);
const font_t *FONT(int id);

int assets_group_available(int group);
int assets_art_ok(void);
int assets_art_status(char *buf, int n);

int assets_group_load(int group, int slot);
int assets_group_begin(int group, int slot);
int assets_group_step(u32 max);
int assets_slot_group(int slot);
void assets_step_cap(u32 us);
int assets_group_wait(void);
int assets_group_yield(void);
const img_t *assets_group_img(int slot, int index);

int assets_load_pet(int species, int coat, int stage);
static inline const img_t *PET(int pose) { return assets_group_img(ASLOT_PET, pose); }

int assets_load_pwalk(int species, int coat, int stage);
static inline const img_t *PWALK(int idx) { return assets_group_img(ASLOT_PWALK, idx); }

int assets_load_food(void);
static inline const img_t *FOOD(int species, int stage, int layer) { return assets_group_img(ASLOT_FOOD, (species * PET_STAGES + stage) * 3 + layer); }

int assets_load_portraits(void);
static inline const img_t *PORTRAIT(int species, int coat, int stage) { return assets_group_img(ASLOT_PORTRAIT, portrait_idx[species][coat][stage]); }

u32 assets_heap_used(void);
u8 *assets_alloc(u32 n);

#endif
