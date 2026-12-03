#ifndef TAMA_SAVESTORE_H
#define TAMA_SAVESTORE_H
#include "save_dev.h"

#define SS_FILE_NAME   "TAMASAVEBIN"
#define SS_FILE_SIZE   16384
#define SS_SLOT_SECTORS 3
#define SS_SLOT_HDR    16
#define SS_PAYLOAD_MAX (SS_SLOT_SECTORS * SD_SECTOR - SS_SLOT_HDR)
#define SS_MIN_INTERVAL_MS 600000u
#define SS_MIN_FLUSH_MS 120000u

enum {
    SSR_NONE = 0,
    SSR_NOT_OPENED,
    SSR_BUILD_OFF,
    SSR_BUILD_RO,
    SSR_NAND,
    SSR_FTL,
    SSR_FILE,
    SSR_HEADER,
    SSR_FLAG,
    SSR_CHIP,
    SSR_DIRTY,
    SSR_WRFAIL,
    SSR_READBACK,
    SSR_PANIC,
    SSR_TOOBIG
};

enum { SS_CLOSED = 0, SS_RO, SS_RW, SS_OFF };

void ss_set_write_limit(int reason, int code);
void ss_fail(int reason, int code);

#define SS_NAND_ERR_FTL (-100)
int ss_after_mount(int nand_rc, int build_mode, int validated, int restored, int fs_writable);

int ss_may_write(u32 sector);
void ss_note_panic(void);

int ss_open(void);
int ss_mode(void);

int ss_load(u8 *buf, int max);

int ss_store(const u8 *buf, int n);
int ss_flush(int force);

int ss_status(char *buf, int n);

#endif
