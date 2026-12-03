#ifndef TAMA_LZMA_H
#define TAMA_LZMA_H
#include "base.h"

#define LZMA_MAX_LCLP 3

typedef struct {
    const u8 *in, *in_end;
    u8 *out;
    u32 pos, size;
    u32 range, code;
    u32 rep0, rep1, rep2, rep3, pending;
    int state, lc, lp, pb, err;
    u16 probs[1846 + (0x300 << LZMA_MAX_LCLP)];
} lzma_t;

int lzma_begin(lzma_t *d, const u8 *src, u32 srclen, u8 *dst, u32 dstlen, int lc, int lp, int pb);
int lzma_step(lzma_t *d, u32 max);

#endif
