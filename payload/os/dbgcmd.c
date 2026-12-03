#include "dbgcmd.h"
#include "plat.h"
#include "game.h"
#include "gfx.h"
#include "ui.h"
#include "items.h"
#include "room.h"
#include "wear.h"
#include "theme.h"
#include "i18n.h"
#include "assets.h"
#include "audio.h"
#include "catalog.h"
#include "os.h"
#include "ui_int.h"
#include <stdarg.h>

extern int dbg_frames[8], dbg_nframes, dbg_bg, dbg_dx;
extern int boo_force;
extern int seq, seq_step, pet_wx, pet_wz;

volatile u32 dbg_heartbeat;

int dbg_streq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

int dbg_atoi(const char *s) {
    int neg = 0, v = 0;
    while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') s++;
    if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
    while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
    return neg ? -v : v;
}

u32 dbg_strtoul(const char *s, const char **end, int base) {
    u32 v = 0;
    if (base == 0) {
        base = 10;
        if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; s += 2; }
    } else if (base == 16 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
    for (;; s++) {
        int d = *s >= '0' && *s <= '9' ? *s - '0' : *s >= 'a' && *s <= 'f' ? *s - 'a' + 10 : *s >= 'A' && *s <= 'F' ? *s - 'A' + 10 : 99;
        if (d >= base) break;
        v = v * (u32)base + (u32)d;
    }
    if (end) *end = s;
    return v;
}

int dbg_q12(const char *s) {
    int neg = 0;
    while (*s == ' ') s++;
    if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
    u32 ip = 0;
    while (*s >= '0' && *s <= '9') ip = ip * 10 + (u32)(*s++ - '0');
    u64 num = 0, den = 1;
    if (*s == '.') {
        s++;
        for (int i = 0; *s >= '0' && *s <= '9'; s++) if (i++ < 9) { num = num * 10 + (u64)(*s - '0'); den *= 10; }
    }
    s64 v = (s64)ip * 4096 + (s64)(num * 4096 / den);
    return (int)(neg ? -v : v);
}

u32 dbg_crc32(const void *p, u32 n, u32 crc) {
    static u32 tab[256];
    if (!tab[1]) for (u32 i = 0; i < 256; i++) { u32 c = i; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (u32)-(s32)(c & 1)); tab[i] = c; }
    const u8 *b = p;
    crc = ~crc;
    while (n--) crc = tab[(crc ^ *b++) & 255] ^ (crc >> 8);
    return ~crc;
}

int dbg_tokens(char *p, char **tok, int max) {
    int n = 0;
    while (*p && n < max) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (!*p) break;
        tok[n++] = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') p++;
        if (*p) *p++ = 0;
    }
    return n;
}

static int vfmt(char *buf, int max, const char *f, va_list ap) {
    char *p = buf, *e = buf + max - 1;
#define PUT(c) do { if (p < e) *p++ = (char)(c); } while (0)
    for (; *f; f++) {
        if (*f != '%') { PUT(*f); continue; }
        f++;
        int zero = 0, width = 0, lng = 0;
        if (*f == '0') { zero = 1; f++; }
        while (*f >= '0' && *f <= '9') width = width * 10 + (*f++ - '0');
        while (*f == 'l') { lng = 1; f++; }
        char t[24];
        int n = 0;
        switch (*f) {
        case 'd': {
            long v = lng ? va_arg(ap, long) : va_arg(ap, int);
            u32 u = v < 0 ? (u32)(-v) : (u32)v;
            int neg = v < 0;
            do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
            if (neg) { if (zero) { PUT('-'); width--; } else t[n++] = '-'; }
            break;
        }
        case 'u': { u32 u = lng ? (u32)va_arg(ap, unsigned long) : va_arg(ap, unsigned); do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u); break; }
        case 'x': case 'X': case 'p': {
            u32 u = *f == 'p' ? (u32)(unsigned long)va_arg(ap, void *) : lng ? (u32)va_arg(ap, unsigned long) : va_arg(ap, unsigned);
            if (*f == 'p') { PUT('0'); PUT('x'); }
            do { t[n++] = "0123456789abcdef"[u & 15]; if (*f == 'X') t[n - 1] = "0123456789ABCDEF"[u & 15]; u >>= 4; } while (u);
            break;
        }
        case 'c': t[n++] = (char)va_arg(ap, int); break;
        case 's': { const char *s = va_arg(ap, const char *); if (!s) s = "(null)"; int l = strlen_(s); for (int i = l; i < width; i++) PUT(' '); while (*s) PUT(*s++); continue; }
        case '%': PUT('%'); continue;
        case 0: f--; continue;
        default: PUT('%'); PUT(*f); continue;
        }
        for (int i = n; i < width; i++) PUT(zero ? '0' : ' ');
        while (n) PUT(t[--n]);
    }
    *p = 0;
    return (int)(p - buf);
#undef PUT
}

static void vprint(dbg_out_t *o, int err, const char *f, va_list ap) {
    char b[320];
    int n = vfmt(b, sizeof b, f, ap);
    if (o) o->put(o, b, n, err);
}
void dbg_printf(dbg_out_t *o, const char *f, ...) { va_list ap; va_start(ap, f); vprint(o, 0, f, ap); va_end(ap); }
void dbg_eprintf(dbg_out_t *o, const char *f, ...) { va_list ap; va_start(ap, f); vprint(o, 1, f, ap); va_end(ap); }

#define LOG_N 128
#define LOG_W 100
static char log_line[LOG_N][LOG_W];
static u32 log_seq;

static int fmtn(char *buf, int max, const char *f, ...) { va_list ap; va_start(ap, f); int n = vfmt(buf, max, f, ap); va_end(ap); return n; }

void dbg_log(const char *fmt, ...) {
    char *d = log_line[log_seq % LOG_N];
    u32 ms = plat_ms();
    int n = fmtn(d, LOG_W, "%u.%03u ", ms / 1000, ms % 1000);
    va_list ap;
    va_start(ap, fmt);
    vfmt(d + n, LOG_W - n, fmt, ap);
    va_end(ap);
    log_seq++;
}
u32 dbg_log_next(void) { return log_seq; }

u32 dbg_log_dump(dbg_out_t *o, u32 since) {
    u32 first = log_seq > LOG_N ? log_seq - LOG_N : 0;
    if ((s32)(since - first) < 0 && since < first) {
        dbg_printf(o, "(%u lines lost)\n", first - since);
        since = first;
    }
    if (since > log_seq) since = log_seq;
    for (u32 s = since; s != log_seq; s++) dbg_printf(o, "%s\n", log_line[s % LOG_N]);
    return log_seq;
}

int dbg_log_tail(char *buf, int max, int lines) {
    u32 first = log_seq > LOG_N ? log_seq - LOG_N : 0;
    u32 from = log_seq - (u32)lines;
    if (log_seq < (u32)lines || from < first) from = first;
    char *p = buf, *e = buf + max - 1;
    for (u32 s = from; s != log_seq; s++) {
        for (const char *q = log_line[s % LOG_N]; *q && p < e; ) *p++ = *q++;
        if (p < e) *p++ = '\n';
    }
    *p = 0;
    return (int)(p - buf);
}

static u32 st_frames, st_sum, st_max, st_over33, st_over100;

void dbg_note_frame(u32 work_ms) {
    dbg_heartbeat++;
    st_frames++;
    st_sum += work_ms;
    if (work_ms > st_max) st_max = work_ms;
    if (work_ms > 33) st_over33++;
    if (work_ms > 100) st_over100++;
}

static u32 ph_n, ph_upd, ph_draw, ph_pres, ph_px, ph_upd_max, ph_draw_max, ph_pres_max, ph_px_max;
static u32 pd_n, pd_sum, pd_max, pd_late;
static u32 pz_last_work;
void dbg_note_phases(u32 upd_us, u32 draw_us, u32 pres_us, u32 px, u32 period_us) {
    pz_last_work = upd_us + draw_us + pres_us;
    ph_n++; ph_upd += upd_us; ph_draw += draw_us; ph_pres += pres_us; ph_px += px;
    if (upd_us > ph_upd_max) ph_upd_max = upd_us;
    if (draw_us > ph_draw_max) ph_draw_max = draw_us;
    if (pres_us > ph_pres_max) ph_pres_max = pres_us;
    if (px > ph_px_max) ph_px_max = px;
    if (period_us) {
        pd_n++; pd_sum += period_us;
        if (period_us > pd_max) pd_max = period_us;
        if (period_us > 34000u) pd_late++;
    }
}

void dbg_perf_print(dbg_out_t *o) {
    u32 avg10 = st_frames ? st_sum * 10 / st_frames : 0;
    dbg_printf(o, "frames %u, work per frame avg %u.%u ms, max %u ms, over 33 ms: %u, over 100 ms: %u\n",
               st_frames, avg10 / 10, avg10 % 10, st_max, st_over33, st_over100);
    if (ph_n) {
        u32 n = ph_n;
        dbg_printf(o, "phases avg/max us: update %u/%u, draw %u/%u, present %u/%u; px avg %u max %u\n",
                   ph_upd / n, ph_upd_max, ph_draw / n, ph_draw_max, ph_pres / n, ph_pres_max, ph_px / n, ph_px_max);
    }
    { char t[96]; if (plat_present_stats(t, sizeof t)) dbg_printf(o, "%s\n", t); }
    { u32 h, m; gfx_sprite_cache_stats(&h, &m); dbg_printf(o, "sprite cache: %u hits, %u misses\n", h, m); }
    if (pd_n) {
        u32 avg = pd_sum / pd_n;
        dbg_printf(o, "period avg %u us (%u.%u fps), max %u us, late %u of %u\n", avg, avg ? 1000000u / avg : 0,
                   avg ? (10000000u / avg) % 10 : 0, pd_max, pd_late, pd_n);
    }
    st_max = 0; st_over33 = st_over100 = 0; st_sum = 0; st_frames = 0;
    ph_n = ph_upd = ph_draw = ph_pres = ph_px = ph_upd_max = ph_draw_max = ph_pres_max = ph_px_max = 0;
    pd_n = pd_sum = pd_max = pd_late = 0;
}

#define PZ_MAX 64
typedef struct { const char *name; int idx; u32 calls, frames, sum, max, cur, last_frame, worst; } pzone_t;
static u32 pz_worst;
static pzone_t pz[PZ_MAX];
static int npz;
static u32 pz_frame = 1, pz_frames;
void dbg_prof(const char *name, int idx, u32 us) {
    pzone_t *z = 0;
    for (int i = 0; i < npz; i++) if (pz[i].name == name && pz[i].idx == idx) { z = &pz[i]; break; }
    if (!z) { if (npz >= PZ_MAX) return; z = &pz[npz++]; memset(z, 0, sizeof *z); z->name = name; z->idx = idx; }
    if (z->last_frame != pz_frame) {
        if (z->cur > z->max) z->max = z->cur;
        z->cur = 0; z->last_frame = pz_frame; z->frames++;
    }
    z->calls++; z->sum += us; z->cur += us;
}
void dbg_prof_frame(void) {
    if (pz_last_work > pz_worst) {
        pz_worst = pz_last_work;
        for (int i = 0; i < npz; i++) pz[i].worst = pz[i].last_frame == pz_frame ? pz[i].cur : 0;
    }
    pz_frame++; pz_frames++;
}
void dbg_prof_print(dbg_out_t *o) {
    dbg_printf(o, "prof over %u frames (us per frame the zone ran in: avg / max; calls; [in the worst frame, %u us of work])\n", pz_frames, pz_worst);
    for (int i = 0; i < npz; i++) {
        pzone_t *z = &pz[i];
        if (z->cur > z->max) z->max = z->cur;
        if (!z->frames) continue;
        dbg_printf(o, "  %s.%d  %u / %u  frames %u calls %u  [%u]\n", z->name, z->idx, z->sum / z->frames, z->max, z->frames, z->calls, z->worst);
    }
    npz = 0; pz_frames = 0; pz_frame++; pz_worst = 0;
}

#ifndef TAMA_BUILD_INFO
#define TAMA_BUILD_INFO "sim"
#endif
const char *dbg_version(void) { return "tama-os " TAMA_BUILD_INFO " " __DATE__ " " __TIME__; }

enum { S_WAIT, S_FRAME };
typedef struct { u8 kind, started; u32 held, press, a, end; int wheel; } step_t;
static step_t sq[8];
static int sq_head, sq_n;
static int auto_catch, auto_rhythm;

static void step_push(int kind, u32 a, u32 held, u32 press, int wheel) {
    if (sq_n >= 8) return;
    step_t *s = &sq[(sq_head + sq_n++) & 7];
    s->kind = (u8)kind; s->started = 0; s->a = a; s->held = held; s->press = press; s->wheel = wheel; s->end = 0;
}
static void step_pop(void) { sq_head = (sq_head + 1) & 7; sq_n--; }

int dbg_busy(void) {
    while (sq_n) {
        step_t *s = &sq[sq_head];
        if (s->kind != S_WAIT) return 1;
        if (!s->started) { s->started = 1; s->end = plat_ms() + s->a; }
        if ((s32)(s->end - plat_ms()) > 0) return 1;
        step_pop();
    }
    return 0;
}

void dbg_cancel(void) { sq_n = 0; }

void dbg_input(input_t *in) {
    static u32 prev;
    memset(in, 0, sizeof *in);
    u32 held = 0, press = 0;
    int wheel = 0;
    if (sq_n) {
        step_t *s = &sq[sq_head];
        if (s->kind == S_WAIT) held = s->held;
        else {
            press = s->press; wheel = s->wheel;
            if (--s->a == 0) step_pop(); else s->press = 0;
        }
    }
    if (auto_catch) { int d = catch_host_wheel(auto_catch); if (d) wheel += d * 4; }
    if (auto_rhythm && rhythm_host_tap(auto_rhythm)) press |= BTN_C;
    u32 now = held | press;
    in->held = now;
    in->pressed = now & ~prev;
    in->released = prev & ~now;
    prev = now;
    in->wheel = wheel;
    in->touching = wheel != 0;
}

void dbg_merge_input(input_t *r) {
    input_t j;
    dbg_input(&j);
    r->held |= j.held; r->pressed |= j.pressed; r->released |= j.released;
    r->wheel += j.wheel; r->touching |= j.touching;
}

static u32 btn_of(const char *s) {
    if (dbg_streq(s, "center")) return BTN_C;
    if (dbg_streq(s, "menu")) return BTN_M;
    if (dbg_streq(s, "play")) return BTN_P;
    if (dbg_streq(s, "prev")) return BTN_PREV;
    if (dbg_streq(s, "next")) return BTN_NEXT;
    return 0;
}

static int frame_of(const char *n) {
    if (dbg_streq(n, "bowl")) return 2 << 8 | FOOD_BOWL;
    if (dbg_streq(n, "mound")) return 2 << 8 | FOOD_MOUND;
    if (dbg_streq(n, "donut")) return 2 << 8 | FOOD_DONUT;
    if (dbg_streq(n, "portrait")) return 3 << 8;
    for (int i = 0; i < (int)(sizeof pet_frame_name / sizeof *pet_frame_name); i++) if (dbg_streq(n, pet_frame_name[i])) return i;
    for (int i = 0; i < (int)(sizeof pwalk_frame_name / sizeof *pwalk_frame_name); i++) if (dbg_streq(n, pwalk_frame_name[i])) return 1 << 8 | i;
    return -1;
}

static void cmd_frame(dbg_out_t *o, int argc, char **argv) {
    dbg_nframes = 0; dbg_bg = -1; dbg_dx = 0;
    for (int k = 1; k < argc; k++) {
        const char *t = argv[k];
        if (t[0] == '@') dbg_dx = dbg_atoi(t + 1);
        else if (dbg_streq(t, "bg")) dbg_bg = RGB(0xE6D2B0);
        else { int f = frame_of(t); if (f < 0) dbg_eprintf(o, "unknown frame: %s\n", t); else if (dbg_nframes < 8) dbg_frames[dbg_nframes++] = f; }
    }
}

static void cmd_roomshot(dbg_out_t *o, const char *cmd, const char *a, const char *b, const char *c) {
    int v = ROOM_HOME;
    for (int i = 0; i < ROOM_VIEWS; i++) if (dbg_streq(b, room_view_label(i))) v = i;
    int got = room_view(v, 0);
    if (got != v) dbg_eprintf(o, "roomshot: view %s is not available (TAMAART.BIN?), showing %s\n", b, room_view_label(got));
    int pose = -1, pcam = dbg_streq(cmd, "pcamshot");
    if (!pcam) room_pan(dbg_atoi(c));
    if (pcam) {
        static const struct { const char *n; int id; } PN[] = { { "idle", P_IDLE }, { "blink", P_BLINK }, { "smile", P_SMILE }, { "smile_blink", P_SMILE_BLINK }, { "sad", P_SAD }, { "tired", P_TIRED }, { "yawn", P_YAWN }, { "sick", P_SICK },
            { "happy", P_HAPPY }, { "joy", P_JOY }, { "wow", P_WOW }, { "sleep", P_SLEEP }, { "stir", P_STIR }, { "hop_arms", P_HOP_ARMS }, { "wave_a", P_WAVE_A }, { "wave_b", P_WAVE_B }, { "wave_c", P_WAVE_C },
            { "pop", VP_POP }, { "sick_sleep", VP_SICK_SLEEP }, { "sick_stir", VP_SICK_STIR } };
        for (unsigned i = 0; i < sizeof PN / sizeof PN[0]; i++) if (dbg_streq(c, PN[i].n)) pose = PN[i].id;
        if (pose < 0) { dbg_eprintf(o, "pcamshot: unknown pose %s\n", c); pose = P_IDLE; }
    }
    room_pet_art_t none;
    memset(&none, 0, sizeof none);
    room_view_pet(v, G.pet.species, G.pet.coat, G.pet.stage, pose >= 0 ? pose : P_IDLE, &none);
    for (int i = 0; i < 90; i++) { room_update(33); dbg_heartbeat++; }
    for (int i = 0; i < 1500 && pcam && !room_view_pet(v, G.pet.species, G.pet.coat, G.pet.stage, pose, &none); i++) { room_update(33); dbg_heartbeat++; }
    room_draw();
    if (v == ROOM_INTRO && room_basket_img(0)) gfx_img(room_basket_img(0), 0, 0, 256);
    if (pcam) {
        room_pet_art_t pa;
        int ok = room_view_pet(v, G.pet.species, G.pet.coat, G.pet.stage, pose, &pa);
        if (ok) {
            u16 tint[3];
            int tinted = room_sprite_tint(tint);
            gfx_img_tint(pa.im, pa.dx, pa.dy, 256, tinted ? tint : NULL);
            wear_load(G.pet.species, G.pet.stage, G.equip);
            wear_set_sick(G.pet.sick);
            wear_draw(pa.wear_pose, pa.dx, pa.dy, 0, 0, 256, 256, 256, tinted ? tint : NULL);
        } else dbg_eprintf(o, "pcamshot: no sprite for view %s pose %s (not baked, or not resident)\n", b, c);
    }
    if (v == ROOM_INTRO && room_basket_img(1)) { gfx_img(room_basket_img(1), 0, 0, 256); gfx_img(room_basket_img(2), 0, 0, 256); }
    gfx_present(0);
    dbgp_shot(o, a);
}

int dbg_exec(dbg_out_t *o, const char *line) {
    char buf[256], *tok[16];
    int n = 0;
    while (line[n] && n < 255) { buf[n] = line[n]; n++; }
    buf[n] = 0;
    if (buf[0] == '#') return 0;
    int argc = dbg_tokens(buf, tok, 16);
    if (argc < 1) return 0;
    const char *cmd = tok[0];
    const char *a = argc > 1 ? tok[1] : "", *b = argc > 2 ? tok[2] : "", *c = argc > 3 ? tok[3] : "";
#define IS(s) dbg_streq(cmd, s)
    if (IS("wait")) step_push(S_WAIT, (u32)dbg_atoi(a), 0, 0, 0);
    else if (IS("press")) { step_push(S_FRAME, 1, 0, btn_of(a), 0); step_push(S_FRAME, 1, 0, 0, 0); }
    else if (IS("hold")) {
        if (dbg_streq(a, "on")) dbgp_hold_switch(o, 1);
        else if (dbg_streq(a, "off")) dbgp_hold_switch(o, 0);
        else { step_push(S_WAIT, (u32)dbg_atoi(b), btn_of(a), 0, 0); step_push(S_FRAME, 1, 0, 0, 0); }
    }
    else if (IS("wheel")) { int k = dbg_atoi(a); if (k) step_push(S_FRAME, (u32)iabs(k), 0, 0, k > 0 ? 4 : -4); }
    else if (IS("shot")) dbgp_shot(o, a);
    else if (IS("clock")) {
        int h = dbg_atoi(a), m = 0;
        for (const char *p = a; *p; p++) if (*p == ':') { m = dbg_atoi(p + 1); break; }
        u32 now = game_now(), tgt = now / DAY_S * DAY_S + (u32)(h * 3600 + m * 60);
        game_shift_clock((s32)(tgt - now));
        sys_set_time(tgt);
    }
    else if (IS("equip")) {
        int slot = -1, it = -1;
        for (int i = 0; i < SLOT_COUNT; i++) if (dbg_streq(SLOT_ID[i], a)) slot = i;
        for (int i = 0; i < IT_COUNT; i++) if (dbg_streq(ITEMS[i].id, b)) it = i;
        if (slot < 0 || (it < 0 && !dbg_streq(b, "none"))) dbg_eprintf(o, "equip: unknown slot or item: %s %s\n", a, b);
        else G.equip[slot] = (s8)it;
    }
    else if (IS("coins")) G.coins = dbg_atoi(a);
    else if (IS("own")) {
        if (dbg_streq(a, "all")) memset(G.owned, 1, sizeof G.owned);
        else if (dbg_streq(a, "none")) memset(G.owned, 0, sizeof G.owned);
        else { int it = -1; for (int i = 0; i < IT_COUNT; i++) if (dbg_streq(ITEMS[i].id, a)) it = i; if (it < 0) dbg_eprintf(o, "own: unknown item: %s\n", a); else G.owned[it] = 1; }
    }
    else if (IS("catalog")) ui_catalog_open(dbg_streq(a, "shop"), dbg_atoi(b), dbg_atoi(c));
    else if (IS("asleep")) G.pet.asleep = dbg_atoi(a);
    else if (IS("roomshot") || IS("pcamshot")) cmd_roomshot(o, cmd, a, b, c);
    else if (IS("advance")) { u32 now = game_now(); sys_set_time(now + (u32)dbg_atoi(a) * 60); step_push(S_FRAME, 1, 0, 0, 0); }
    else if (IS("need")) G.pet.need[dbg_atoi(a)] = dbg_atoi(b) * 1000;
    else if (IS("pet")) { G.pet.species = dbg_atoi(a); G.pet.stage = dbg_atoi(b); G.pet.coat = dbg_atoi(c); }
    else if (IS("wear")) {
        if (b[0]) { int slot = dbg_atoi(a), it = dbg_atoi(b); if (slot >= 0 && slot < SLOT_COUNT) G.equip[slot] = (s8)it; }
        else for (int i = 0; i < IT_COUNT; i++) if (dbg_streq(ITEMS[i].id, a)) G.equip[ITEMS[i].slot] = (s8)i;
    }
    else if (IS("coat")) G.pet.coat = dbg_atoi(a);
    else if (IS("bond")) G.pet.bond = NEED(dbg_atoi(a));
    else if (IS("hints")) ui_hints_show();
    else if (IS("perfect")) G.pet.perfect_days = dbg_atoi(a);
    else if (IS("name")) pet_set_name(dbg_streq(a, "-") ? "" : a);
    else if (IS("age")) G.pet.born = game_now() - (u32)dbg_atoi(a) * DAY_S - 600;
    else if (IS("lineage")) { for (int i = dbg_atoi(a); i > 0; i--) { G.pet.born = game_now() - (u32)(i * 3 + 2) * DAY_S; G.pet.stage = 2; G.pet.species = i % SP_COUNT; G.pet.coat = 0; G.pet.bond = NEED(20 * (i % 5 + 1)); G.pet.perfect_days = i * 2; G.pet.name[0] = 0; pet_set_name(i % 2 ? "Mochi" : "Biscuit"); pet_retire(); pet_new(-1); } }
    else if (IS("farewell")) { G.pet.stage = 2; G.pet.grew = 0; G.pet.retire_ready = 1; }
    else if (IS("walk")) pet_walk_to(dbg_q12(a), dbg_q12(b));
    else if (IS("place")) pet_place(dbg_q12(a), dbg_q12(b));
    else if (IS("booroll")) boo_force = a[0] ? dbg_atoi(a) : -1;
    else if (IS("wander")) wander_on = !dbg_streq(a, "off");
    else if (IS("sick")) G.pet.sick = 1;
    else if (IS("mess")) G.pet.messes = dbg_atoi(a);
    else if (IS("pending")) { int owed = a[0] ? dbg_atoi(a) : 100, lows = b[0] ? dbg_atoi(b) : 0; G.pending.active = 1; G.pending.ok = lows == 0; G.pending.lows = (u8)lows; G.pending.owed = owed; G.pending.pay_at = 0; }
    else if (IS("art")) { char t[128]; assets_art_status(t, sizeof t); dbg_printf(o, "art: %s\n", t); u32 hs; plat_heap(&hs); dbg_printf(o, "heap: %u KB of %u KB used by assets\n", (unsigned)(assets_heap_used() >> 10), (unsigned)(hs >> 10)); }
    else if (IS("state")) {
        dbg_printf(o, "t=%02d:%02d has_pet=%d resumed=%d away=%us gen=%d coins=%d lineage=%d", hour_of(game_now()), minute_of(game_now()), G.has_pet, G.resumed, G.away, G.gen, G.coins, G.nline);
        if (G.has_pet) dbg_printf(o, " | %s %s coat=%s stage=%d name='%s' needs=%d/%d/%d/%d/%d/%d bond=%d sick=%d asleep=%d messes=%d", SPECIES[G.pet.species].id, SPECIES[G.pet.species].coat[G.pet.coat], SPECIES[G.pet.species].coat[G.pet.coat], G.pet.stage, G.pet.name, G.pet.need[0] / 1000, G.pet.need[1] / 1000, G.pet.need[2] / 1000, G.pet.need[3] / 1000, G.pet.need[4] / 1000, G.pet.need[5] / 1000, G.pet.bond / 1000, G.pet.sick, G.pet.asleep, G.pet.messes);
        { unsigned idle; int tch, aw; os_idle_info(&idle, &tch, &aw); dbg_printf(o, " | seq=%d/%d pos=%d,%d screen=%s idle=%ums touch=%d awake=%d", seq, seq_step, pet_wx * 100 / 4096, pet_wz * 100 / 4096, os_screen_state(), idle, tch, aw); }
        dbg_printf(o, "\n");
    }
    else if (IS("theme")) theme_set(dbg_atoi(a));
    else if (IS("lang")) lang_set(dbg_atoi(a));
    else if (IS("autocatch")) auto_catch = dbg_atoi(a);
    else if (IS("autorhythm")) auto_rhythm = dbg_atoi(a);
    else if (IS("sound")) G.set.volume = dbg_streq(a, "on") ? VOLUME_DEFAULT : 0;
    else if (IS("volume")) {
        if (a[0]) G.set.volume = dbg_atoi(a) < 0 ? 0 : dbg_atoi(a) > VOLUME_MAX ? VOLUME_MAX : dbg_atoi(a); else dbg_printf(o, "volume %d\n", G.set.volume);
    }
    else if (IS("debug") || IS("fps")) {
        if (a[0]) G.set.fps = dbg_streq(a, "on"); else dbg_printf(o, "%s %s\n", cmd, G.set.fps ? "on" : "off");
    }
    else if (IS("clicker")) {
        if (a[0]) G.set.clicker = dbg_streq(a, "on"); else dbg_printf(o, "clicker %s\n", G.set.clicker ? "on" : "off");
    }
    else if (IS("dev")) {
        if (a[0]) G.set.dev = dbg_streq(a, "on"); else dbg_printf(o, "dev %s\n", G.set.dev ? "on" : "off");
    }
    else if (IS("sfx")) { int id = sfx_find(a); if (id < 0) dbg_eprintf(o, "unknown sfx: %s\n", a); else sfx(id); }
    else if (IS("note")) sfx_note(dbg_atoi(a), dbg_atoi(b));
    else if (IS("frame")) cmd_frame(o, argc, tok);
    else if (IS("ping")) dbg_printf(o, "pong\n");
    else if (IS("version")) dbg_printf(o, "%s\n", dbg_version());
    else if (IS("about")) { const char *t = sys_info(); o->put(o, t, strlen_(t), 0); o->put(o, "\n", 1, 0); }
    else if (IS("perf")) { dbg_perf_print(o); dbgp_cmd(o, argc, tok, line); }
    else if (IS("prof")) dbg_prof_print(o);
    else if (IS("gbench")) { extern u32 ui_bench(int); int k = (int)dbg_strtoul(a, NULL, 10); dbg_printf(o, "gbench %d: %u us\n", k, ui_bench(k)); }
    else if (IS("log")) { u32 next = dbg_log_dump(o, a[0] ? dbg_strtoul(a, NULL, 10) : 0); dbg_printf(o, "#next %u\n", next); }
    else if (!dbgp_cmd(o, argc, tok, line)) { dbg_eprintf(o, "unknown command: %s\n", cmd); return -1; }
#undef IS
    return 0;
}
