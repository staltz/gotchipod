#ifndef TAMA_UI_H
#define TAMA_UI_H
#include "base.h"

enum { UI_CENTER, UI_MENU, UI_PREV, UI_NEXT, UI_PLAY, UI_PLAY_HOLD };

void ui_init(u32 ms);
void ui_hints_show(void);
void ui_wheel(int d);
void ui_button(int b);
void ui_update(u32 ms);
void ui_draw(void);
void ui_battery(int pct, int charging);
void ui_debug_fps(int fps10, int work10);
int ui_keep_awake(void);

void sys_set_time(u32 t);
void sys_power_off(void);
void sys_brightness(int level);
const char *sys_info(void);

#if TAMA_DBG
int catch_host_wheel(int mode);
int rhythm_host_tap(int mode);
#endif

#endif
