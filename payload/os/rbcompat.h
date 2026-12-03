#ifndef TAMA_RBCOMPAT_H
#define TAMA_RBCOMPAT_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef TAMA_HOST
#include <string.h>
#else
void *memcpy(void *d, const void *s, unsigned n);
void *memset(void *d, int c, unsigned n);
void *memmove(void *d, const void *s, unsigned n);
int memcmp(const void *a, const void *b, unsigned n);
#endif

#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#define ARRAYLEN(a) (sizeof(a) / sizeof((a)[0]))
#define TIME_AFTER(a, b) ((long)(b) - (long)(a) < 0)
#define TIME_BEFORE(a, b) TIME_AFTER(b, a)

#define STORAGE_ALIGN_ATTR __attribute__((aligned(32)))

void rb_logf(const char *fmt, ...);
void rb_panicf(const char *fmt, ...);
#define logf(...) rb_logf(__VA_ARGS__)
#define panicf(...) rb_panicf(__VA_ARGS__)

struct mutex { int unused; };
static inline void mutex_init(struct mutex *m) { (void)m; }
static inline void mutex_lock(struct mutex *m) { (void)m; }
static inline void mutex_unlock(struct mutex *m) { (void)m; }

#ifndef TAMA_HOST
#include "../runtime.h"
#include "../soc.h"

typedef volatile uint32_t *REG32_PTR_T;

#define FMC_BASE 0x38a00000
#define FMCTRL0                 (*(REG32_PTR_T)(FMC_BASE + 0x0000))
#define FMCTRL1                 (*(REG32_PTR_T)(FMC_BASE + 0x0004))
#define FMCMD                   (*(REG32_PTR_T)(FMC_BASE + 0x0008))
#define FMADDR0                 (*(REG32_PTR_T)(FMC_BASE + 0x000C))
#define FMADDR1                 (*(REG32_PTR_T)(FMC_BASE + 0x0010))
#define FMADDR2                 (*(REG32_PTR_T)(FMC_BASE + 0x0014))
#define FMADDR3                 (*(REG32_PTR_T)(FMC_BASE + 0x0018))
#define FMADDR4                 (*(REG32_PTR_T)(FMC_BASE + 0x001C))
#define FMADDR5                 (*(REG32_PTR_T)(FMC_BASE + 0x0020))
#define FMADDR6                 (*(REG32_PTR_T)(FMC_BASE + 0x0024))
#define FMADDR7                 (*(REG32_PTR_T)(FMC_BASE + 0x0028))
#define FMANUM                  (*(REG32_PTR_T)(FMC_BASE + 0x002C))
#define FMDNUM                  (*(REG32_PTR_T)(FMC_BASE + 0x0030))
#define FMDATAW0                (*(REG32_PTR_T)(FMC_BASE + 0x0034))
#define FMDATAW1                (*(REG32_PTR_T)(FMC_BASE + 0x0038))
#define FMCSTAT                 (*(REG32_PTR_T)(FMC_BASE + 0x0048))
#define FMSYND0                 (*(REG32_PTR_T)(FMC_BASE + 0x004C))
#define FMSYND5                 (*(REG32_PTR_T)(FMC_BASE + 0x0060))
#define FMSYND6                 (*(REG32_PTR_T)(FMC_BASE + 0x0064))
#define FMSYND7                 (*(REG32_PTR_T)(FMC_BASE + 0x0068))
#define FMFIFO                  (*(REG32_PTR_T)(FMC_BASE + 0x0080))
#define FMUNK78                 (*(REG32_PTR_T)(FMC_BASE + 0x0078))
#define FMUNK7C                 (*(REG32_PTR_T)(FMC_BASE + 0x007C))
#define FMTRANS0                (*(REG32_PTR_T)(FMC_BASE + 0x080C))
#define FMUNK810                (*(REG32_PTR_T)(FMC_BASE + 0x0810))
#define FMTRANS1                (*(REG32_PTR_T)(FMC_BASE + 0x0814))
#define FMTRANSSTAT             (*(REG32_PTR_T)(FMC_BASE + 0x0840))

#define FMCTRL0_CE(bank)        (1 << ((bank) + 1))
#define FMCTRL0_CE_MASK         (0xff << 1)
#define FMCTRL0_ENABLEDMA       (1 << 10)
#define FMCTRL0_UNK1            (1 << 11)
#define FMCTRL0_AUTOXFER        (1 << 24)
#define FMCTRL1_DOTRANSADDR     (1 << 0)
#define FMCTRL1_DOREADDATA      (1 << 1)
#define FMCTRL1_DOWRITEDATA     (1 << 2)
#define FMCTRL1_CLEARWFIFO      (1 << 6)
#define FMCTRL1_CLEARRFIFO      (1 << 7)
#define FMCSTAT_RBBDONE         (1 << 0)
#define FMCSTAT_CMDDONE         (1 << 1)
#define FMCSTAT_ADDRDONE        (1 << 2)
#define FMCSTAT_TRANSDONE       (1 << 3)
#define FMCSTAT_UNK20           (1 << 20)
#define FMCSTAT_STATUSREADY     (1 << 23)
#define FMCSTAT_UNK27           (1 << 27)

#define CLOCKGATE_NAND      8
#define CLOCKGATE_NANDECC   12
#define PCON(i)             (*(REG32_PTR_T)(GPIO_BASE + ((i) << 5)))

#define USEC_TIMER          REG(TIMER_USEC)

static inline void udelay(unsigned long us)
{
    u32 start = REG(TIMER_USEC);
    unsigned long guard = us * 4000ul + 100000ul;
    while ((u32)(REG(TIMER_USEC) - start) < us && guard--)
        __asm__ volatile("");
}

static inline void commit_dcache_range(const void *base, unsigned int size)
{
    uintptr_t a = (uintptr_t)base & ~31u, end = (uintptr_t)base + size;
    for (; a < end; a += 32)
        __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" :: "r"(a) : "memory");
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4" :: "r"(0) : "memory");
}

static inline void commit_discard_dcache_range(const void *base, unsigned int size)
{
    uintptr_t a = (uintptr_t)base & ~31u, end = (uintptr_t)base + size;
    for (; a < end; a += 32)
        __asm__ volatile("mcr p15, 0, %0, c7, c14, 1" :: "r"(a) : "memory");
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4" :: "r"(0) : "memory");
}

static inline void discard_dcache_range(const void *base, unsigned int size)
{
    uintptr_t a = (uintptr_t)base, end = a + size;
    if (end <= a)
        return;
    if (a & 31u) {
        a &= ~31u;
        __asm__ volatile("mcr p15, 0, %0, c7, c14, 1" :: "r"(a) : "memory");
        a += 32;
    }
    if (end & 31u) {
        end &= ~31u;
        __asm__ volatile("mcr p15, 0, %0, c7, c14, 1" :: "r"(end) : "memory");
    }
    for (; a < end; a += 32)
        __asm__ volatile("mcr p15, 0, %0, c7, c6, 1" :: "r"(a) : "memory");
}
#endif

#endif
