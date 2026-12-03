#include "dbglink.h"

static struct {
    const dbglink_io_t *io;
    int (*exec)(dbg_out_t *o, const char *line);
    dbg_out_t out;
    char line[256];
    int n, over;
    int pending, err;
    char errmsg[96];
    u8 ob[512];
    int on, dead;
    char lastc;
    u8 inb[256];
    int ip, ie;
} L;

static void flush_out(dbg_out_t *o) {
    (void)o;
    if (L.on && L.io && !L.dead && L.io->tx(L.io->ctx, L.ob, (u32)L.on) < 0) L.dead = 1;
    L.on = 0;
}

static void put_out(dbg_out_t *o, const char *s, int n, int err) {
    if (err && !L.err) {
        L.err = 1;
        int k = 0;
        while (k < n && k < (int)sizeof L.errmsg - 1 && s[k] != '\n') { L.errmsg[k] = s[k]; k++; }
        L.errmsg[k] = 0;
    }
    for (int i = 0; i < n; i++) {
        if (L.on == (int)sizeof L.ob) flush_out(o);
        L.ob[L.on++] = (u8)s[i];
    }
    if (n > 0) L.lastc = s[n - 1];
}

static void bin_out(dbg_out_t *o, const char *kind, const void *data, u32 len) {
    char h[40], *p = h;
    p = fmt_s(p, ".BIN ");
    p = fmt_s(p, kind);
    *p++ = ' ';
    p = fmt_u(p, len);
    *p++ = '\n';
    put_out(o, h, (int)(p - h), 0);
    flush_out(o);
    if (L.io && !L.dead && L.io->tx(L.io->ctx, (const u8 *)data, len) < 0) L.dead = 1;
}

static int raw_out(dbg_out_t *o, void *dst, u32 len, u32 timeout_ms) {
    flush_out(o);
    if (!L.io || !L.io->raw_rx) return -1;
    return L.io->raw_rx(L.io->ctx, dst, len, timeout_ms);
}

static void finish(void) {
    if (L.lastc && L.lastc != '\n') put_out(&L.out, "\n", 1, 0);
    if (L.err) { put_out(&L.out, ".ERR ", 5, 0); put_out(&L.out, L.errmsg, strlen_(L.errmsg), 0); put_out(&L.out, "\n", 1, 0); }
    else put_out(&L.out, ".OK\n", 4, 0);
    flush_out(&L.out);
    if (L.io && L.io->drain && !L.dead) L.io->drain(L.io->ctx);
    L.pending = 0;
}

void dbglink_init(const dbglink_io_t *io, int (*exec)(dbg_out_t *o, const char *line)) {
    L.io = io;
    L.exec = exec ? exec : dbg_exec;
    L.out.put = put_out; L.out.bin = bin_out; L.out.raw_rx = raw_out; L.out.flush = flush_out; L.out.ctx = &L;
    L.n = L.over = L.pending = L.on = L.dead = L.ip = L.ie = 0;
}

void dbglink_set_exec(int (*exec)(dbg_out_t *o, const char *line)) { L.exec = exec ? exec : dbg_exec; }
dbg_out_t *dbglink_out(void) { return &L.out; }
int dbglink_busy(void) { return L.pending; }

static void run_line(void) {
    L.line[L.n] = 0;
    L.n = 0;
    if (L.over) {
        L.over = 0;
        L.err = 1; fmt_s(L.errmsg, "line too long");
        finish();
        return;
    }
    if (!L.line[0]) return;
    L.err = 0; L.errmsg[0] = 0; L.dead = 0;
    L.exec(&L.out, L.line);
    if (dbg_busy()) { L.pending = 1; return; }
    finish();
}

void dbglink_poll(void) {
    if (!L.io) return;
    if (L.pending) {
        if (dbg_busy()) return;
        finish();
    }
    for (;;) {
        if (L.ip == L.ie) {
            int k = L.io->rx(L.io->ctx, L.inb, (int)sizeof L.inb);
            if (k <= 0) return;
            L.ip = 0; L.ie = k;
        }
        while (L.ip < L.ie) {
            u8 c = L.inb[L.ip++];
            if (c == '\r') continue;
            if (c == '\n') {
                run_line();
                if (L.pending) return;
                continue;
            }
            if (L.n < (int)sizeof L.line - 1) L.line[L.n++] = (char)c; else L.over = 1;
        }
    }
}
