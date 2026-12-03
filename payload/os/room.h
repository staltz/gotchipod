#ifndef TAMA_ROOM_H
#define TAMA_ROOM_H
#include "gfx.h"

enum {
    ROOM_HOME,
    ROOM_BED,
    ROOM_SIDE,
    ROOM_WROOM,
    ROOM_WCLOTHES,
    ROOM_WACC,
    ROOM_WHUD,
    ROOM_SROOM,
    ROOM_SCLOTHES,
    ROOM_SACC,
    ROOM_SHUD,
    ROOM_WPLANT, ROOM_WWALL, ROOM_WFURN, ROOM_SPLANT, ROOM_SWALL, ROOM_SFURN,
    ROOM_INTRO,
    ROOM_CLOSE,
    ROOM_NAME,
    ROOM_VIEWS
};

void room_init(void);
int room_view(int view, int ms);
int room_view_out(int view, int ms);
int room_view_available(int view);
void room_prefetch(int view, int view2);
void room_pan(int pan);
void room_update(int dt_ms);
int room_idle(u32 budget);
int room_compose_idle(void);
void room_draw(void);

void room_pet_xf(int *fx, int *fy, int *dx, int *dy, int *sq8);
void room_pet_xf_at(int bed, int *fx, int *fy, int *dx, int *dy, int *sq8);
int room_cam_bed(void);
void room_mess_xf(int *fx, int *fy, int *dx, int *dy, int *sq8);
int room_sprite_tint(u16 t[3]);
const u16 *room_flat(void);
const img_t *room_mess(int i);
int room_view_now(void);
const char *room_view_label(int view);

int room_floor_fp(int view, int *x_q8, int *z_q8);
int room_floor_pt(int view, int x_q8, int z_q8, int *sx_q4, int *sy_q4, int *k_q12);
int room_pet_xf_floor(int view, int x_q8, int z_q8, int *fx, int *fy, int *dx, int *dy, int *sq8);
int room_pet_xf_floor_now(int x_q8, int z_q8, int *fx, int *fy, int *dx, int *dy, int *sq8);
int room_view_from(void);

typedef struct {
    const img_t *im;
    int dx, dy;
    int head_x, head_y;
    int foot_x, foot_y;
    int wear_pose;
} room_pet_art_t;
int room_view_pet(int view, int species, int coat, int stage, int pose, room_pet_art_t *o);
void room_prefetch_pet(int view, int species, int coat, int stage);
const img_t *room_basket_img(int part);

#endif
