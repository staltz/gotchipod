#include "../../payload/os/ftl.c"
#include "../../payload/os/savestore.h"
#include "../../payload/os/fatfile.h"
#include "../../payload/os/artfile.h"
#include <stdio.h>
#include <stdlib.h>

int mock_attach(const char *dir, int chip_index);
struct shared { uint64_t ops, progs, erases, fail_at; int torn, violations, cut_mode; };
struct shared *mock_shared(void);
void mock_ready(void);

static int panicked_flag;
void rb_logf(const char *fmt, ...) { if (getenv("SAVETEST_LOG")) fprintf(stderr, "  log: %s\n", fmt); }
void rb_panicf(const char *fmt, ...) { fprintf(stderr, "  PANIC: %s\n", fmt); panicked_flag = 1; }

static int dev_up, dev_rw;
static u32 fake_ms = 1000000;
static u32 written[4096];
static int nwritten, guard_refusals;

u32 sd_now_ms(void) { return fake_ms; }
u32 sd_sectors(void) { return dev_up ? ftl_num_sectors() : 0; }
int sd_info(char *buf, int n) { return snprintf(buf, (size_t)n, "[MOCK %08X]", nand_get_id()); }

int sd_read(u32 sector, u32 count, void *buf) {
    if (!dev_up) return -1;
    int r = ftl_read(sector, count, buf);
    if (panicked_flag) { ss_note_panic(); return -2; }
    return r;
}
int sd_write(u32 sector, u32 count, const void *buf) {
    if (!dev_up || !dev_rw || panicked_flag) return -1;
    for (u32 i = 0; i < count; i++)
        if (!ss_may_write(sector + i)) { guard_refusals++; fprintf(stderr, "GUARD REFUSED sector %u\n", sector + i); return -3; }
    for (u32 i = 0; i < count; i++) if (nwritten < 4096) written[nwritten++] = sector + i;
    int r = ftl_write(sector, count, buf);
    if (panicked_flag) { ss_note_panic(); return -2; }
    return r;
}
int sd_sync(void) {
    if (!dev_up || !dev_rw || panicked_flag) return -1;
    int r = ftl_sync();
    if (panicked_flag) { ss_note_panic(); return -2; }
    return r;
}

static int format_medium(void) {
    mock_ready();
    int rc = ftl_setup_geometry();
    if (rc) return rc;
    ftl_vfl_usn = 0x100;
    for (uint32_t b = 0; b < geo->banks; b++) {
        struct ftl_vfl_cxt *c = &ftl_vfl_cxt[b];
        memset(c, 0, sizeof *c);
        c->usn = ++ftl_vfl_usn;
        c->ftlctrlblocks[0] = (uint16_t)usersb;
        c->ftlctrlblocks[1] = (uint16_t)(usersb + 1);
        c->ftlctrlblocks[2] = (uint16_t)(usersb + 2);
        c->updatecount = 0xFFFFFF00u;
        for (int i = 0; i < 4; i++) c->vflcxtblocks[i] = (uint16_t)(2 + i);
        for (uint32_t k = 0; k < geo->planes * geo->vflspares; k++) c->remap[k] = FTL_VFL_FREE;
        for (int i = 0; i < 4; i++)
            for (uint32_t u = 0; u < geo->planes; u++)
                for (uint32_t vb = 0; vb < nsuperblocks; vb++)
                    if (ftl_unit_block(u, vb) == (uint32_t)(2 + i)) {
                        c->remap[u * geo->vflspares + c->usedcount[u]++] = (uint16_t)(2 + i);
                    }
        if (ftl_vfl_check_cxt(c)) return -50;
        if (ftl_vfl_store_cxt(b)) return -51;
    }
    ftl_ctrl[0] = (uint16_t)usersb; ftl_ctrl[1] = (uint16_t)(usersb + 1); ftl_ctrl[2] = (uint16_t)(usersb + 2);
    memset(&ftl_cxt, 0, sizeof ftl_cxt);
    ftl_cxt.usn = 0xFFFFFF00u;
    ftl_cxt.freecount = FTL_POOL_SIZE;
    for (int i = 0; i < FTL_POOL_SIZE; i++) ftl_cxt.blockpool[i] = (uint16_t)(usersb + 3 + i);
    for (uint32_t i = 0; i < usersb; i++) ftl_map[i] = (uint16_t)i;
    ftl_nlogs = 0;
    ftl_ctrl_idx = 0; ftl_ctrl_v = 0;
    ftl_nmappages = (usersb * 2 + pagesize - 1) / pagesize;
    ftl_necpages = (nsuperblocks * 2 + pagesize - 1) / pagesize;
    ftl_nrcpages = ftl_necpages;
    ftl_nlogpages = (sbpages * FTL_MAX_LOGS * 2 + pagesize - 1) / pagesize;
    memset(ftl_stats, 0xff, sizeof ftl_stats);
    if (ftl_commit()) return -52;
    return 0;
}

static u32 fnv(u32 h, const u8 *p, size_t n) { while (n--) { h ^= *p++; h *= 16777619u; } return h; }

static void gen(u8 *b, int n, u32 seed) {
    u32 x = seed * 2654435761u + 12345;
    for (int i = 0; i < n; i++) { x = x * 1103515245u + 12345u; b[i] = (u8)(x >> 16); }
    if (n >= 4) { b[0] = (u8)seed; b[1] = (u8)(seed >> 8); b[2] = (u8)(seed >> 16); b[3] = (u8)(seed >> 24); }
}

static int populate(const char *image) {
    FILE *f = fopen(image, "rb");
    if (!f) { perror(image); return -1; }
    static u8 buf[64 * 2048], z[2048];
    memset(z, 0, sizeof z);
    u32 sector = 0, runstart = 0, runlen = 0;
    u8 sec[2048];
    int total = 0;
    while (fread(sec, 1, 2048, f) == 2048) {
        if (memcmp(sec, z, 2048) != 0) {
            if (runlen == 0) runstart = sector;
            memcpy(buf + runlen * 2048, sec, 2048);
            runlen++;
            if (runlen == 64) { if (ftl_write(runstart, runlen, buf)) return -2; total += (int)runlen; runlen = 0; }
        } else if (runlen) {
            if (ftl_write(runstart, runlen, buf)) return -2;
            total += (int)runlen; runlen = 0;
        }
        sector++;
    }
    if (runlen) { if (ftl_write(runstart, runlen, buf)) return -2; total += (int)runlen; }
    fclose(f);
    if (ftl_sync()) return -3;
    printf("POPULATED %d sectors\n", total);
    return 0;
}

static u8 big[1024 * 2048];

static int hashall(void) {
    ff_file_t f;
    int r = ff_find(SS_FILE_NAME, SS_FILE_SIZE, &f);
    u32 total = ftl_num_sectors(), h = 2166136261u;
    for (u32 s = 0; s < total; s += 1024) {
        u32 n = total - s < 1024 ? total - s : 1024;
        if (ftl_read(s, n, big)) { printf("HASHALL read error at %u\n", s); return -1; }
        if (r == 0)
            for (u32 k = 1; k <= 6; k++)
                for (u32 i = 0; i < 2048; i++) {
                    u64 b = f.off[k] + i;
                    if (b >= (u64)s * 2048 && b < (u64)(s + n) * 2048) big[b - (u64)s * 2048] = 0;
                }
        h = fnv(h, big, (size_t)n * 2048);
    }
    printf("HASHALL %08x\n", h);
    return 0;
}

static void cmd_status(void) { char b[300]; ss_status(b, sizeof b); printf("STATUS %s\n", b); }

static int boot(int rw, int argc, char **argv) {
    struct shared *sh = mock_shared();
    sh->ops = sh->progs = sh->erases = 0; sh->fail_at = 0; sh->torn = 0;
    dev_rw = rw;
    ftl_set_write_allowed(rw);
    int rc = nand_init();
    struct ftl_info fi;
    memset(&fi, 0, sizeof fi);
    if (rc == 0) { dev_up = 1; ftl_mount_info(&fi); }
    const struct nand_geometry *g = nand_get_geometry();
    int mode = ss_after_mount(rc, rw ? 2 : 1, g && g->validated, fi.restored, fi.writable);
    printf("BOOT nand_rc=%d restored=%d fs_writable=%d mode=%d\n", rc, fi.restored, fi.writable, mode);
    for (int i = 0; i < argc; i++) {
        char *a = argv[i];
        if (!strncmp(a, "cut:", 4) || !strncmp(a, "torn:", 5)) {
            sh->ops = 0; sh->fail_at = (uint64_t)atoll(strchr(a, ':') + 1); sh->torn = a[0] == 't';
        } else if (!strncmp(a, "advance:", 8)) fake_ms += (u32)atol(a + 8);
        else if (!strcmp(a, "load")) {
            static u8 b[SS_PAYLOAD_MAX];
            int n = ss_load(b, sizeof b);
            printf("LOAD %d %08x\n", n, fnv(2166136261u, b, (size_t)n));
        } else if (!strncmp(a, "store:", 6)) {
            int n; unsigned seed;
            sscanf(a + 6, "%d:%u", &n, &seed);
            static u8 b[8192];
            gen(b, n, seed);
            printf("STORE %d %08x -> %d\n", n, fnv(2166136261u, b, (size_t)n), ss_store(b, n));
        } else if (!strncmp(a, "flush", 5)) {
            int force = a[5] == ':' ? atoi(a + 6) : 1;
            printf("FLUSH -> %d\n", ss_flush(force));
        } else if (!strcmp(a, "status")) cmd_status();
        else if (!strcmp(a, "ops")) printf("OPS progs=%llu erases=%llu violations=%d panicked=%d refused=%d\n",
                                           (unsigned long long)sh->progs, (unsigned long long)sh->erases, sh->violations, panicked_flag, guard_refusals);
        else if (!strcmp(a, "hashall")) hashall();
        else if (!strcmp(a, "filesectors")) {
            ff_file_t f; int r = ff_find(SS_FILE_NAME, SS_FILE_SIZE, &f);
            printf("FILESECTORS rc=%d", r);
            if (r == 0) for (u32 k = 0; k < f.nchunks; k++) printf(" %llu", (unsigned long long)f.off[k]);
            printf("\n");
        } else if (!strncmp(a, "corrupt:", 8)) {
            ff_file_t f; static u8 sec[2048];
            if (ff_find(SS_FILE_NAME, SS_FILE_SIZE, &f)) { printf("CORRUPT no file\n"); continue; }
            u32 k = (u32)atoi(a + 8);
            ftl_read(f.sector[k], 1, sec); sec[100] ^= 0x5A;
            int r = ftl_write(f.sector[k], 1, sec); r |= ftl_sync();   (void)0;
            printf("CORRUPT chunk %u -> %d\n", k, r);
        }
        else if (!strncmp(a, "art", 3)) {
            int chunk = 8192, mis = 0;
            if (a[3] == ':') sscanf(a + 4, "%d:%d", &chunk, &mis);
            static u8 arena[(1 << 20) + 64] __attribute__((aligned(32)));
            int r = art_open(ART_FILE_NAME);
            if (r) { printf("ART open %d\n", r); fflush(stdout); continue; }
            u32 size = art_size(), h = 2166136261u;
            int bad = 0;
            for (u32 off = 0; off < size; off += (u32)chunk) {
                u32 n = size - off < (u32)chunk ? size - off : (u32)chunk;
                if (n > (1u << 20)) n = 1u << 20;
                if (art_read(off, arena + mis, n)) { bad = 1; break; }
                h = fnv(h, arena + mis, n);
            }
            int oob = art_read(size - 4, arena, 8) == 0 || art_read(size + 1, arena, 0) == 0;
            printf("ART size=%u hash=%08x bad=%d oob_accepted=%d\n", size, h, bad, oob);
        }
        else if (!strcmp(a, "written")) { printf("WRITTEN"); for (int k = 0; k < nwritten; k++) printf(" %u", written[k]); printf("\n"); }
        else { printf("unknown action %s\n", a); return 2; }
        fflush(stdout);
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "usage: harness DIR CHIP mkfs|populate IMG|boot ro|rw [actions]\n"); return 2; }
    mock_attach(argv[1], atoi(argv[2]));
    const char *cmd = argv[3];
    if (!strcmp(cmd, "mkfs")) { int r = format_medium(); printf("MKFS %d\n", r); return r ? 1 : 0; }
    if (!strcmp(cmd, "populate")) {
        ftl_set_write_allowed(1);
        int rc = nand_init();
        struct ftl_info fi; ftl_mount_info(&fi);
        printf("MOUNT rc=%d restored=%d writable=%d sectors=%u\n", rc, fi.restored, fi.writable, ftl_num_sectors());
        if (rc || !fi.writable) return 1;
        return populate(argv[4]) ? 1 : 0;
    }
    if (!strcmp(cmd, "boot")) return boot(argc > 4 && !strcmp(argv[4], "rw"), argc - 5, argv + 5);
    return 2;
}
