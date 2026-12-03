#include <stdarg.h>
#include "i18n.h"
#include "game.h"
#include "i18n_gen.h"

const char *const LANG_NAME[LANG_COUNT] = { "English", "Suomi" };

int lang_get(void) { return G.set.lang == LANG_FI ? LANG_FI : LANG_EN; }
void lang_set(int l) { G.set.lang = l == LANG_FI ? LANG_FI : LANG_EN; }

static int cmp(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return (int)(u8)*a - (int)(u8)*b;
}

const char *TR(const char *en) {
    if (lang_get() == LANG_EN || !en) return en;
    int lo = 0, hi = I18N_COUNT - 1;
    while (lo <= hi) {
        int mid = (lo + hi) >> 1, c = cmp(en, i18n_tab[mid].en);
        if (!c) return i18n_tab[mid].fi;
        if (c < 0) hi = mid - 1; else lo = mid + 1;
    }
    return en;
}

#define RING 6
#define RING_LEN 128
static char ring[RING][RING_LEN];
static int ring_i;
static char *scratch(void) { return ring[ring_i++ % RING]; }

const char *TI(int n) {
    char *b = scratch(), tmp[12];
    int neg = n < 0, k = 0, o = 0;
    u32 v = neg ? (u32)(-n) : (u32)n;
    do { tmp[k++] = (char)('0' + v % 10); v /= 10; } while (v);
    if (neg) b[o++] = '-';
    while (k) b[o++] = tmp[--k];
    b[o] = 0;
    return b;
}

#define MAX_PAIRS 8
typedef struct { const char *name[MAX_PAIRS], *val[MAX_PAIRS]; int n; } vars_t;

static char *fill(const char *key, const vars_t *v) {
    const char *s = TR(key);
    char *out = scratch();
    int o = 0;
    while (*s && o < RING_LEN - 1) {
        if (*s == '{') {
            const char *e = s + 1;
            while ((*e >= 'a' && *e <= 'z') || (*e >= 'A' && *e <= 'Z') || (*e >= '0' && *e <= '9') || *e == '_') e++;
            if (*e == '}' && e > s + 1) {
                int nl = (int)(e - s - 1);
                for (int k = 0; k < v->n; k++) {
                    int i = 0;
                    while (i < nl && v->name[k][i] == s[1 + i]) i++;
                    if (i == nl && !v->name[k][i]) {
                        for (const char *p = v->val[k]; *p && o < RING_LEN - 1; p++) out[o++] = *p;
                        s = e + 1;
                        goto next;
                    }
                }
            }
        }
        out[o++] = *s++;
    next:;
    }
    out[o] = 0;
    return out;
}

static void collect(vars_t *v, va_list ap) {
    for (;;) {
        const char *name = va_arg(ap, const char *);
        if (!name || v->n >= MAX_PAIRS) break;
        v->name[v->n] = name;
        v->val[v->n++] = va_arg(ap, const char *);
    }
}

char *trf(const char *key, ...) {
    vars_t v = { .n = 0 };
    va_list ap;
    va_start(ap, key);
    collect(&v, ap);
    va_end(ap);
    return fill(key, &v);
}

char *trn(int n, const char *one, const char *many, ...) {
    vars_t v = { .n = 1 };
    v.name[0] = "n"; v.val[0] = TI(n);
    va_list ap;
    va_start(ap, many);
    collect(&v, ap);
    va_end(ap);
    return fill(n == 1 ? one : many, &v);
}

static int to_upper2(u8 d) { return d >= 0xA0 && d <= 0xBE && d != 0xB7 ? d - 0x20 : d; }
static int to_lower2(u8 d) { return d >= 0x80 && d <= 0x9E && d != 0x97 ? d + 0x20 : d; }

static const char *map_case(const char *s, int upper, int first_only) {
    char *out = scratch();
    int o = 0;
    while (*s && o < RING_LEN - 2) {
        u8 c = (u8)*s;
        if (c == 0xC3 && s[1]) {
            u8 d = (u8)s[1];
            d = (u8)(upper ? to_upper2(d) : to_lower2(d));
            out[o++] = (char)c; out[o++] = (char)d; s += 2;
        } else {
            if (upper && c >= 'a' && c <= 'z') c = (u8)(c - 32);
            else if (!upper && c >= 'A' && c <= 'Z') c = (u8)(c + 32);
            out[o++] = (char)c; s++;
        }
        if (first_only) break;
    }
    while (*s && o < RING_LEN - 1) out[o++] = *s++;
    out[o] = 0;
    return out;
}
const char *str_upper(const char *s) { return map_case(s, 1, 0); }
const char *str_lower(const char *s) { return map_case(s, 0, 0); }
const char *str_cap(const char *s) { return map_case(s, 1, 1); }
