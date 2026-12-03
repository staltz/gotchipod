#include "theme.h"
#include "theme_gen.h"

int th_idx;
const theme_t *TH = &th_table[0];

void theme_set(int idx) {
    if (idx < 0 || idx >= THEME_COUNT) idx = 0;
    th_idx = idx;
    TH = &th_table[idx];
}
int theme_count(void) { return THEME_COUNT; }
const char *theme_name(int idx) { return idx >= 0 && idx < THEME_COUNT ? th_names[idx] : "?"; }

void th_panel(int x, int y, int w, int h, int r, u16 fill, u16 edge, int shadow) {
    gfx_panel_s(x, y, w, h, r, fill, edge, TH->shade, shadow ? TH->shade_a : 0);
}

void th_chip(int x, int y, int w, int h, int r, u16 fill, int shadow, int gloss) {
    if (r < 0) r = h / 2;
    gfx_chip_s(x, y, w, h, r, fill, TH->shade, shadow ? TH->shade_a : 0, gloss);
}

int ink_on(u16 bg, u16 *ink, u16 *outline) {
    for (int i = 0; i < INK_ON_COUNT; i++) if (ink_on_tab[i].bg == bg) {
        *ink = ink_on_tab[i].ink; *outline = ink_on_tab[i].outline;
        return ink_on_tab[i].has_outline;
    }
    int r = (bg >> 11) * 255 / 31, g = ((bg >> 5) & 63) * 255 / 63, b = (bg & 31) * 255 / 31;
    int l = (r * r * 54 + g * g * 183 + b * b * 18) / 255;
    if (l > 26010) { *ink = RGB(((r * 28 / 100) << 16) | ((g * 28 / 100) << 8) | (b * 28 / 100)); *outline = 0; return 0; }
    *ink = 0xFFFF; *outline = RGB(((r / 2) << 16) | ((g / 2) << 8) | (b / 2));
    return 1;
}
