#ifndef TAMA_GAME_H
#define TAMA_GAME_H
#include "base.h"
#include "items.h"

enum { N_HUNGER, N_HAPPY, N_ENERGY, N_CLEAN, N_HEALTH, N_SPIRIT, N_COUNT };
enum { SLEEP_NONE, SLEEP_NIGHT, SLEEP_NAP };
#define NEED(v) ((v) * 1000)
#define GOOD NEED(DATA_GOOD)
#define PAYOUT DATA_PAYOUT
#define BED_HOUR DATA_BED_HOUR
#define WAKE_HOUR DATA_WAKE_HOUR
#define TUCK_HOUR DATA_TUCK_HOUR
#define DAY_S 86400u
#define HOUR_S 3600u
#define MIN_S 60u

#define NAME_LETTERS 8
#define NAME_BYTES 20
#define LINEAGE_MAX 64
#define SAVE_PERIOD_S 5

enum { EV_SLEEP = 1, EV_WAKE = 2, EV_SICK = 4, EV_MESS = 8, EV_GREW = 16, EV_BEDCHECK = 32 };

typedef struct {
    int species, stage, gen, coat;
    char name[NAME_BYTES];
    u32 id;
    u32 born;
    int need[N_COUNT];
    int acc[N_COUNT];
    int bond;
    int sick, messes, asleep, sleep_kind;
    u32 next_mess, nap_until, woken_until;
    u32 last_check;
    int perfect_days;
    u32 stroke_start; int stroke_got;
    u32 boo_start; int boo_got;
    int grew, retire_ready;
} pet_t;

typedef struct {
    char name[NAME_BYTES];
    int species, coat, gen, bond, perfect_days;
    u32 id, born, retired;
    s8 wear[4];
} lineage_t;

typedef struct {
    int active;
    u32 key, pay_at;
    int ok, lows, owed;
} pending_t;

typedef struct {
    int brightness;
    int lifespan;
    int screen_off;
    int lang, volume;
    int fps;
    int dev;
    int clicker;
} settings_t;
#define VOLUME_MAX 5
#define VOLUME_DEFAULT 4

typedef struct {
    int has_pet;
    pet_t pet;
    int coins, gen;
    settings_t set;
    pending_t pending;
    lineage_t line[LINEAGE_MAX];
    int nline;
    s8 equip[SLOT_COUNT];
    u8 owned[IT_COUNT];
    u32 last_sim;
    u32 away;
    int resumed;
    u32 events;
    int bed_ok, bed_lows;
    int ev_sleep_kind;
    int ev_wake_player, ev_wake_morning;
    int ev_grew_stage;
    u32 last_save;
} game_t;

extern game_t G;

extern const int SCREEN_OFF_S[];
extern const char *const SCREEN_OFF_LABEL[];
#define SCREEN_OFF_COUNT 5

void game_init(u32 now);
void game_reset_all(void);
u32 game_now(void);
void game_set_now(u32 t);
void game_shift_clock(s32 delta);
void game_tick(void);
u32 game_take_events(void);

int game_load(void);
void game_save(void);

int game_pick(int n);

int hour_of(u32 t);
int minute_of(u32 t);
int sec_of_day(u32 t);
int is_night(u32 t);
int can_tuck(u32 t);
int age_days(void);
const lifespan_t *lifespan(void);

void pet_new(int species);
void pet_set_name(const char *utf8);
const lineage_t *pet_retire(void);
int pet_can_say_goodbye(void);
void pet_say_goodbye(void);
int good_needs(void);
int pet_mood(void);
enum { MOOD_HAPPY, MOOD_NEUTRAL, MOOD_SAD, MOOD_HUNGRY, MOOD_TIRED, MOOD_SICK };

void act_meal(void);
void act_snack(void);
int act_stroke(void);
void act_boo(int annoyed);
void act_clean(void);
int act_medicine(void);
void act_pray(void);
void act_bible(void);
void act_played(int score);
int act_sleep(void);
void act_wake(void);
int take_pending(pending_t *out);

#endif
