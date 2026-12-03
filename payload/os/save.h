#ifndef TAMA_SAVE_H
#define TAMA_SAVE_H
#include "game.h"

#define SAVE_MAX 3072
#define SAVE_ESSENTIALS_SIZE 32

int save_pack(u8 *buf, int max);
int save_unpack(const u8 *buf, int n);

int save_pack_essentials(u8 out[SAVE_ESSENTIALS_SIZE]);
int save_unpack_essentials(const u8 *in, int n);

u16 save_crc16(const u8 *p, int n);

#endif
