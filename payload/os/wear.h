#ifndef TAMA_WEAR_H
#define TAMA_WEAR_H
#include "gfx.h"

void wear_load(int species, int stage, const s8 *equip);

int wear_available(int item, int species, int stage);

void wear_set_sick(int sick);

#define WEAR_WALK_POSE(pw) (WEAR_WALK + (pw))
void wear_draw(int pose, int x, int y, int px, int py, int sx, int sy, int a, const u16 *tint);

#endif
