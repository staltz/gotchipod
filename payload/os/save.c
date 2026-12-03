#include "save.h"
#include "plat.h"

#define SAVE_VERSION 5
#define OLD_NEEDS 5
#define SPIRIT_START NEED(80)

#define V1_SPECIES 6
static const u8 V1_MAX_COAT[V1_SPECIES] = { 1, 3, 1, 1, 1, 3 };
static const char *const V1_COAT[V1_SPECIES][3] = {
    { "red" }, { "snow", "cocoa", "ash" }, { "emperor" }, { "moon" }, { "white" }, { "ginger", "grey", "tuxedo" },
};
static const char *const V1_NEW_SPECIES[V1_SPECIES] = { "dog", "bunny", "parrot", "panda", "lion", "squirrel" };

static int str_eq(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }

static int migrate_v1(int *species, int *coat) {
    if (*species < 0 || *species >= V1_SPECIES || *coat < 0 || *coat >= V1_MAX_COAT[*species]) return 0;
    const char *old_coat = V1_COAT[*species][*coat];
    int sp = 0;
    for (int i = 0; i < SP_COUNT; i++) if (str_eq(SPECIES[i].id, V1_NEW_SPECIES[*species])) sp = i;
    int c = 0;
    for (int i = 0; i < SPECIES[sp].ncoat; i++) if (str_eq(SPECIES[sp].coat[i], old_coat)) c = i;
    *species = sp; *coat = c;
    return 1;
}

typedef struct { u8 *p; int n, max, err; } wr_t;
typedef struct { const u8 *p; int n, i, err; } rd_t;

static void w8(wr_t *w, u32 v) { if (w->n < w->max) w->p[w->n++] = (u8)v; else w->err = 1; }
static void w16(wr_t *w, u32 v) { w8(w, v); w8(w, v >> 8); }
static void w24(wr_t *w, u32 v) { w16(w, v); w8(w, v >> 16); }
static void w32(wr_t *w, u32 v) { w16(w, v); w16(w, v >> 16); }
static u32 r8(rd_t *r) { if (r->i < r->n) return r->p[r->i++]; r->err = 1; return 0; }
static u32 r16(rd_t *r) { u32 a = r8(r); return a | r8(r) << 8; }
static u32 r24(rd_t *r) { u32 a = r16(r); return a | r8(r) << 16; }
static u32 r32(rd_t *r) { u32 a = r16(r); return a | r16(r) << 16; }

static void wname(wr_t *w, const char *s) {
    int n = 0;
    while (s[n] && n < NAME_BYTES - 1) n++;
    w8(w, (u32)n);
    for (int i = 0; i < n; i++) w8(w, (u8)s[i]);
}
static void rname(rd_t *r, char *d) {
    u32 n = r8(r);
    if (n > NAME_BYTES - 1) { r->err = 1; n = 0; }
    for (u32 i = 0; i < n; i++) d[i] = (char)r8(r);
    d[n] = 0;
}

u16 save_crc16(const u8 *p, int n) {
    u32 c = 0xFFFF;
    while (n--) {
        c ^= (u32)*p++ << 8;
        for (int i = 0; i < 8; i++) c = c & 0x8000 ? (c << 1) ^ 0x1021 : c << 1;
    }
    return (u16)c;
}

static game_t tmp;

#ifndef TAMA_SAVE_TINY
int save_pack(u8 *buf, int max) {
    wr_t w = { buf, 0, max, 0 };
    w8(&w, 'T'); w8(&w, 'G'); w8(&w, SAVE_VERSION); w16(&w, 0);
    w8(&w, (u32)G.set.dev | (u32)G.set.lang << 1 | (u32)G.set.fps << 2 | (u32)G.set.volume << 3 | (u32)!G.set.clicker << 6);
    w8(&w, (u32)G.set.brightness); w8(&w, (u32)G.set.lifespan); w8(&w, (u32)G.set.screen_off);
    w32(&w, (u32)G.coins); w16(&w, (u32)G.gen); w32(&w, G.last_sim);
    const pending_t *pd = &G.pending;
    w8(&w, (u32)pd->active | (u32)pd->ok << 1);
    if (pd->active) { w32(&w, pd->key); w32(&w, pd->pay_at); w8(&w, (u32)pd->lows); w16(&w, (u32)pd->owed); }
    for (int i = 0; i < IT_COUNT; i += 8) {
        u32 b = 0;
        for (int j = 0; j < 8 && i + j < IT_COUNT; j++) b |= (u32)(G.owned[i + j] != 0) << j;
        w8(&w, b);
    }
    for (int s = 0; s < SLOT_COUNT; s++) w8(&w, (u32)(G.equip[s] + 1));
    w8(&w, (u32)G.has_pet);
    if (G.has_pet) {
        const pet_t *p = &G.pet;
        w8(&w, (u32)p->species); w8(&w, (u32)p->coat); w8(&w, (u32)p->stage); w16(&w, (u32)p->gen);
        wname(&w, p->name);
        w32(&w, p->id); w32(&w, p->born);
        for (int k = 0; k < N_COUNT; k++) w24(&w, (u32)p->need[k]);
        w24(&w, (u32)p->bond);
        w8(&w, (u32)p->sick | (u32)p->asleep << 1 | (u32)p->sleep_kind << 2 | (u32)p->grew << 4 | (u32)p->retire_ready << 5);
        w8(&w, (u32)p->messes);
        w32(&w, p->next_mess); w32(&w, p->nap_until); w32(&w, p->woken_until); w32(&w, p->last_check);
        w16(&w, (u32)p->perfect_days);
        w32(&w, p->stroke_start); w16(&w, (u32)p->stroke_got);
        w32(&w, p->boo_start); w8(&w, (u32)p->boo_got);
    }
    w8(&w, (u32)G.nline);
    for (int i = 0; i < G.nline; i++) {
        const lineage_t *e = &G.line[i];
        wname(&w, e->name);
        w8(&w, (u32)e->species); w8(&w, (u32)e->coat); w16(&w, (u32)e->gen);
        w8(&w, (u32)e->bond); w16(&w, (u32)e->perfect_days);
        w32(&w, e->id); w32(&w, e->born); w32(&w, e->retired);
        for (int j = 0; j < 4; j++) w8(&w, (u32)(e->wear[j] + 1));
    }
    if (w.err || w.n + 2 > max) return 0;
    int len = w.n - 5;
    buf[3] = (u8)len; buf[4] = (u8)(len >> 8);
    u16 crc = save_crc16(buf, w.n);
    w16(&w, crc);
    return w.n;
}

int save_unpack(const u8 *buf, int n) {
    if (n < 9 || buf[0] != 'T' || buf[1] != 'G' || (buf[2] < 1 || buf[2] > SAVE_VERSION)) return 0;
    int v1 = buf[2] == 1, v_old = buf[2] < 3, v_sound = buf[2] < 4, v_noclicker = buf[2] < 5;
    int len = buf[3] | buf[4] << 8;
    if (len + 7 != n) return 0;
    if (save_crc16(buf, n - 2) != (u16)(buf[n - 2] | buf[n - 1] << 8)) return 0;
    rd_t r = { buf, n - 2, 5, 0 };
    game_t *t = &tmp;
    memset(t, 0, sizeof *t);
    u32 f = r8(&r);
    t->set.lang = (int)(f >> 1 & 1); t->set.fps = (int)(f >> 2 & 1);
    if (v_sound) t->set.volume = f & 1 ? VOLUME_DEFAULT : 0;
    else { t->set.dev = (int)(f & 1); t->set.volume = (int)(f >> 3 & 7); if (t->set.volume > VOLUME_MAX) r.err = 1; }
    t->set.clicker = v_noclicker ? t->set.volume > 0 : !(f >> 6 & 1);
    t->set.brightness = (int)r8(&r); t->set.lifespan = (int)r8(&r); t->set.screen_off = (int)r8(&r);
    t->coins = (int)r32(&r); t->gen = (int)r16(&r); t->last_sim = r32(&r);
    f = r8(&r);
    t->pending.active = (int)(f & 1); t->pending.ok = (int)(f >> 1 & 1);
    if (t->pending.active) { t->pending.key = r32(&r); t->pending.pay_at = r32(&r); t->pending.lows = (int)r8(&r); t->pending.owed = (int)r16(&r); }
    for (int i = 0; i < IT_COUNT; i += 8) {
        u32 b = r8(&r);
        for (int j = 0; j < 8 && i + j < IT_COUNT; j++) t->owned[i + j] = (u8)(b >> j & 1);
    }
    for (int s = 0; s < SLOT_COUNT; s++) {
        int v = (int)r8(&r) - 1;
        if (v >= IT_COUNT) r.err = 1;
        t->equip[s] = (s8)v;
    }
    t->has_pet = (int)r8(&r);
    if (t->has_pet) {
        pet_t *p = &t->pet;
        p->species = (int)r8(&r); p->coat = (int)r8(&r); p->stage = (int)r8(&r); p->gen = (int)r16(&r);
        rname(&r, p->name);
        p->id = r32(&r); p->born = r32(&r);
        for (int k = 0; k < (v_old ? OLD_NEEDS : N_COUNT); k++) p->need[k] = (int)r24(&r);
        if (v_old) p->need[N_SPIRIT] = SPIRIT_START;
        p->bond = (int)r24(&r);
        f = r8(&r);
        p->sick = (int)(f & 1); p->asleep = (int)(f >> 1 & 1); p->sleep_kind = (int)(f >> 2 & 3);
        p->grew = (int)(f >> 4 & 1); p->retire_ready = (int)(f >> 5 & 1);
        p->messes = (int)r8(&r);
        p->next_mess = r32(&r); p->nap_until = r32(&r); p->woken_until = r32(&r); p->last_check = r32(&r);
        p->perfect_days = (int)r16(&r);
        p->stroke_start = r32(&r); p->stroke_got = (int)r16(&r);
        p->boo_start = r32(&r); p->boo_got = (int)r8(&r);
        if (v1 && !migrate_v1(&p->species, &p->coat)) r.err = 1;
        if (p->species >= SP_COUNT || p->coat >= SPECIES[p->species < SP_COUNT ? p->species : 0].ncoat || p->stage > 2 ||
            p->sleep_kind > 2 || p->messes > 3 || p->bond > NEED(100)) r.err = 1;
        for (int k = 0; k < N_COUNT; k++) if (p->need[k] > NEED(100)) r.err = 1;
    }
    t->nline = (int)r8(&r);
    if (t->nline > LINEAGE_MAX) r.err = 1;
    for (int i = 0; i < t->nline && !r.err; i++) {
        lineage_t *e = &t->line[i];
        rname(&r, e->name);
        e->species = (int)r8(&r); e->coat = (int)r8(&r); e->gen = (int)r16(&r);
        e->bond = (int)r8(&r); e->perfect_days = (int)r16(&r);
        e->id = r32(&r); e->born = r32(&r); e->retired = r32(&r);
        for (int j = 0; j < 4; j++) { int v = (int)r8(&r) - 1; if (v >= IT_COUNT) r.err = 1; e->wear[j] = (s8)v; }
        if (v1 && !migrate_v1(&e->species, &e->coat)) r.err = 1;
        if (e->species >= SP_COUNT || e->coat >= SPECIES[e->species < SP_COUNT ? e->species : 0].ncoat) r.err = 1;
    }
    if (r.err || r.i != n - 2) return 0;
    if (t->set.brightness < 1 || t->set.brightness > 5 || t->set.lifespan > 3 || t->set.screen_off >= SCREEN_OFF_COUNT) return 0;

    t->away = G.away; t->resumed = G.resumed; t->events = G.events; t->last_save = G.last_save;
    G = *t;
    return 1;
}
#endif

static const u8 VOLUME_CODE[VOLUME_MAX + 1] = { 0, 2, 3, 4, 1, 5 };

static int letter_code(const char *s, int *adv) {
    u8 c = (u8)s[0];
    *adv = 1;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 1;
    if (c >= 'a' && c <= 'z') return c - 'a' + 1;
    if (c == 0xC3) {
        u8 d = (u8)s[1];
        *adv = 2;
        if (d == 0x85 || d == 0xA5) return 27;
        if (d == 0x84 || d == 0xA4) return 28;
        if (d == 0x96 || d == 0xB6) return 29;
    }
    return 0;
}

int save_pack_essentials(u8 out[SAVE_ESSENTIALS_SIZE]) {
    wr_t w = { out, 0, SAVE_ESSENTIALS_SIZE, 0 };
    const pet_t *p = &G.pet;
    int has = G.has_pet;
    u32 vc = VOLUME_CODE[iclamp(G.set.volume, 0, VOLUME_MAX)];
    w8(&w, 0xE4u | (u32)has | (u32)G.set.fps << 1 | (vc >> 1 & 3) << 3);
    w8(&w, has ? (u32)p->species | (u32)p->stage << 3 | (u32)p->coat << 5 | (u32)p->sick << 7 : 0);
    w8(&w, (u32)G.set.lang | (vc & 1) << 1 | (u32)G.set.lifespan << 2 | (u32)(has ? p->messes : 0) << 4 | (u32)(has ? p->sleep_kind : 0) << 6);
    w8(&w, (u32)(G.set.brightness - 1) | (u32)G.set.screen_off << 3 | (u32)(has ? p->grew : 0) << 6 | (u32)(has ? p->retire_ready : 0) << 7);
    w32(&w, has ? p->born : 0); w32(&w, G.last_sim);
    for (int k = 0; k < N_COUNT; k++) w8(&w, has ? (u32)(p->need[k] * 255 + 50000) / 100000 : 0);
    w8(&w, (has ? (u32)(p->bond + 500) / 1000 : 0) | (u32)G.set.dev << 7);
    w16(&w, (u32)imin(G.coins, 65535));
    w8(&w, (u32)G.gen);
    w8(&w, has ? (u32)imin(p->perfect_days, 255) : 0);
    w8(&w, has ? p->last_check & 0xFF : 0);
    u64 bits = 0;
    if (has) {
        int n = 0;
        for (const char *s = p->name; *s && n < NAME_LETTERS;) {
            int adv, c = letter_code(s, &adv);
            if (c) bits |= (u64)c << (5 * n++);
            s += adv;
        }
    }
    for (int i = 0; i < 5; i++) w8(&w, (u32)(bits >> (8 * i)));
    w8(&w, G.pending.active ? (u32)imin(G.pending.owed / 100, 255) : 0);
    w16(&w, save_crc16(out, w.n));
    return w.err ? 0 : w.n;
}

int save_unpack_essentials(const u8 *in, int n) {
    int old_needs = n == SAVE_ESSENTIALS_SIZE - 1;
    if ((n != SAVE_ESSENTIALS_SIZE && !old_needs) || (in[0] & 0xE0) != 0xE0) return 0;
    int old_cast = !(in[0] & 4);
    if (save_crc16(in, n - 2) != (u16)(in[n - 2] | in[n - 1] << 8)) return 0;
    rd_t r = { in, n - 2, 1, 0 };
    game_t *t = &tmp;
    memset(t, 0, sizeof *t);
    int has = in[0] & 1;
    u32 a = r8(&r), b = r8(&r), c = r8(&r);
    t->set.fps = in[0] >> 1 & 1;
    u32 vc = (b >> 1 & 1) | (u32)(in[0] >> 3 & 3) << 1;
    t->set.volume = -1;
    for (int v = 0; v <= VOLUME_MAX; v++) if (VOLUME_CODE[v] == vc) t->set.volume = v;
    if (t->set.volume < 0) return 0;
    t->set.clicker = t->set.volume > 0;
    t->set.lang = (int)(b & 1); t->set.lifespan = (int)(b >> 2 & 3);
    t->set.brightness = (int)(c & 7) + 1; t->set.screen_off = (int)(c >> 3 & 7);
    for (int s = 0; s < SLOT_COUNT; s++) t->equip[s] = DEFAULT_EQUIP[s];
    for (int i = 0; i < DEFAULT_OWNED_COUNT; i++) t->owned[DEFAULT_OWNED[i]] = 1;
    u32 born = r32(&r);
    t->last_sim = r32(&r);
    int need[N_COUNT];
    for (int k = 0; k < N_COUNT; k++) need[k] = k < OLD_NEEDS || !old_needs ? (int)(r8(&r) * 100000u / 255) : SPIRIT_START;
    u32 bb = r8(&r);
    int bond = (int)(bb & 0x7F) * 1000;
    t->set.dev = (int)(bb >> 7);
    t->coins = (int)r16(&r);
    t->gen = (int)r8(&r);
    int perfect = (int)r8(&r), chk = (int)r8(&r);
    u64 bits = 0;
    for (int i = 0; i < 5; i++) bits |= (u64)r8(&r) << (8 * i);
    int owed = (int)r8(&r) * 100;
    if (t->set.lifespan > 3 || t->set.screen_off >= SCREEN_OFF_COUNT || r.err) return 0;
    t->has_pet = has;
    if (has) {
        pet_t *p = &t->pet;
        p->species = (int)(a & 7); p->stage = (int)(a >> 3 & 3); p->coat = (int)(a >> 5 & 3); p->sick = (int)(a >> 7 & 1);
        if (old_cast && !migrate_v1(&p->species, &p->coat)) return 0;
        if (p->species >= SP_COUNT || p->coat >= SPECIES[p->species].ncoat || p->stage > 2) return 0;
        p->messes = (int)(b >> 4 & 3); p->sleep_kind = (int)(b >> 6 & 3);
        if (p->sleep_kind > 2) return 0;
        p->asleep = p->sleep_kind != SLEEP_NONE;
        p->grew = (int)(c >> 6 & 1); p->retire_ready = (int)(c >> 7 & 1);
        p->gen = t->gen;
        p->born = born;
        for (int k = 0; k < N_COUNT; k++) p->need[k] = need[k];
        p->bond = bond; p->perfect_days = perfect;
        int len = 0;
        for (int i = 0; i < NAME_LETTERS; i++) {
            int code = (int)(bits >> (5 * i) & 31);
            if (!code) break;
            if (code <= 26) p->name[len++] = (char)((i ? 'a' : 'A') + code - 1);
            else {
                static const u8 lo[3] = { 0xA5, 0xA4, 0xB6 }, up[3] = { 0x85, 0x84, 0x96 };
                if (code > 29) return 0;
                p->name[len++] = (char)0xC3; p->name[len++] = (char)(i ? lo[code - 27] : up[code - 27]);
            }
        }
        p->name[len] = 0;
        u32 ls = t->last_sim;
        p->id = (ls * 2654435761u) ^ (u32)game_pick(1000000);
        p->next_mess = ls + 3 * HOUR_S;
        p->nap_until = ls + 30 * MIN_S;
        p->stroke_start = ls;
        u32 key = (ls / DAY_S) - (hour_of(ls) < WAKE_HOUR ? 1 : 0) + 1;
        p->last_check = (key & 0xFF) == (u32)chk ? key : 0;
        if (owed) {
            t->pending.active = 1; t->pending.ok = 1; t->pending.owed = owed; t->pending.key = key;
            t->pending.pay_at = ((ls / DAY_S) + (hour_of(ls) >= WAKE_HOUR ? 1u : 0u)) * DAY_S + WAKE_HOUR * HOUR_S;
        }
    }
    t->away = G.away; t->resumed = G.resumed; t->events = G.events; t->last_save = G.last_save;
    G = *t;
    return 1;
}

void game_save(void) {
    static u8 buf[SAVE_MAX];
    G.last_save = game_now();
#ifdef TAMA_SAVE_TINY
    int n = save_pack_essentials(buf);
#else
    int n = save_pack(buf, SAVE_MAX);
#endif
    if (n > 0) plat_save_store(buf, n);
}

int game_load(void) {
    static u8 buf[SAVE_MAX];
    int n = plat_save_load(buf, SAVE_MAX);
    if (n <= 0) return 0;
    int ok = 0;
#ifndef TAMA_SAVE_TINY
    ok = save_unpack(buf, n);
#endif
    if (!ok) ok = save_unpack_essentials(buf, n);
    if (!ok) return 0;
    u32 now = game_now();
    G.away = now > G.last_sim ? now - G.last_sim : 0;
    G.resumed = 1;
    game_tick();
    G.events = 0;
    return 1;
}
