#include "lzma.h"

enum {
    IS_MATCH = 0,
    IS_REP = IS_MATCH + (12 << 4),
    IS_REP_G0 = IS_REP + 12,
    IS_REP_G1 = IS_REP_G0 + 12,
    IS_REP_G2 = IS_REP_G1 + 12,
    IS_REP0_LONG = IS_REP_G2 + 12,
    POS_SLOT = IS_REP0_LONG + (12 << 4),
    SPEC_POS = POS_SLOT + (4 << 6),
    ALIGN = SPEC_POS + 114,
    LEN = ALIGN + 16,
    LEN_SIZE = 2 + (16 << 3) + (16 << 3) + 256,
    LITERAL = LEN + 2 * LEN_SIZE
};
enum { L_CHOICE = 0, L_CHOICE2 = 1, L_LOW = 2, L_MID = 2 + (16 << 3), L_HIGH = 2 + (16 << 4) };

typedef struct { u32 range, code; const u8 *in; } rc_t;

#define INLINE static inline __attribute__((always_inline))

INLINE void rc_norm(rc_t *r) {
    if (r->range < (1u << 24)) { r->range <<= 8; r->code = (r->code << 8) | *r->in++; }
}
INLINE int rc_bit(rc_t *r, u16 *p) {
    rc_norm(r);
    u32 bound = (r->range >> 11) * *p;
    if (r->code < bound) { r->range = bound; *p += (2048 - *p) >> 5; return 0; }
    r->range -= bound; r->code -= bound; *p -= *p >> 5;
    return 1;
}
INLINE u32 rc_tree(rc_t *r, u16 *p, int bits) {
    u32 m = 1;
    for (int i = 0; i < bits; i++) m = (m << 1) + rc_bit(r, p + m);
    return m - (1u << bits);
}
INLINE u32 rc_rtree(rc_t *r, u16 *p, int bits) {
    u32 m = 1, v = 0;
    for (int i = 0; i < bits; i++) { int b = rc_bit(r, p + m); m = (m << 1) + b; v |= (u32)b << i; }
    return v;
}
INLINE u32 rc_len(rc_t *r, u16 *p, int pos_state) {
    if (!rc_bit(r, p + L_CHOICE)) return rc_tree(r, p + L_LOW + (pos_state << 3), 3);
    if (!rc_bit(r, p + L_CHOICE2)) return 8 + rc_tree(r, p + L_MID + (pos_state << 3), 3);
    return 16 + rc_tree(r, p + L_HIGH, 8);
}

int lzma_begin(lzma_t *d, const u8 *src, u32 srclen, u8 *dst, u32 dstlen, int lc, int lp, int pb) {
    if (lc < 0 || lp < 0 || pb < 0 || lc + lp > LZMA_MAX_LCLP || pb > 4 || srclen < 5 || src[0] != 0) return 0;
    d->in = src + 5; d->in_end = src + srclen;
    d->out = dst; d->pos = 0; d->size = dstlen;
    d->range = 0xFFFFFFFFu;
    d->code = ((u32)src[1] << 24) | ((u32)src[2] << 16) | ((u32)src[3] << 8) | src[4];
    d->rep0 = d->rep1 = d->rep2 = d->rep3 = 1;
    d->pending = 0; d->state = 0; d->err = 0;
    d->lc = lc; d->lp = lp; d->pb = pb;
    int n = LITERAL + (0x300 << (lc + lp));
    for (int i = 0; i < n; i++) d->probs[i] = 1024;
    return 1;
}

int lzma_step(lzma_t *d, u32 max) {
    if (d->err) return -1;
    u32 limit = d->size - d->pos < max ? d->size : d->pos + max;
    u8 *out = d->out;
    u16 *P = d->probs;
    u32 pos = d->pos, rep0 = d->rep0, rep1 = d->rep1, rep2 = d->rep2, rep3 = d->rep3;
    int state = d->state;
    const int lc = d->lc, pb_mask = (1 << d->pb) - 1, lp_mask = (1 << d->lp) - 1;
    rc_t r = { d->range, d->code, d->in };
    u32 pend = d->pending;
    int err = 0;

    while (pend && pos < limit) { out[pos] = out[pos - rep0]; pos++; pend--; }
    while (pos < limit) {
        if (r.in > d->in_end) { err = 1; break; }
        int ps = pos & pb_mask;
        if (!rc_bit(&r, P + IS_MATCH + (state << 4) + ps)) {
            u16 *lit = P + LITERAL + 0x300 * (((pos & lp_mask) << lc) + ((pos ? out[pos - 1] : 0) >> (8 - lc)));
            u32 sym = 1;
            if (state >= 7) {
                if (rep0 > pos) { err = 1; break; }
                u32 mb = out[pos - rep0];
                do {
                    u32 mbit = (mb >> 7) & 1; mb <<= 1;
                    int b = rc_bit(&r, lit + ((1 + mbit) << 8) + sym);
                    sym = (sym << 1) | b;
                    if (mbit != (u32)b) break;
                } while (sym < 0x100);
            }
            while (sym < 0x100) sym = (sym << 1) | rc_bit(&r, lit + sym);
            out[pos++] = (u8)sym;
            state = state < 4 ? 0 : state < 10 ? state - 3 : state - 6;
            continue;
        }
        u32 len;
        if (!rc_bit(&r, P + IS_REP + state)) {
            rep3 = rep2; rep2 = rep1; rep1 = rep0;
            len = rc_len(&r, P + LEN, ps);
            state = state < 7 ? 7 : 10;
            u32 slot = rc_tree(&r, P + POS_SLOT + ((len < 4 ? len : 3) << 6), 6), dist;
            if (slot < 4) dist = slot;
            else {
                int nb = (int)(slot >> 1) - 1;
                dist = 2 | (slot & 1);
                if (slot < 14) dist = (dist << nb) + rc_rtree(&r, P + SPEC_POS + (dist << nb) - slot - 1, nb);
                else {
                    for (int i = nb - 4; i > 0; i--) {
                        rc_norm(&r);
                        r.range >>= 1;
                        r.code -= r.range;
                        u32 t = 0u - (r.code >> 31);
                        r.code += r.range & t;
                        dist = (dist << 1) + (t + 1);
                    }
                    dist = (dist << 4) + rc_rtree(&r, P + ALIGN, 4);
                }
            }
            rep0 = dist + 1;
            if (rep0 == 0) break;
        } else {
            if (!rc_bit(&r, P + IS_REP_G0 + state)) {
                if (!rc_bit(&r, P + IS_REP0_LONG + (state << 4) + ps)) {
                    if (rep0 > pos) { err = 1; break; }
                    state = state < 7 ? 9 : 11;
                    out[pos] = out[pos - rep0]; pos++;
                    continue;
                }
            } else {
                u32 dist;
                if (!rc_bit(&r, P + IS_REP_G1 + state)) dist = rep1;
                else {
                    if (!rc_bit(&r, P + IS_REP_G2 + state)) dist = rep2;
                    else { dist = rep3; rep3 = rep2; }
                    rep2 = rep1;
                }
                rep1 = rep0; rep0 = dist;
            }
            len = rc_len(&r, P + LEN + LEN_SIZE, ps);
            state = state < 7 ? 8 : 11;
        }
        len += 2;
        if (rep0 > pos) { err = 1; break; }
        u32 n = limit - pos < len ? limit - pos : len;
        pend = len - n;
        for (u32 i = 0; i < n; i++) { out[pos] = out[pos - rep0]; pos++; }
    }
    d->pos = pos; d->rep0 = rep0; d->rep1 = rep1; d->rep2 = rep2; d->rep3 = rep3;
    d->state = state; d->range = r.range; d->code = r.code; d->in = r.in; d->pending = pend;
    if (err || (pos < d->size && pos < limit)) { d->err = 1; return -1; }
    return pos == d->size ? 1 : 0;
}
