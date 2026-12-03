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
 * firmware/target/arm/s5l8700/ipodnano2g/ftl-target.h.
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
 * Adapted from Rockbox firmware/target/arm/s5l8702/ipodnano3g/ftl-nano3g.h
 * (GPL-2.0-or-later). Modified 2026 for GotchiPod.
 */

#ifndef __FTL_TARGET_H__
#define __FTL_TARGET_H__

#include <stdint.h>
#include <stdbool.h>

int ftl_init(void);

int ftl_read(uint32_t sector, uint32_t count, void *buffer);

int ftl_write(uint32_t sector, uint32_t count, const void *buffer);

int ftl_sync(void);

uint32_t ftl_num_sectors(void);

bool ftl_readonly_mount(void);

void ftl_set_write_allowed(bool allowed);

struct ftl_info
{
    bool mounted, writable, restored;
    uint32_t superblocks, logblocks, sbpages, pagesize;
    uint32_t freecount, openlogs;
};
void ftl_mount_info(struct ftl_info *i);

#endif
