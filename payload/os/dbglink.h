#ifndef TAMA_DBGLINK_H
#define TAMA_DBGLINK_H
#include "dbgcmd.h"

typedef struct {
    int (*rx)(void *ctx, u8 *p, int max);
    int (*tx)(void *ctx, const u8 *p, u32 n);
    int (*raw_rx)(void *ctx, void *dst, u32 len, u32 timeout_ms);
    void (*drain)(void *ctx);
    void *ctx;
} dbglink_io_t;

void dbglink_init(const dbglink_io_t *io, int (*exec)(dbg_out_t *o, const char *line));
void dbglink_poll(void);
dbg_out_t *dbglink_out(void);
int dbglink_busy(void);
void dbglink_set_exec(int (*exec)(dbg_out_t *o, const char *line));

#endif
