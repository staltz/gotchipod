#include "../../payload/os/rbcompat.h"
#include "../../payload/os/nand.h"
#include "../../payload/os/ftl.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>

struct chip { uint32_t id; uint8_t banks, mode; uint16_t blocks, ppb, pagesize, userblocks; bool validated; };
static const struct chip chips[] = {
    { 0xA514D3AD, 4, 8, 4096, 128, 2048, 3872, true  },
    { 0xB614D5EC, 2, 8, 4096, 128, 4096, 3872, true  },
    { 0xBA94D598, 2, 12, 4096, 128, 4096, 3872, true },
    { 0x3E94D52C, 2, 3, 4096, 128, 4096, 3872, false },
};

struct shared {
    uint64_t ops, progs, erases;
    uint64_t fail_at;
    int torn;
    int violations;
    int cut_mode;
};

static struct shared *sh;
static uint8_t *state;
static uint8_t *data;
static uint32_t *metas;
static uint16_t *lastprog;
static const struct chip *chip;
static struct nand_geometry geo;
static size_t npages, pagesz;
static uint32_t nbanks;
static bool ready;

static void *map(const char *dir, const char *name, size_t size)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    int fd = open(path, O_RDWR | O_CREAT, 0644);
    if (fd < 0 || ftruncate(fd, (off_t)size)) { perror(path); exit(2); }
    void *p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (p == MAP_FAILED) { perror("mmap"); exit(2); }
    close(fd);
    return p;
}

int mock_attach(const char *dir, int chip_index)
{
    chip = &chips[chip_index];
    nbanks = chip->banks;
    pagesz = chip->pagesize;
    npages = (size_t)chip->banks * chip->blocks * chip->ppb;
    sh = map(dir, "shared", 4096);
    state = map(dir, "state", npages);
    data = map(dir, "data", npages * pagesz);
    metas = map(dir, "meta", npages * 12);
    lastprog = map(dir, "lastprog", (size_t)chip->banks * chip->blocks * 2);
    return 0;
}

struct shared *mock_shared(void) { return sh; }

static size_t pidx(uint32_t bank, uint32_t page)
{
    return (size_t)bank * chip->blocks * chip->ppb + page;
}

static void cut(void)
{
    msync(sh, 4096, MS_SYNC);
    fprintf(stderr, "[power cut at op %llu]\n", (unsigned long long)sh->ops);
    _exit(77);
}

int nand_erase_block(uint32_t bank, uint32_t block)
{
    if (!ready || bank >= nbanks || block >= chip->blocks) return -1;
    sh->ops++; sh->erases++;
    if (sh->fail_at && sh->ops == sh->fail_at && !sh->cut_mode) cut();
    size_t first = pidx(bank, block * chip->ppb);
    memset(state + first, 0, chip->ppb);
    lastprog[(size_t)bank * chip->blocks + block] = 0;
    if (sh->fail_at && sh->ops == sh->fail_at) cut();
    return 0;
}

static int program(uint32_t bank, uint32_t page, const void *buf, const uint32_t *meta)
{
    if (bank >= nbanks || page >= (uint32_t)chip->blocks * chip->ppb) return -1;
    size_t i = pidx(bank, page);
    uint32_t block = page / chip->ppb, pg = page % chip->ppb;
    uint16_t *lp = &lastprog[(size_t)bank * chip->blocks + block];
    sh->ops++; sh->progs++;
    if (state[i] != 0) {
        fprintf(stderr, "MOCK VIOLATION: program of non-erased page bank %u block %u page %u\n", bank, block, pg);
        sh->violations++;
    } else if (pg < *lp) {
        fprintf(stderr, "MOCK VIOLATION: out-of-order program bank %u block %u page %u after %u\n", bank, block, pg, *lp - 1);
        sh->violations++;
    }
    if (sh->fail_at && sh->ops == sh->fail_at && !sh->cut_mode) {
        if (sh->torn) {
            memset(data + i * pagesz, 0xA5, pagesz);
            state[i] = 2;
            *lp = (uint16_t)(pg + 1);
        }
        cut();
    }
    memcpy(data + i * pagesz, buf, pagesz);
    memcpy(metas + i * 3, meta, 12);
    state[i] = 1;
    if (pg + 1 > *lp) *lp = (uint16_t)(pg + 1);
    if (sh->fail_at && sh->ops == sh->fail_at) cut();
    return 0;
}

int nand_write_page(uint32_t bank, uint32_t page, const void *databuf, const uint32_t *meta)
{
    return program(bank, page, databuf, meta);
}

int nand_write_pages(const struct nand_write *w, unsigned int n, bool two_plane, uint32_t *failbank)
{
    (void)failbank;
    if (!ready || !n || (two_plane && (n & 1))) return -1;
    for (unsigned i = 0; i < n; i++) {
        int rc = program(w[i].bank, w[i].page, w[i].buf, w[i].meta);
        if (rc) return rc;
    }
    return 0;
}

int nand_read_page(uint32_t bank, uint32_t page, void *databuf, uint32_t *meta)
{
    if (!ready || bank >= nbanks || page >= (uint32_t)chip->blocks * chip->ppb) return -1;
    size_t i = pidx(bank, page);
    if (state[i] == 0) {
        memset(databuf, 0xff, pagesz);
        if (meta) meta[0] = meta[1] = meta[2] = 0xffffffff;
        return NAND_ECC_CLEAN;
    }
    memcpy(databuf, data + i * pagesz, pagesz);
    if (meta) memcpy(meta, metas + i * 3, 12);
    return state[i] == 2 ? NAND_ECC_FAILED : NAND_ECC_CORRECTED;
}

int nand_read_pages(struct nand_read *r, unsigned int n)
{
    if (!ready || !n) return -1;
    for (unsigned i = 0; i < n; i++) {
        r[i].ecc = nand_read_page(r[i].bank, r[i].page, r[i].buf, r[i].meta);
        if (r[i].ecc < 0) return -1;
        r[i].result = r[i].ecc == NAND_ECC_FAILED ? (1u << 30) : 0;
    }
    return 0;
}

uint32_t nand_get_id(void) { return chip ? chip->id : 0; }
unsigned int nand_get_bank_count(void) { return nbanks; }

const struct nand_geometry *nand_get_geometry(void)
{
    if (!ready) return NULL;
    geo.banks = nbanks;
    geo.blocks = chip->blocks;
    geo.pagesperblock = chip->ppb;
    geo.planes = chip->mode == 1 ? 1 : chip->mode == 4 ? 4 : 2;
    geo.userblocks = chip->userblocks;
    geo.vflspares = (chip->blocks - chip->userblocks) / geo.planes - 23;
    geo.twoplane = chip->mode == 8;
    geo.pagesize = chip->pagesize;
    geo.mode = chip->mode;
    switch (chip->mode) {
    case 3: case 8: geo.layout = NAND_LAYOUT_ADJACENT; break;
    case 2: case 9: case 12: geo.layout = NAND_LAYOUT_HALVES; break;
    case 4: geo.layout = NAND_LAYOUT_BOTH; break;
    case 1: geo.layout = NAND_LAYOUT_SINGLE; break;
    default: geo.layout = NAND_LAYOUT_UNKNOWN;
    }
    geo.validated = chip->validated || getenv("MOCK_VALIDATED");
    return &geo;
}

int nand_init(void)
{
    ready = true;
    int rc = ftl_init();
    if (rc) { ready = false; return NAND_ERR_FTL + rc; }
    return 0;
}

void mock_ready(void) { ready = true; }
