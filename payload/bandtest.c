#include "runtime.h"
#include "soc.h"
#include "lcd.h"
#include "i2c.h"

#define C_RED    0xF800
#define C_GREEN  0x07E0
#define C_BLUE   0x001F
#define C_YELLOW 0xFFE0

#define COLMOD_18 0x66
#define COLMOD_16 0x05

static void set_colmod(u16 v) {
    lcd_set_mode(LCD_MODE_P8);
    lcd_cmd(CMD_COLMOD);
    lcd_data(v);
}

static void band(u16 y0, u16 y1, u16 colour, u32 pixmode) {
    lcd_set_mode(LCD_MODE_P8);
    lcd_cmd(CMD_CASET);
    lcd_data(0 >> 8); lcd_data(0 & 0xFF);
    lcd_data((SCREEN_W - 1) >> 8); lcd_data((SCREEN_W - 1) & 0xFF);

    lcd_cmd(CMD_PASET);
    lcd_data(y0 >> 8); lcd_data(y0 & 0xFF);
    lcd_data(y1 >> 8); lcd_data(y1 & 0xFF);

    lcd_cmd(CMD_RAMWR);

    lcd_set_mode(pixmode);
    u32 n = (u32)SCREEN_W * (u32)(y1 - y0 + 1);
    for (u32 i = 0; i < n; i++) lcd_data(colour);
    lcd_set_mode(LCD_MODE_P8);
}

int main(void) {
    if (!i2c_init()) for (;;) delay_ms(1000);
    if (!pmu_write(PMU_REG_LEDCTL, 0xDF)) for (;;) delay_ms(1000);
    if (!lcd_wake()) for (;;) delay_ms(1000);

    set_colmod(COLMOD_18);
    band(0, 59, C_RED, LCD_MODE_P9);
    delay_ms(1200);

    set_colmod(COLMOD_16);
    band(60, 119, C_GREEN, LCD_MODE_P16);
    delay_ms(1200);

    set_colmod(COLMOD_16);
    band(120, 179, C_BLUE, LCD_MODE_P9);
    delay_ms(1200);

    set_colmod(COLMOD_18);
    band(180, 239, C_YELLOW, LCD_MODE_P16);

    for (;;) delay_ms(1000);
}
