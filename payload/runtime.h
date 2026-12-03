#ifndef TAMA_RUNTIME_H
#define TAMA_RUNTIME_H

typedef unsigned char      u8;
typedef unsigned short     u16;
typedef unsigned int       u32;
typedef signed int         s32;

#define REG(addr)   (*(volatile u32 *)(addr))
#define REG16(addr) (*(volatile u16 *)(addr))

#define MAYBE_UNUSED __attribute__((unused))

static inline void barrier(void) { __asm__ volatile ("" ::: "memory"); }

#define LOOPS_PER_MS 100000u

static volatile u32 *runtime_usec_reg;

static inline void delay_loops(u32 n) {
    while (n--) __asm__ volatile ("nop");
}

static inline void delay_us(u32 us) {
    if (runtime_usec_reg) {
        u32 start = *runtime_usec_reg;
        while ((u32)(*runtime_usec_reg - start) < us)
            __asm__ volatile ("");
        return;
    }
    delay_loops(us * (LOOPS_PER_MS / 1000u));
}

static inline void delay_ms(u32 ms) {
    if (runtime_usec_reg) {
        while (ms--) delay_us(1000u);
        return;
    }
    delay_loops(ms * LOOPS_PER_MS);
}

static inline u32 min_u32(u32 a, u32 b) { return a < b ? a : b; }

#endif
