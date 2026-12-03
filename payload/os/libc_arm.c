#include "base.h"

void *memcpy(void *d, const void *s, unsigned n) {
    u8 *a = d; const u8 *b = s;
    if ((((u32)a | (u32)b) & 3) == 0) {
        u32 *aw = (u32 *)a; const u32 *bw = (const u32 *)b;
        while (n >= 16) { aw[0] = bw[0]; aw[1] = bw[1]; aw[2] = bw[2]; aw[3] = bw[3]; aw += 4; bw += 4; n -= 16; }
        while (n >= 4) { *aw++ = *bw++; n -= 4; }
        a = (u8 *)aw; b = (const u8 *)bw;
    }
    while (n--) *a++ = *b++;
    return d;
}
void *memmove(void *d, const void *s, unsigned n) {
    u8 *a = d; const u8 *b = s;
    if (a < b || a >= b + n) return memcpy(d, s, n);
    while (n--) a[n] = b[n];
    return d;
}
void *memset(void *d, int c, unsigned n) {
    u8 *a = d;
    if (((u32)a & 3) == 0) {
        u32 w = (u8)c * 0x01010101u, *aw = (u32 *)a;
        while (n >= 4) { *aw++ = w; n -= 4; }
        a = (u8 *)aw;
    }
    while (n--) *a++ = (u8)c;
    return d;
}

void __aeabi_memcpy(void *d, const void *s, unsigned n) { memcpy(d, s, n); }
void __aeabi_memcpy4(void *d, const void *s, unsigned n) { memcpy(d, s, n); }
void __aeabi_memcpy8(void *d, const void *s, unsigned n) { memcpy(d, s, n); }
void __aeabi_memmove(void *d, const void *s, unsigned n) { memmove(d, s, n); }
void __aeabi_memmove4(void *d, const void *s, unsigned n) { memmove(d, s, n); }
void __aeabi_memset(void *d, unsigned n, int c) { memset(d, c, n); }
void __aeabi_memset4(void *d, unsigned n, int c) { memset(d, c, n); }
void __aeabi_memclr(void *d, unsigned n) { memset(d, 0, n); }
void __aeabi_memclr4(void *d, unsigned n) { memset(d, 0, n); }
void __aeabi_memclr8(void *d, unsigned n) { memset(d, 0, n); }

static u32 udiv(u32 n, u32 d, u32 *rem) {
    if (d == 0) { *rem = n; return 0xFFFFFFFFu; }
    u32 q = 0, r = 0;
    int i = 31;
    while (i >= 0 && !(n >> i)) i--;
    for (; i >= 0; i--) {
        r = (r << 1) | ((n >> i) & 1u);
        if (r >= d) { r -= d; q |= 1u << i; }
    }
    *rem = r;
    return q;
}

u32 __aeabi_uidiv(u32 n, u32 d) { u32 r; return udiv(n, d, &r); }
u64 __aeabi_uidivmod(u32 n, u32 d) { u32 r, q = udiv(n, d, &r); return ((u64)r << 32) | q; }
s32 __aeabi_idiv(s32 n, s32 d) {
    u32 r, q = udiv(n < 0 ? -(u32)n : (u32)n, d < 0 ? -(u32)d : (u32)d, &r);
    return ((n < 0) != (d < 0)) ? -(s32)q : (s32)q;
}
u64 __aeabi_idivmod(s32 n, s32 d) {
    u32 r, q = udiv(n < 0 ? -(u32)n : (u32)n, d < 0 ? -(u32)d : (u32)d, &r);
    s32 sq = ((n < 0) != (d < 0)) ? -(s32)q : (s32)q;
    s32 sr = n < 0 ? -(s32)r : (s32)r;
    return ((u64)(u32)sr << 32) | (u32)sq;
}

static u64 udiv64(u64 n, u64 d, u64 *rem) {
    if (d == 0) { *rem = n; return ~0ull; }
    u64 q = 0, r = 0;
    for (int i = 63; i >= 0; i--) {
        r = (r << 1) | ((n >> i) & 1u);
        if (r >= d) { r -= d; q |= 1ull << i; }
    }
    *rem = r;
    return q;
}
typedef struct { u64 q, r; } u64pair;
typedef struct { s64 q, r; } s64pair;
u64 __tama_uldivmod(u64 n, u64 d, u64 *rem) { return udiv64(n, d, rem); }
s64 __tama_ldivmod(s64 n, s64 d, s64 *rem) {
    u64 r, q = udiv64(n < 0 ? -(u64)n : (u64)n, d < 0 ? -(u64)d : (u64)d, &r);
    *rem = n < 0 ? -(s64)r : (s64)r;
    return ((n < 0) != (d < 0)) ? -(s64)q : (s64)q;
}
__asm__(
    "    .global __aeabi_uldivmod\n"
    "__aeabi_uldivmod:\n"
    "    push {r4, lr}\n"
    "    sub sp, sp, #16\n"
    "    add r4, sp, #8\n"
    "    str r4, [sp]\n"
    "    bl __tama_uldivmod\n"
    "    ldr r2, [sp, #8]\n"
    "    ldr r3, [sp, #12]\n"
    "    add sp, sp, #16\n"
    "    pop {r4, pc}\n"
    "    .global __aeabi_ldivmod\n"
    "__aeabi_ldivmod:\n"
    "    push {r4, lr}\n"
    "    sub sp, sp, #16\n"
    "    add r4, sp, #8\n"
    "    str r4, [sp]\n"
    "    bl __tama_ldivmod\n"
    "    ldr r2, [sp, #8]\n"
    "    ldr r3, [sp, #12]\n"
    "    add sp, sp, #16\n"
    "    pop {r4, pc}\n");
