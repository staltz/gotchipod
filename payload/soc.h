#ifndef TAMA_SOC_H
#define TAMA_SOC_H

#define CLK_PWRCON0 0x3C500048
#define CLK_PWRCON1 0x3C50004C

#define CLK_PLLMODE     0x3C500044
#define CLK_CG16_RTIME  0x3C500012

#define PLLMODE_OSCSEL_BIT   (1u << 8)
#define CG16_DISABLE_BIT     (1u << 15)
#define CG16_SEL_OSC         0

#define CLOCKGATE_LCD   1
#define CLOCKGATE_WHEEL 33
#define CLOCKGATE_I2C0  36
#define CLOCKGATE_TIMER 37
#define CLOCKGATE_GPIO  44

static inline void clockgate_enable(u32 gate, int on) {
    volatile u32 *reg = (gate >= 32) ? (volatile u32 *)CLK_PWRCON1
                                     : (volatile u32 *)CLK_PWRCON0;
    u32 bit = 1u << (gate & 0x1F);
    if (on) *reg &= ~bit;
    else    *reg |=  bit;
    barrier();
}

#define TIMER_BASE      0x3C700000
#define TIMER_TECON     (TIMER_BASE + 0xA0)
#define TIMER_TECMD     (TIMER_BASE + 0xA4)
#define TIMER_TEDATA0   (TIMER_BASE + 0xA8)
#define TIMER_TEPRE     (TIMER_BASE + 0xB0)
#define TIMER_USEC      (TIMER_BASE + 0xB4)

MAYBE_UNUSED
static void timer_us_init(void) {
    REG(CLK_PLLMODE) &= ~PLLMODE_OSCSEL_BIT;
    REG16(CLK_CG16_RTIME) = (u16)(CG16_SEL_OSC << 12);
    clockgate_enable(CLOCKGATE_TIMER, 1);
    REG(TIMER_TECON)   = 0x440u;
    REG(TIMER_TEPRE)   = 11u;
    REG(TIMER_TEDATA0) = 0xFFFFFFFFu;
    REG(TIMER_TECMD)   = 3u;
    barrier();
    runtime_usec_reg = (volatile u32 *)TIMER_USEC;
}

#define LCD_BASE    0x38300000
#define LCD_CON     (LCD_BASE + 0x00)
#define LCD_WCMD    (LCD_BASE + 0x04)
#define LCD_RCMD    (LCD_BASE + 0x0C)
#define LCD_RDATA   (LCD_BASE + 0x10)
#define LCD_DBUFF   (LCD_BASE + 0x14)
#define LCD_INTCON  (LCD_BASE + 0x18)
#define LCD_STATUS  (LCD_BASE + 0x1C)
#define LCD_PHTIME  (LCD_BASE + 0x20)
#define LCD_RSTTIME (LCD_BASE + 0x24)
#define LCD_DRVRST  (LCD_BASE + 0x28)
#define LCD_WDATA   (LCD_BASE + 0x40)

#define LCD_ST_RDATA 0x01
#define LCD_ST_IDLE  0x02
#define LCD_ST_BUSY  0x10

#define LCD_MODE_P8 0x80000c20u
#define LCD_MODE_P9 0x81100db8u
#define LCD_MODE_P16 0x80100db0u
#define LCD_MODE_S8 0x41000c20u
#define LCD_MODE_S9 0x41100db8u

#define LCD_PHTIME_3G 0x33u

#define CMD_SLPOUT 0x11
#define CMD_DISPON 0x29
#define CMD_CASET  0x2A
#define CMD_PASET  0x2B
#define CMD_RAMWR  0x2C
#define CMD_MADCTL 0x36
#define CMD_COLMOD 0x3A
#define CMD_NORON  0x13

#define COLMOD_18BPP 0x66

#define MADCTL_3G 0x60

#define SCREEN_W 320
#define SCREEN_H 240

#define GPIO_BASE     0x3CF00000
#define GPIO_PORT(n)  (GPIO_BASE + ((n) << 5))
#define GPIO_PCON(n)  (GPIO_PORT(n) + 0x00)
#define GPIO_PDAT(n)  (GPIO_PORT(n) + 0x04)
#define GPIO_PUNB(n)  (GPIO_PORT(n) + 0x0C)
#define GPIO_PUNC(n)  (GPIO_PORT(n) + 0x10)
#define GPIO_N_GROUPS 16

#define PCON3_I2C_MUX(v)  (((v) & ~0x00000FF0u) | 0x00000220u)

MAYBE_UNUSED
static void gpio_preinit_nano3g(void) {
    static const u32 pcon[GPIO_N_GROUPS] = {
        0xE322222Fu, 0xEEEEEE00u, 0x2332EEEEu, 0x3333E222u,
        0xEEE33333u, 0x3EE0EEEEu, 0x0F00EE33u, 0xEEEEEEE0u,
        0x22222222u, 0x22222222u, 0x33322222u, 0xEEEEEEEEu,
        0xEEEEEEEEu, 0xEEEEEEEEu, 0xEE2222EEu, 0xEEEE0EEEu,
    };
    clockgate_enable(CLOCKGATE_GPIO, 1);
    for (u32 i = 0; i < GPIO_N_GROUPS; i++) {
        REG(GPIO_PCON(i)) = pcon[i];
        REG(GPIO_PUNB(i)) = 0;
        REG(GPIO_PUNC(i)) = 0;
    }
    barrier();
}

#define IIC_BASE      0x3C600000
#define IICCON        (IIC_BASE + 0x00)
#define IICSTAT       (IIC_BASE + 0x04)
#define IICADD        (IIC_BASE + 0x08)
#define IICDS         (IIC_BASE + 0x0C)
#define IICUNK10      (IIC_BASE + 0x10)
#define IICUNK14      (IIC_BASE + 0x14)
#define IICUNK18      (IIC_BASE + 0x18)
#define IICSTA2       (IIC_BASE + 0x20)

#define PMU_ADDR_W 0xE6

#define PMU_REG_EVENTA       0x02
#define PMU_REG_EVENTB       0x03
#define PMU_REG_STATUSA      0x04
#define PMU_REG_STATUSB      0x05
#define PMU_REG_SYSCTRLA     0x08
#define PMU_REG_LEDCTL       0x20

#define PMU_STATUSB_HOLD     0x01
#define PMU_SYSCTRLA_STANDBY 0x01
#define PMU_LED_ENABLE       0x80
#define PMU_LED_UNKNOWN      0x40
#define PMU_LED_BRIGHT       0x1F

#define WHEEL_BASE      0x3C200000
#define WHEEL_CON       (WHEEL_BASE + 0x00)
#define WHEEL_TXCON     (WHEEL_BASE + 0x04)
#define WHEEL_UNK08     (WHEEL_BASE + 0x08)
#define WHEEL_INTEN     (WHEEL_BASE + 0x10)
#define WHEEL_INTSTAT   (WHEEL_BASE + 0x14)
#define WHEEL_RXDATA    (WHEEL_BASE + 0x18)
#define WHEEL_TXDATA    (WHEEL_BASE + 0x1C)

#endif
