#ifndef TAMA_BASE_H
#define TAMA_BASE_H

#include "../runtime.h"

typedef signed short       s16;
typedef signed char        s8;
typedef unsigned long long u64;
typedef signed long long   s64;

#ifndef NULL
#define NULL ((void *)0)
#endif

#ifndef TAMA_USB
#define TAMA_USB 0
#endif
#if defined(TAMA_HOST) || TAMA_USB
#define TAMA_DBG 1
#else
#define TAMA_DBG 0
#endif

#ifdef TAMA_HOST
#include <string.h>
#else
void *memcpy(void *d, const void *s, unsigned n);
void *memset(void *d, int c, unsigned n);
void *memmove(void *d, const void *s, unsigned n);
int memcmp(const void *a, const void *b, unsigned n);
#endif
int strlen_(const char *s);

static inline int imin(int a, int b) { return a < b ? a : b; }
static inline int imax(int a, int b) { return a > b ? a : b; }
static inline int iclamp(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static inline int iabs(int v) { return v < 0 ? -v : v; }

int isin(int a);
static inline int icos(int a) { return isin(a + 256); }
u32 isqrt(u32 v);

int ease_out(int t);
int ease_back(int t);
int ease_inout(int t);
int prog(int t, int start, int dur);

void rnd_seed(u32 s);
u32 rnd(void);
int rnd_range(int a, int b);

char *fmt_u(char *p, u32 v);
char *fmt_2(char *p, u32 v);
char *fmt_s(char *p, const char *s);

#endif
