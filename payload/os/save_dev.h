#ifndef TAMA_SAVE_DEV_H
#define TAMA_SAVE_DEV_H
#include "base.h"

#define SD_SECTOR 2048

int sd_read(u32 sector, u32 count, void *buf);
int sd_write(u32 sector, u32 count, const void *buf);
int sd_sync(void);
u32 sd_sectors(void);
u32 sd_now_ms(void);
int sd_info(char *buf, int n);

#endif
