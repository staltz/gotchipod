#ifndef TAMA_LCD_H
#define TAMA_LCD_H

#include "runtime.h"
#include "soc.h"
#include "panel_init.h"

#define WAIT_LIMIT    20000u

static int lcd_dead;

static int lcd_wait_idle(void) {
    if (lcd_dead) return 0;
    for (u32 i = 0; i < WAIT_LIMIT; i++)
        if (REG(LCD_STATUS) & LCD_ST_IDLE) return 1;
    lcd_dead = 1;
    return 0;
}

static int lcd_wait_fifo(void) {
    if (lcd_dead) return 0;
    for (u32 i = 0; i < WAIT_LIMIT; i++)
        if (!(REG(LCD_STATUS) & LCD_ST_BUSY)) return 1;
    lcd_dead = 1;
    return 0;
}

static void lcd_set_mode(u32 mode) {
    if (!lcd_wait_idle()) return;
    delay_loops(200);
    REG(LCD_CON) = mode;
    barrier();
}

static void lcd_cmd(u16 cmd) {
    if (!lcd_wait_fifo()) return;
    REG(LCD_WCMD) = cmd;
    barrier();
}

static void lcd_data(u16 data) {
    if (!lcd_wait_fifo()) return;
    REG(LCD_WDATA) = data;
    barrier();
}

MAYBE_UNUSED
static void lcd_cmd_params(u16 cmd, const u8 *params, u32 n) {
    lcd_cmd(cmd);
    for (u32 i = 0; i < n; i++) lcd_data(params[i]);
}

static void lcd_begin_window(u16 x0, u16 y0, u16 x1, u16 y1) {
    lcd_set_mode(LCD_MODE_P8);
    lcd_cmd(CMD_CASET);
    lcd_data(x0 >> 8); lcd_data(x0 & 0xFF);
    lcd_data(x1 >> 8); lcd_data(x1 & 0xFF);

    lcd_cmd(CMD_PASET);
    lcd_data(y0 >> 8); lcd_data(y0 & 0xFF);
    lcd_data(y1 >> 8); lcd_data(y1 & 0xFF);

    lcd_cmd(CMD_RAMWR);
    lcd_set_mode(LCD_MODE_P9);
}

static void lcd_end_window(void) {
    lcd_set_mode(LCD_MODE_P8);
}

MAYBE_UNUSED
static void lcd_fill(u16 colour) {
    lcd_begin_window(0, 0, SCREEN_W - 1, SCREEN_H - 1);
    for (u32 i = 0; i < (u32)SCREEN_W * SCREEN_H; i++) lcd_data(colour);
    lcd_end_window();
}

MAYBE_UNUSED
static void lcd_fill_run(u16 x0, u16 y0, u16 x1, u16 y1, u16 colour) {
    lcd_begin_window(x0, y0, x1, y1);
    u32 n = (u32)(x1 - x0 + 1) * (u32)(y1 - y0 + 1);
    for (u32 i = 0; i < n; i++) lcd_data(colour);
    lcd_end_window();
}

MAYBE_UNUSED
static void lcd_blit(u16 x0, u16 y0, u16 w, u16 h, const u16 *pixels) {
    lcd_begin_window(x0, y0, x0 + w - 1, y0 + h - 1);
    u32 n = (u32)w * h;
    for (u32 i = 0; i < n; i++) lcd_data(pixels[i]);
    lcd_end_window();
}

static void lcd_run_init(const u16 *seq) {
    lcd_set_mode(LCD_MODE_P8);
    while (1) {
        u16 w = *seq++;
        if (w == 0x0000) return;
        if (w == 0xFF00) {
            delay_ms((u32)(*seq++) * 10u);
            continue;
        }
        u8 len = (u8)(w >> 8);
        lcd_cmd((u16)(w & 0xFF));
        for (u8 i = 0; i < len; i++) lcd_data(*seq++);
    }
}

static u32 lcd_detected_idx = PANEL_SEQ_COUNT;

static u32 lcd_panel_index(void) {
    for (u32 attempt = 0; attempt < 3; attempt++) {
        u8 id[4];
        lcd_set_mode(LCD_MODE_P8);
        lcd_cmd(0x04);
        for (u32 i = 0; i < 4; i++) {
            if (!lcd_wait_idle()) return PANEL_SEQ_COUNT;
            REG(LCD_RDATA) = 0;
            id[i] = 0;
            for (u32 n = 0; n < WAIT_LIMIT; n++) {
                if (REG(LCD_STATUS) & LCD_ST_RDATA) {
                    id[i] = (u8)(REG(LCD_DBUFF) >> 1);
                    break;
                }
            }
        }

        if (id[1] == 0x58) return 4;
        if (id[1] == 0x38) {
            if (id[2] == 0xB3) return 0;
            if (id[2] == 0xC4) return 1;
            if (id[2] == 0xD5) return 2;
            if (id[2] == 0xE6) return 3;
        }
    }
    return PANEL_SEQ_COUNT;
}

MAYBE_UNUSED
static int lcd_cold_start(void) {
    clockgate_enable(CLOCKGATE_LCD, 1);

    REG(LCD_PHTIME) = LCD_PHTIME_3G;
    barrier();

    u32 idx = lcd_panel_index();
    lcd_detected_idx = idx;
    if (idx >= PANEL_SEQ_COUNT) {
        idx = 3;
    }
    lcd_run_init(panel_seqs[idx].words);

    return !lcd_dead;
}

MAYBE_UNUSED
static int lcd_wake(void) {
    clockgate_enable(CLOCKGATE_LCD, 1);

    lcd_set_mode(LCD_MODE_P8);
    REG(LCD_PHTIME) = LCD_PHTIME_3G;
    barrier();

    lcd_cmd(CMD_COLMOD);
    lcd_data(COLMOD_18BPP);

    lcd_cmd(CMD_MADCTL);
    lcd_data(MADCTL_3G);

    lcd_cmd(CMD_SLPOUT);
    delay_ms(120);
    lcd_cmd(CMD_DISPON);
    delay_ms(10);

    return !lcd_dead;
}

MAYBE_UNUSED
static void lcd_sleep(void) {
    lcd_set_mode(LCD_MODE_P8);
    lcd_cmd(0x28);
    lcd_cmd(0x10);
    delay_ms(120);
}

#endif
