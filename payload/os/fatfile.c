#include "fatfile.h"

#define SECTOR_BYTES SD_SECTOR

static u8 cache[SECTOR_BYTES] __attribute__((aligned(32)));
static u32 cache_sector = 0xFFFFFFFFu;

static int same(const u8 *a, const u8 *b, u32 n) { while (n--) if (*a++ != *b++) return 0; return 1; }
static u32 le16(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8; }
static u32 le32(const u8 *p) { return le16(p) | le16(p + 2) << 16; }

static int load(u32 sector) {
    if (sector == cache_sector) return 0;
    cache_sector = 0xFFFFFFFFu;
    if (sector >= sd_sectors()) return FF_E_IO;
    if (sd_read(sector, 1, cache) != 0) return FF_E_IO;
    cache_sector = sector;
    return 0;
}

typedef struct {
    u64 base;
    u32 bps, spc, reserved, nfats, fatsz, rootclus, data_start, clusters;
    u32 clbytes;
} vol_t;

static int vread(u64 off, void *dst, u32 len) {
    u8 *d = dst;
    while (len) {
        u32 sec = (u32)(off >> 11), in = (u32)(off & (SECTOR_BYTES - 1));
        u32 n = SECTOR_BYTES - in;
        if (n > len) n = len;
        int r = load(sec);
        if (r) return r;
        memcpy(d, cache + in, n);
        d += n; off += n; len -= n;
    }
    return 0;
}

static u64 cluster_off(const vol_t *v, u32 c) {
    return v->base + (u64)(v->data_start + (c - 2) * v->spc) * v->bps;
}

static u32 fat_next(const vol_t *v, u32 c) {
    u8 e[4];
    if (c < 2 || c >= v->clusters + 2) return 0;
    if (vread(v->base + (u64)v->reserved * v->bps + (u64)c * 4, e, 4)) return 0;
    u32 n = le32(e) & 0x0FFFFFFFu;
    if (n == 0x0FFFFFF7u || n == 0 || (n >= 0x0FFFFFF0u && n < 0x0FFFFFF8u)) return 0;
    if (n < 0x0FFFFFF8u && (n < 2 || n >= v->clusters + 2)) return 0;
    return n;
}

static int parse_bpb(const u8 *s, vol_t *v) {
    if (s[510] != 0x55 || s[511] != 0xAA) return FF_E_BPB;
    if (s[0] != 0xEB && s[0] != 0xE9) return FF_E_BPB;
    u32 bps = le16(s + 11), spc = s[13], res = le16(s + 14), nfats = s[16];
    if (bps != 512 && bps != 1024 && bps != 2048 && bps != 4096) return FF_E_BPB;
    if (spc == 0 || (spc & (spc - 1)) || spc > 128) return FF_E_BPB;
    if (res == 0 || nfats == 0 || nfats > 2) return FF_E_BPB;
    if (le16(s + 17) != 0 || le16(s + 19) != 0 || le16(s + 22) != 0) return FF_E_BPB;
    u32 fatsz = le32(s + 36), tot = le32(s + 32), root = le32(s + 44);
    if (fatsz == 0 || fatsz > 0x01000000u || tot == 0 || root < 2) return FF_E_BPB;
    u32 data = res + nfats * fatsz;
    if (data >= tot) return FF_E_BPB;
    v->bps = bps; v->spc = spc; v->reserved = res; v->nfats = nfats; v->fatsz = fatsz;
    v->rootclus = root; v->data_start = data;
    v->clusters = (tot - data) / spc;
    v->clbytes = spc * bps;
    if (v->clusters < 65525u) return FF_E_BPB;
    return FF_OK;
}

static int try_volume(u32 sector, vol_t *v) {
    if (load(sector)) return FF_E_IO;
    int r = parse_bpb(cache, v);
    if (r) return r;
    v->base = (u64)sector * SECTOR_BYTES;
    return FF_OK;
}

static int locate(const char *name11, vol_t *vp, u32 *first_p, u32 *size_p, ff_file_t *f) {
    vol_t v;
    int found = 0, part = -1, r;
    u32 vol_sector = 0;
    cache_sector = 0xFFFFFFFFu;

    r = try_volume(0, &v);
    if (r == FF_E_IO) return r;
    if (r == FF_OK) { found = 1; }
    if (!found) {
        u8 mbr[64];
        if (load(0)) return FF_E_IO;
        if (cache[510] != 0x55 || cache[511] != 0xAA) return FF_E_MBR;
        for (int i = 0; i < 4 && !found; i++) {
            memcpy(mbr, cache + 0x1BE + 16 * i, 16);
            u32 type = mbr[4], start = le32(mbr + 8), size = le32(mbr + 12);
            if (type == 0x00 || type == 0x05 || type == 0x0F || type == 0x3F || type == 0xEE) continue;
            if (size == 0 || start == 0) continue;
            for (u32 j = 1; j <= 2 && !found; j++) {
                u64 s = (u64)start * j;
                if (s >= sd_sectors()) continue;
                r = try_volume((u32)s, &v);
                if (r == FF_E_IO) return r;
                if (r == FF_OK) { found = 1; part = i; vol_sector = (u32)s; }
                if (load(0)) return FF_E_IO;
            }
        }
        if (!found) return FF_E_NOPART;
    }
    if (f) {
        f->vol_sector = vol_sector;
        f->part = part;
        f->bps = v.bps; f->spc = v.spc;
    }

    u32 clu = v.rootclus, hops = 0;
    u32 first = 0, size = 0;
    int done = 0;
    found = 0;
    while (!done) {
        u64 off = cluster_off(&v, clu);
        for (u32 e = 0; e < v.clbytes; e += 32) {
            u8 ent[32];
            if (vread(off + e, ent, 32)) return FF_E_IO;
            if (ent[0] == 0x00) { done = 1; break; }
            if (ent[0] == 0xE5) continue;
            if ((ent[11] & 0x0F) == 0x0F) continue;
            if (ent[11] & 0x18) continue;
            if (!same(ent, (const u8 *)name11, 11)) continue;
            first = le16(ent + 26) | le16(ent + 20) << 16;
            size = le32(ent + 28);
            found = 2;
            done = 1;
            break;
        }
        if (done) break;
        clu = fat_next(&v, clu);
        if (clu == 0) return FF_E_IO;
        if (clu >= 0x0FFFFFF8u) break;
        if (++hops > 4096) return FF_E_CHAIN;
    }
    if (found != 2) return FF_E_NOFILE;
    *vp = v; *first_p = first; *size_p = size;
    return FF_OK;
}

int ff_find(const char *name11, u32 expect_size, ff_file_t *f) {
    vol_t v;
    u32 first, size;
    if (!name11 || !f || expect_size == 0 || expect_size % SECTOR_BYTES ||
        expect_size / SECTOR_BYTES > FF_MAX_CHUNKS) return FF_E_ARG;
    memset(f, 0, sizeof *f);
    int r = locate(name11, &v, &first, &size, f);
    if (r) return r;
    if (size != expect_size) return FF_E_SIZE;
    if (first < 2) return FF_E_CHAIN;

    if (v.clbytes % SECTOR_BYTES) return FF_E_ALIGN;

    u32 need = (size + v.clbytes - 1) / v.clbytes, c = first;
    u32 chain[FF_MAX_CHUNKS];
    if (need > FF_MAX_CHUNKS) return FF_E_CHAIN;
    for (u32 i = 0; i < need; i++) {
        chain[i] = c;
        u32 n = fat_next(&v, c);
        if (i + 1 < need) {
            if (n == 0 || n >= 0x0FFFFFF8u) return FF_E_CHAIN;
            c = n;
        } else if (n == 0) return FF_E_CHAIN;
    }
    f->size = size;
    f->first_cluster = first;
    f->nchunks = size / SECTOR_BYTES;
    for (u32 k = 0; k < f->nchunks; k++) {
        u32 byte_in_file = k * SECTOR_BYTES;
        u64 off = cluster_off(&v, chain[byte_in_file / v.clbytes]) + byte_in_file % v.clbytes;
        u64 sec = off / SECTOR_BYTES;
        if (sec + 1 >= sd_sectors()) return FF_E_CHAIN;
        f->off[k] = off;
        f->sector[k] = (u32)sec;
    }
    return FF_OK;
}

int ff_find_runs(const char *name11, ff_run_t *runs, u32 max_runs, u32 *nruns, u32 *size_out) {
    vol_t v;
    u32 first, size;
    if (!name11 || !runs || !max_runs || !nruns || !size_out) return FF_E_ARG;
    *nruns = 0; *size_out = 0;
    int r = locate(name11, &v, &first, &size, 0);
    if (r) return r;
    if (size == 0) return FF_E_SIZE;
    if (first < 2 || first >= v.clusters + 2) return FF_E_CHAIN;
    u32 need = (size + v.clbytes - 1) / v.clbytes, c = first, n_runs = 0;
    u64 dev_end = (u64)sd_sectors() * SECTOR_BYTES;
    for (u32 i = 0; i < need; i++) {
        u64 off = cluster_off(&v, c);
        u32 len = v.clbytes;
        if (off + len > dev_end) return FF_E_CHAIN;
        if (n_runs && runs[n_runs - 1].off + runs[n_runs - 1].len == off) runs[n_runs - 1].len += len;
        else {
            if (n_runs >= max_runs) return FF_E_FRAG;
            runs[n_runs].off = off; runs[n_runs].len = len; n_runs++;
        }
        u32 n = fat_next(&v, c);
        if (i + 1 < need) {
            if (n == 0 || n >= 0x0FFFFFF8u) return FF_E_CHAIN;
            c = n;
        } else if (n == 0) return FF_E_CHAIN;
    }
    u32 total = 0;
    for (u32 i = 0; i < n_runs; i++) total += runs[i].len;
    runs[n_runs - 1].len -= total - size;
    *nruns = n_runs; *size_out = size;
    return FF_OK;
}

const char *ff_errstr(int e) {
    switch (e) {
    case FF_OK: return "ok";
    case FF_E_IO: return "read error";
    case FF_E_MBR: return "no partition table";
    case FF_E_NOPART: return "no FAT32 volume";
    case FF_E_BPB: return "bad boot sector";
    case FF_E_NOFILE: return "file not found";
    case FF_E_SIZE: return "wrong file size";
    case FF_E_CHAIN: return "bad cluster chain";
    case FF_E_ALIGN: return "clusters under 2 KB";
    case FF_E_FRAG: return "file too fragmented";
    default: return "bad call";
    }
}
