#ifndef TAMA_THEME_H
#define TAMA_THEME_H
#include "gfx.h"
#include "assets_gen.h"

enum { TP_DOTS, TP_STRIPES, TP_CHECKS, TP_STARS, TP_PETALS };
enum { TH_MOCHI, TH_MINT, TH_SAKURA, TH_NIGHT, TH_CANDY };

typedef struct {
    u16 panel, edge, ink, soft, accent, accent_ink, accent2, track;
    u16 pat_a, pat_b, pat;
    u16 shade, shade_a;
    u16 deep, deep2, text;
} theme_t;

int ink_on(u16 bg, u16 *ink, u16 *outline);

extern const theme_t *TH;
extern int th_idx;
void theme_set(int idx);
int theme_count(void);
const char *theme_name(int idx);

static inline int ith(int id) { return id > A_TH_BEGIN && id < A_TH_END ? id + th_idx : id; }
#define ITH(id) ith(id)

void th_panel(int x, int y, int w, int h, int r, u16 fill, u16 edge, int shadow);
void th_chip(int x, int y, int w, int h, int r, u16 fill, int shadow, int gloss);

#endif
