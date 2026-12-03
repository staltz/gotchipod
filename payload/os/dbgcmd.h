#ifndef TAMA_DBGCMD_H
#define TAMA_DBGCMD_H
#include "base.h"
#include "plat.h"

typedef struct dbg_out {
    void (*put)(struct dbg_out *o, const char *s, int n, int err);
    void *ctx;
    void (*bin)(struct dbg_out *o, const char *kind, const void *data, u32 len);
    int (*raw_rx)(struct dbg_out *o, void *dst, u32 len, u32 timeout_ms);
    void (*flush)(struct dbg_out *o);
} dbg_out_t;

void dbg_printf(dbg_out_t *o, const char *fmt, ...);
void dbg_eprintf(dbg_out_t *o, const char *fmt, ...);

int dbg_exec(dbg_out_t *o, const char *line);

int dbg_busy(void);
void dbg_input(input_t *in);
void dbg_merge_input(input_t *real);
void dbg_cancel(void);

#if TAMA_DBG
void dbg_log(const char *fmt, ...);
#else
#define dbg_log(...) ((void)0)
#endif
#ifdef TAMA_HOST
#include <stdio.h>
#define dbg_note(f, ...) printf(f "\n", __VA_ARGS__)
#else
#define dbg_note(f, ...) dbg_log(f, __VA_ARGS__)
#endif
u32 dbg_log_dump(dbg_out_t *o, u32 since);
u32 dbg_log_next(void);
int dbg_log_tail(char *buf, int max, int lines);

void dbg_note_frame(u32 work_ms);
void dbg_note_phases(u32 upd_us, u32 draw_us, u32 pres_us, u32 px, u32 period_us);
extern volatile u32 dbg_heartbeat;
void dbg_perf_print(dbg_out_t *o);
void dbg_prof(const char *name, int idx, u32 us);
void dbg_prof_frame(void);
void dbg_prof_print(dbg_out_t *o);
#define PROF(name, idx, stmt) do { u32 _pt0 = plat_us(); stmt; dbg_prof(name, idx, plat_us() - _pt0); } while (0)
const char *dbg_version(void);
#if !TAMA_DBG
#define dbg_note_frame(ms) ((void)0)
#define dbg_note_phases(a, b, c, d, e) ((void)0)
#undef PROF
#define PROF(name, idx, stmt) do { stmt; } while (0)
#define dbg_prof_frame() ((void)0)
#define dbg_prof(name, idx, us) ((void)0)
#endif

int dbg_atoi(const char *s);
u32 dbg_strtoul(const char *s, const char **end, int base);
int dbg_streq(const char *a, const char *b);
int dbg_q12(const char *s);
u32 dbg_crc32(const void *p, u32 n, u32 crc);
int dbg_tokens(char *line, char **tok, int max);

void dbgp_shot(dbg_out_t *o, const char *arg);
int dbgp_cmd(dbg_out_t *o, int argc, char **argv, const char *line);
void dbgp_hold_switch(dbg_out_t *o, int on);

#endif
