#ifndef TAMA_ARTFILE_H
#define TAMA_ARTFILE_H
#include "save_dev.h"

#define ART_FILE_NAME "TAMAART BIN"
#define ART_MAX_RUNS  512

int art_open(const char *name11);
u32 art_size(void);
int art_read(u32 off, void *dst, u32 len);

#endif
