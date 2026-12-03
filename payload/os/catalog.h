#ifndef TAMA_CATALOG_H
#define TAMA_CATALOG_H

enum { CS_ROOM, CS_CLOTHES, CS_ACC, CS_HUD, CS_STOPS };
enum { CZ_NONE, CZ_PLANT, CZ_WALL, CZ_FURN };

void cat_cam_goto(int shop, int stop, int closeup);
void cat_cam_home(void);
void cat_cam_reset(void);
void cat_cam_update(int dt_ms);
int cat_cam_next_views(int *a, int *b);
int cat_cam_active(void);
void cat_cam_draw_bg(void);
void cat_cam_draw_pet(void);
int cat_cam_pet_visible(void);
int cat_cam_pet_spot(int shop, int stop, int *x, int *z);
void cat_cam_point(int *x, int *y);

void ui_catalog_register(void);
void ui_catalog_register_pre(void);
void ui_catalog_register_post(void);
void ui_catalog_open(int shop, int stop, int sel);
void ui_catalog_buy_confirmed(void);

#endif
