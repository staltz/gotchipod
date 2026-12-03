/***************************************************************************
 *             __________               __   ___.
 *   Open      \______   \ ____   ____ |  | _\_ |__   _______  ___
 *   Source     |       _//  _ \_/ ___\|  |/ /| __ \ /  _ \  \/  /
 *   Jukebox    |    |   (  <_> )  \___|    < | \_\ (  <_> > <  <
 *   Firmware   |____|_  /\____/ \___  >__|_ \|___  /\____/__/\_ \
 *                     \/            \/     \/    \/            \/
 *
 * Copyright (C) 2009 by Michael Sparmann
 *
 * Interface modelled on
 * firmware/target/arm/s5l8700/ipodnano2g/nand-target.h.
 *
 * Copyright (C) 2026 by Andrew Rice
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This software is distributed on an "AS IS" basis, WITHOUT WARRANTY OF ANY
 * KIND, either express or implied.
 *
 ****************************************************************************/
/*
 * Adapted from Rockbox firmware/target/arm/s5l8702/ipodnano3g/nand-nano3g.h
 * (GPL-2.0-or-later). Modified 2026 for GotchiPod.
 */

#ifndef __NAND_TARGET_H__
#define __NAND_TARGET_H__

#include <stdint.h>
#include <stdbool.h>

#define NAND_PAGE_SIZE      2048
#define NAND_MAX_PAGE_SIZE  4096

#define NAND_MAX_BANKS      4

#define NAND_ECC_CLEAN      0
#define NAND_ECC_CORRECTED  1
#define NAND_ECC_FAILED     3
#define NAND_ECC_STATUS6    6

#define NAND_META_WORDS     3

#define NAND_LAYOUT_UNKNOWN     0
#define NAND_LAYOUT_SINGLE      1
#define NAND_LAYOUT_ADJACENT    2
#define NAND_LAYOUT_HALVES      3
#define NAND_LAYOUT_BOTH        4
#define NAND_LAYOUT_SPLIT13     5

struct nand_geometry
{
    unsigned int banks;
    unsigned int blocks;
    unsigned int pagesperblock;
    unsigned int planes;
    unsigned int userblocks;
    unsigned int vflspares;
    bool twoplane;
    unsigned int pagesize;
    unsigned int mode;
    unsigned int layout;
    bool validated;
};

int nand_reset(uint32_t bank);

int nand_identify(uint32_t *id, uint32_t *ext);

int nand_read_page(uint32_t bank, uint32_t page, void *databuf,
                   uint32_t *meta);

struct nand_read
{
    uint32_t bank;
    uint32_t page;
    void *buf;
    uint32_t *meta;
    int ecc;
    uint32_t result;
};

int nand_read_pages(struct nand_read *r, unsigned int n);

#define NAND_OP_FAILED      (-2)
int nand_erase_block(uint32_t bank, uint32_t block);
int nand_write_page(uint32_t bank, uint32_t page, const void *databuf,
                    const uint32_t *meta);

struct nand_write
{
    uint32_t bank;
    uint32_t page;
    const void *buf;
    const uint32_t *meta;
};

int nand_write_pages(const struct nand_write *w, unsigned int n,
                     bool two_plane, uint32_t *failbank);

int nand_init(void);

enum nand_init_result
{
    NAND_ERR_RESET_CMD   = -1,
    NAND_ERR_IDENTIFY    = -2,
    NAND_ERR_READY_CMD   = -3,
    NAND_ERR_UNSUPPORTED = -5,
    NAND_ERR_MIXED       = -6,
    NAND_ERR_FTL         = -100,
};

uint32_t nand_get_id(void);

unsigned int nand_get_bank_count(void);

const struct nand_geometry *nand_get_geometry(void);

#endif
