#ifndef TAMA_DBGDEV_H
#define TAMA_DBGDEV_H
#include "dbgcmd.h"
#include "dbglink.h"

#define RUN_LOAD        0x08000000u
#define RUN_MAX         0x00800000u
#define RUN_STAGE       0x08A00000u
#define RUN_RELOC       0x09D00000u
#define EXC_STACK_TOP   0x09E00000u
#define VECTOR_BASE     0x00000000u

enum { CRASH_NONE = 0, CRASH_UNDEF, CRASH_PABT, CRASH_DABT, CRASH_IRQ, CRASH_RESET, CRASH_STALL, CRASH_SWI };

typedef struct {
    u32 kind;
    u32 r[13];
    u32 sp, lr, pc, cpsr;
    u32 far, fsr;
    u32 stack[24];
    u32 heartbeat, uptime_ms;
    u32 count;
} crash_info_t;

extern crash_info_t crash_info;
extern int crash_active;

void crash_install(void);
void crash_stall_arm(int on);
int crash_stall_armed(void);
void crash_print(dbg_out_t *o);
const char *crash_kind_name(u32 kind);
void crash_test(dbg_out_t *o, const char *what);
int crash_vectors_ok(void);

void dbgdev_init(void);
void dbgdev_do_pending(void);
const dbglink_io_t *dbgdev_link_io(void);
void dbgdev_poll(void);
int dbgdev_cmd(dbg_out_t *o, int argc, char **argv, const char *line);
void dbgdev_quiesce(void);
void dbgdev_reset(void) __attribute__((noreturn));
void dbgdev_show(const char *l1, const char *l2);

void plat_dbg_audio_kill(void);
void plat_dbg_audio_off(void);
void plat_dbg_timers_off(void);
void plat_dbg_backlight_on(void);
void plat_dbg_power_cycle(void);

#endif
