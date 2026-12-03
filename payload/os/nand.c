/***************************************************************************
 *             __________               __   ___.
 *   Open      \______   \ ____   ____ |  | _\_ |__   _______  ___
 *   Source     |       _//  _ \_/ ___\|  |/ /| __ \ /  _ \  \/  /
 *   Jukebox    |    |   (  <_> )  \___|    < | \_\ (  <_> > <  <
 *   Firmware   |____|_  /\____/ \___  >__|_ \|___  /\____/__/\_ \
 *                     \/            \/     \/    \/            \/
 *
 * Copyright (C) 2009 by Michael Sparmann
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
 * Ported from Rockbox firmware/target/arm/s5l8702/ipodnano3g/nand-nano3g.c
 * (GPL-2.0-or-later). Modified 2026 for GotchiPod: replaced Rockbox kernel
 * includes with rbcompat.h and removed storage-API entry points.
 */

#include "rbcompat.h"
#include "nand.h"
#include "ftl.h"

#define NAND_CMD_READ       0x00
#define NAND_CMD_READ2      0x30
#define NAND_CMD_READSTATUS 0x70
#define NAND_CMD_READID     0x90
#define NAND_CMD_RESET      0xFF
#define NAND_CMD_PROGRAM    0x80
#define NAND_CMD_PROGRAM_PLANE1 0x81
#define NAND_CMD_PROGRAM_QUEUE  0x11
#define NAND_CMD_PROGRAM2   0x10
#define NAND_CMD_ERASE      0x60
#define NAND_CMD_ERASE2     0xD0

#define NAND_STATUS_FAIL    (1 << 0)
#define NAND_STATUS_READY   (1 << 6)

#define NAND_UNIT_SIZE      2048
#define NAND_CHUNK_SIZE     512

#define NAND_TUNK1          4
#define NAND_TWP            3

#define NAND_POLL_SPINS     1000000

struct nand_chip_info
{
    uint32_t id;
    uint8_t banks;
    uint8_t mode;
    uint16_t blocks;
    uint16_t pagesperblock;
    uint16_t pagesize;
    uint16_t userblocks;
    bool validated;
};

static const struct nand_chip_info nand_chip_table[] =
{
    { 0xA514D3AD, 4,  8, 4096, 128, 2048, 3872, true  },
    { 0xA555D5AD, 4,  8, 8192, 128, 2048, 7744, true  },
    { 0xB614D5EC, 2,  8, 4096, 128, 4096, 3872, true  },
    { 0xBA94D598, 2, 12, 4096, 128, 4096, 3872, true  },
    { 0x3E94D589, 2,  3, 4096, 128, 4096, 3872, true  },
    { 0xB614D5AD, 4,  1, 4096, 128, 4096, 3872, false },
    { 0x2555D5EC, 4,  9, 8192, 128, 2048, 7744, false },
    { 0xB614D5EC, 4,  1, 4096, 128, 4096, 3872, false },
    { 0xA585D598, 2, 13, 8320, 128, 2048, 7744, false },
    { 0xA585D598, 4, 13, 8320, 128, 2048, 7744, false },
    { 0xBA94D598, 4,  1, 4096, 128, 4096, 3872, false },
    { 0x3ED5D789, 2,  2, 8192, 128, 4096, 7744, false },
    { 0xA5D5D589, 2,  4, 8192, 128, 2048, 7744, false },
    { 0xA5D5D589, 4,  2, 8192, 128, 2048, 7744, false },
    { 0xA5D5D52C, 2,  4, 8192, 128, 2048, 7744, false },
    { 0xA5D5D52C, 4,  2, 8192, 128, 2048, 7744, false },
    { 0x3E94D52C, 2,  3, 4096, 128, 4096, 3872, false },
    { 0x3ED5D72C, 2,  2, 8192, 128, 4096, 7744, false },
};
static unsigned int nand_mode_planes(unsigned int mode)
{
    return mode == 1 ? 1 : mode == 4 ? 4 : 2;
}

static unsigned int nand_mode_layout(unsigned int mode)
{
    switch (mode)
    {
    case 3: case 8:         return NAND_LAYOUT_ADJACENT;
    case 2: case 9: case 12: return NAND_LAYOUT_HALVES;
    case 4:                 return NAND_LAYOUT_BOTH;
    case 1:                 return NAND_LAYOUT_SINGLE;
    case 13:                return NAND_LAYOUT_SPLIT13;
    default:                return NAND_LAYOUT_UNKNOWN;
    }
}

static const struct nand_chip_info *nand_chip;
static uint32_t nand_id;
static unsigned int nand_banks;
static bool nand_ready = false;
static struct nand_geometry nand_geo;

const struct nand_geometry *nand_get_geometry(void)
{
    if (!nand_ready)
        return NULL;
    nand_geo.banks = nand_banks;
    nand_geo.blocks = nand_chip->blocks;
    nand_geo.pagesperblock = nand_chip->pagesperblock;
    nand_geo.planes = nand_mode_planes(nand_chip->mode);
    nand_geo.userblocks = nand_chip->userblocks;
    nand_geo.vflspares = (nand_chip->blocks - nand_chip->userblocks)
                       / nand_geo.planes - 23;
    nand_geo.twoplane = nand_chip->mode == 8;
    nand_geo.pagesize = nand_chip->pagesize;
    nand_geo.mode = nand_chip->mode;
    nand_geo.layout = nand_mode_layout(nand_chip->mode);
    nand_geo.validated = nand_chip->validated;
    return &nand_geo;
}

struct nand_ecc_acc
{
    bool flagged;
    uint32_t unk810;
    uint32_t transstat;
};

static void nand_touch(void)
{
}

static void nand_set_fmctrl0(uint32_t bank)
{
    FMCTRL0 = (NAND_TUNK1 << 16) | (NAND_TWP << 12) | FMCTRL0_UNK1
            | 1 | FMCTRL0_CE(bank);
}

static int nand_wait_reg(volatile uint32_t *reg, uint32_t bit)
{
    unsigned long spins = NAND_POLL_SPINS;
    while (spins--)
    {
        if (*reg & bit)
        {
            *reg = bit;
            return 0;
        }
    }
    return -1;
}

static int nand_wait_stat(uint32_t bit)
{
    return nand_wait_reg(&FMCSTAT, bit);
}

static int nand_wait_stat_noclear(uint32_t bit)
{
    unsigned long spins = NAND_POLL_SPINS;
    while (spins--)
        if (FMCSTAT & bit)
            return 0;
    return -1;
}

static void nand_clear_status(void)
{
    FMCSTAT = 0xffffffff;
}

static int nand_send_cmd(uint32_t cmd)
{
    FMCMD = cmd;
    return nand_wait_stat(FMCSTAT_CMDDONE);
}

static int nand_send_addr_byte(uint32_t addr)
{
    FMANUM = 0;
    FMADDR0 = addr;
    FMCTRL1 = FMCTRL1_DOTRANSADDR;
    return nand_wait_stat(FMCSTAT_ADDRDONE);
}

static int nand_send_addr_page(uint32_t page)
{
    FMANUM = 4;
    FMADDR0 = page << 16;
    FMADDR1 = (page >> 16) & 0xFF;
    FMCTRL1 = FMCTRL1_DOTRANSADDR;
    return nand_wait_stat(FMCSTAT_ADDRDONE);
}

static void nand_gpio_config(void)
{
    PCON(10) = (PCON(10) & 0xFFFF0000) | 0x00002222;
    PCON(9)  = (PCON(9)  & ~0x000F000F) | 0x00020002;
    PCON(8)  = 0x22222222;
}

static int nand_read_status(void)
{
    unsigned long timeout = USEC_TIMER + 200000;
    unsigned long spins;
    uint32_t status = 0;

    FMADDR2 = 1;
    if (nand_send_cmd(NAND_CMD_READSTATUS))
        return -1;
    do
    {
        FMCTRL1 = 0xca;
        for (spins = 10000; spins; spins--)
        {
            status = FMSYND0;
            if (status & NAND_STATUS_READY)
                break;
        }
    } while (!(status & NAND_STATUS_READY)
             && TIME_BEFORE(USEC_TIMER, timeout));
    if (!(status & NAND_STATUS_READY))
        return -1;
    FMCSTAT = FMCSTAT_STATUSREADY;
    FMCTRL1 = 0x20;
    return status & 0xff;
}

static int nand_wait_ready(void)
{
    int status = nand_read_status();

    FMADDR2 = 0;
    FMCTRL1 = 0xe0;
    return status < 0 ? NAND_ERR_READY_CMD : 0;
}

int nand_reset(uint32_t bank)
{
    clockgate_enable(CLOCKGATE_NAND, true);
    clockgate_enable(CLOCKGATE_NANDECC, true);
    nand_gpio_config();

    nand_set_fmctrl0(bank);
    if (nand_send_cmd(NAND_CMD_RESET))
        return NAND_ERR_RESET_CMD;

    udelay(5000);
    return nand_wait_ready();
}

int nand_identify(uint32_t *id, uint32_t *ext)
{
    if (nand_send_cmd(NAND_CMD_READID))
        return -1;
    if (nand_send_addr_byte(0))
        return -1;

    FMDNUM = 7;
    FMADDR2 = 1;
    FMCSTAT = FMCSTAT_TRANSDONE;
    FMCTRL1 = FMCTRL1_DOREADDATA | FMCTRL1_CLEARWFIFO | FMCTRL1_CLEARRFIFO
            | (1 << 8);
    if (nand_wait_stat_noclear(FMCSTAT_TRANSDONE))
        return -1;
    FMADDR2 = 0x100;
    FMCTRL1 = FMCTRL1_CLEARWFIFO | (1 << 8) | (1 << 9);

    *id = FMFIFO;
    if (ext)
        *ext = FMFIFO;
    nand_clear_status();
    return 0;
}

static int nand_kick_chunk(uint32_t half, uint32_t sub, uint32_t upper)
{
    FMTRANSSTAT = 0x7f;
    FMTRANS1 = 0x01000180;
    FMTRANS0 = (1 << (sub + 8)) | (upper << 16) | (1 << (half + 8)) | 1;
    return nand_wait_reg(&FMTRANSSTAT, 1 << 2);
}

static int nand_transfer_chunk(uint32_t chunk, void *dst,
                               struct nand_ecc_acc *ecc)
{
    uint32_t half  = chunk & 1;
    uint32_t upper = (chunk >> 1) & 1;
    uint32_t sub   = half + 4;

    FMADDR6 = upper ? 0x10 : 0;
    FMADDR2 = 1 << sub;
    FMDNUM = 0xf;
    FMCTRL1 = 0x32;
    if (nand_wait_stat(FMCSTAT_TRANSDONE))
        return -1;

    FMDNUM = 0x1ff;
    FMADDR2 = 1 << half;
    FMADDR6 = 0;
    FMCTRL1 = 0x22;
    if (nand_wait_stat(FMCSTAT_TRANSDONE))
        return -1;
    if (FMCSTAT & FMCSTAT_UNK27)
    {
        if (nand_kick_chunk(half, sub, upper))
            return -1;
        ecc->flagged = true;
        ecc->unk810 |= FMUNK810;
        ecc->transstat |= FMTRANSSTAT;
    }

    commit_discard_dcache_range(dst, NAND_CHUNK_SIZE);
    FMDATAW0 = (uint32_t)(intptr_t)dst;
    FMDATAW1 = 7;
    FMCTRL0 = (FMCTRL0 & ~FMCTRL0_ENABLEDMA) | FMCTRL0_AUTOXFER | 1;
    FMADDR2 = 1 << (half + 8);
    FMCTRL1 = 0x1a0;
    if (nand_wait_stat(FMCSTAT_UNK20))
        return -1;
    discard_dcache_range(dst, NAND_CHUNK_SIZE);
    return 0;
}

int nand_read_page(uint32_t bank, uint32_t page, void *databuf,
                   uint32_t *meta)
{
    struct nand_ecc_acc ecc = { false, 0, 0 };
    unsigned long spins;
    uint32_t chunk;

    if (nand_chip->pagesize != NAND_UNIT_SIZE)
    {
        struct nand_read r = { bank, page, databuf, meta, 0, 0 };

        return nand_read_pages(&r, 1) ? -1 : r.ecc;
    }

    nand_set_fmctrl0(bank);
    if (nand_send_cmd(NAND_CMD_READ))
        return -1;
    if (nand_send_addr_page(page))
        return -1;
    if (nand_send_cmd(NAND_CMD_READ2))
        return -1;
    if (nand_wait_ready())
        return -1;
    if (nand_send_cmd(NAND_CMD_READ))
        return -1;

    for (chunk = 0; chunk < 4; chunk++)
    {
        FMCSTAT = FMCSTAT_UNK27;
        if (nand_transfer_chunk(chunk,
                (uint8_t *)databuf + chunk * NAND_CHUNK_SIZE, &ecc))
            return -1;
    }

    FMUNK78 = 0x5140;
    FMUNK7C = 2;
    spins = NAND_POLL_SPINS;
    while (FMUNK7C & 2)
        if (!--spins)
            return -1;
    if (meta)
    {
        meta[0] = FMSYND5;
        meta[1] = FMSYND6;
        meta[2] = FMSYND7;
    }

    nand_clear_status();

    if (!ecc.flagged)
        return NAND_ECC_CLEAN;
    if (ecc.unk810 & 1)
        return NAND_ECC_FAILED;
    if (ecc.transstat & 0x20)
        return NAND_ECC_STATUS6;
    return NAND_ECC_CORRECTED;
}

static void nand_read_ecc_result(uint32_t *result)
{
    uint32_t ecc = FMUNK810;

    if (ecc & 1)
        *result |= 1u << 30;
    else
    {
        uint32_t count = (ecc >> 16) & 0xf;
        if (count)
            *result |= 1u << (count - 1);
    }
}

static int nand_read_loaded_page(struct nand_read *r, struct nand_read *next,
                                 bool primed, uint32_t *result)
{
    static const uint32_t bufsel[3] = { 0x102, 0x201, 0x102 };
    static const uint32_t correct[4] = { 0x1101, 0x11201, 0x21101, 0x31201 };
    uint32_t units = nand_chip->pagesize / NAND_UNIT_SIZE;
    uint32_t unit, chunk, stat;
    unsigned long spins;

    if (!primed)
    {
        FMCTRL1 = 0x100e0;
        if (nand_send_cmd(NAND_CMD_READ))
            return -1;

        FMDNUM = 0xf;
        FMADDR2 = 0x10;
        FMADDR6 = 0;
        FMCTRL1 = 0x32;
        if (nand_wait_stat(FMCSTAT_TRANSDONE))
            return -1;
        FMDNUM = 0x1ff;
        FMADDR2 = 1;
        FMCTRL1 = 0xe2;
        if (nand_wait_stat(FMCSTAT_TRANSDONE))
            return -1;

        FMCTRL0 |= FMCTRL0_AUTOXFER;
        FMDATAW0 = (uint32_t)(intptr_t)r->buf;
    }

    for (unit = 0; unit < units; unit++)
    {
        if (unit)
        {
            FMDNUM = 0xf;
            FMADDR2 = 0x10;
            FMADDR6 = 0;
            FMCTRL1 = 0x32;
            if (nand_wait_stat(FMCSTAT_TRANSDONE))
                return -1;
            FMADDR2 = 0x201;
            FMDNUM = 0x1ff;
            FMCTRL1 = 0xe2;
            FMTRANSSTAT = 0x1ff;
            FMTRANS1 = 0x180;
            FMTRANS0 = correct[3];
            if (nand_wait_reg(&FMTRANSSTAT, 1))
                return -1;
            nand_read_ecc_result(result);
            FMCTRL1 = 0x100;
            if (nand_wait_stat(FMCSTAT_UNK20))
                return -1;
            FMDATAW0 = (uint32_t)(intptr_t)r->buf + unit * NAND_UNIT_SIZE;
            if (nand_wait_stat(FMCSTAT_TRANSDONE))
                return -1;
        }

        for (chunk = 0; chunk < 3; chunk++)
        {
            FMDNUM = 0xf;
            FMADDR2 = 0x10;
            FMADDR6 = (chunk + 1) << 4;
            FMCTRL1 = 0x32;
            if (nand_wait_stat(FMCSTAT_TRANSDONE))
                return -1;
            FMADDR2 = bufsel[chunk];
            FMDNUM = 0x1ff;
            FMCTRL1 = 0xe2;

            FMTRANSSTAT = 0x1ff;
            FMTRANS1 = 0x180;
            FMTRANS0 = correct[chunk];
            if (nand_wait_reg(&FMTRANSSTAT, 1))
                return -1;
            nand_read_ecc_result(result);
            FMCTRL1 = 0x100;
            if (nand_wait_stat(FMCSTAT_UNK20)
                || nand_wait_stat(FMCSTAT_TRANSDONE))
                return -1;
        }
    }

    stat = FMCSTAT & FMCSTAT_UNK27;
    FMCSTAT = FMCSTAT_UNK27;
    if (!stat)
        *result |= 1u << 29;
    FMTRANSSTAT = 0x1ff;
    FMTRANS1 = 0x180;
    FMTRANS0 = correct[3];

    if (next)
    {
        FMCTRL0 = (FMCTRL0 & ~FMCTRL0_CE_MASK) | FMCTRL0_CE(next->bank);
        FMADDR2 = 1;
        if (nand_send_cmd(NAND_CMD_READSTATUS))
            return -1;
        FMCTRL1 = 0xca;
        if (nand_wait_stat(FMCSTAT_STATUSREADY))
            return -1;
        FMCTRL1 = 0x20;
    }
    if (nand_wait_reg(&FMTRANSSTAT, 1))
        return -1;
    nand_read_ecc_result(result);

    if (!next)
    {
        FMDATAW1 = 7;
        FMADDR2 = 0x200;
        FMDNUM = 0x1ff;
        FMCTRL1 = 0x1e0;
        if (nand_wait_stat(FMCSTAT_UNK20))
            return -1;
    }

    FMUNK78 = 0x3210;
    FMUNK7C = 2;
    spins = NAND_POLL_SPINS;
    while (FMUNK7C & 2)
        if (!--spins)
            return -1;
    if (r->meta)
    {
        r->meta[0] = FMSYND5;
        r->meta[1] = FMSYND6;
        r->meta[2] = FMSYND7;
    }

    if (next)
    {
        FMCTRL1 = 0x100e0;
        if (nand_send_cmd(NAND_CMD_READ))
            return -1;
        FMDNUM = 0xf;
        FMADDR2 = 0x10;
        FMADDR6 = 0;
        FMCTRL1 = 0x32;
        if (nand_wait_stat(FMCSTAT_TRANSDONE))
            return -1;
        FMADDR2 = 0x201;
        FMDNUM = 0x1ff;
        FMCTRL1 = 0xe2;
        FMCTRL1 = 0x100;
        if (nand_wait_stat(FMCSTAT_UNK20))
            return -1;
        FMDATAW0 = (uint32_t)(intptr_t)next->buf;
        if (nand_wait_stat(FMCSTAT_TRANSDONE))
            return -1;
    }
    return 0;
}

int nand_read_pages(struct nand_read *r, unsigned int n)
{
    unsigned int first, end, i;
    uint32_t used;
    int status;

    if (!nand_ready || !n)
        return -1;
    for (i = 0; i < n; i++)
    {
        if (r[i].bank >= nand_banks
            || r[i].page >= (uint32_t)nand_chip->blocks
                            * nand_chip->pagesperblock)
            return -1;
        commit_discard_dcache_range(r[i].buf, nand_chip->pagesize);
        r[i].ecc = NAND_ECC_FAILED;
    }

    FMCTRL1 = 0x0ff3f8e0;
    FMCSTAT = 0x0ff00ffe;
    FMCTRL0 = (NAND_TUNK1 << 16) | (NAND_TWP << 12) | FMCTRL0_UNK1 | 1;

    for (first = 0; first < n; first = end)
    {
        used = 0;
        for (end = first; end < n && !(used & (1u << r[end].bank)); end++)
            used |= 1u << r[end].bank;

        for (i = first; i < end; i++)
        {
            FMCTRL0 = (FMCTRL0 & ~FMCTRL0_CE_MASK) | FMCTRL0_CE(r[i].bank);
            if (nand_send_cmd(NAND_CMD_READ)
                || nand_send_addr_page(r[i].page)
                || nand_send_cmd(NAND_CMD_READ2))
                goto fail;
        }

        for (i = first; i < end; i++)
        {
            uint32_t result = 0;

            if (i == first)
                FMCTRL0 = (FMCTRL0 & ~FMCTRL0_CE_MASK)
                        | FMCTRL0_CE(r[i].bank);
            status = i == first ? nand_read_status() : NAND_STATUS_READY;
            if (status < 0
                || nand_read_loaded_page(&r[i], i + 1 < end ? &r[i + 1] : NULL,
                                         i != first, &result))
                goto fail;
            r[i].result = result;
            r[i].ecc = (result & (1u << 30)) ? NAND_ECC_FAILED
                     : (result & 0xff) ? NAND_ECC_CORRECTED
                     : NAND_ECC_CLEAN;
            discard_dcache_range(r[i].buf, nand_chip->pagesize);
        }
        FMCTRL0 &= ~FMCTRL0_AUTOXFER;
        FMCTRL0 &= ~FMCTRL0_CE_MASK;
    }
    return 0;

fail:
    FMCTRL0 &= ~FMCTRL0_AUTOXFER;
    nand_clear_status();
    return -1;
}

static int nand_finish(int status)
{
    nand_clear_status();
    if (status < 0)
        return -1;
    return (status & NAND_STATUS_FAIL) ? NAND_OP_FAILED : 0;
}

int nand_erase_block(uint32_t bank, uint32_t block)
{
    if (!nand_ready || bank >= nand_banks || block >= nand_chip->blocks)
        return -1;

    FMCTRL1 = 0x0ff3f8e0;
    FMCSTAT = 0x0ff00ffe;
    nand_set_fmctrl0(bank);
    if (nand_send_cmd(NAND_CMD_ERASE))
        return nand_finish(-1);
    FMANUM = 2;
    FMADDR0 = block * nand_chip->pagesperblock;
    FMCTRL1 = FMCTRL1_DOTRANSADDR;
    if (nand_wait_stat(FMCSTAT_ADDRDONE))
        return nand_finish(-1);
    if (nand_send_cmd(NAND_CMD_ERASE2))
        return nand_finish(-1);
    return nand_finish(nand_read_status());
}

static int nand_load_spare(const uint32_t *meta)
{
    unsigned long spins = NAND_POLL_SPINS;

    FMSYND5 = meta[0];
    FMSYND6 = meta[1];
    FMSYND7 = meta[2];
    FMUNK78 = 0x3210;
    FMUNK7C = 1;
    while (FMUNK7C & 1)
        if (!--spins)
            return -1;
    return nand_wait_stat(FMCSTAT_UNK20);
}

static void nand_encode(uint32_t cmd)
{
    FMTRANSSTAT = 0x1ff;
    FMTRANS1 = 0x180;
    FMTRANS0 = cmd;
}

static int nand_run_status(uint32_t bank)
{
    FMCTRL0 = (FMCTRL0 & ~FMCTRL0_CE_MASK) | FMCTRL0_CE(bank);
    return nand_read_status();
}

int nand_write_pages(const struct nand_write *w, unsigned int n,
                     bool two_plane, uint32_t *failbank)
{
    static const uint32_t encode[4] = { 0x01102, 0x11202, 0x21102, 0x31202 };
    static const uint32_t bufsel[4] = { 0x102, 0x201, 0x102, 0x201 };
    uint32_t chunks = nand_chip->pagesize / NAND_CHUNK_SIZE;
    uint32_t used, bank, i, chunk;
    int status;

    if (!nand_ready || !n || (two_plane && (n & 1)))
        return -1;
    for (i = 0; i < n; i++)
    {
        if (w[i].bank >= nand_banks
            || w[i].page >= (uint32_t)nand_chip->blocks
                            * nand_chip->pagesperblock)
            return -1;
        commit_dcache_range(w[i].buf, nand_chip->pagesize);
    }

    FMCTRL1 = 0x0ff3f8e0;
    FMCSTAT = 0x0ff00ffe;
    FMCTRL0 = (NAND_TUNK1 << 16) | (NAND_TWP << 12) | FMCTRL0_UNK1 | 1;
    FMCTRL0 = (FMCTRL0 & ~FMCTRL0_CE_MASK) | FMCTRL0_CE(w[0].bank);
    used = 1 << w[0].bank;

    FMDATAW0 = (uint32_t)(intptr_t)w[0].buf;
    FMCTRL0 |= FMCTRL0_AUTOXFER;
    FMDNUM = 0x1ff;
    FMADDR2 = 1;
    FMCTRL1 = 0x2e0;
    if (nand_load_spare(w[0].meta))
        goto fail;
    nand_encode(encode[0]);

    for (i = 0; i < n; i++)
    {
        bool plane1 = two_plane && (i & 1);
        bool last = i + 1 == n;

        if (nand_send_cmd(plane1 ? NAND_CMD_PROGRAM_PLANE1 : NAND_CMD_PROGRAM)
            || nand_send_addr_page(w[i].page)
            || nand_wait_reg(&FMTRANSSTAT, 1 << 0))
            goto fail;

        for (chunk = 0; chunk < chunks; chunk++)
        {
            bool pageend = chunk + 1 == chunks;

            if (pageend && last)
                FMCTRL0 &= ~FMCTRL0_AUTOXFER;

            FMDNUM = 0xf;
            FMADDR2 = 0x1000;
            FMADDR7 = (chunk % 4) << 4;
            FMCTRL1 = 0x34;
            if (pageend && !last)
                FMDATAW0 = (uint32_t)(intptr_t)w[i + 1].buf;
            else if (chunk % 4 == 3 && !pageend)
                FMDATAW0 = (uint32_t)(intptr_t)w[i].buf
                         + (chunk + 1) * NAND_CHUNK_SIZE;
            if (nand_wait_stat(FMCSTAT_TRANSDONE))
                goto fail;

            if (pageend && last)
            {
                FMDATAW1 = 7;
                FMADDR2 = 0x200;
                FMDNUM = 0x1ff;
                FMCTRL1 = 0xe4;
                if (nand_wait_stat(FMCSTAT_TRANSDONE))
                    goto fail;
                break;
            }
            FMADDR2 = bufsel[chunk % 4];
            FMDNUM = 0x1ff;
            FMCTRL1 = 0x2e4;
            if (pageend)
            {
                if (nand_load_spare(w[i + 1].meta))
                    goto fail;
                nand_encode(encode[0]);
                if (nand_wait_stat(FMCSTAT_TRANSDONE))
                    goto fail;
                break;
            }
            if (nand_wait_stat(FMCSTAT_UNK20))
                goto fail;
            nand_encode(encode[(chunk + 1) % 4]);
            if (nand_wait_reg(&FMTRANSSTAT, 1 << 0)
                || nand_wait_stat(FMCSTAT_TRANSDONE))
                goto fail;
        }

        if (nand_send_cmd(two_plane && !plane1 ? NAND_CMD_PROGRAM_QUEUE
                                               : NAND_CMD_PROGRAM2))
            goto fail;
        if (last)
            break;

        bank = w[i + 1].bank;
        FMCTRL0 = (FMCTRL0 & ~FMCTRL0_CE_MASK) | FMCTRL0_CE(bank);
        if (used & (1 << bank))
        {
            status = nand_read_status();
            if (status < 0)
                goto fail;
            if (status & NAND_STATUS_FAIL)
                goto failed;
        }
        used |= 1 << bank;
    }

    for (bank = 0; bank < NAND_MAX_BANKS; bank++)
    {
        if (!(used & (1 << bank)))
            continue;
        status = nand_run_status(bank);
        if (status < 0)
            goto fail;
        if (status & NAND_STATUS_FAIL)
            goto failed;
    }
    FMCTRL0 &= ~FMCTRL0_CE_MASK;
    nand_clear_status();
    return 0;

failed:
    if (failbank)
        *failbank = __builtin_ctz(FMCTRL0 & 0x1fe) - 1;
    FMCTRL0 &= ~FMCTRL0_AUTOXFER;
    nand_clear_status();
    return NAND_OP_FAILED;

fail:
    if (failbank)
        *failbank = __builtin_ctz(FMCTRL0 & 0x1fe) - 1;
    FMCTRL0 &= ~FMCTRL0_AUTOXFER;
    return nand_finish(-1);
}

int nand_write_page(uint32_t bank, uint32_t page, const void *databuf,
                    const uint32_t *meta)
{
    struct nand_write w = { bank, page, databuf, meta };

    return nand_write_pages(&w, 1, false, NULL);
}

uint32_t nand_get_id(void)
{
    return nand_id;
}

unsigned int nand_get_bank_count(void)
{
    return nand_banks;
}

static int nand_init_chip(void)
{
    uint32_t bank, id;
    unsigned int i;
    int rc;

    nand_ready = false;
    nand_banks = 0;
    nand_chip = NULL;

    rc = nand_reset(0);
    if (rc)
    {
        logf("nand: reset failed (%d)", rc);
        return rc;
    }
    if (nand_identify(&id, NULL))
    {
        logf("nand: identify failed");
        return NAND_ERR_IDENTIFY;
    }
    nand_id = id;

    nand_banks = 1;
    for (bank = 1; bank < NAND_MAX_BANKS; bank++)
    {
        if (nand_reset(bank) || nand_identify(&id, NULL)
            || !id || id == 0xffffffff)
            continue;
        if (id != nand_id || bank != nand_banks)
        {
            logf("nand: bank %lu answers %08lx", (unsigned long)bank,
                 (unsigned long)id);
            return NAND_ERR_MIXED;
        }
        nand_banks++;
    }

    for (i = 0; i < ARRAYLEN(nand_chip_table); i++)
        if (nand_chip_table[i].id == nand_id
            && nand_chip_table[i].banks == nand_banks)
            nand_chip = &nand_chip_table[i];
    if (!nand_chip)
    {
        logf("nand: chip %08lx x %u is not supported", (unsigned long)nand_id,
             nand_banks);
        return NAND_ERR_UNSUPPORTED;
    }

    nand_ready = true;
    nand_touch();

    rc = ftl_init();
    if (rc)
    {
        logf("nand: FTL mount failed (%d)", rc);
        nand_ready = false;
        return NAND_ERR_FTL + rc;
    }
    return 0;
}

int nand_init(void)
{
    return nand_init_chip();
}
