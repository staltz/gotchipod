#include "savestore.h"
#include "fatfile.h"

static struct {
    int mode, reason, code;
    int lim_reason, lim_code;
    int dead;
    ff_file_t f;
    int flag;
    int valid[2];
    u32 seq[2], len[2];
    int newest;
    int pending;
    u32 pend_len;
    int ever;
    u32 last_ms, writes;
    int last_ok;
} ss = { .mode = SS_CLOSED, .reason = SSR_NOT_OPENED, .newest = -1, .last_ok = -1 };

static u8 slot_buf[2][SS_SLOT_SECTORS * SD_SECTOR] __attribute__((aligned(32)));
static u8 wbuf[SS_SLOT_SECTORS * SD_SECTOR] __attribute__((aligned(32)));
static u8 hdr_buf[SD_SECTOR] __attribute__((aligned(32)));
static u8 two[2 * SD_SECTOR] __attribute__((aligned(32)));
static u8 pend[SS_PAYLOAD_MAX];

static const char MAGIC[] = "TAMASAVEFILE-V1\n";
static const char FLAG_ON[] = "WRITE=ON\n";

static int same(const u8 *a, const u8 *b, u32 n) { while (n--) if (*a++ != *b++) return 0; return 1; }
static u32 get32(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }
static void put32(u8 *p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); p[2] = (u8)(v >> 16); p[3] = (u8)(v >> 24); }

static u32 crc_update(u32 c, const u8 *p, u32 n) {
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return c;
}
static u32 slot_crc(const u8 *b, u32 len) {
    return ~crc_update(crc_update(0xFFFFFFFFu, b + 4, 8), b + SS_SLOT_HDR, len);
}
static int slot_ok(const u8 *b, u32 *seq, u32 *len) {
    if (!same(b, (const u8 *)"SLT1", 4)) return 0;
    u32 l = get32(b + 8);
    if (l == 0 || l > SS_PAYLOAD_MAX) return 0;
    if (get32(b + 12) != slot_crc(b, l)) return 0;
    *seq = get32(b + 4); *len = l;
    return 1;
}
static int newer(u32 a, u32 b) { return (int)(a - b) > 0; }

void ss_set_write_limit(int reason, int code) { ss.lim_reason = reason; ss.lim_code = code; }
void ss_fail(int reason, int code) {
    if (ss.mode != SS_CLOSED) return;
    ss.mode = SS_OFF; ss.reason = reason; ss.code = code;
}
int ss_mode(void) { return ss.mode; }

int ss_may_write(u32 sector) {
    if (ss.mode != SS_RW || ss.dead) return 0;
    for (u32 k = 1; k <= 2 * SS_SLOT_SECTORS; k++) {
        u32 first = ss.f.sector[k], last = (u32)((ss.f.off[k] + SD_SECTOR - 1) / SD_SECTOR);
        if (sector == first || sector == last) return 1;
    }
    return 0;
}

void ss_note_panic(void) {
    ss.dead = 1;
    if (ss.mode == SS_RW) { ss.mode = SS_RO; ss.reason = SSR_PANIC; ss.last_ok = 0; }
}

static int chunk_read(u32 k, u8 *dst) {
    u32 s = ss.f.sector[k], in = (u32)(ss.f.off[k] & (SD_SECTOR - 1));
    if (!in) return sd_read(s, 1, dst);
    int e = sd_read(s, 2, two);
    if (e) return e;
    memcpy(dst, two + in, SD_SECTOR);
    return 0;
}
static int chunk_write(u32 k, const u8 *src) {
    u32 s = ss.f.sector[k], in = (u32)(ss.f.off[k] & (SD_SECTOR - 1));
    if (!in) return sd_write(s, 1, src);
    int e = sd_read(s, 2, two);
    if (e) return e;
    memcpy(two + in, src, SD_SECTOR);
    return sd_write(s, 2, two);
}

static int header_ok(void) {
    if (chunk_read(0, hdr_buf)) return -1;
    if (!same(hdr_buf, (const u8 *)MAGIC, 16)) return 0;
    ss.flag = same(hdr_buf + 16, (const u8 *)FLAG_ON, 9);
    return 1;
}

static void pick_newest(void) {
    ss.newest = -1;
    for (int s = 0; s < 2; s++)
        if (ss.valid[s] && (ss.newest < 0 || newer(ss.seq[s], ss.seq[ss.newest]))) ss.newest = s;
}

int ss_after_mount(int nand_rc, int build_mode, int validated, int restored, int fs_writable) {
    if (nand_rc != 0) {
        if (nand_rc <= SS_NAND_ERR_FTL) ss_fail(SSR_FTL, nand_rc - SS_NAND_ERR_FTL);
        else ss_fail(SSR_NAND, nand_rc);
        return ss.mode;
    }
    if (build_mode < 2) ss_set_write_limit(SSR_BUILD_RO, 0);
    else if (!validated) ss_set_write_limit(SSR_CHIP, 0);
    else if (restored) ss_set_write_limit(SSR_DIRTY, 0);
    else if (!fs_writable) ss_set_write_limit(SSR_CHIP, 1);
    return ss_open();
}

int ss_open(void) {
    if (ss.mode != SS_CLOSED) return ss.mode;
    int r = ff_find(SS_FILE_NAME, SS_FILE_SIZE, &ss.f);
    if (r) { ss.mode = SS_OFF; ss.reason = SSR_FILE; ss.code = r; return ss.mode; }
    r = header_ok();
    if (r < 0) { ss.mode = SS_OFF; ss.reason = SSR_FILE; ss.code = FF_E_IO; return ss.mode; }
    if (r == 0) { ss.mode = SS_OFF; ss.reason = SSR_HEADER; return ss.mode; }
    for (int s = 0; s < 2; s++) {
        for (int k = 0; k < SS_SLOT_SECTORS; k++)
            if (chunk_read(1 + s * SS_SLOT_SECTORS + k, slot_buf[s] + k * SD_SECTOR)) {
                ss.mode = SS_OFF; ss.reason = SSR_FILE; ss.code = FF_E_IO; return ss.mode;
            }
        ss.valid[s] = slot_ok(slot_buf[s], &ss.seq[s], &ss.len[s]);
    }
    pick_newest();
    if (ss.lim_reason != SSR_NONE) { ss.mode = SS_RO; ss.reason = ss.lim_reason; ss.code = ss.lim_code; }
    else if (!ss.flag) { ss.mode = SS_RO; ss.reason = SSR_FLAG; }
    else { ss.mode = SS_RW; ss.reason = SSR_NONE; }
    return ss.mode;
}

int ss_load(u8 *buf, int max) {
    if (ss.mode != SS_RO && ss.mode != SS_RW) return 0;
    if (ss.newest < 0 || (int)ss.len[ss.newest] > max) return 0;
    memcpy(buf, slot_buf[ss.newest] + SS_SLOT_HDR, ss.len[ss.newest]);
    return (int)ss.len[ss.newest];
}

static int write_failed(int reason, int code) {
    ss.dead = 1; ss.reason = reason; ss.code = code; ss.last_ok = 0;
    return -1;
}

static int do_write(void) {
    u32 n = ss.pend_len;
    ss.pending = 0;
    if (ss.mode != SS_RW || ss.dead) return -1;
    if (ss.newest >= 0 && ss.len[ss.newest] == n && same(slot_buf[ss.newest] + SS_SLOT_HDR, pend, n)) return 0;

    int r = header_ok();
    if (r < 0) return write_failed(SSR_WRFAIL, FF_E_IO);
    if (r == 0) { ss.mode = SS_OFF; ss.reason = SSR_HEADER; ss.last_ok = 0; return -1; }
    if (!ss.flag) { ss.mode = SS_RO; ss.reason = SSR_FLAG; return -1; }

    int target = ss.newest == 0 ? 1 : 0;
    u32 seq = ss.newest >= 0 ? ss.seq[ss.newest] + 1 : 1;
    u32 base = 1 + (u32)target * SS_SLOT_SECTORS;
    memset(wbuf, 0, sizeof wbuf);
    memcpy(wbuf, "SLT1", 4);
    put32(wbuf + 4, seq);
    put32(wbuf + 8, n);
    memcpy(wbuf + SS_SLOT_HDR, pend, n);
    put32(wbuf + 12, slot_crc(wbuf, n));
    u32 nsec = (SS_SLOT_HDR + n + SD_SECTOR - 1) / SD_SECTOR;

    ss.valid[target] = 0;
    for (int k = (int)nsec - 1; k >= 0; k--) {
        int e = chunk_write(base + (u32)k, wbuf + (u32)k * SD_SECTOR);
        if (e) return write_failed(SSR_WRFAIL, e);
    }
    int e = sd_sync();
    if (e) return write_failed(SSR_WRFAIL, e);

    for (u32 k = 0; k < nsec; k++)
        if (chunk_read(base + k, slot_buf[target] + k * SD_SECTOR))
            return write_failed(SSR_READBACK, 1);
    u32 rs, rl;
    if (!slot_ok(slot_buf[target], &rs, &rl) || rs != seq || rl != n ||
        !same(slot_buf[target] + SS_SLOT_HDR, pend, n))
        return write_failed(SSR_READBACK, 2);
    ss.valid[target] = 1; ss.seq[target] = seq; ss.len[target] = n;
    pick_newest();
    ss.last_ms = sd_now_ms();
    ss.ever = 1; ss.writes++; ss.last_ok = 1;
    return 1;
}

int ss_store(const u8 *buf, int n) {
    if (ss.mode != SS_RW || ss.dead) return -1;
    if (n <= 0 || n > SS_PAYLOAD_MAX) { ss.reason = SSR_TOOBIG; ss.code = n; return -2; }
    memcpy(pend, buf, (u32)n);
    ss.pend_len = (u32)n;
    ss.pending = 1;
    if (ss.ever && sd_now_ms() - ss.last_ms < SS_MIN_INTERVAL_MS) return 0;
    return do_write() > 0 ? 1 : 0;
}

int ss_flush(int force) {
    if (!ss.pending || ss.mode != SS_RW || ss.dead) return 0;
    if (!force && ss.ever && sd_now_ms() - ss.last_ms < SS_MIN_FLUSH_MS) return 0;
    return do_write() > 0 ? 1 : 0;
}

static char *fmt_code(char *p, int code) {
    if (!code) return p;
    p = fmt_s(p, " (");
    if (code < 0) { p = fmt_s(p, "-"); p = fmt_u(p, (u32)-code); } else p = fmt_u(p, (u32)code);
    return fmt_s(p, ")");
}

static char *fmt_slot(char *p, int s) {
    p = fmt_s(p, s ? "B" : "A");
    if (!ss.valid[s]) return fmt_s(p, "-");
    p = fmt_s(p, "#");
    p = fmt_u(p, ss.seq[s]);
    return ss.newest == s ? fmt_s(p, "*") : p;
}

int ss_status(char *buf, int n) {
    char t[200], *p = t;
    static const char *const why[] = {
        "", "not started", "this build has saving off", "report-only build", "NAND did not start",
        "flash did not mount", "", "bad file header", "file says WRITE=NO", "NAND chip not validated",
        "flash was not shut down cleanly", "write failed", "readback differed", "flash error", "save too big"
    };
    switch (ss.mode) {
    case SS_CLOSED: p = fmt_s(p, "Save: not started."); break;
    case SS_OFF:
        p = fmt_s(p, "Save off: ");
        if (ss.reason == SSR_FILE) { p = fmt_s(p, "TAMASAVE.BIN "); p = fmt_s(p, ff_errstr(ss.code)); }
        else { p = fmt_s(p, why[ss.reason]); p = fmt_code(p, ss.code); }
        p = fmt_s(p, ".");
        break;
    default:
        p = fmt_s(p, ss.mode == SS_RW ? "Save on: " : "Save found, not writing: ");
        if (ss.mode == SS_RO) {
            p = fmt_s(p, why[ss.reason]);
            p = fmt_code(p, ss.code);
            p = fmt_s(p, ". ");
        }
        p = fmt_slot(p, 0); p = fmt_s(p, " "); p = fmt_slot(p, 1);
        if (ss.writes || ss.last_ok == 0) {
            p = fmt_s(p, ", wrote "); p = fmt_u(p, ss.writes);
            p = fmt_s(p, ss.last_ok == 0 ? ", last FAILED" : ", last ok");
        }
        if (ss.pending) p = fmt_s(p, ", queued");
        p = fmt_s(p, ".");
        break;
    }
    char d[64];
    if (sd_info(d, sizeof d) > 0) { p = fmt_s(p, " "); p = fmt_s(p, d); }
    int len = (int)(p - t);
    if (len >= n) len = n - 1;
    if (len < 0) len = 0;
    memcpy(buf, t, (u32)len);
    if (n > 0) buf[len] = 0;
    return len;
}
