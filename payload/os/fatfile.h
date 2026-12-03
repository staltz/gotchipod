#ifndef TAMA_FATFILE_H
#define TAMA_FATFILE_H
#include "save_dev.h"

#define FF_MAX_CHUNKS 16

enum {
    FF_OK = 0,
    FF_E_IO = -1,
    FF_E_MBR = -2,
    FF_E_NOPART = -3,
    FF_E_BPB = -4,
    FF_E_NOFILE = -5,
    FF_E_SIZE = -6,
    FF_E_CHAIN = -7,
    FF_E_ALIGN = -8,
    FF_E_ARG = -9,
    FF_E_FRAG = -10
};

typedef struct {
    u32 size;
    u32 nchunks;
    u64 off[FF_MAX_CHUNKS];
    u32 sector[FF_MAX_CHUNKS];
    u32 vol_sector;
    u32 bps, spc;
    u32 first_cluster;
    int part;
} ff_file_t;

int ff_find(const char *name11, u32 expect_size, ff_file_t *f);

typedef struct { u64 off; u32 len; } ff_run_t;
int ff_find_runs(const char *name11, ff_run_t *runs, u32 max_runs, u32 *nruns, u32 *size_out);

const char *ff_errstr(int e);

#endif
