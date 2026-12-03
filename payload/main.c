#include "runtime.h"
#include "soc.h"
#include "lcd.h"
#include "i2c.h"
#include "wheel.h"
#include "sprite.h"

#define SPRITE_SCALE 4
#define PET_W        (SPRITE_W * SPRITE_SCALE)
#define PET_H        (SPRITE_H * SPRITE_SCALE)
#define STATUS_H     26
#define FLOOR_Y      210
#define PET_Y_BASE   (FLOOR_Y - PET_H - 6)
#define PET_X_MIN    12
#define PET_X_MAX    (SCREEN_W - PET_W - 12)

typedef struct {
    u16 bg;
    u16 status;
    u16 floor;
} theme_t;

static const theme_t themes[] = {
    { 0x0841, 0x2126, 0x18E3 },
    { 0x1A6B, 0x1185, 0x2347 },
    { 0x2B97, 0x19CE, 0x3C8A },
    { 0x3906, 0x5188, 0x2884 },
};
#define THEME_COUNT 4

#define C_TEXT    0xFFFF
#define C_HEART   0xF800
#define C_EMPTY   0x4208
#define C_WHEEL   0x07FF
#define C_PWROFF  0xF800

static const u8 font3x5[][5] = {
    {0b111, 0b101, 0b101, 0b101, 0b111},
    {0b010, 0b110, 0b010, 0b010, 0b111},
    {0b111, 0b001, 0b111, 0b100, 0b111},
    {0b111, 0b001, 0b111, 0b001, 0b111},
    {0b101, 0b101, 0b111, 0b001, 0b001},
    {0b111, 0b100, 0b111, 0b001, 0b111},
    {0b111, 0b100, 0b111, 0b101, 0b111},
    {0b111, 0b001, 0b001, 0b001, 0b001},
    {0b111, 0b101, 0b111, 0b101, 0b111},
    {0b111, 0b101, 0b111, 0b001, 0b111},
};

static void draw_glyph(u16 x, u16 y, u8 digit, u16 scale, u16 colour) {
    if (digit > 9) return;
    for (u16 row = 0; row < 5; row++) {
        u8 bits = font3x5[digit][row];
        for (u16 col = 0; col < 3; col++) {
            if (bits & (0b100 >> col)) {
                u16 px = x + col * scale;
                u16 py = y + row * scale;
                lcd_fill_run(px, py, px + scale - 1, py + scale - 1, colour);
            }
        }
    }
}

static void draw_number(u16 x, u16 y, u32 value, u16 scale, u16 colour) {
    u8 digits[5];
    int n = 0;
    if (value == 0) { digits[n++] = 0; }
    while (value > 0 && n < 5) { digits[n++] = value % 10; value /= 10; }
    u16 step = scale * 4;
    for (int i = 0; i < n; i++)
        draw_glyph(x + (u16)i * step, y, digits[n - 1 - i], scale, colour);
}

static void draw_heart(u16 x, u16 y, u16 colour) {
    static const u8 h[5] = { 0b01010, 0b11111, 0b11111, 0b01110, 0b00100 };
    for (u16 r = 0; r < 5; r++) {
        for (u16 c = 0; c < 5; c++) {
            if (h[r] & (0b10000 >> c))
                lcd_fill_run(x + c * 2, y + r * 2,
                             x + c * 2 + 1, y + r * 2 + 1, colour);
        }
    }
}

static void draw_sprite_scaled(u16 x0, u16 y0, u16 bg) {
    static u16 line[PET_W];

    for (u16 row = 0; row < SPRITE_H; row++) {
        for (u16 col = 0; col < SPRITE_W; col++) {
            u8 idx = sprite_pixels[row][col];
            u16 c = (idx == 0) ? bg : sprite_palette[idx];
            u16 base = col * SPRITE_SCALE;
            for (u16 k = 0; k < SPRITE_SCALE; k++) line[base + k] = c;
        }
        for (u16 sy = 0; sy < SPRITE_SCALE; sy++) {
            lcd_blit(x0, y0 + row * SPRITE_SCALE + sy, PET_W, 1, line);
        }
    }
}

static void draw_status(u32 age_seconds, u32 hearts, int touching, u16 bar_bg) {
    lcd_fill_run(0, 0, SCREEN_W - 1, STATUS_H - 1, bar_bg);

    for (u32 i = 0; i < 3; i++) {
        u16 x = 10 + (u16)i * 18;
        u16 c = (i < hearts) ? C_HEART : C_EMPTY;
        draw_heart(x, 8, c);
    }

    lcd_fill_run(156, 9, 163, 16, touching ? C_WHEEL : bar_bg);

    draw_number(SCREEN_W - 72, 6, age_seconds, 3, C_TEXT);
}

static void draw_room(const theme_t *th) {
    lcd_fill_run(0, STATUS_H, SCREEN_W - 1, FLOOR_Y - 1, th->bg);
    lcd_fill_run(0, FLOOR_Y, SCREEN_W - 1, SCREEN_H - 1, th->floor);
}

static void erase_pet_trail(u16 old_x, u16 old_y, u16 new_x, u16 new_y, u16 bg) {
    if (new_x > old_x) {
        u16 ex = min_u32((u32)new_x - 1u, (u32)old_x + PET_W - 1u);
        lcd_fill_run(old_x, old_y, ex, old_y + PET_H - 1, bg);
    } else if (new_x < old_x) {
        u16 sx = (old_x > new_x + PET_W) ? old_x : (u16)(new_x + PET_W);
        lcd_fill_run(sx, old_y, old_x + PET_W - 1, old_y + PET_H - 1, bg);
    }
    if (new_y > old_y) {
        u16 ey = min_u32((u32)new_y - 1u, (u32)old_y + PET_H - 1u);
        lcd_fill_run(old_x, old_y, old_x + PET_W - 1, ey, bg);
    } else if (new_y < old_y) {
        u16 sy = (old_y > new_y + PET_H) ? old_y : (u16)(new_y + PET_H);
        lcd_fill_run(old_x, sy, old_x + PET_W - 1, old_y + PET_H - 1, bg);
    }
}

static void power_off_clean(wheel_state_t *wheel) {
    bl_off();
    lcd_sleep();

    for (u32 waited = 0; waited < 3000; waited += 20) {
        wheel_poll(wheel);
        if ((wheel->buttons & BTN_PLAY) == 0) break;
        delay_ms(20);
    }
    delay_ms(150);

    pmu_power_off();
}

int main(void) {
    gpio_preinit_nano3g();
    timer_us_init();
    if (!i2c_init()) {
        for (;;) delay_ms(1000);
    }
    pmu_preinit_rails();

    bl_off();
    delay_ms(30);

    int lcd_ok = lcd_cold_start();
    if (!lcd_ok) {
        bl_on();
        for (;;) delay_ms(1000);
    }

    wheel_state_t wheel;
    wheel_init(&wheel);

    u32 theme_idx = 0;
    const theme_t *th = &themes[theme_idx];

    u32 age = 0;
    u32 hearts = 3;
    s32 pet_x = (SCREEN_W - PET_W) / 2;
    s32 pet_y = PET_Y_BASE;
    s32 jump_ticks = 0;
    int idle_hop = 0;

    draw_room(th);
    draw_status(age, hearts, 0, th->status);
    draw_sprite_scaled((u16)pet_x, (u16)pet_y, th->bg);
    bl_on();

    int prev_hold = pmu_hold_locked();
    u32 play_hold_ms = 0;
    int pwroff_bar_visible = 0;
    int last_touching = 0;

    u32 tick_ms = 0;
    u32 last_sec_ms = 0;
    u32 last_hop_ms = 0;
    u32 last_hold_check_ms = 0;

    for (;;) {
        delay_ms(20);
        tick_ms += 20;

        wheel_poll(&wheel);

        if (tick_ms - last_hold_check_ms >= 100) {
            last_hold_check_ms = tick_ms;
            int hold_now = pmu_hold_locked();
            if (hold_now && !prev_hold) {
                delay_ms(150);
                if (pmu_hold_locked()) {
                    power_off_clean(&wheel);
                }
            }
            prev_hold = hold_now;
        }

        if (wheel.buttons & BTN_PLAY) {
            play_hold_ms += 20;
            u32 w = (play_hold_ms * (u32)SCREEN_W) / 1500u;
            if (w > SCREEN_W) w = SCREEN_W;
            if (w > 0) {
                lcd_fill_run(0, SCREEN_H - 8, (u16)(w - 1), SCREEN_H - 1, C_PWROFF);
                pwroff_bar_visible = 1;
            }
            if (play_hold_ms >= 1500) {
                power_off_clean(&wheel);
            }
        } else {
            play_hold_ms = 0;
            if (pwroff_bar_visible) {
                lcd_fill_run(0, SCREEN_H - 8, SCREEN_W - 1, SCREEN_H - 1, th->floor);
                pwroff_bar_visible = 0;
            }
        }

        s32 old_x = pet_x;
        s32 old_y = pet_y;
        int status_dirty = 0;
        int room_dirty = 0;

        if (wheel.wheel_delta != 0) {
            pet_x += wheel.wheel_delta * 3;
        }
        if (wheel.pressed & BTN_LEFT)  pet_x -= 18;
        if (wheel.pressed & BTN_RIGHT) pet_x += 18;

        if (pet_x < PET_X_MIN) pet_x = PET_X_MIN;
        if (pet_x > PET_X_MAX) pet_x = PET_X_MAX;

        if (wheel.pressed & BTN_SELECT) {
            jump_ticks = 14;
            if (hearts < 3) {
                hearts++;
                status_dirty = 1;
            }
        }

        if (wheel.pressed & BTN_MENU) {
            theme_idx = (theme_idx + 1u) % THEME_COUNT;
            th = &themes[theme_idx];
            room_dirty = 1;
            status_dirty = 1;
        }

        if (wheel.touching != last_touching) {
            last_touching = wheel.touching;
            status_dirty = 1;
        }

        if (tick_ms - last_hop_ms >= 500) {
            last_hop_ms = tick_ms;
            idle_hop = !idle_hop;
        }

        if (jump_ticks > 0) {
            s32 k = jump_ticks - 7;
            s32 lift = 24 - (k * k) / 2;
            if (lift < 0) lift = 0;
            pet_y = PET_Y_BASE - lift;
            jump_ticks--;
        } else {
            pet_y = PET_Y_BASE - (idle_hop ? 4 : 0);
        }

        if (tick_ms - last_sec_ms >= 1000) {
            last_sec_ms = tick_ms;
            age++;
            if ((age % 15) == 0 && hearts > 0) hearts--;
            status_dirty = 1;
        }

        if (room_dirty) {
            draw_room(th);
            draw_sprite_scaled((u16)pet_x, (u16)pet_y, th->bg);
        } else if (pet_x != old_x || pet_y != old_y) {
            erase_pet_trail((u16)old_x, (u16)old_y, (u16)pet_x, (u16)pet_y, th->bg);
            draw_sprite_scaled((u16)pet_x, (u16)pet_y, th->bg);
        }

        if (status_dirty) {
            draw_status(age, hearts, wheel.touching, th->status);
        }
    }

    return 0;
}
