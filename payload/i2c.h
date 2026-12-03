#ifndef TAMA_I2C_H
#define TAMA_I2C_H

#include "runtime.h"
#include "soc.h"

#define I2C_LIMIT 100000u

static int i2c_ready(void) {
    for (u32 i = 0; i < I2C_LIMIT; i++)
        if (REG(IICUNK10) == 0) return 1;
    return 0;
}

static int i2c_done(void) {
    for (u32 i = 0; i < I2C_LIMIT; i++) {
        u32 stat2 = REG(IICSTA2);
        if ((REG(IICSTAT) & 0x20) == 0 || (stat2 & 0x2100)) {
            REG(IICSTA2) = 0x2100;
            return 1;
        }
        if (!i2c_ready()) return 0;
    }
    return 0;
}

static int i2c_init(void) {
    clockgate_enable(CLOCKGATE_GPIO, 1);

    REG(CLK_PLLMODE) &= ~(1u << 8);
    REG16(CLK_CG16_RTIME) = (u16)(
        (0 << 15) |
        (CG16_SEL_OSC << 12) |
        (0 << 4) |
        (0 << 0)
    );
    barrier();

    REG(GPIO_PCON(3)) = PCON3_I2C_MUX(REG(GPIO_PCON(3)));
    clockgate_enable(CLOCKGATE_I2C0, 1);

    if (!i2c_ready()) return 0;
    REG(IICADD) = 0x40;
    if (!i2c_ready()) return 0;
    REG(IICUNK14) = 1;
    if (!i2c_ready()) return 0;
    REG(IICUNK18) = 0;
    if (!i2c_ready()) return 0;
    REG(IICSTAT) = 0x80;
    if (!i2c_ready()) return 0;
    REG(IICCON) = 0;
    if (!i2c_ready()) return 0;
    REG(IICSTA2) = 0x3F00;
    return 1;
}

static int i2c_put(u8 byte) {
    if (!i2c_ready()) return 0;
    REG(IICDS) = byte;
    delay_loops(50);
    if (!i2c_ready()) return 0;
    REG(IICCON) = REG(IICCON);
    if (!i2c_done()) return 0;
    return (REG(IICSTAT) & 1) == 0;
}

static int i2c_stop(void) {
    if (!i2c_ready()) return 0;
    REG(IICSTAT) &= ~0x20u;
    if (!i2c_ready()) return 0;
    REG(IICCON) = 0x10;
    return i2c_done();
}

static int i2c_start(u8 slave, int rd) {
    if (!i2c_ready()) return 0;
    REG(IICCON) = 0x80;
    u32 mode = rd ? 0x80u : 0xC0u;
    if (!i2c_ready()) return 0;
    REG(IICSTAT) = mode;
    if (!i2c_ready()) return 0;
    REG(IICDS) = (u32)(slave | (rd ? 1u : 0u));
    if (!i2c_ready()) return 0;
    REG(IICSTAT) = mode | 0x30u;
    if (!i2c_ready()) return 0;
    if (!i2c_done()) return 0;
    return (REG(IICSTAT) & 1u) == 0;
}

static int pmu_write(u8 reg, u8 value) {
    int ok = i2c_start(PMU_ADDR_W, 0) &&
             i2c_put(reg) &&
             i2c_put(value);
    i2c_stop();
    if (i2c_ready()) REG(IICSTAT) = 0;
    return ok;
}

MAYBE_UNUSED
static int pmu_read(u8 reg, u8 *out) {
    int ok = i2c_start(PMU_ADDR_W, 0) && i2c_put(reg);
    i2c_stop();
    if (!ok) {
        if (i2c_ready()) REG(IICSTAT) = 0;
        return 0;
    }

    ok = i2c_start(PMU_ADDR_W, 1);
    if (ok) {
        if (!i2c_ready()) {
            ok = 0;
        } else {
            REG(IICCON) &= ~0x80u;
            if (!i2c_done()) {
                ok = 0;
            } else {
                *out = (u8)REG(IICDS);
            }
        }
    }
    i2c_stop();
    if (i2c_ready()) REG(IICSTAT) = 0;
    return ok;
}

MAYBE_UNUSED
static void pmu_preinit_rails(void) {
    pmu_write(0x1B, 0x14);
    pmu_write(0x16, 0x14);
    pmu_write(0x15, 0x14);
    pmu_write(0x18, 0x18);
    u8 r10 = 0;
    if (pmu_read(0x10, &r10))
        pmu_write(0x10, (u8)((r10 & 0xDFu) | 0x08u));
    pmu_write(0x34, 0x72);
    u8 r30 = 0;
    if (pmu_read(0x30, &r30))
        pmu_write(0x30, (u8)(r30 | 0x20u));
    pmu_write(0x21, 0x5C);
    pmu_write(0x0B, 0x06);
    pmu_write(0x1D, 0x00);
    delay_ms(20);
}

MAYBE_UNUSED
static int backlight_on(void) {
    if (!i2c_init()) return 0;
    return pmu_write(PMU_REG_LEDCTL, PMU_LED_ENABLE | PMU_LED_UNKNOWN | PMU_LED_BRIGHT);
}

#endif

MAYBE_UNUSED
static inline void bl_on(void) {
    pmu_write(PMU_REG_LEDCTL, 0xDF);
}

MAYBE_UNUSED
static inline void bl_off(void) {
    pmu_write(PMU_REG_LEDCTL, 0x00);
}

MAYBE_UNUSED
static int pmu_hold_locked(void) {
    u8 statusb = 0xFF;
    if (!pmu_read(PMU_REG_STATUSB, &statusb)) return 0;
    return (statusb & PMU_STATUSB_HOLD) == 0;
}

MAYBE_UNUSED
static void pmu_power_off(void) {
    bl_off();
    pmu_write(PMU_REG_EVENTA, 0xFF);
    pmu_write(PMU_REG_EVENTB, 0xFF);
    delay_ms(20);
    pmu_write(PMU_REG_SYSCTRLA, PMU_SYSCTRLA_STANDBY);
    for (;;) delay_ms(100);
}
