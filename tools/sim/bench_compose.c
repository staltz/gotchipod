#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "dbgcmd.h"
static double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
#define NSTAGE 16
static const char *st_name[NSTAGE]; static double st_t[NSTAGE]; static int st_n;
static void st_add(const char *n, double t) { for (int i = 0; i < st_n; i++) if (st_name[i] == n) { st_t[i] += t; return; } if (st_n < NSTAGE) { st_name[st_n] = n; st_t[st_n++] = t; } }
#undef PROF
static int prof_on;
#define PROF(name, idx, stmt) do { if (prof_on) { double _t0 = now_s(); stmt; st_add(name, now_s() - _t0); } else { stmt; } } while (0)
#include ROOM_SRC
#ifndef ROOM_COMPOSE_JOBS
int room_compose_idle(void) { return 0; }
#endif

extern int os_init(void);
static void out_put(dbg_out_t *o, const char *s, int n, int err) { (void)o; fwrite(s, 1, (size_t)n, err ? stderr : stdout); }
static dbg_out_t out = { .put = out_put };
static void cmd(const char *s) { dbg_exec(&out, s); }

static u32 fnv(const u16 *p, int n) { u32 h = 2166136261u; for (int i = 0; i < n; i++) { h = (h ^ (p[i] & 255)) * 16777619u; h = (h ^ (p[i] >> 8)) * 16777619u; } return h; }

static int load(int view, int stage, int asleep, int m) {
    char c[64];
    snprintf(c, sizeof c, "pet 0 %d 0", stage); cmd(c);
    snprintf(c, sizeof c, "asleep %d", asleep); cmd(c);
    snprintf(c, sizeof c, "clock %d:%02d", m / 60, m % 60); cmd(c);
    if (!room_view_available(view)) return -1;
    room_view(view, 0);
    s_q8 = asleep ? 256 : 0;
    for (int i = 0; i < 400; i++) { room_update(33); if (view_ready(stage_rv(view), vst(stage_rv(view), asleep), m)) break; }
    int rv = stage_rv(view);
    return view_ready(rv, vst(rv, asleep), m) ? rv : -1;
}
static const int eq_first[6] = { IT_WP_PEACH, IT_FL_OAK, IT_RUG_CREAM, IT_PL_FERN, IT_WALL_CLOCK, IT_FURN_LAMP };
static const int eq_count[6] = { 4, 3, 3, 4, 3, 3 };
static const int eq_slot[6] = { SLOT_WALLPAPER, SLOT_FLOOR, SLOT_RUG, SLOT_PLANT, SLOT_WALL, SLOT_FURN };
static void set_eq(u32 code) {
    for (int i = 0; i < 6; i++) {
        int n = eq_count[i] + (i >= 3), d = (int)(code % (u32)n); code /= (u32)n;
        G.equip[eq_slot[i]] = (s8)(i >= 3 ? (d == 0 ? -1 : eq_first[i] + d - 1) : eq_first[i] + d);
    }
}
static u32 rng = 12345;
static u32 rnd2(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

#ifdef ROOM_COMPOSE_JOBS
static int job_check(int rv, int st, int m, int prev_m, int interleave, int inplace, const char *name) {
    lit_t L, L0; s8 eq[6];
    static buf_t ref, scratch;
    static u16 refpx[SW * SH], scpx[SW * SH];
    ref.px = refpx; scratch.px = scpx;
    rect_t full = { 0, 0, SW, SH }, small = { 0, 0, SW, 12 };
    light_of(m, st, &L); eq_of(eq);
    cand_t c;
    memset(&c, 0, sizeof c);
    c.rv = rv; c.st = st; c.m = m; c.skyq = m >> 2; c.L = L; memcpy(c.eq, eq, 6); c.src = -1;
    int kind = prev_m >= 0, v = 3;
    if (kind) {
        light_of(prev_m, st, &L0);
        if (!lit_eq(&L0, &L)) return 0;
        compose(&bufs[2], rv, st, &L0, eq, prev_m, full);
        bufs[2].valid = 1; bufs[2].view = rv; bufs[2].st = st; bufs[2].L = L0; bufs[2].skyq = prev_m >> 2; memcpy(bufs[2].eq, eq, 6);
        memcpy(refpx, bufs[2].px, sizeof refpx);
        int fs = find_fix(rv);
        rect_t r = img_rect(assets_group_img(ASLOT_RFIX0 + fs, RF_SKY));
        compose(&ref, rv, st, &L, eq, m, r);
        if (eq[5] == 0) { rect_t lr = img_rect(assets_group_img(ASLOT_RFIX0 + fs, RF_LAMP)); compose(&ref, rv, st, &L, eq, m, lr); }
        c.src = 2; if (inplace) v = 2;
    } else compose(&ref, rv, st, &L, eq, m, full);
    job_begin(&c, v, kind, inplace);
    int n = 0, steps = 0;
    while (job.on) {
        job_step(); steps++;
        if (interleave && ++n % 5 == 2 && n < 60) { acc_owner = 0; compose(&scratch, rv, st, &L, eq, m, small); }
    }
    int diff = memcmp(bufs[v].px, refpx, sizeof refpx) != 0 || !bufs[v].valid;
    fprintf(stderr, "job check %-13s rv %d %s: %s (%d steps)\n", name, rv, interleave ? "with composes in between" : "undisturbed", diff ? "DIFFERENT" : "identical", steps);
    return diff;
}
#endif

int main(int argc, char **argv) {
    int check = argc > 1 && !strcmp(argv[1], "check"), iters = argc > 2 ? atoi(argv[2]) : 20;
    if (!os_init()) { fprintf(stderr, "os_init failed\n"); return 1; }
    cmd("wander off");
    room_init();
    static buf_t tb;
    static u16 tpx[SW * SH];
    tb.px = tpx;
    rect_t full = { 0, 0, SW, SH };
    if (!check) {
        static const struct { const char *n; int view, stage, asleep, m; u32 eq; } S[] = {
            { "home day (pure keyframe)", ROOM_HOME, 2, 0, 12 * 60, 0 },
            { "home dusk (two keyframes blended)", ROOM_HOME, 2, 0, 18 * 60 + 40, 0 },
            { "home night asleep (stars, moon)", ROOM_HOME, 2, 1, 23 * 60, 0 },
            { "home day, furnished", ROOM_HOME, 2, 0, 12 * 60 + 5, 1 + 3 * 4 + 3 * 12 + 3 * 36 + 2 * 108 + 1 * 432 + 1 },
            { "side day", ROOM_SIDE, 2, 0, 12 * 60, 0 },
        };
        for (unsigned s = 0; s < sizeof S / sizeof S[0]; s++) {
            int rv = load(S[s].view, S[s].stage, S[s].asleep, S[s].m);
            if (rv < 0) { printf("%-40s not resident\n", S[s].n); continue; }
            set_eq(S[s].eq);
            lit_t L; s8 eq[6];
            int st = vst(rv, S[s].asleep);
            light_of(S[s].m, st, &L); eq_of(eq);
            compose(&tb, rv, st, &L, eq, S[s].m, full);
            double t0 = now_s();
            for (int i = 0; i < iters; i++) compose(&tb, rv, st, &L, eq, S[s].m, full);
            double dt = (now_s() - t0) / iters * 1000;
            st_n = 0; memset(st_t, 0, sizeof st_t); prof_on = 1;
            for (int i = 0; i < iters; i++) compose(&tb, rv, st, &L, eq, S[s].m, full);
            prof_on = 0;
            printf("%-36s %7.3f ms  [", S[s].n, dt);
            for (int i = 0; i < st_n; i++) printf(" %s %.3f", st_name[i], st_t[i] / iters * 1000);
            printf(" ]  crc %08x\n", fnv(tb.px, SW * SH));
        }
        return 0;
    }
    static const int views[] = { ROOM_HOME, ROOM_BED, ROOM_SIDE, ROOM_WROOM, ROOM_WCLOTHES, ROOM_SROOM, ROOM_WPLANT, ROOM_SFURN, ROOM_INTRO, ROOM_CLOSE, ROOM_NAME };
    int cfg = 0;
    for (unsigned vi_ = 0; vi_ < sizeof views / sizeof views[0]; vi_++)
        for (int stage = 0; stage < 3; stage++)
            for (int asleep = 0; asleep < 2; asleep++)
                for (int k = 0; k < 8; k++) {
                    int m = (int)(rnd2() % 1440);
                    int rv = load(views[vi_], stage, asleep, m);
                    if (rv < 0) continue;
                    int st = vst(rv, asleep);
                    lit_t L; s8 eq[6];
                    for (int e = 0; e < 3; e++) {
                        set_eq(e == 0 ? 0 : rnd2() % (4 * 3 * 3 * 5 * 4 * 4));
                        light_of(m, st, &L); eq_of(eq);
                        compose(&tb, rv, st, &L, eq, m, full);
                        printf("rv %d st %d m %d eq %d.%d.%d.%d.%d.%d  full %08x", rv, st, m, eq[0], eq[1], eq[2], eq[3], eq[4], eq[5], fnv(tb.px, SW * SH));
                        rect_t part = { 40 + (int)(rnd2() % 50), 20 + (int)(rnd2() % 40), 150 + (int)(rnd2() % 150), 90 + (int)(rnd2() % 120) };
                        compose(&tb, rv, st, &L, eq, m + 1, part);
                        printf("  part %08x", fnv(tb.px, SW * SH));
                        for (int al = rv + 1; al < rv + 3 && al < RV_COUNT; al++)
                            if (room_art[al] == rv) { compose(&tb, al, st, &L, eq, m, full); printf("  alias%d %08x", al, fnv(tb.px, SW * SH)); }
                        printf("\n");
                        cfg++;
                    }
                }
    printf("configs %d\n", cfg);
#ifdef ROOM_COMPOSE_JOBS
    int bad = 0;
    set_eq(989);
    for (int w = 0; w < 2; w++) {
        int rv = load(w ? ROOM_WROOM : ROOM_HOME, 2, 0, 12 * 60 + 8);
        if (rv < 0) continue;
        for (int il = 0; il < 2; il++) {
            bad += job_check(rv, 0, 12 * 60 + 8, -1, il, 0, "full");
            if (!w) { bad += job_check(rv, 0, 12 * 60 + 8, 12 * 60 + 3, il, 0, "sky copy"); bad += job_check(rv, 0, 12 * 60 + 8, 12 * 60 + 3, il, 1, "sky in place"); }
            else { bad += job_check(rv + 1, 0, 12 * 60 + 8, -1, il, 0, "aliased"); bad += job_check(rv + 2, 0, 12 * 60 + 8, -1, il, 0, "aliased"); }
        }
    }
    fprintf(stderr, "job checks: %s\n", bad ? "FAILED" : "all identical to a synchronous compose");
    if (bad) return 1;
#endif
    return 0;
}
