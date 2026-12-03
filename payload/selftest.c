#include "runtime.h"
#include "soc.h"
#include "lcd.h"
#include "i2c.h"

#define C_RED    0xF800
#define C_GREEN  0x07E0
#define C_BLUE   0x001F
#define C_YELLOW 0xFFE0

static void lcd_data16(u16 data) {
    if (!lcd_wait_fifo()) return;
    REG16(LCD_WDATA) = data;
    barrier();
}

static void lcd_fill_run16(u16 x0, u16 y0, u16 x1, u16 y1, u16 colour) {
    lcd_begin_window(x0, y0, x1, y1);
    u32 n = (u32)(x1 - x0 + 1) * (u32)(y1 - y0 + 1);
    for (u32 i = 0; i < n; i++) lcd_data16(colour);
    lcd_end_window();
}

static void bl_blink_code(int n) {
    for (int i = 0; i < n; i++) {
        pmu_write(PMU_REG_LEDCTL, 0x00);
        delay_ms(120);
        pmu_write(PMU_REG_LEDCTL, 0xDF);
        delay_ms(120);
    }
}

int main(void) {
    gpio_preinit_nano3g();

    if (!i2c_init()) for (;;) delay_ms(1000);

    pmu_preinit_rails();

    bl_on();

    int lcd_ok = lcd_cold_start();

    int code;
    if (!lcd_ok) {
        code = 7;
    } else {
        lcd_fill(C_BLUE);
        delay_ms(500);

        lcd_fill(C_GREEN);
        delay_ms(500);

        lcd_fill_run  (0,   0,   159, 119, C_RED);
        lcd_fill_run16(160, 0,   319, 119, C_GREEN);
        lcd_fill_run  (0,   120, 159, 239, C_BLUE);
        lcd_fill_run16(160, 120, 319, 239, C_YELLOW);

        if (lcd_dead) {
            code = 7;
        } else if (lcd_detected_idx < PANEL_SEQ_COUNT) {
            code = (int)lcd_detected_idx + 1;
        } else {
            code = 6;
        }
    }

    for (;;) {
        pmu_write(PMU_REG_LEDCTL, 0xDF);
        delay_ms(1500);
        bl_blink_code(code);
    }
}
