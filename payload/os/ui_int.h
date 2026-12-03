#ifndef TAMA_UI_INT_H
#define TAMA_UI_INT_H
#include "ui.h"
#include "gfx.h"
#include "assets.h"
#include "game.h"
#include "plat.h"
#include "theme.h"
#include "i18n.h"
#include "audio.h"

#define PANEL   (TH->panel)
#define EDGE    (TH->edge)
#define INK     (TH->ink)
#define SOFT    (TH->soft)
#define ACC     (TH->accent)
#define ACC_INK (TH->accent_ink)
#define ACC2    (TH->accent2)
#define TRACK   (TH->track)
#define SHADE   (TH->shade)
#define SHADE_A (TH->shade_a)
#define WHITE   0xFFFF
#define DIM     RGB(0x201228)
#define DANGER  RGB(0xF2667A)
#define GREEN   RGB(0x4CC97B)

extern u32 T;

int TW(int f, const char *s);
void icon(int id, int x, int y);
void dim(int v, int a);
int wave(u32 t, u32 period);

u32 ut(void);
int ease_k(int dt, int rate);
void icon_f(int id, int xq, int yq);
void pop_begin(int cx, int cy, int sx, int sy);
void pop_end(void);
void panel_q(int x, int y, int w, int h, int r);
void panel_edge(int x, int y, int w, int h, int r, u16 edge);
void chip_q(int x, int y, int w, int h, int r, u16 fill, int shadow, int gloss);
void hearts(int xq, int yq, int n);
void pattern_bg(int v);
void ui_letterbox(int on);
void ui_flash(int a);
int ui_letterbox_amount(void);
int vq(int v);
void ribbon(int cx, int y, const char *s, int f, int h, int minw);
void panel(int x, int y, int w, int h, int r);
int wrap(int f, const char *s, int maxw, char out[4][48]);
int wrap_n(int f, const char *s, int maxw, char (*out)[48], int maxn);
int battery_tag(int x, int y);
int coin_tag(int x, int y, int n, int right);
void hearts_s(int xq, int yq, int n, int size);

#define TY_MICRO A_F900_11
#define TY_SMALL A_F900_12
#define TY_BODY  A_F900_14
#define TY_HEAD  A_F900_16
#define TY_TITLE A_F900_20
#define TY_BIG   A_F900_24
#define TY_HUGE  A_F900_32
int TWq(int f, const char *s);
int TY_SW2(int f);
void tx(int f, const char *s, int xq, int yq, u16 c, int al);
void tx_ls(int f, const char *s, int xq, int yq, u16 c, int al, int lsq);
void tx_st(int f, const char *s, int xq, int yq, u16 c, u16 st, int sw2, int al);
void tx_on(int f, const char *s, int xq, int yq, u16 bg, int al, int lsq);

const char *pname(void);

enum { FX_HEART, FX_STAR4, FX_STAR5, FX_Z, FX_BUBBLE, FX_NOTE, FX_VEIN, FX_COIN, FX_RING, FX_DOT, FX_PUFF, FX_TEXT, FX_CONFETTI, FX_FAITH };
typedef struct { u8 used, type, grow, font; s32 x, y, vx, vy, g, drag; s32 life, max, size; u16 color, color2; const char *s; int ph; int vr, rot; } fx_t;
fx_t *fx_add(int type, int x, int y, int vx, int vy, int size, int max_ms);
void fx_hearts(int x, int y, int n);
void fx_sparks(int x, int y, int n, u16 col);
void fx_ring(int x, int y, u16 col, int size);
void fx_text(int x, int y, const char *s, u16 col, u16 stroke, int font);
void fx_coins(int x, int y, int n);
void fx_confetti(int n);

void toast(const char *msg, int ic, int dur);
void banner(const char *title, const char *sub, int dur);
int banner_active(void);

typedef struct { int g; const char *label; } hint_t;
enum { G_CENTER, G_WHEEL, G_MENU, G_PLAY, G_PREV, G_NEXT };
#define HINT(gl, lb) (h[n].g = (gl), h[n].label = (lb), n++)

enum { SC_HOME, SC_RING, SC_FEED, SC_PLAY, SC_SPIRIT, SC_MENU, SC_STATUS, SC_SETTINGS, SC_CLOCK, SC_CONFIRM, SC_PAYOUT, SC_TREE, SC_CATCH, SC_RHYTHM,
       SC_SPLASH, SC_BASKET, SC_NAME, SC_FAREWELL, SC_CATALOG, SC_DEVELOPER,
       SC_COUNT };
enum { DLG_NONE, DLG_RESET, DLG_POWER, DLG_RETIRE, DLG_INFO, DLG_GOODBYE, DLG_BUY };
typedef struct {
    int kind;
    u32 t0, out0;
    int leaving;
    int sel, selq, bump;
    int cov;
    u32 bump0;
    int adj, field, v[6];
    int dlg;
    char title[32], msg[128];
    pending_t pay;
    u32 priv[16];
} scr_t;
#define SCR_PRIV(s, type) ((type *)(s)->priv)
#define STACK_MAX 8
#define GONE_MAX 4
extern scr_t stack[STACK_MAX], gone[GONE_MAX];
extern int nstack, ngone;
scr_t *top(void);
scr_t *push(int kind);
void pop(void);
int vis(const scr_t *s);
int is_top(int kind);
int find(int kind);
void sel_move(scr_t *s, int d, int n, int wrapsel);

typedef struct {
    void (*input_wheel)(scr_t *s, int d);
    void (*input_button)(scr_t *s, int b);
    void (*update)(scr_t *s, int dt);
    void (*draw)(scr_t *s, int v);
    void (*draw_top)(scr_t *s, int v);
    int (*hints)(scr_t *s, hint_t *h);
    u8 keep_awake;
    u8 hint_fade;
    u8 pan;
    int (*edges)(scr_t *s, int ids[2]);
    u8 opaque;
} screen_def_t;
void ui_screen_register(int kind, const screen_def_t *def);

typedef struct {
    void (*init)(void);
    void (*update)(int dt);
    void (*draw_base)(int pan);
    int (*keep_awake)(void);
} ui_hook_t;
void ui_hook_add(const ui_hook_t *h);

enum { PA_IDLE, PA_STROKE, PA_JOY, PA_EAT, PA_BATH, PA_GULP, PA_WOW, PA_REFUSE, PA_STARTLE, PA_COWER,
       PA_LAUGH, PA_ROFL, PA_HUFF, PA_SLEEP, PA_STIR, PA_SMILE,
       PA_WALK,
       PA_WAVE,
       PA_POP,
       PA_PRAY,
       PA_READ };
typedef struct { int act; u32 t0, dur; int opt; } pact_t;
extern pact_t pq[4];
extern int npq;
extern int pet_hidden;
extern int pet_alpha, pet_bed;
extern int food_kind, food_prog;
void pet_play(int act, int dur, int opt);
void pet_then(int act, int dur, int opt);
int pet_act(void);
void pet_end_action(void);
void pet_bed_cut(void);
void pet_bath(int on);
int head_x(void);
int head_y(void);
int body_x(void);
int body_y(void);
void pet_foot(int *x, int *y);
void load_pet_art(void);

extern int pet_wx, pet_wz, pet_face, wander_on;
int pet_dstage(void);
int pet_S(void);
void pet_place(int x, int z);
void pet_place_rug(void);
int pet_at_rug(void);
void pet_walk_to(int x, int z);
void pet_walk_to_speed(int x, int z, int speed);
void pet_walk_prefetch(int x, int z);
void pet_walk_to_rug(void);
int pet_walking(void);
int gnd_y(int z);
int gnd_pxu(int z);
void world_xy(int wx, int wy, int wz, int *sx, int *sy);
int pet_k12(void);
int walk_update(int dt, int walking);
int walk_sin(void);
int walk_phase(void);
int walk_pose(int expr, int *front);
int pw_yaw_of(int idx);

enum { SEQ_NONE, SEQ_FEED, SEQ_CLEAN, SEQ_MED, SEQ_TOBED, SEQ_WAKE, SEQ_GROW, SEQ_ARRIVE, SEQ_PLAYED, SEQ_FAREWELL, SEQ_SPIRIT,
       SEQ_COUNT };
extern int seq, seq_opt, seq_step;
extern u32 seq_t0;
void seq_start(int s, int opt);
int busy(void);
void ui_seq_register(int id, void (*update)(int t));
void new_pet(void);

void open_dialog(int dlg, const char *title, const char *msg);

void ui_open_catalog(int dir);
void ui_open_name_entry(int first);
void ui_room_side_view(int k);
void ui_start_farewell(void);
void ui_farewell_go(void);

const img_t *portrait_img(int species, int coat, int stage, const s8 *wear);
void portrait_draw(int species, int coat, int stage, const s8 *wear, int cxq, int cyq, int rq);

void catch_start(void);
void rhythm_start(void);

typedef struct { int pose, hop, sy, dx, lean, ov; } stage_pet_t;
extern int stage_on, stage_x, stage_far;
extern stage_pet_t stage_pet;
extern void (*stage_under)(void);
void stage_enter(int far_);
void stage_leave(void);
int stage_game_art(int kind);
void stage_warm(int pose);
void stage_update(void);
int stage_idle_pose(void);
int stage_bake_pxu(void);
int stage_hop_px(int units_q12);
void stage_pose_joy(int a_ms);
void stage_pose_idle(int t_ms);
void stage_draw(void);
int game_x16(int x_q12);
int game_y16(int y_q12, int k);
int pet_height_q12(void);
int exp_decay(int rate, int dt_ms);
void game_hud(int v, int frac_q12, int score, int icon_id);
enum { GW_3, GW_2, GW_1, GW_GO, GW_FINISH };
void game_bigword(int which, int t_ms);
void game_result(int t_ms, int score, int stars, const char *label);
void game_exit(int frac_q12);

enum { RV_HOME, RV_INTRO, RV_CLOSE, RV_NAME };
void life_view(int rv, int snap);
void life_view_point(int *x, int *y);
int life_scene_active(void);
void ui_life_register(void);
void ui_name_register(void);

void pet_anchor_head(int *x, int *y);
int pet_cur_frame(int *hop, int *sy, int *dx);
int pet_draw_view(int view, int pose, int hop_q4, int piv_up, int kx, int ky, int a, int shadow);
int life_prefetch_view(void);
void pet_draw_xf(void);
const u16 *pet_room_flat(void);
const u16 *pet_tint(void);

void ui_pet_register(void);
void ui_home_register(void);
void ui_menus_register(void);
void ui_games_register(void);
void ui_catch_register(void);
void ui_rhythm_register(void);
void ui_catalog_register(void);
void ui_catalog_register_pre(void);
void ui_catalog_register_post(void);

#endif
