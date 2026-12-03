#include "audio.h"
#include "plat.h"
#include "game.h"
#define SFX_GEN_TABLES
#include "sfx_gen.h"

#define WT_N 1024
#define NT 24
#define NN 8
#define MIXBLK 512
#define NOISE_SEED 0x9e3779b9u
#define FADE_STEP 75

static const u16 VOLUME_GAIN[VOLUME_MAX + 1] = { 0, 5097, 10923, 20388, 32768, 49515 };

typedef struct {
    u32 phase, inc, glide;
    u32 g, gpk, m_att, m_dec;
    u32 delay, n_att, n_left;
    const s16 *hi, *lo;
    s32 x;
} tvoice_t;

typedef struct {
    u32 g, m_dec, delay, n_left, rng;
    s32 b0, a1, a2, x1, x2, y1, y2;
} nvoice_t;

typedef struct { u16 np; u8 wave, used; s16 d[WT_N + 1]; } wt_t;

static tvoice_t tv[NT];
static nvoice_t nv[NN];
static wt_t wts[SFX_NWT + 4];
static s32 gain = 32768, gtarget = 32768;
static int screen_ok = 1;
static u32 arng = 0x2545F491u;

static u32 arnd(void) { arng ^= arng << 13; arng ^= arng >> 17; arng ^= arng << 5; return arng; }
static inline u32 mul30(u32 g, u32 m) { return (u32)(((u64)g * m + (1u << 29)) >> 30); }

static void wt_build(wt_t *t, int wave, int np) {
    static s64 acc[WT_N];
    memset(acc, 0, sizeof acc);
    u32 K = SFX_WT_K[wave];
    for (int n = 1; n <= np; n++) {
        if (wave != 3 && !(n & 1)) continue;
        s32 c = (s32)(wave == 1 ? K / ((u32)n * (u32)n) : K / (u32)n);
        if (wave == 1 && (((n - 1) >> 1) & 1)) c = -c;
        if (wave == 3 && !(n & 1)) c = -c;
        u32 idx = 0;
        for (int j = 0; j < WT_N; j++) { acc[j] += (s64)c * SFX_SINE[idx]; idx = (idx + (u32)n) & (WT_N - 1); }
    }
    for (int j = 0; j < WT_N; j++) t->d[j] = (s16)iclamp((int)((acc[j] + (1 << 23)) >> 24), -32768, 32767);
    t->d[WT_N] = t->d[0];
    t->np = (u16)np; t->wave = (u8)wave; t->used = 1;
}

static const s16 *wt_get(int wave, int np) {
    if (!wave || !np) return SFX_SINE;
    if (np > WT_N / 2 - 1) np = WT_N / 2 - 1;
    int freeslot = -1;
    for (int i = 0; i < (int)(sizeof wts / sizeof wts[0]); i++) {
        if (wts[i].used) { if (wts[i].wave == wave && wts[i].np == np) return wts[i].d; }
        else if (freeslot < 0) freeslot = i;
    }
    if (freeslot < 0) return SFX_SINE;
    wt_build(&wts[freeslot], wave, np);
    return wts[freeslot].d;
}

static tvoice_t *tone_slot(void) {
    tvoice_t *best = &tv[0];
    for (int i = 0; i < NT; i++) {
        if (!tv[i].n_left) return &tv[i];
        if (tv[i].n_left < best->n_left) best = &tv[i];
    }
    return best;
}
static nvoice_t *noise_slot(void) {
    nvoice_t *best = &nv[0];
    for (int i = 0; i < NN; i++) {
        if (!nv[i].n_left) return &nv[i];
        if (nv[i].n_left < best->n_left) best = &nv[i];
    }
    return best;
}

static void tone_start(const sfx_tone_t *t) {
    tvoice_t *v = tone_slot();
    v->phase = 0; v->inc = t->inc0; v->glide = t->glide;
    v->g = t->g0; v->gpk = t->gpk; v->m_att = t->m_att; v->m_dec = t->m_dec;
    v->delay = t->start; v->n_att = t->n_att; v->n_left = t->n_tot;
    v->hi = wt_get(t->wave, t->np_hi);
    v->lo = (t->wave && t->np_lo != t->np_hi && t->x) ? wt_get(t->wave, t->np_lo) : NULL;
    v->x = t->x;
}
static void noise_start(const sfx_noise_t *n) {
    nvoice_t *v = noise_slot();
    v->g = n->g0; v->m_dec = n->m_dec; v->delay = n->start; v->n_left = n->n_tot;
    v->rng = NOISE_SEED; v->b0 = n->b0; v->a1 = n->a1; v->a2 = n->a2;
    v->x1 = v->x2 = v->y1 = v->y2 = 0;
}

static int gate(void) { return G.set.volume > 0 && screen_ok && plat_audio_ready(); }

static void revive(void) {
    gain = gtarget = 32768;
}

void sfx(int id) {
    if (!gate() || (unsigned)id >= SFX__COUNT) return;
    const sfx_def_t *d = &sfx_defs[id];
    int var = d->nvar > 1 ? (int)(arnd() % d->nvar) : 0;
    revive();
    const sfx_tone_t *t = sfx_tones + d->t0 + var * d->nt;
    for (int i = 0; i < d->nt; i++) tone_start(&t[i]);
    const sfx_noise_t *n = sfx_noises + d->n0 + var * d->nn;
    for (int i = 0; i < d->nn; i++) noise_start(&n[i]);
}

static s32 blend_x(u32 f16, u32 lb16) {
    u32 r = (u32)(((u64)f16 << 16) / lb16);
    s32 q = (s32)(((s64)(r - 65536) << 16) / (s32)(r + 65536));
    s32 q3 = (s32)(((s64)q * q >> 16) * q >> 16);
    s32 ln = 2 * q + 2 * q3 / 3;
    return (s32)(((s64)ln * 141821) >> 16);
}

static u32 exp_neg_q30(u32 x) {
    s64 x2 = ((s64)x * x) >> 30, x3 = (x2 * x) >> 30;
    return (u32)((1LL << 30) - (s64)x + x2 / 2 - x3 / 6);
}

void sfx_note(int freq_hz, int dur_ms) {
    if (!gate() || freq_hz < 50 || freq_hz > 8000) return;
    if (dur_ms <= 0) dur_ms = SFX_NOTE_DEFAULT_MS;
    revive();
    for (int k = 0; k < 2; k++) {
        const sfx_note_t *o = &sfx_note_ops[k];
        u32 f = (u32)freq_hz * o->fmul;
        u32 n_tot = (u32)((u64)dur_ms * o->dur_pm / 1000 * SFX_SR / 1000);
        if (n_tot < 400) n_tot = 400;
        u32 n_att = 353;
        sfx_tone_t t;
        t.start = 0;
        t.inc0 = (u32)(((u64)f << 32) / SFX_SR);
        t.glide = 1u << 30;
        t.n_att = n_att; t.n_tot = n_tot;
        t.g0 = o->g0; t.gpk = o->gpk; t.m_att = o->m_att;
        t.m_dec = exp_neg_q30((u32)(((u64)o->ln_q16 << 14) / (n_tot - n_att)));
        t.wave = o->wave; t.pad = 0;
        t.np_hi = t.np_lo = 0; t.x = 0;
        if (t.wave) {
            u32 f16 = f * 16, i1 = 0;
            while (i1 < SFX_NLEVEL && f16 >= SFX_LVL_UB16[i1]) i1++;
            s32 x = 0;
            if (i1 >= SFX_NLEVEL - 1) i1 = SFX_NLEVEL - 1;
            else if (i1 > 0) x = blend_x(f16, SFX_LVL_UB16[i1 - 1]);
            t.np_hi = SFX_LVL_NP[i1];
            t.np_lo = SFX_LVL_NP[i1 < SFX_NLEVEL - 1 ? i1 + 1 : i1];
            t.x = (u16)iclamp(x, 0, 32767);
        }
        tone_start(&t);
    }
}

static void mix_tone(tvoice_t *v, s32 *acc, int n) {
    int i = 0;
    if (v->delay) { u32 d = v->delay < (u32)n ? v->delay : (u32)n; v->delay -= d; i = (int)d; }
    int end = n;
    if ((u32)(end - i) > v->n_left) end = i + (int)v->n_left;
    u32 ph = v->phase, inc = v->inc, g = v->g, na = v->n_att;
    const u32 glide = v->glide, m_att = v->m_att, m_dec = v->m_dec, gpk = v->gpk;
    const s16 *hi = v->hi, *lo = v->lo;
    const s32 x = v->x;
    v->n_left -= (u32)(end - i);
    for (; i < end; i++) {
        u32 idx = ph >> 22, fr = (ph >> 7) & 0x7FFF;
        s32 a = hi[idx], s = a + (((hi[idx + 1] - a) * (s32)fr) >> 15);
        if (lo) { a = lo[idx]; s32 s2 = a + (((lo[idx + 1] - a) * (s32)fr) >> 15); s += ((s2 - s) * x) >> 15; }
        acc[i] += (s32)(((s64)s * g) >> 32);
        ph += inc;
        if (glide != (1u << 30)) inc = (u32)(((u64)inc * glide) >> 30);
        if (na) { g = mul30(g, m_att); if (!--na) g = gpk; }
        else g = mul30(g, m_dec);
    }
    v->phase = ph; v->inc = inc; v->g = g; v->n_att = na;
}

static void mix_noise(nvoice_t *v, s32 *acc, int n) {
    int i = 0;
    if (v->delay) { u32 d = v->delay < (u32)n ? v->delay : (u32)n; v->delay -= d; i = (int)d; }
    int end = n;
    if ((u32)(end - i) > v->n_left) end = i + (int)v->n_left;
    u32 g = v->g, r = v->rng;
    const u32 m = v->m_dec;
    const s32 b0 = v->b0, a1 = v->a1, a2 = v->a2;
    s32 x1 = v->x1, x2 = v->x2, y1 = v->y1, y2 = v->y2;
    v->n_left -= (u32)(end - i);
    for (; i < end; i++) {
        r ^= r << 13; r ^= r >> 17; r ^= r << 5;
        s32 x0 = ((s32)(r >> 16) - 32768) << 8;
        s32 y0 = (s32)(((s64)b0 * (x0 - x2) - (s64)a1 * y1 - (s64)a2 * y2) >> 28);
        x2 = x1; x1 = x0; y2 = y1; y1 = y0;
        acc[i] += (s32)(((s64)y0 * g) >> 40);
        g = mul30(g, m);
    }
    v->g = g; v->rng = r; v->x1 = x1; v->x2 = x2; v->y1 = y1; v->y2 = y2;
}

int audio_busy(void) {
    if (gain != gtarget) return 1;
    for (int i = 0; i < NT; i++) if (tv[i].n_left) return 1;
    for (int i = 0; i < NN; i++) if (nv[i].n_left) return 1;
    return 0;
}

int audio_mix(s16 *out, int frames) {
    int occupied = 0;
    for (int i = 0; i < NT; i++) if (tv[i].n_left) { occupied = 1; break; }
    if (!occupied) for (int i = 0; i < NN; i++) if (nv[i].n_left) { occupied = 1; break; }
    if (!occupied) {
        memset(out, 0, (unsigned)frames * 4);
        if (gain != gtarget) gain = gtarget;
        return 0;
    }
    const s32 vol = VOLUME_GAIN[iclamp(G.set.volume, 0, VOLUME_MAX)];
    while (frames > 0) {
        s32 acc[MIXBLK];
        int n = imin(frames, MIXBLK);
        memset(acc, 0, (unsigned)n * sizeof acc[0]);
        for (int i = 0; i < NT; i++) if (tv[i].n_left) mix_tone(&tv[i], acc, n);
        for (int i = 0; i < NN; i++) if (nv[i].n_left) mix_noise(&nv[i], acc, n);
        for (int i = 0; i < n; i++) {
            s32 s = acc[i];
            if (gain != gtarget) {
                gain += gtarget > gain ? FADE_STEP : -FADE_STEP;
                if ((gtarget == 0 && gain <= 0) || (gtarget == 32768 && gain >= 32768)) gain = gtarget;
            }
            if (gain != 32768) s = (s32)(((s64)s * gain) >> 15);
            if (vol != 32768) s = (s32)(((s64)s * vol) >> 15);
            s = iclamp(s, -32768, 32767);
            out[2 * i] = out[2 * i + 1] = (s16)s;
        }
        out += 2 * n; frames -= n;
        if (gain == 0 && gtarget == 0) {
            for (int i = 0; i < NT; i++) tv[i].n_left = 0;
            for (int i = 0; i < NN; i++) nv[i].n_left = 0;
        }
    }
    return 1;
}

void audio_stop(void) {
    if (audio_busy()) gtarget = 0;
}

int audio_wanted(void) { return G.set.volume > 0 && screen_ok; }

void audio_clear(void) {
    for (int i = 0; i < NT; i++) tv[i].n_left = 0;
    for (int i = 0; i < NN; i++) nv[i].n_left = 0;
    gain = gtarget = 32768;
}

void audio_frame(int screen_on) {
    screen_ok = screen_on;
    if (G.set.volume <= 0 || !screen_on) audio_stop();
}

void audio_init(void) {
    memset(tv, 0, sizeof tv);
    memset(nv, 0, sizeof nv);
    gain = gtarget = 32768;
    screen_ok = 1;
}

#if TAMA_DBG
int sfx_find(const char *name) {
    for (int i = 0; i < SFX__COUNT; i++) {
        const char *a = sfx_names[i], *b = name;
        while (*a && *a == *b) { a++; b++; }
        if (!*a && !*b) return i;
    }
    return -1;
}
#endif
