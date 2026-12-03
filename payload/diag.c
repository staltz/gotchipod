#include "runtime.h"
#include "soc.h"
#include "lcd.h"
#include "i2c.h"

static void bl(u8 v) { pmu_write(PMU_REG_LEDCTL, v); }

static void blinks(int n) {
    for (int i = 0; i < n; i++) {
        bl(0xDF); delay_ms(900);
        bl(0x00); delay_ms(900);
    }
}

static void report_forever(int n) {
    for (;;) {
        blinks(n);
        delay_ms(3000);
    }
}

int main(void) {
    if (!i2c_init()) report_forever(3);
    if (!pmu_write(PMU_REG_LEDCTL, 0xDF)) report_forever(4);

    bl(0xDF);
    delay_ms(400);

    clockgate_enable(CLOCKGATE_LCD, 1);
    delay_ms(10);

    u32 st1 = REG(LCD_STATUS);

    lcd_dead = 0;
    if (!lcd_wait_idle()) report_forever(5);

    lcd_dead = 0;
    if (!lcd_wait_fifo()) report_forever(6);

    u32 st2 = REG(LCD_STATUS);
    (void)st1; (void)st2;

    lcd_dead = 0;
    if (!lcd_cold_start()) report_forever(7);

    lcd_fill(0xF800);

    for (;;) {
        bl(0xDF); delay_ms(2500);
        bl(0x00); delay_ms(300);
    }
}
