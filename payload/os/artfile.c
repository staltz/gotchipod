#include "artfile.h"
#include "fatfile.h"

#define BOUNCE_SECTORS 8

static ff_run_t runs[ART_MAX_RUNS];
static u32 run_start[ART_MAX_RUNS];
static u32 nruns, fsize, last_run;
static u8 bounce[BOUNCE_SECTORS * SD_SECTOR] __attribute__((aligned(32)));

int art_open(const char *name11) {
    nruns = fsize = last_run = 0;
    u32 n, size;
    int r = ff_find_runs(name11, runs, ART_MAX_RUNS, &n, &size);
    if (r) return r;
    u32 at = 0;
    for (u32 i = 0; i < n; i++) { run_start[i] = at; at += runs[i].len; }
    nruns = n; fsize = size;
    return FF_OK;
}

u32 art_size(void) { return fsize; }

int art_read(u32 off, void *dst, u32 len) {
    u8 *d = dst;
    if (!nruns || off > fsize || len > fsize - off) return -1;
    while (len) {
        u32 i = last_run;
        if (off < run_start[i]) i = 0;
        while (i + 1 < nruns && off >= run_start[i + 1]) i++;
        last_run = i;
        u32 in_run = off - run_start[i];
        u64 dev = runs[i].off + in_run;
        u32 n = runs[i].len - in_run;
        if (n > len) n = len;
        if (!(dev & (SD_SECTOR - 1)) && n >= SD_SECTOR && !((unsigned long)d & 31)) {
            n &= ~(u32)(SD_SECTOR - 1);
            if (sd_read((u32)(dev / SD_SECTOR), n / SD_SECTOR, d)) return -2;
        } else {
            u32 in = (u32)(dev & (SD_SECTOR - 1));
            u32 ns = (in + n + SD_SECTOR - 1) / SD_SECTOR;
            if (ns > BOUNCE_SECTORS) ns = BOUNCE_SECTORS;
            if (sd_read((u32)(dev / SD_SECTOR), ns, bounce)) return -2;
            if (n > ns * SD_SECTOR - in) n = ns * SD_SECTOR - in;
            memcpy(d, bounce + in, n);
        }
        d += n; off += n; len -= n;
    }
    return 0;
}
