#ifndef TAMA_I18N_H
#define TAMA_I18N_H
#include "base.h"

enum { LANG_EN, LANG_FI, LANG_COUNT };
extern const char *const LANG_NAME[LANG_COUNT];

int lang_get(void);
void lang_set(int l);

const char *TR(const char *en);
const char *TI(int n);
char *trf(const char *key, ...);
char *trn(int n, const char *one, const char *many, ...);
#define TRF(key, ...) trf((key), __VA_ARGS__, (const char *)0)
#define TRN(n, one, many, ...) trn((n), (one), (many), ##__VA_ARGS__, (const char *)0)

const char *str_upper(const char *s);
const char *str_lower(const char *s);
const char *str_cap(const char *s);

#endif
