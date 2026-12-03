#ifndef TAMA_PETART_H
#define TAMA_PETART_H
#include "assets.h"

#define PA_WX(gi) (0x1000 | (gi))
#define PA_EX(e)  (0x2000 | (e))
#define PA_GM(gi) (0x3000 | (gi))
#define PA_IS(id) ((id) >= 0x1000)

void petart_pump(void);
int petart_idle(void);

const img_t *petart_img(int id);
int petart_wear_pose(int id);
int petart_head(int id, int species, int stage, int *x, int *y);
int petart_same_walk(int a, int b);

int petart_walk(int species, int coat, int stage, int face, int ph, int mood, int blink, int *body, int *face_ov, int *ice);
int petart_walk_available(int species, int coat, int stage);

int petart_turn(int species, int coat, int stage, int side, int mood, int blink, int *body, int *ov);
int petart_tail(int species, int coat, int stage, int mood, int tail_q12);
int petart_ice_joy(int species, int coat, int stage);
int petart_spirit(int species, int coat, int stage, int read, int *body);

int petart_game_ready(int species, int coat, int stage, int kind);
int petart_run(int vx_q12, int ph, int eat, int *ov);
int petart_dance(int up, int roll, int tail, int smile, int *ov);

const img_t *petart_portrait(int species, int coat, int stage, const s8 wear[4]);
int petart_portrait_loaded(int species, int stage);

#endif
