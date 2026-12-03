#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "save.h"
#include "plat.h"

int plat_save_load(u8 *buf, int max) { (void)buf; (void)max; return 0; }
void plat_save_store(const u8 *buf, int n) { (void)buf; (void)n; }

static u32 now_s;
static int tick_s = 1, sample_every = 600, force_tick, end_only;

static const char *NEEDK[] = { "hunger", "happy", "energy", "clean", "health", "spirit" };
static int need_index(const char *s) { for (int i = 0; i < N_COUNT; i++) if (!strcmp(s, NEEDK[i])) return i; return -1; }
static int species_index(const char *s) { for (int i = 0; i < SP_COUNT; i++) if (!strcmp(s, SPECIES[i].id)) return i; return -1; }

static void sample(const char *tag) {
    pet_t *p = &G.pet;
    printf("S %s %u", tag, now_s);
    if (G.has_pet) {
        for (int k = 0; k < N_COUNT; k++) printf(" %.6f", (p->need[k] * 3600.0 + p->acc[k]) / 3600.0 / 1000.0);
        printf(" %.4f %d %d %d %d %d %d %d", p->bond / 1000.0, p->sick, p->messes, p->asleep, p->sleep_kind, p->stage, p->grew, p->retire_ready);
        printf(" %d %d", p->perfect_days, G.coins);
    } else printf(" nopet");
    printf(" %d %d %d %d\n", G.pending.active, G.pending.active ? G.pending.owed : 0, G.pending.active ? G.pending.ok : 0, G.pending.active ? G.pending.lows : 0);
}

static void advance(u32 secs, int step, const char *tag, int sampling) {
    u32 t0 = now_s;
    for (u32 el = 0; el < secs;) {
        u32 d = (u32)step < secs - el ? (u32)step : secs - el;
        el += d; now_s = t0 + el;
        game_set_now(now_s);
        game_tick();
        if (sampling && (end_only ? el == secs : sample_every && el % (u32)sample_every == 0)) sample(tag);
    }
}

static void do_act(const char *a, const char *arg) {
    if (!G.has_pet) return;
    if (!strcmp(a, "meal")) act_meal();
    else if (!strcmp(a, "snack")) act_snack();
    else if (!strcmp(a, "clean")) act_clean();
    else if (!strcmp(a, "medicine")) act_medicine();
    else if (!strcmp(a, "pray")) act_pray();
    else if (!strcmp(a, "bible")) act_bible();
    else if (!strcmp(a, "sleep")) act_sleep();
    else if (!strcmp(a, "wake")) act_wake();
    else if (!strcmp(a, "stroke")) act_stroke();
    else if (!strcmp(a, "boo")) act_boo(atoi(arg));
    else if (!strcmp(a, "played")) act_played((int)(atof(arg) * 4096.0 + 0.5));
    else fprintf(stderr, "unknown act %s\n", a);
}

static void roundtrip(void) {
    static u8 a[SAVE_MAX], b[SAVE_MAX];
    int n = save_pack(a, SAVE_MAX);
    game_t keep = G;
    memset(&G, 0, sizeof G);
    int ok = n > 0 && save_unpack(a, n);
    int m = ok ? save_pack(b, SAVE_MAX) : 0;
    int same = ok && m == n && !memcmp(a, b, (size_t)n);
    int fields = same && G.coins == keep.coins && G.gen == keep.gen && G.last_sim == keep.last_sim && G.nline == keep.nline &&
                 memcmp(&G.set, &keep.set, sizeof G.set) == 0 && memcmp(G.owned, keep.owned, sizeof G.owned) == 0 &&
                 memcmp(G.equip, keep.equip, sizeof G.equip) == 0 && G.has_pet == keep.has_pet &&
                 (!G.has_pet || (!memcmp(G.pet.need, keep.pet.need, sizeof G.pet.need) && G.pet.born == keep.pet.born &&
                                 !strcmp(G.pet.name, keep.pet.name) && G.pet.bond == keep.pet.bond && G.pet.id == keep.pet.id &&
                                 G.pet.next_mess == keep.pet.next_mess && G.pet.stroke_got == keep.pet.stroke_got));
    int rejected = 0;
    for (int i = 0; i < n; i++) { a[i] ^= 0x5A; rejected += !save_unpack(a, n); a[i] ^= 0x5A; }
    printf("R roundtrip bytes=%d same=%d fields=%d corrupt_rejected=%d/%d lineage=%d\n", n, same, fields, rejected, n, keep.nline);
    if (!ok) G = keep;
    else { u8 acc[N_COUNT * 4]; (void)acc; for (int k = 0; k < N_COUNT; k++) G.pet.acc[k] = keep.pet.acc[k]; }
}

static void essentials(void) {
    u8 e[SAVE_ESSENTIALS_SIZE];
    int n = save_pack_essentials(e);
    game_t keep = G;
    int ok = n == SAVE_ESSENTIALS_SIZE && save_unpack_essentials(e, n);
    int good = ok && G.has_pet == keep.has_pet;
    double maxdev = 0;
    if (good && G.has_pet) {
        for (int k = 0; k < N_COUNT; k++) { double d = (G.pet.need[k] - keep.pet.need[k]) / 1000.0; if (d < 0) d = -d; if (d > maxdev) maxdev = d; }
        good = G.pet.species == keep.pet.species && G.pet.stage == keep.pet.stage && G.pet.coat == keep.pet.coat &&
               G.pet.sick == keep.pet.sick && G.pet.messes == keep.pet.messes && G.pet.asleep == keep.pet.asleep &&
               G.pet.born == keep.pet.born && G.last_sim == keep.last_sim && !strcmp(G.pet.name, keep.pet.name) &&
               G.coins == keep.coins && G.gen == keep.gen && G.set.lang == keep.set.lang && G.set.volume == keep.set.volume && G.set.fps == keep.set.fps && G.set.dev == keep.set.dev &&
               G.set.clicker == (keep.set.volume > 0);
    }
    printf("R essentials bytes=%d ok=%d need_dev=%.3f name=%s\n", n, good, maxdev, G.has_pet ? G.pet.name : "-");
    G = keep;
}

#define MAXLINES 4096
static char *lines[MAXLINES];
static int nlines;

static void run(int from, int to);

static void exec(char *line, int *i, int to) {
    char c[32] = "", a[64] = "", b[64] = "", d[64] = "";
    int n = sscanf(line, "%31s %63s %63s %63s", c, a, b, d);
    if (n < 1 || c[0] == '#') return;
    if (!strcmp(c, "seed")) rnd_seed((u32)strtoul(a, NULL, 10));
    else if (!strcmp(c, "time")) { now_s = (u32)strtoul(a, NULL, 10); game_init(now_s); game_set_now(now_s); }
    else if (!strcmp(c, "lifespan")) { for (int k = 0; k < 4; k++) if (!strcmp(a, LIFESPANS[k].id)) G.set.lifespan = k; }
    else if (!strcmp(c, "newpet")) { pet_new(!strcmp(a, "random") ? -1 : species_index(a)); }
    else if (!strcmp(c, "fps") || !strcmp(c, "debug")) G.set.fps = !strcmp(a, "on");
    else if (!strcmp(c, "volume")) G.set.volume = atoi(a);
    else if (!strcmp(c, "dev")) G.set.dev = !strcmp(a, "on");
    else if (!strcmp(c, "clicker")) G.set.clicker = !strcmp(a, "on");
    else if (!strcmp(c, "tick")) tick_s = atoi(a);
    else if (!strcmp(c, "sample")) sample_every = atoi(a);
    else if (!strcmp(c, "run")) advance((u32)atoi(a), force_tick ? force_tick : tick_s, "run", 1);
    else if (!strcmp(c, "jump")) { now_s += (u32)atoi(a); game_set_now(now_s); game_tick(); sample("jump"); }
    else if (!strcmp(c, "act")) do_act(a, b);
    else if (!strcmp(c, "set")) {
        if (!strcmp(a, "need")) { int k = need_index(b); G.pet.need[k] = (int)(atof(d) * 1000.0 + 0.5); G.pet.acc[k] = 0; }
        else if (!strcmp(a, "sick")) G.pet.sick = atoi(b);
        else if (!strcmp(a, "messes")) G.pet.messes = atoi(b);
        else if (!strcmp(a, "bond")) G.pet.bond = (int)(atof(b) * 1000.0 + 0.5);
        else if (!strcmp(a, "coins")) G.coins = atoi(b);
    }
    else if (!strcmp(c, "shift")) { int s = atoi(a); now_s += (u32)s; game_set_now(now_s); game_shift_clock(s); sample("shift"); }
    else if (!strcmp(c, "take")) { pending_t pd; int got = take_pending(&pd); printf("T take got=%d owed=%d coins=%d\n", got, got ? pd.owed : 0, G.coins); }
    else if (!strcmp(c, "retire")) { pet_retire(); }
    else if (!strcmp(c, "name")) pet_set_name(a);
    else if (!strcmp(c, "buy")) {
        int it = -1;
        for (int k = 0; k < IT_COUNT; k++) if (!strcmp(ITEMS[k].id, a)) it = k;
        printf("R buy %s -> %d coins=%d owned=%d worn=%d\n", a, buy_item(it), G.coins, item_owned(it), item_worn(it));
    }
    else if (!strcmp(c, "equip")) {
        int slot = -1, it = -1;
        for (int k = 0; k < SLOT_COUNT; k++) if (!strcmp(SLOT_ID[k], a)) slot = k;
        for (int k = 0; k < IT_COUNT; k++) if (!strcmp(ITEMS[k].id, b)) it = k;
        equip(slot, it);
        printf("R equip %s %s -> worn=%d\n", a, b, equipped(slot));
    }
    else if (!strcmp(c, "sample1")) sample(a);
    else if (!strcmp(c, "repeat")) {
        int count = atoi(a), start = *i + 1, depth = 1, end = start;
        while (end < to && depth) { char w[16]; sscanf(lines[end], "%15s", w); if (!strcmp(w, "repeat")) depth++; if (!strcmp(w, "end")) depth--; end++; }
        for (int r = 0; r < count; r++) run(start, end - 1);
        *i = end - 1;
    }
    else if (!strcmp(c, "roundtrip")) roundtrip();
    else if (!strcmp(c, "essentials")) essentials();
    else if (!strcmp(c, "end")) { }
    else fprintf(stderr, "unknown command %s\n", c);
}

static void run(int from, int to) { for (int i = from; i < to; i++) exec(lines[i], &i, to); }

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    if (argc > 2) force_tick = atoi(argv[2]);
    if (argc > 3) end_only = 1;
    FILE *f = fopen(argv[1], "r");
    if (!f) { perror(argv[1]); return 2; }
    char buf[256];
    while (nlines < MAXLINES && fgets(buf, sizeof buf, f)) lines[nlines++] = strdup(buf);
    fclose(f);
    run(0, nlines);
    return 0;
}
