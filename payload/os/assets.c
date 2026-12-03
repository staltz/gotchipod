#include "assets.h"
#include "lzma.h"
#include "plat.h"

typedef struct { u32 stream, csize, usize, first, count, props, flags, crc; } group_t;

#define ART_CHUNK 8192u
#define ART_READ_COST 3u

static const u8 *pack;
static const group_t *groups;
static const u32 *aoff;
static u8 *common_buf, *heap_base;
static u32 heap_size;
static u8 *slot_buf[ASLOT_COUNT];
static u32 slot_cap[ASLOT_COUNT], used;
static int slot_grp[ASLOT_COUNT];
static lzma_t dec;
static int dec_slot = -1, dec_group;

static u8 ext_ok[GROUP_COUNT];
static u8 *stage;
static u32 stage_cap, rd_pos, rd_crc;
static int dec_reading;
static int art_state;
static const char *art_why = "";
static u32 art_groups, art_size_bytes, art_fails;
static u32 art_bytes, art_ms, art_worst;

static u32 crc_tab[256];
static void crc_init(void) {
    for (u32 i = 0; i < 256; i++) {
        u32 c = i;
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
        crc_tab[i] = c;
    }
}
static u32 crc_update(u32 c, const u8 *p, u32 n) {
    while (n--) c = crc_tab[(c ^ *p++) & 255u] ^ (c >> 8);
    return c;
}
static u32 rd32(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }

static int begin(int g, u8 *dst) {
    const group_t *e = &groups[g];
    return lzma_begin(&dec, pack + e->stream, e->csize, dst, e->usize, e->props & 15, (e->props >> 4) & 15, (e->props >> 8) & 15);
}

static void art_init(void) {
    if (!GROUP_EXTERNAL_COUNT) return;
    u32 size = 0;
    int r = plat_art_open(&size, &art_why);
    if (r) { art_state = -1; return; }
    art_size_bytes = size;
    u8 hd[32];
    u32 n = 0, maxc = 0;
    for (int g = 0; g < GROUP_COUNT; g++) if (group_info[g].external) { n++; if (groups[g].csize > maxc) maxc = groups[g].csize; }
    if (size < 32 || plat_art_read(0, hd, 32)) { art_state = -1; art_why = "read error"; return; }
    if (hd[0] != 'T' || hd[1] != 'A' || hd[2] != 'M' || hd[3] != 'A' || hd[4] != 'R' || hd[5] != 'T' || hd[6] != '1' || hd[7] != 0 || rd32(hd + 8) != 1) {
        art_state = -1; art_why = "not an art file"; return;
    }
    if (rd32(hd + 12) != ASSET_BUILD_ID) { art_state = -1; art_why = "for another build"; return; }
    if (rd32(hd + 16) != n || rd32(hd + 20) != size) { art_state = -1; art_why = "wrong size"; return; }
    crc_init();
    u32 crc = crc_update(0xFFFFFFFFu, hd, 24);
    u32 buf[64];
    u32 k = 0;
    for (int g = 0; g < GROUP_COUNT; g++) {
        if (!group_info[g].external) continue;
        if (k % 16 == 0) {
            u32 m = n - k < 16 ? n - k : 16;
            if (plat_art_read(32 + k * 16, buf, m * 16)) { art_state = -1; art_why = "read error"; return; }
            crc = crc_update(crc, (const u8 *)buf, m * 16);
        }
        const u32 *e = buf + (k % 16) * 4;
        if (e[0] != (u32)g || e[1] != groups[g].stream || e[2] != groups[g].csize || e[3] != groups[g].crc
            || (u64)e[1] + e[2] > size) { art_state = -1; art_why = "table differs from the image"; return; }
        k++;
    }
    if (~crc != rd32(hd + 24)) { art_state = -1; art_why = "damaged header"; return; }

    used = (used + 31) & ~31u;
    stage_cap = (maxc + 31) & ~31u;
    if (!stage_cap || used + stage_cap > heap_size) { art_state = -1; art_why = "no memory"; return; }
    stage = heap_base + used; used += stage_cap;
    int big = -1;
    for (int g = 0; g < GROUP_COUNT; g++) if (group_info[g].external && groups[g].csize == maxc) { big = g; break; }
    if (big >= 0) {
        const group_t *e = &groups[big];
        u32 c = 0xFFFFFFFFu;
        for (u32 pos = 0; pos < e->csize; pos += ART_CHUNK) {
            u32 m = e->csize - pos < ART_CHUNK ? e->csize - pos : ART_CHUNK;
            u32 t0 = plat_ms();
            if (plat_art_read(e->stream + pos, stage + pos, m)) { art_state = -1; art_why = "read error"; return; }
            u32 dt = plat_ms() - t0;
            art_ms += dt; art_bytes += m;
            if (dt > art_worst) art_worst = dt;
            c = crc_update(c, stage + pos, m);
        }
        if (~c != e->crc) { art_state = -1; art_why = "damaged data"; return; }
    }
    for (int g = 0; g < GROUP_COUNT; g++) if (group_info[g].external) ext_ok[g] = 1;
    art_groups = n;
    art_state = 1;
}

int assets_init(u8 *h, u32 size) {
    u32 plen;
    pack = plat_assets(&plen);
    if (!pack || plen < 16 || pack[0] != 'T' || pack[1] != 'A' || pack[2] != 'M' || pack[3] != '3') return 0;
    const u32 *hd = (const u32 *)pack;
    if (hd[1] != GROUP_COUNT || hd[2] != ASSET_COUNT || hd[3] != ASSET_BUILD_ID) return 0;
    groups = (const group_t *)(pack + 16);
    aoff = (const u32 *)(groups + GROUP_COUNT);
    used = 0; heap_base = h; heap_size = size;
    u32 n = (groups[0].usize + 3) & ~3u;
    if (n > size) return 0;
    common_buf = h; used = n;
    if (!begin(0, common_buf) || lzma_step(&dec, n) != 1) return 0;
    for (int s = 0; s < ASLOT_COUNT; s++) {
        slot_cap[s] = (group_kind_max_raw[slot_kind[s]] + 3) & ~3u;
        if (used + slot_cap[s] > size) return 0;
        slot_buf[s] = h + used; used += slot_cap[s];
        slot_grp[s] = -1;
    }
    art_init();
    return 1;
}

int assets_group_available(int g) {
    if (g < 0 || g >= GROUP_COUNT) return 0;
    return !group_info[g].external || ext_ok[g];
}

int assets_art_ok(void) { return !GROUP_EXTERNAL_COUNT || art_state > 0; }

int assets_art_status(char *buf, int n) {
    char t[160], *p = t;
    if (!GROUP_EXTERNAL_COUNT) p = fmt_s(p, "Art: all in the image.");
    else if (art_state > 0) {
        p = fmt_s(p, "Art file ok (");
        p = fmt_u(p, art_groups); p = fmt_s(p, " groups, ");
        p = fmt_u(p, (art_size_bytes + 512) >> 10); p = fmt_s(p, " KB)");
        if (art_fails) { p = fmt_s(p, ", "); p = fmt_u(p, art_fails); p = fmt_s(p, " failed reads"); }
        if (art_bytes) {
            p = fmt_s(p, "; read "); p = fmt_u(p, (art_bytes + 512) >> 10); p = fmt_s(p, " KB in ");
            p = fmt_u(p, art_ms); p = fmt_s(p, " ms, slowest slice "); p = fmt_u(p, art_worst); p = fmt_s(p, " ms");
        }
        p = fmt_s(p, ".");
    } else {
        p = fmt_s(p, "Art file: "); p = fmt_s(p, art_why); p = fmt_s(p, "; extras off.");
    }
    int len = (int)(p - t);
    if (len >= n) len = n - 1;
    if (len < 0) return 0;
    memcpy(buf, t, (unsigned)len);
    buf[len] = 0;
    return len;
}

int assets_group_begin(int g, int s) {
    if (g <= 0 || g >= GROUP_COUNT || s < 0 || s >= ASLOT_COUNT) return 0;
    if (slot_grp[s] == g) return 1;
    if (dec_slot >= 0 && assets_group_step(0xFFFFFFFFu) < 0) return 0;
    if (group_info[g].kind != slot_kind[s] || groups[g].usize > slot_cap[s]) return 0;
    if (!assets_group_available(g)) return 0;
    slot_grp[s] = -1;
    gfx_img_changed();
    if (group_info[g].external) {
        dec_reading = 1; rd_pos = 0; rd_crc = 0xFFFFFFFFu;
    } else {
        dec_reading = 0;
        if (!begin(g, slot_buf[s])) return 0;
    }
    dec_slot = s; dec_group = g;
    return 2;
}

static int ext_fail(void) {
    ext_ok[dec_group] = 0;
    art_fails++;
    slot_grp[dec_slot] = -1;
    dec_slot = -1;
    dec_reading = 0;
    return -1;
}

static u32 step_cap_us = 3000;
void assets_step_cap(u32 us) { step_cap_us = us; }
#ifdef TAMA_HOST
#define CAPPED(max) 0
#else
#define CAPPED(max) ((max) != 0xFFFFFFFFu && step_cap_us)
#endif

int assets_group_step(u32 max) {
    if (dec_slot < 0) return 1;
    u32 st0 = plat_us();
    if (dec_reading) {
        const group_t *e = &groups[dec_group];
        u32 budget = max;
        do {
            u32 n = e->csize - rd_pos;
            if (n > ART_CHUNK) n = ART_CHUNK;
            u32 t0 = plat_ms();
            if (plat_art_read(e->stream + rd_pos, stage + rd_pos, n)) return ext_fail();
            u32 dt = plat_ms() - t0;
            art_ms += dt; art_bytes += n;
            if (dt > art_worst) art_worst = dt;
            rd_crc = crc_update(rd_crc, stage + rd_pos, n);
            rd_pos += n;
            u32 cost = n * ART_READ_COST;
            budget = budget > cost ? budget - cost : 0;
        } while (rd_pos < e->csize && budget > 0 && !(CAPPED(max) && plat_us() - st0 >= step_cap_us));
        if (rd_pos < e->csize) return 0;
        if (~rd_crc != e->crc) return ext_fail();
        dec_reading = 0;
        if (!lzma_begin(&dec, stage, e->csize, slot_buf[dec_slot], e->usize, e->props & 15, (e->props >> 4) & 15, (e->props >> 8) & 15)) return ext_fail();
        if (budget == 0) return 0;
        if (max != 0xFFFFFFFFu) max = budget;
    }
    int r;
    if (CAPPED(max)) {
        for (;;) {
            u32 piece = max < 2048 ? max : 2048;
            r = lzma_step(&dec, piece);
            max -= piece;
            if (r != 0 || !max || plat_us() - st0 >= step_cap_us) break;
        }
    } else r = lzma_step(&dec, max);
    if (r != 0) {
        if (r > 0) { slot_grp[dec_slot] = dec_group; gfx_img_changed(); }
        else if (group_info[dec_group].external) { ext_ok[dec_group] = 0; art_fails++; }
        dec_slot = -1;
    }
    return r;
}

int assets_group_load(int g, int s) {
    int r = assets_group_begin(g, s);
    return r == 2 ? assets_group_step(0xFFFFFFFFu) == 1 : r;
}

int assets_slot_group(int s) { return slot_grp[s]; }
#ifndef TAMA_HOST
static int dec_reserved;
static u32 dec_reserved_ms;
#endif
int assets_group_wait(void) {
#ifdef TAMA_HOST
    return 0;
#else
    if (dec_slot < 0) { dec_reserved = 0; return 0; }
    dec_reserved = 1; dec_reserved_ms = plat_ms();
    return 1;
#endif
}
int assets_group_yield(void) {
#ifdef TAMA_HOST
    return 0;
#else
    if (dec_reserved && plat_ms() - dec_reserved_ms > 200) dec_reserved = 0;
    return dec_slot >= 0 || dec_reserved;
#endif
}

const img_t *assets_group_img(int s, int index) {
    int g = slot_grp[s];
    if (g < 0 || index < 0 || index >= group_info[g].count) return NULL;
    return (const img_t *)(slot_buf[s] + aoff[groups[g].first + index]);
}

static int coat_ok(int g) { return assets_group_available(g); }
int assets_load_pet(int sp, int coat, int st) {
    if (coat < 0 || coat >= pet_coat_count[sp] || !coat_ok(pet_group[sp][coat][st])) coat = 0;
    if (assets_group_load(pet_group[sp][coat][st], ASLOT_PET)) return 1;
    return coat && assets_group_load(pet_group[sp][0][st], ASLOT_PET);
}

int assets_load_pwalk(int sp, int coat, int st) {
    if (coat < 0 || coat >= pet_coat_count[sp] || !coat_ok(pet_group[sp][coat][st]) || !coat_ok(pwalk_group[sp][coat][st])) coat = 0;
    if (assets_group_load(pwalk_group[sp][coat][st], ASLOT_PWALK)) return 1;
    return coat && assets_group_load(pwalk_group[sp][0][st], ASLOT_PWALK);
}
int assets_load_food(void) { return assets_group_load(G_FOOD_ALL, ASLOT_FOOD); }
int assets_load_portraits(void) { return assets_group_load(G_PORTRAIT_ALL, ASLOT_PORTRAIT); }

const img_t *IMG(int id) { return (const img_t *)(common_buf + aoff[id]); }
const font_t *FONT(int id) { return (const font_t *)(common_buf + aoff[id]); }
u32 assets_heap_used(void) { return used; }
u8 *assets_alloc(u32 n) {
    n = (n + 3) & ~3u;
    if (used + n > heap_size) return NULL;
    u8 *p = heap_base + used;
    used += n;
    return p;
}
