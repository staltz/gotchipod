#include "base.h"
#include "sintab.h"

int isin(int a) {
    a &= 1023;
    if (a < 256) return sintab[a];
    if (a < 512) return sintab[512 - a];
    if (a < 768) return -sintab[a - 512];
    return -sintab[1024 - a];
}

u32 isqrt(u32 v) {
    u32 r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
        b >>= 2;
    }
    return r;
}

int ease_out(int t) {
    t = iclamp(t, 0, 4096);
    int u = 4096 - t;
    return 4096 - (int)(((s64)u * u >> 12) * u >> 12);
}

int ease_back(int t) {
    t = iclamp(t, 0, 4096);
    int u = t - 4096;
    int u2 = (int)((s64)u * u >> 12), u3 = (int)((s64)u2 * u >> 12);
    return 4096 + (int)((s64)u3 * 11067 >> 12) + (int)((s64)u2 * 6970 >> 12);
}

int ease_inout(int t) {
    t = iclamp(t, 0, 4096);
    if (t < 2048) return (int)((s64)4 * t * t >> 12) * t >> 12;
    int u = 8192 - 2 * t;
    return 4096 - (int)(((s64)u * u >> 12) * u >> 13);
}

int prog(int t, int start, int dur) {
    if (dur <= 0) return t >= start ? 4096 : 0;
    return iclamp((int)(((s64)(t - start) << 12) / dur), 0, 4096);
}

static u32 rs = 0x2545F491u;
void rnd_seed(u32 s) { rs = s ? s : 0x2545F491u; for (int i = 0; i < 8; i++) rnd(); }
u32 rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
int rnd_range(int a, int b) { return b <= a ? a : a + (int)(rnd() % (u32)(b - a)); }

char *fmt_u(char *p, u32 v) {
    char t[12]; int n = 0;
    do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}
char *fmt_2(char *p, u32 v) { *p++ = (char)('0' + v / 10 % 10); *p++ = (char)('0' + v % 10); *p = 0; return p; }
char *fmt_s(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
int strlen_(const char *s) { int n = 0; while (s[n]) n++; return n; }
