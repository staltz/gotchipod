#include "game.h"

game_t G;
static u32 clock_now;

const int SCREEN_OFF_S[] = { 15, 30, 60, 120, 0 };
const char *const SCREEN_OFF_LABEL[] = { "15 sec", "30 sec", "1 min", "2 min", "Never" };
static const int FLOOR[N_COUNT] = { NEED(25), NEED(25), NEED(20), NEED(25), NEED(30), NEED(25) };

u32 game_now(void) { return clock_now; }
void game_set_now(u32 t) { clock_now = t; }

int sec_of_day(u32 t) { return (int)(t % DAY_S); }
int hour_of(u32 t) { return sec_of_day(t) / 3600; }
int minute_of(u32 t) { return sec_of_day(t) / 60 % 60; }
int is_night(u32 t) { int h = hour_of(t); return h >= BED_HOUR || h < WAKE_HOUR; }
int can_tuck(u32 t) { int h = hour_of(t); return h >= TUCK_HOUR || h < WAKE_HOUR; }
static u32 night_key(u32 t) { u32 d = t / DAY_S; return hour_of(t) < WAKE_HOUR ? d - 1 : d; }
static u32 next_wake(u32 t) {
    u32 d = t / DAY_S;
    if (hour_of(t) >= WAKE_HOUR) d++;
    return d * DAY_S + WAKE_HOUR * HOUR_S;
}
int age_days(void) { return G.has_pet ? (int)((clock_now - G.pet.born) / DAY_S) + 1 : 0; }
const lifespan_t *lifespan(void) { return &LIFESPANS[iclamp(G.set.lifespan, 0, 3)]; }

static int clampn(int v) { return iclamp(v, 0, NEED(100)); }
static void bond(int v) { G.pet.bond = clampn(G.pet.bond + v); }

int game_pick(int n) { return n <= 0 ? 0 : (int)(((u64)rnd() * (u32)n) >> 32); }
static u32 rnd_secs(u32 a_ms, u32 b_ms) { return (a_ms + (u32)(((u64)rnd() * (b_ms - a_ms)) >> 32) + 999) / 1000; }
#define HOUR_MS 3600000u
#define MIN_MS 60000u

void game_init(u32 now) {
    memset(&G, 0, sizeof G);
    clock_now = now;
    G.set.brightness = 5;
    G.set.lifespan = 1;
    G.set.screen_off = 1;
    G.set.lang = 0;
    G.set.volume = VOLUME_DEFAULT;
    G.set.clicker = 1;
    for (int s = 0; s < SLOT_COUNT; s++) G.equip[s] = DEFAULT_EQUIP[s];
    for (int i = 0; i < DEFAULT_OWNED_COUNT; i++) G.owned[DEFAULT_OWNED[i]] = 1;
    G.last_sim = now;
}

void game_reset_all(void) {
    game_init(clock_now);
    game_save();
}

void pet_new(int species) {
    u32 t = clock_now;
    if (species < 0) {
        int last = G.nline ? G.line[G.nline - 1].species : -1, pool[SP_COUNT], n = 0;
        for (int i = 0; i < SP_COUNT; i++) if (i != last) pool[n++] = i;
        species = pool[game_pick(n)];
    }
    G.gen++;
    pet_t *p = &G.pet;
    memset(p, 0, sizeof *p);
    p->species = species;
    p->id = (t * 2654435761u) ^ (u32)game_pick(1000000);
    p->coat = species_random_coat(species);
    p->gen = G.gen;
    p->born = t;
    p->need[N_HUNGER] = NEED(78); p->need[N_HAPPY] = NEED(82); p->need[N_ENERGY] = NEED(90);
    p->need[N_CLEAN] = NEED(95); p->need[N_HEALTH] = NEED(100); p->need[N_SPIRIT] = NEED(80);
    p->bond = NEED(8);
    p->next_mess = t + rnd_secs(2 * HOUR_MS + HOUR_MS / 2, 4 * HOUR_MS);
    p->stroke_start = t;
    G.has_pet = 1;
    G.last_sim = t;
#ifdef TAMA_LEGACY_NAMES
    { const char *nm = species_random_name(species); int i = 0; for (; nm[i]; i++) p->name[i] = nm[i]; }
#endif
    game_save();
}

void pet_set_name(const char *s) {
    char *d = G.pet.name;
    int letters = 0, n = 0;
    for (; *s; s++) {
        int cont = ((u8)*s & 0xC0) == 0x80;
        if (!cont && letters == NAME_LETTERS) break;
        if (n >= NAME_BYTES - 1) break;
        if (!cont) letters++;
        d[n++] = *s;
    }
    d[n] = 0;
    game_save();
}

const lineage_t *pet_retire(void) {
    if (!G.has_pet) return NULL;
    if (G.nline == LINEAGE_MAX) { memmove(&G.line[0], &G.line[1], sizeof G.line[0] * (LINEAGE_MAX - 1)); G.nline--; }
    lineage_t *e = &G.line[G.nline++];
    memset(e, 0, sizeof *e);
    memcpy(e->name, G.pet.name, sizeof e->name);
    e->species = G.pet.species; e->coat = G.pet.coat; e->gen = G.pet.gen;
    e->bond = (G.pet.bond + 500) / 1000;
    e->perfect_days = G.pet.perfect_days; e->id = G.pet.id; e->born = G.pet.born; e->retired = clock_now;
    for (int i = 0; i < 4; i++) e->wear[i] = G.equip[SLOT_OUTFIT + i];
    G.has_pet = 0;
    game_save();
    return e;
}

int pet_can_say_goodbye(void) { return G.has_pet && lifespan()->manual && G.pet.stage == 2 && !G.pet.asleep; }
void pet_say_goodbye(void) { if (G.has_pet) G.pet.retire_ready = 1; }

#define NX(p, k) ((p)->need[k] * 3600 + (p)->acc[k])
#define THR(v) (NEED(v) * 3600)

int good_needs(void) {
    int m = 0;
    for (int k = 0; k < N_COUNT; k++)
        if (NX(&G.pet, k) >= THR(DATA_GOOD) && !(k == N_HEALTH && G.pet.sick)) m |= 1 << k;
    return m;
}

int pet_mood(void) {
    const pet_t *p = &G.pet;
    if (p->sick) return MOOD_SICK;
    if (p->need[N_ENERGY] < NEED(35)) return MOOD_TIRED;
    if (p->need[N_HUNGER] < NEED(40)) return MOOD_HUNGRY;
    if (p->need[N_HAPPY] < NEED(40)) return MOOD_SAD;
    int avg = (p->need[N_HUNGER] + p->need[N_HAPPY] + p->need[N_ENERGY] + p->need[N_CLEAN]) / 4;
    return avg >= NEED(72) ? MOOD_HAPPY : MOOD_NEUTRAL;
}

static void bedtime_check(u32 t) {
    pet_t *p = &G.pet;
    u32 key = night_key(t) + 1;
    if (p->last_check == key) return;
    p->last_check = key;
    int good = good_needs(), ok = good == (1 << N_COUNT) - 1;
    if (ok) { p->perfect_days++; bond(NEED(3)); }
    int prev = G.pending.active ? G.pending.owed : 0;
    G.pending.active = 1;
    G.pending.key = key; G.pending.ok = ok; G.pending.lows = ((1 << N_COUNT) - 1) & ~good;
    G.pending.pay_at = next_wake(t);
    G.pending.owed = prev + (ok ? PAYOUT : 0);
    G.bed_ok = ok; G.bed_lows = G.pending.lows;
    G.events |= EV_BEDCHECK;
}

static void fall_asleep(u32 t, int kind) {
    G.pet.asleep = 1;
    G.pet.sleep_kind = kind;
    if (kind == SLEEP_NIGHT) bedtime_check(t);
    G.ev_sleep_kind = kind;
    G.events |= EV_SLEEP;
}

static void wake(u32 t, int by_player) {
    int was_night = G.pet.sleep_kind == SLEEP_NIGHT;
    G.pet.asleep = 0;
    G.pet.sleep_kind = SLEEP_NONE;
    if (by_player && is_night(t)) G.pet.woken_until = t + 8 * MIN_S;
    G.ev_wake_player = by_player;
    G.ev_wake_morning = was_night && !by_player;
    G.events |= EV_WAKE;
}

static void drift(pet_t *p, int k, int rate, int dt, int lo, int hi) {
    int tot = NX(p, k) + rate * dt;
    if (tot < lo) tot = lo;
    if (tot > hi) tot = hi;
    p->need[k] = tot / 3600;
    p->acc[k] = tot % 3600;
}

static void step(u32 t, u32 dt) {
    pet_t *p = &G.pet;
    u32 end = t + dt;

    if (is_night(end)) {
        if (!p->asleep && end >= p->woken_until) fall_asleep(end, SLEEP_NIGHT);
        else if (p->asleep && p->sleep_kind == SLEEP_NAP) { p->sleep_kind = SLEEP_NIGHT; bedtime_check(end); }
    } else if (p->asleep && p->sleep_kind == SLEEP_NIGHT && !can_tuck(end)) {
        wake(end, 0);
    }
    if (p->asleep && p->sleep_kind == SLEEP_NAP && (NX(p, N_ENERGY) >= THR(97) || end >= p->nap_until)) wake(end, 0);

    int rate[N_COUNT] = { 0 };
    if (p->asleep) { rate[N_HUNGER] = -2000; rate[N_HAPPY] = -1000; rate[N_CLEAN] = -1000; rate[N_SPIRIT] = -1000; rate[N_ENERGY] = p->sleep_kind == SLEEP_NAP ? 45000 : 14000; }
    else { rate[N_HUNGER] = -7000; rate[N_HAPPY] = -6000 - (p->sick ? 3000 : 0); rate[N_CLEAN] = -4000 - 2000 * p->messes; rate[N_SPIRIT] = -3500; rate[N_ENERGY] = -2400; }
    for (int k = 0; k < N_COUNT; k++) {
        if (k == N_HEALTH) continue;
        if (rate[k] < 0) drift(p, k, rate[k], (int)dt, imin(NX(p, k), FLOOR[k] * 3600), THR(100));
        else drift(p, k, rate[k], (int)dt, 0, THR(100));
    }

    int stress = (NX(p, N_HUNGER) < THR(35)) + (NX(p, N_CLEAN) < THR(35)) + (NX(p, N_ENERGY) < THR(30));
    if (stress) drift(p, N_HEALTH, -3000 * stress, (int)dt, FLOOR[N_HEALTH] * 3600, THR(100));
    else if (!p->sick && NX(p, N_HUNGER) >= THR(50) && NX(p, N_CLEAN) >= THR(50)) drift(p, N_HEALTH, 2500, (int)dt, 0, THR(100));
    if (!p->sick && NX(p, N_HEALTH) < THR(50)) { p->sick = 1; G.events |= EV_SICK; }

    if (!p->asleep && end >= p->next_mess) {
        if (p->messes < 3) { p->messes++; G.events |= EV_MESS; }
        p->next_mess = end + rnd_secs(3 * HOUR_MS, 5 * HOUR_MS);
    }

    const lifespan_t *life = lifespan();
    u32 life_s = (u32)life->days * DAY_S, el = end > p->born ? end - p->born : 0;
    int stage = (u64)el * 21 < (u64)life_s * 2 ? 0 : (u64)el * 21 < (u64)life_s * 7 ? 1 : 2;
    if (stage > p->stage) { p->stage = stage; p->grew = 1; G.ev_grew_stage = stage; G.events |= EV_GREW; }
    if (!life->manual && el >= life_s) p->retire_ready = 1;
}

static void simulate(u32 to) {
    if (to <= G.last_sim) { G.last_sim = to; return; }
    u32 t = G.last_sim;
    if (to - t > 120 * DAY_S) t = to - 120 * DAY_S;
    while (t < to) {
        u32 dt = imin(5 * MIN_S, to - t);
        if (G.has_pet) step(t, dt);
        t += dt;
    }
    G.last_sim = to;
}

void game_tick(void) {
    simulate(clock_now);
    if ((s32)(clock_now - G.last_save) >= SAVE_PERIOD_S || (s32)(clock_now - G.last_save) < 0) game_save();
}

static u32 shifted(u32 v, s32 delta) {
    if (!v) return 0;
    s64 r = (s64)v + delta;
    return r < 1 ? 1u : (u32)r;
}

void game_shift_clock(s32 delta) {
    pet_t *p = &G.pet;
    G.last_sim = shifted(G.last_sim, delta);
    if (G.has_pet) {
        p->born = shifted(p->born, delta); p->next_mess = shifted(p->next_mess, delta);
        p->nap_until = shifted(p->nap_until, delta); p->woken_until = shifted(p->woken_until, delta);
        p->stroke_start = shifted(p->stroke_start, delta); p->boo_start = shifted(p->boo_start, delta);
    }
    if (G.pending.active) G.pending.pay_at = shifted(G.pending.pay_at, delta);
    for (int i = 0; i < G.nline; i++) { G.line[i].born = shifted(G.line[i].born, delta); G.line[i].retired = shifted(G.line[i].retired, delta); }
    game_save();
}

u32 game_take_events(void) { u32 e = G.events; G.events = 0; return e; }

void act_meal(void) {
    pet_t *p = &G.pet;
    p->need[N_HUNGER] = imin(NEED(100), p->need[N_HUNGER] + NEED(45));
    u32 soon = clock_now + rnd_secs(40 * MIN_MS, 90 * MIN_MS);
    if (soon < p->next_mess) p->next_mess = soon;
    bond(1500);
    game_save();
}
void act_snack(void) {
    pet_t *p = &G.pet;
    p->need[N_HUNGER] = imin(NEED(100), p->need[N_HUNGER] + NEED(15));
    p->need[N_HAPPY] = imin(NEED(100), p->need[N_HAPPY] + NEED(12));
    bond(1000);
    game_save();
}
int act_stroke(void) {
    pet_t *p = &G.pet;
    if (clock_now - p->stroke_start > 30 * MIN_S) { p->stroke_start = clock_now; p->stroke_got = 0; }
    if (p->stroke_got < NEED(15)) {
        p->stroke_got += 500;
        p->need[N_HAPPY] = imin(NEED(100), p->need[N_HAPPY] + 500);
        bond(120);
    }
    return 1;
}
void act_boo(int annoyed) {
    pet_t *p = &G.pet;
    if (!p->boo_start || clock_now - p->boo_start > 30 * MIN_S) { p->boo_start = clock_now; p->boo_got = 0; }
    if (annoyed) { p->need[N_HAPPY] = imax(0, p->need[N_HAPPY] - NEED(2)); return; }
    if (p->boo_got < 8) { p->boo_got += 2; p->need[N_HAPPY] = imin(NEED(100), p->need[N_HAPPY] + NEED(2)); bond(250); }
}
void act_clean(void) {
    pet_t *p = &G.pet;
    p->need[N_CLEAN] = NEED(100);
    p->messes = 0;
    p->need[N_HAPPY] = imin(NEED(100), p->need[N_HAPPY] + NEED(3));
    bond(1000);
    game_save();
}
int act_medicine(void) {
    pet_t *p = &G.pet;
    if (!p->sick) return 0;
    p->sick = 0;
    p->need[N_HEALTH] = imax(p->need[N_HEALTH], NEED(85));
    bond(2000);
    game_save();
    return 1;
}
void act_played(int score) {
    pet_t *p = &G.pet;
    score = iclamp(score, 0, 4096);
    p->need[N_HAPPY] = imin(NEED(100), p->need[N_HAPPY] + NEED(22) + NEED(22) * score / 4096);
    p->need[N_ENERGY] = imax(FLOOR[N_ENERGY], p->need[N_ENERGY] - NEED(4));
    p->need[N_HUNGER] = imax(FLOOR[N_HUNGER], p->need[N_HUNGER] - NEED(4));
    bond(2000);
    game_save();
}
void act_pray(void) {
    pet_t *p = &G.pet;
    p->need[N_SPIRIT] = imin(NEED(100), p->need[N_SPIRIT] + NEED(30));
    p->need[N_HAPPY] = imin(NEED(100), p->need[N_HAPPY] + NEED(3));
    bond(1500);
    game_save();
}
void act_bible(void) {
    pet_t *p = &G.pet;
    p->need[N_SPIRIT] = imin(NEED(100), p->need[N_SPIRIT] + NEED(45));
    p->need[N_HAPPY] = imin(NEED(100), p->need[N_HAPPY] + NEED(4));
    bond(2000);
    game_save();
}
int act_sleep(void) {
    pet_t *p = &G.pet;
    if (p->asleep) return SLEEP_NONE;
    p->woken_until = 0;
    int kind;
    if (can_tuck(clock_now)) { fall_asleep(clock_now, SLEEP_NIGHT); kind = SLEEP_NIGHT; }
    else {
        p->nap_until = clock_now + 90 * MIN_S;
        fall_asleep(clock_now, SLEEP_NAP);
        kind = SLEEP_NAP;
    }
    game_save();
    return kind;
}
void act_wake(void) { if (G.pet.asleep) { wake(clock_now, 1); game_save(); } }

int take_pending(pending_t *out) {
    if (!G.pending.active || clock_now < G.pending.pay_at) return 0;
    *out = G.pending;
    G.pending.active = 0;
    G.coins += out->owed;
    game_save();
    return 1;
}
