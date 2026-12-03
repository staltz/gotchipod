#include "ui_int.h"

static const int ID_THOUGHT[N_COUNT] = { A_I_THOUGHT_HUNGER, A_I_THOUGHT_HAPPY, A_I_THOUGHT_ENERGY, A_I_THOUGHT_CLEAN, A_I_THOUGHT_HEALTH, A_I_THOUGHT_SPIRIT };

int seq, seq_opt, seq_step;
u32 seq_t0;
static int seq_walking;
static u32 stroke_n;
static int z_t;
static int hud_a = 256;
static u32 boo_log[8]; static int nboo;
static int wt_x, wt_z, wt_set;
static int wander_t = 4000;
static int greeted;
int boo_force = -1;
static u32 wseed = 1;

#define BED_WALK_X 6349
#define BED_WALK_Z (-1557)

int busy(void) { return seq != SEQ_NONE; }
void seq_start(int s, int opt) { seq = s; seq_opt = opt; seq_step = 0; seq_t0 = T; seq_walking = 0; }
static void seq_start_walk(int s, int opt) {
    seq_start(s, opt);
    seq_walking = 1;
    pet_walk_to_rug();
}

static u32 wrnd(void) { wseed ^= wseed << 13; wseed ^= wseed >> 17; wseed ^= wseed << 5; return wseed; }

static struct { u32 at; int on, sfx, nha, big; } boo_cb;
static struct { u32 at; int i, big; } ha_q[8];

static void ha_spawn(int i, int big) {
    int sd = i % 2 ? 1 : -1, hx = head_x(), hy = head_y();
    fx_t *p = fx_add(FX_TEXT, hx + sd * (14 + rnd_range(0, 10)), hy + 4, sd * 14, -26, 10, 1000);
    p->s = (big && i % 3 == 2) ? "HA!" : "ha";
    p->color = WHITE; p->color2 = RGB(0xFF6B9A); p->font = big ? TY_HEAD : TY_BODY;
    p->grow = 1; p->rot = sd * 33;
}
static void boo_events(void) {
    if (boo_cb.on && T >= boo_cb.at) {
        boo_cb.on = 0;
        sfx(boo_cb.sfx);
        for (int i = 0; i < boo_cb.nha; i++) {
            for (int j = 0; j < 8; j++) if (!ha_q[j].at) { ha_q[j].at = boo_cb.at + (u32)i * 190 + 1; ha_q[j].i = i; ha_q[j].big = boo_cb.big; break; }
        }
    }
    for (int j = 0; j < 8; j++) if (ha_q[j].at && T >= ha_q[j].at) { ha_spawn(ha_q[j].i, ha_q[j].big); ha_q[j].at = 0; }
}

static void (*seq_defs[SEQ_COUNT])(int t);
void ui_seq_register(int id, void (*update)(int t)) { seq_defs[id] = update; }

static void seq_feed(int t) {
    int meal = seq_opt == 0;
    if (seq_step == 0) {
        food_kind = meal ? 0 : 1; food_prog = 0;
        const short (*pt)[2] = pet_food_pt[G.pet.species * PET_STAGES + pet_dstage()];
        sfx(SFX_POP);
        fx_ring(pt[0][0], pt[0][1] - 6, WHITE, 14);
        seq_step = 1;
    }
    if (seq_step == 1 && t >= 350) { pet_play(PA_EAT, 2700, 0); seq_step = 2; }
    if (seq_step >= 2 && seq_step < 5 && t >= 350 + (seq_step - 2) * 870) {
        sfx(SFX_EAT);
        for (int j = 0; j < 3; j++) {
            fx_t *p = fx_add(FX_DOT, body_x() + rnd_range(-8, 9), body_y() - 6, rnd_range(-25, 26), -30 - rnd_range(0, 30), 0, 500);
            p->size = 42; p->g = 220; p->color = meal ? RGB(0xC98B5E) : RGB(0xFF8FB8);
        }
        seq_step++;
    }
    if (seq_step >= 2 && seq_step <= 5) food_prog = prog(t, 350, 2600);
    if (seq_step == 5 && t >= 2960) {
        food_kind = -1;
        if (meal) act_meal(); else act_snack();
        pet_play(PA_JOY, 1100, 0);
        sfx(SFX_HAPPY);
        fx_hearts(head_x(), head_y(), 4);
        fx_text(head_x(), head_y() - 14, TR(meal ? "Yum!" : "Sweet!"), WHITE, RGB(0xC8553D), TY_HEAD);
        seq_step = 6;
    }
    if (seq_step == 6 && t >= 4160) { seq = SEQ_NONE; game_save(); }
}

static void seq_clean(int t) {
    if (seq_step == 0) { pet_bath(1); pet_play(PA_BATH, 2900, 0); seq_step = 1; }
    while (seq_step >= 1 && seq_step <= 24 && t >= (seq_step - 1) * 400 / 3) {
        fx_add(FX_BUBBLE, body_x() + rnd_range(-30, 31), body_y() + rnd_range(-12, 28), rnd_range(-8, 9), -22 - rnd_range(0, 26), 5 + rnd_range(0, 9), 900 + rnd_range(0, 600));
        if ((seq_step - 1) % 3 == 0) sfx(SFX_BUBBLE);
        seq_step++;
    }
    if (seq_step == 25 && t >= 3200) {
        pet_bath(0);
        const short (*mp)[2] = &home_pt[pet_dstage()][HP_MESS0];
        for (int i = 0; i < G.pet.messes; i++) fx_sparks(mp[i][0], mp[i][1] - 6, 7, RGB(0xBDEBFF));
        act_clean();
        pet_play(PA_JOY, 1100, 0);
        sfx(SFX_SPARKLE);
        fx_sparks(body_x(), body_y() - 10, 14, RGB(0xDFF6FF));
        toast(TR("Squeaky clean!"), A_I_TOAST_SPARKLE, 2000);
        seq_step = 26;
    }
    if (seq_step == 26 && t >= 4400) { seq = SEQ_NONE; game_save(); }
}

static void seq_med(int t) {
    if (seq_step == 0) { fx_ring(head_x(), head_y() + 10, RGB(0x7BE495), 18); pet_play(PA_GULP, 1350, 0); sfx(SFX_GULP); seq_step = 1; }
    if (seq_step == 1 && t >= 1350) {
        act_medicine();
        pet_play(PA_JOY, 1200, 0);
        sfx(SFX_HEAL);
        fx_sparks(head_x(), head_y() + 12, 16, RGB(0x9BF0B4));
        fx_hearts(head_x(), head_y(), 3);
        toast(TR("All better!"), A_I_TOAST_CROSS, 2000);
        seq_step = 2;
    }
    if (seq_step == 2 && t >= 2650) { seq = SEQ_NONE; game_save(); }
}

static void seq_spirit(int t) {
    int pray = seq_opt == 0, dur = pray ? 3400 : 4200, n = pray ? 14 : 4;
    if (seq_step == 0) { pet_play(pray ? PA_PRAY : PA_READ, 0, 0); sfx(pray ? SFX_PRAY : SFX_PAGE); seq_step = 1; }
    if (pray) {
        while (seq_step >= 1 && seq_step <= n && t >= (seq_step - 1) * dur / n) {
            fx_t *p = fx_add(FX_STAR4, body_x() + rnd_range(-32, 33), body_y() + 8 + rnd_range(0, 17), rnd_range(-4, 5), -20 - rnd_range(0, 17), 4 + rnd_range(0, 5), 1400);
            p->color = (seq_step - 1) % 3 ? RGB(0xFFE9A8) : RGB(0xE2C8FF); p->vr = 244;
            seq_step++;
        }
    } else {
        while (seq_step >= 1 && seq_step <= n && t >= (seq_step - 1) * (dur / n) + dur / n * 6 / 10) {
            int i = seq_step - 1;
            sfx(SFX_PAGE);
            fx_t *p = fx_add(FX_FAITH, head_x() + (i % 2 ? 24 : -24), head_y() + 10, i % 2 ? 8 : -8, -18, 13, 1400);
            p->grow = 1; p->color = RGB(0xFFE08A);
            fx_sparks(body_x(), body_y() + 2, 5, RGB(0xFFF4DC));
            seq_step++;
        }
    }
    if (seq_step == n + 1 && t >= dur) {
        if (pray) act_pray(); else act_bible();
        pet_play(PA_JOY, 1100, 0);
        sfx(SFX_HEAL);
        fx_sparks(head_x(), head_y() + 8, 14, RGB(0xE2C8FF));
        fx_hearts(head_x(), head_y(), 3);
        fx_text(head_x(), head_y() - 14, TR(pray ? "Amen!" : "Blessed!"), WHITE, RGB(0x7A3FB8), TY_HEAD);
        seq_step = n + 2;
    }
    if (seq_step == n + 2 && t >= dur + 1200) { seq = SEQ_NONE; game_save(); }
}

static void seq_tobed(int t) {
    (void)t;
    if (seq_step == 0) { pet_walk_to(BED_WALK_X, BED_WALK_Z); seq_step = 1; }
    if (seq_step == 1 && !pet_walking()) { pet_bed = 1; pet_play(PA_SLEEP, 0, 0); sfx(SFX_SLEEP); seq_t0 = T; seq_step = 2; }
    if (seq_step == 2 && (int)(T - seq_t0) >= 1400) {
        if (G.events & EV_BEDCHECK) {
            G.events &= ~(u32)EV_BEDCHECK;
            if (G.bed_ok) { toast(TR("Perfect day! Coins in the morning"), A_I_TOAST_COIN, 3200); sfx(SFX_SPARKLE); }
            else {
                int n = 0;
                for (int k = 0; k < N_COUNT; k++) n += (G.bed_lows >> k) & 1;
                toast(TRN(n, "{n} need was low at bedtime", "{n} needs were low at bedtime"), A_I_TOAST_MOON, 3200);
            }
        }
        seq = SEQ_NONE;
    }
}

static void seq_wake(int t) {
    if (seq_step == 0) {
        pet_bed = 0; pet_place(BED_WALK_X, BED_WALK_Z);
        pet_play(PA_JOY, 700, 0);
        sfx(SFX_WAKE);
        seq_step = 1;
    }
    if (seq_step == 1 && t >= 800) { pet_walk_to_rug(); seq_step = 2; }
    if (seq_step == 2 && !pet_walking()) seq = SEQ_NONE;
}

static void seq_grow(int t) {
    if (seq_step == 0) {
        ui_letterbox(1);
        life_view(RV_CLOSE, 0);
        pet_play(PA_WOW, 0, 0);
        sfx(SFX_GROW);
        seq_step = 1;
    }
    while (seq_step >= 1 && seq_step <= 12 && t >= (seq_step - 1) * 80) {
        int an = (seq_step - 1) * 147;
        fx_t *p = fx_add(FX_STAR4, body_x() + (icos(an) * 44 >> 12), body_y() + (isin(an) * 30 >> 12), -icos(an) * 60 >> 12, -isin(an) * 40 >> 12, 9, 700);
        p->color = RGB(0xFFE08A); p->vr = 978;
        seq_step++;
    }
    if (seq_step == 13 && t >= 960) {
        ui_flash(4096);
        G.pet.grew = 0;
        load_pet_art();
        pet_place_rug();
        pet_play(PA_POP, 1100, 0);
        fx_confetti(50);
        sfx(SFX_FANFARE);
        banner(TRF("{name} grew up!", "name", pname()),
               TRF(G.pet.stage == 2 ? "Now an adult {species}" : "Now a young {species}", "species", str_lower(TR(SPECIES_NAME[G.pet.species]))), 3200);
        seq_step = 14;
    }
    if (seq_step == 14 && t >= 960 + 2800) { ui_letterbox(0); life_view(RV_HOME, 0); seq = SEQ_NONE; game_save(); }
}

static void seq_update(void) {
    if (seq_walking) {
        if (pet_walking()) return;
        seq_walking = 0; seq_t0 = T;
    }
    int t = (int)(T - seq_t0);
    if (seq > 0 && seq < SEQ_COUNT && seq_defs[seq]) seq_defs[seq](t);
}

static void boo(void) {
    int hx = head_x(), hy = head_y();
    if (G.pet.asleep) {
        if (!pet_bed) return;
        sfx(SFX_MUMBLE);
        pet_play(PA_STIR, 1100, 0);
        for (int i = 0; i < 3; i++) { fx_t *p = fx_add(FX_Z, hx + 6 + i * 5, hy - i * 4, 14 + i * 6, -24 - i * 8, 11 + i * 2, 1200); p->grow = 1; }
        return;
    }
    int act = pet_act();
    int free_ = act == PA_IDLE || act == PA_WALK || act == PA_STROKE;
    int reacting = act == PA_STARTLE || act == PA_COWER || act == PA_LAUGH;
    if (!free_ && !reacting) return;
    int n = 0;
    for (int i = 0; i < nboo; i++) if (T - boo_log[i] <= 12000) boo_log[n++] = boo_log[i];
    nboo = n;
    if (nboo < 8) boo_log[nboo++] = T;
    if (!free_ && nboo <= 4) return;
    boo_cb.on = 0;
    if (G.pet.sick) { sfx(SFX_EEK); pet_play(PA_STARTLE, 900, 1024); return; }
    if (nboo > 4) {
        act_boo(1); nboo = 0;
        sfx(SFX_HUFF);
        pet_play(PA_HUFF, 1800, rnd_range(0, 2) ? 1 : -1);
        fx_t *p = fx_add(FX_VEIN, hx + 16, hy + 2, 0, 0, 13, 1600); p->grow = 1; p->rot = 33;
        for (int i = 0; i < 3; i++) { fx_t *q = fx_add(FX_PUFF, hx - 12 - i * 4, hy + 20, -30 - i * 10, -6, 10 + i * 3, 700); q->drag = 2; }
        return;
    }
    sfx(SFX_BOO);
    act_boo(0);
    int r = boo_force >= 0 ? boo_force : rnd_range(0, 100);
    if (r < 22) {
        sfx(SFX_EEK);
        pet_play(PA_COWER, 1900, 0); pet_then(PA_LAUGH, 1600, 0);
        boo_cb.on = 1; boo_cb.at = T + 1900; boo_cb.sfx = SFX_GIGGLE; boo_cb.nha = 3; boo_cb.big = 0;
        fx_t *p = fx_add(FX_TEXT, hx + 28, hy - 14, 0, -10, 10, 800);
        p->s = "!!"; p->color = RGB(0xBFE3F2); p->color2 = RGB(0x2B4C7E); p->font = A_F900_20; p->grow = 1;
    } else {
        fx_t *p = fx_add(FX_TEXT, hx + 28, hy - 16, 0, -12, 10, 900);
        p->s = "!"; p->color = RGB(0xFFE08A); p->color2 = RGB(0x5B3A1E); p->font = A_F900_24; p->grow = 1; p->rot = 33;
        fx_ring(hx, hy + 10, WHITE, 26);
        if (r < 45) {
            pet_play(PA_STARTLE, 900, 0); pet_then(PA_ROFL, 2400, 0);
            boo_cb.on = 1; boo_cb.at = T + 900; boo_cb.sfx = SFX_BIGLAUGH; boo_cb.nha = 6; boo_cb.big = 1;
        } else {
            pet_play(PA_STARTLE, 1150, 0); pet_then(PA_LAUGH, 1700, 0);
            boo_cb.on = 1; boo_cb.at = T + 1150; boo_cb.sfx = SFX_GIGGLE; boo_cb.nha = 3; boo_cb.big = 0;
        }
    }
}

static void home_input_wheel(int d) {
    (void)d;
    if (busy()) return;
    stroke_n++;
    if (G.pet.asleep) { if (stroke_n % 4 == 0) { fx_hearts(head_x(), head_y(), 1); sfx(SFX_HEART); } return; }
    int act = pet_act();
    if (act != PA_IDLE && act != PA_STROKE && act != PA_WALK) return;
    act_stroke();
    if (act == PA_STROKE) pq[0].dur = (T - pq[0].t0) + 900; else pet_play(PA_STROKE, 900, 0);
    if (stroke_n % 3 == 0) { fx_hearts(head_x(), head_y() + 4, 1); sfx(SFX_HEART); }
}

static void greet(void) {
    if (pet_act() != PA_IDLE) return;
    pet_play(PA_JOY, 1300, 0);
    sfx(SFX_HAPPY);
    fx_hearts(head_x(), head_y(), 5);
    toast(TRF("{name} missed you!", "name", pname()), A_I_TOAST_HEART, 2600);
}

enum { RI_STATUS, RI_FEED, RI_PLAY, RI_CLEAN, RI_MED, RI_SPIRIT, RI_SLEEP, RING_N };

static const char *ring_label(int i) {
    static const char *const L[RING_N] = { "Status", "Feed", "Play", "Clean", "Medicine", "Spirit", "" };
    if (i == RI_SLEEP) return TR(G.pet.asleep ? "Wake up" : can_tuck(game_now()) ? "Bedtime" : "Nap");
    return TR(L[i]);
}
static const char *ring_sub(int i) {
    switch (i) {
    case RI_STATUS: return TRF("How is {name}?", "name", pname());
    case RI_FEED: return TR("Meal or snack");
    case RI_PLAY: return TR("Mini-games");
    case RI_CLEAN: return TR("Bath and tidy up");
    case RI_MED: return TR(G.pet.sick ? "Feeling unwell" : "Not needed right now");
    case RI_SPIRIT: return TR("Pray or read the Bible");
    default: return TR(G.pet.asleep ? "Gently wake" : can_tuck(game_now()) ? "Tuck in for the night" : "A short rest");
    }
}

static void do_sleep_toggle(void) {
    if (G.pet.asleep) {
        act_wake();
        if (is_night(game_now())) toast(TRF("{name} is up, but still sleepy", "name", pname()), A_I_TOAST_MOON, 2600);
        seq_start(SEQ_WAKE, 0);
    } else {
        int kind = act_sleep();
        G.events &= ~(u32)EV_SLEEP;
        toast(kind == SLEEP_NIGHT ? TRF("Good night, {name}", "name", pname()) : TR("Nap time"), A_I_TOAST_MOON, 2000);
        seq_start(SEQ_TOBED, 0);
    }
}

static void ring_choose(scr_t *s) {
    int i = s->sel;
    if (G.pet.asleep && i != RI_SLEEP && i != RI_STATUS) { sfx(SFX_DENY); toast(TRF("Shh… {name} is sleeping", "name", pname()), A_I_TOAST_MOON, 2000); return; }
    sfx(SFX_SELECT);
    pop();
    if (i == RI_FEED) push(SC_FEED);
    else if (i == RI_PLAY) push(SC_PLAY);
    else if (i == RI_SPIRIT) push(SC_SPIRIT);
    else if (i == RI_CLEAN) seq_start_walk(SEQ_CLEAN, 0);
    else if (i == RI_MED) {
        if (!G.pet.sick) { pet_play(PA_REFUSE, 900, 0); sfx(SFX_DENY); toast(TRF("{name} feels fine", "name", pname()), A_I_TOAST_CROSS, 2000); return; }
        seq_start(SEQ_MED, 0);
    } else if (i == RI_SLEEP) do_sleep_toggle();
    else push(SC_STATUS);
}
static void feed_choose(int kind) {
    if (G.pet.need[N_HUNGER] >= NEED(96)) { pet_play(PA_REFUSE, 900, 0); sfx(SFX_DENY); toast(TRF("{name} is full", "name", pname()), A_I_TOAST_BOWL, 2000); return; }
    seq_start_walk(SEQ_FEED, kind);
}
static void play_choose(int kind) {
    if (G.pet.need[N_ENERGY] < NEED(26)) { pet_play(PA_REFUSE, 900, 0); sfx(SFX_DENY); toast(TRF("{name} is too tired to play", "name", pname()), A_I_TOAST_BOLT, 2000); return; }
    if (kind == 0) { push(SC_CATCH); catch_start(); } else { push(SC_RHYTHM); rhythm_start(); }
}

static void draw_hud(int a) {
    if (a < 6 || !G.has_pet) return;
    gfx_alpha(a);
    int yo = -((256 - a) * 10 >> 8);
    gfx_xf_push(); gfx_xf_translate(0, Q(yo));
    int pw = (TWq(TY_BODY, pname()) + Q(40) + 15) >> 4;
    panel(6, 6, pw, 24, 12);
    gfx_circle(Q(19), Q(18), Q(8.5), ACC, 256);
    icon(A_I_PAW_HUD, 19, 18);
    tx(TY_BODY, pname(), Q(33), Q(18.5), INK, AL_LEFT);
    const char *st = str_upper(TR(STAGE_LABEL[G.pet.stage]));
    int sw = (TWq(TY_MICRO, st) + Q(16) + 15) >> 4;
    th_chip(Q(9), Q(34), Q(sw), Q(16), -1, ACC2, 1, 1);
    tx_on(TY_MICRO, st, Q(9) + Q(sw) / 2, Q(42.5), ACC2, AL_CENTER, Q(0.3));
    int bw = battery_tag(314, 6);
    u32 t = game_now();
    int h = hour_of(t), night = h >= 19 || h < 6;
    char tm[8]; char *p = fmt_2(tm, (u32)h); p = fmt_s(p, ":"); fmt_2(p, (u32)minute_of(t));
    int tw0 = imax(TWq(TY_BODY, tm), imax(TWq(TY_BODY, "00:00"), imax(TWq(TY_BODY, "08:88"), TWq(TY_BODY, "22:22"))));
    int w = (Q(36) + tw0 + 15) >> 4;
    int xq = imax(Q(6 + pw + 6), imin(Q(SW - w) / 2, Q(314 - bw - 6 - w))), x = (xq + 8) >> 4;
    panel(x, 6, w, 24, 12);
    icon_f(night ? A_I_MOON_HUD : A_I_SUN, Q(x + 14), Q(17.5));
    tx(TY_BODY, tm, Q(x + 26) + tw0 / 2, Q(18.5), INK, AL_CENTER);
    gfx_xf_pop();
    gfx_alpha(256);
}

static void draw_thought(void) {
    if (!G.has_pet || G.pet.asleep || busy() || !is_top(SC_HOME) || hud_a < 128) return;
    int lows[N_COUNT], n = 0;
    for (int k = 0; k < N_COUNT; k++) if (k == N_HEALTH ? G.pet.sick : G.pet.need[k] < NEED(45)) lows[n++] = k;
    if (!n) return;
    int k = lows[(T / 2400) % (u32)n];
    int bx = iclamp(head_x() + 30, 20, SW - 20), by = imax(46, head_y() - 6) + (wave(T, 2618) * 2 >> 12);
    gfx_circle(Q(bx), Q(by + 2), Q(15), SHADE, SHADE_A);
    gfx_circle(Q(bx), Q(by), Q(15), EDGE, 256);
    gfx_circle(Q(bx - 15), Q(by + 12), Q(4.4), EDGE, 256);
    gfx_circle(Q(bx - 21), Q(by + 18), Q(2.6), EDGE, 256);
    gfx_circle(Q(bx), Q(by), Q(13.4), PANEL, 256);
    gfx_circle(Q(bx - 15), Q(by + 12), Q(3.1), PANEL, 256);
    gfx_circle(Q(bx - 21), Q(by + 18), Q(1.5), PANEL, 256);
    int ps = 4096 + (isin((int)(T * 815 / 1000)) * 75 >> 10) / 1;
    gfx_xf_push();
    gfx_xform(Q(bx), Q(by), ps, ps);
    icon(ID_THOUGHT[k], 0, 0);
    gfx_xf_pop();
}

static void draw_ring(scr_t *s, int v) {
    dim(v, 77);
    static const int RIDS[RING_N] = { A_I_RING_0, A_I_RING_1, A_I_RING_2, A_I_RING_3, A_I_RING_4, A_I_RING_5, A_I_RING_6 };
    static const int RON[RING_N] = { A_I_RING_ON_0, A_I_RING_ON_1, A_I_RING_ON_2, A_I_RING_ON_3, A_I_RING_ON_4, A_I_RING_ON_5, A_I_RING_ON_6 };
    static const u16 RC[RING_N] = { RGB(0xF7B801), RGB(0xFF9F43), RGB(0xFF6B9A), RGB(0x3DB8F5), RGB(0x4CC97B), RGB(0xA55BE0), RGB(0x8E7CF0) };
    static const s16 RCOS[RING_N] = { 0, 3202, 3993, 1777, -1777, -3993, -3202 }, RSIN[RING_N] = { -4096, -2554, 911, 3690, 3690, 911, -2554 };
    int t = (int)(T - s->t0);
    for (int j = 0; j < RING_N; j++) {
        int on = j == s->sel, i = j;
        int k = ease_back(prog(t, j * 35, 300));
        if (s->leaving) k = (int)((s64)k * v >> 12);
        int x = Q(160) + (int)((s64)(RCOS[j] * 106 * 16 >> 12) * k >> 12), y = Q(88) + (int)((s64)(RSIN[j] * 58 * 16 >> 12) * k >> 12);
        int pop_ = on ? 4096 + (ease_back(prog((int)(T - s->bump0), 0, 220)) * 28 / 100) : 4096;
        int r = (int)((s64)Q(16.5) * pop_ / 4096 * imax(41, k) / 4096);
        gfx_alpha(imin(256, k * 358 >> 12));
        gfx_circle(x, y + Q(2.5), r, SHADE, SHADE_A);
        if (on) {
            gfx_ring(x, y, r + Q(2.5) + (wave(ut(), 1047) * 19 >> 12), Q(2), WHITE, 230);
            gfx_circle(x, y, r, RC[i], 256);
            gfx_ellipse(x, y - r * 42 / 100, r * 72 / 100, r * 42 / 100, 0, WHITE, 56);
            int sc = (int)((s64)r * 64 / 5);
            gfx_xf_push(); gfx_xform(x, y, sc, sc); icon(RON[i], 0, 0); gfx_xf_pop();
        } else {
            gfx_circle(x, y, r, EDGE, 256);
            gfx_circle(x, y - Q(0.6), r - Q(1.6), PANEL, 256);
            int sc = (int)((s64)r * 31 / 2);
            gfx_xf_push(); gfx_xform(x, y, sc, sc); icon(RIDS[i], 0, 0); gfx_xf_pop();
        }
        gfx_alpha(256);
    }
    int k = (int)((s64)ease_back(prog(t, 120, 300)) * v >> 12);
    if (k <= 0) return;
    const char *lab = ring_label(s->sel), *sub = ring_sub(s->sel);
    int lw = imax(TWq(TY_HEAD, lab), TWq(TY_SMALL, sub)) + Q(36);
    pop_begin(Q(160), Q(193), k, k);
    gfx_alpha(imin(256, k >> 4));
    panel_q(-lw / 2, Q(-20), lw, Q(40), Q(14));
    tx(TY_HEAD, lab, 0, Q(-7.5), INK, AL_CENTER);
    tx(TY_SMALL, sub, 0, Q(10.5), SOFT, AL_CENTER);
    gfx_alpha(256);
    pop_end();
}

static void draw_choice(scr_t *s, int v, const char *title, const int *ic, const int *ic_on, const u16 *col,
                        const char *const *label, const char *const *sub) {
    dim(v, 77);
    int t = (int)(T - s->t0);
    int k0 = ease_back(prog(t, 0, 300)); if (s->leaving) k0 = (int)((s64)k0 * v >> 12);
    pop_begin(Q(160), Q(26), k0, k0);
    ribbon(0, -12, TR(title), TY_HEAD, 24, 110);
    pop_end();
    int cw = 126, gap = 10, total = 2 * cw + gap;
    for (int i = 0; i < 2; i++) {
        int on = i == s->sel;
        int k = ease_back(prog(t, 50 + i * 60, 320)); if (s->leaving) k = (int)((s64)k * v >> 12);
        int x = 160 - total / 2 + i * (cw + gap) + cw / 2;
        int y = Q(134) + (((4096 - k) * 30 * 16) >> 12) - (on ? Q(5) + (ease_back(prog((int)(T - s->bump0), 0, 250)) * 48 >> 12) : 0);
        int sc = on ? XF_S(1.05) : XF_S(0.96);
        pop_begin(Q(x), y, sc, sc);
        gfx_alpha(iclamp(k * 333 >> 12, 0, 256));
        panel_edge(Q(-cw / 2), Q(-56), Q(cw), Q(112), Q(16), on ? ACC : EDGE);
        if (on) {
            gfx_rrect(Q(-cw / 2) - Q(0.5), Q(-56.5), Q(cw + 1), Q(111), Q(16.5), ACC, 256);
            gfx_rrect(Q(-cw / 2) + Q(1.5), Q(-54.5), Q(cw - 3), Q(107), Q(14.5), PANEL, 256);
        }
        gfx_circle(0, Q(-23), Q(25), on ? col[i] : TRACK, 256);
        gfx_ellipse(0, Q(-33), Q(18), Q(10), 0, WHITE, 51);
        icon_f(on ? ic_on[i] : ic[i], 0, Q(-23) + (on ? wave(ut(), 1257) * 24 >> 12 : 0));
        tx(TY_HEAD, TR(label[i]), 0, Q(18), INK, AL_CENTER);
        tx(TY_SMALL, TR(sub[i]), 0, Q(38), SOFT, AL_CENTER);
        gfx_alpha(256);
        pop_end();
    }
}

static void draw_feed(scr_t *s, int v) {
    static const int i0[2] = { A_I_CARD_MEAL, A_I_CARD_SNACK }, i1[2] = { A_I_CARD_MEAL_ON, A_I_CARD_SNACK };
    static const u16 c[2] = { RGB(0xFF9F43), RGB(0xE9B872) };
    static const char *const l[2] = { "Meal", "Snack" }, *const sb[2] = { "Fills the tummy", "A happy treat" };
    draw_choice(s, v, "Feed", i0, i1, c, l, sb);
}
static void draw_play(scr_t *s, int v) {
    static const int i0[2] = { A_I_CARD_CATCH, A_I_CARD_DANCE }, i1[2] = { A_I_CARD_CATCH_ON, A_I_CARD_DANCE_ON };
    static const u16 c[2] = { RGB(0xFF5A5F), RGB(0x8E7CF0) };
    static const char *const l[2] = { "Catch", "Rhythm" }, *const sb[2] = { "Turn to move", "Tap on the beat" };
    draw_choice(s, v, "Play", i0, i1, c, l, sb);
}
static void draw_spirit(scr_t *s, int v) {
    static const int i0[2] = { A_I_CARD_PRAY, A_I_CARD_BIBLE }, i1[2] = { A_I_CARD_PRAY_ON, A_I_CARD_BIBLE_ON };
    static const u16 c[2] = { RGB(0xA55BE0), RGB(0x8E2D3A) };
    static const char *const l[2] = { "Pray", "Bible" }, *const sb[2] = { "A quiet prayer", "Read a story" };
    draw_choice(s, v, "Spirit", i0, i1, c, l, sb);
}

static void home_wheel(scr_t *s, int d) { (void)s; home_input_wheel(d); }
static void ring_wheel(scr_t *s, int d) { sel_move(s, d, RING_N, 1); s->bump0 = T; sfx(SFX_TICK); }
static void choice_wheel(scr_t *s, int d) { int o = s->sel; sel_move(s, d, 2, 0); if (s->sel != o) sfx(SFX_TICK); }

static void home_button(scr_t *s, int b) {
    (void)s;
    if (busy()) return;
    if (b == UI_CENTER) { sfx(SFX_OPEN); push(SC_RING); }
    else if (b == UI_MENU) { sfx(SFX_OPEN); push(SC_MENU); }
    else if (b == UI_PLAY) boo();
    else if ((b == UI_PREV || b == UI_NEXT) && G.has_pet) { sfx(SFX_SWOOSH); ui_open_catalog(b == UI_PREV ? -1 : 1); }
}
static void ring_button(scr_t *s, int b) {
    if (b == UI_MENU) { sfx(SFX_BACK); pop(); } else if (b == UI_CENTER) ring_choose(s);
}
static void spirit_button(scr_t *s, int b) {
    if (b == UI_MENU) { sfx(SFX_BACK); pop(); }
    else if (b == UI_CENTER) { int k = s->sel; sfx(SFX_SELECT); pop(); seq_start_walk(SEQ_SPIRIT, k); }
}
static void feed_button(scr_t *s, int b) {
    if (b == UI_MENU) { sfx(SFX_BACK); pop(); } else if (b == UI_CENTER) { int k = s->sel; sfx(SFX_SELECT); pop(); feed_choose(k); }
}
static void play_button(scr_t *s, int b) {
    if (b == UI_MENU) { sfx(SFX_BACK); pop(); }
    else if (b == UI_CENTER) { int k = s->sel; sfx(SFX_SELECT); pop(); play_choose(k); }
}
static int home_edges(scr_t *s, int ids[2]) {
    (void)s;
    if (!G.has_pet || !G.pet.name[0] || busy()) return 0;
    ids[0] = A_I_EDGE_HANGER; ids[1] = A_I_EDGE_SHOP;
    return 1;
}

static int home_hints(scr_t *s, hint_t *h) {
    (void)s;
    int n = 0;
    if (busy() || !G.has_pet) return 0;
    if (G.pet.asleep) { HINT(G_CENTER, "Care"); HINT(G_MENU, "Menu"); }
    else { HINT(G_WHEEL, "Pet"); HINT(G_CENTER, "Care"); HINT(G_PLAY, "Boo!"); HINT(G_MENU, "Menu"); }
    return n;
}
static int choose_hints(scr_t *s, hint_t *h) {
    (void)s;
    int n = 0;
    HINT(G_WHEEL, "Choose"); HINT(G_CENTER, "OK"); HINT(G_MENU, "Back");
    return n;
}

static void home_hook_update(int dt) {
    if (G.has_pet) {
        load_pet_art();
        boo_events();
        int top = is_top(SC_HOME);
        if (!busy()) {
            if (G.pet.asleep && !pet_bed) seq_start(SEQ_TOBED, 0);
            else if (!G.pet.asleep && pet_bed) seq_start(SEQ_WAKE, 0);
        }
        if (!busy() && top && !G.pet.asleep) {
            pending_t pd;
            if (take_pending(&pd)) {
                scr_t *s = push(SC_PAYOUT);
                s->pay = pd;
            } else if (G.pet.grew) seq_start_walk(SEQ_GROW, 0);
            else if (G.pet.retire_ready) ui_start_farewell();
            else if (!greeted) {
                greeted = 1;
                if (G.away > 4 * 3600) greet();
            } else if (pet_act() == PA_IDLE && !G.pet.sick && wander_on) {
                wander_t -= dt;
                if (wander_t < 1500 && !wt_set) {
                    wt_x = (int)(wrnd() % 9421) - 4710; wt_z = -819 + (int)(wrnd() % 4096);
                    wt_set = 1;
                }
                if (wt_set) pet_walk_prefetch(wt_x, wt_z);
                if (wander_t < 0) {
                    wander_t = 5000 + (int)(wrnd() % 7000);
                    wt_set = 0;
                    pet_walk_to(wt_x, wt_z);
                }
            }
        }
    }
    seq_update();

    if (pet_bed && G.pet.asleep && is_top(SC_HOME) && !busy() && !stage_on && (z_t -= dt) < 0) {
        z_t = 1150;
        fx_t *p = fx_add(FX_Z, head_x() + 10, head_y() + 2, 9, -15, 12, 1800);
        p->grow = 1;
    }
    int banner_on = banner_active();
    hud_a += ((is_top(SC_HOME) && seq != SEQ_GROW && !banner_on && ui_letterbox_amount() < 2048 ? 256 : 0) - hud_a) * imin(256, dt * 9 * 256 / 1000) >> 8;
}

static void draw_stink(void) {
    if (!G.has_pet || hud_a < 77) return;
    for (int m = 0; m < G.pet.messes; m++) {
        int sx = home_pt[pet_dstage()][HP_STINK0 + m][0], sy = home_pt[pet_dstage()][HP_STINK0 + m][1];
        for (int k = -1; k <= 1; k++) {
            int dx = k * 5, pts[14];
            int drift = (int)(((T * 6 * 16 / 1000) + (u32)((dx + 8) * 16)) & 63);
            for (int i = 0; i <= 6; i++) {
                pts[i * 2] = (sx + dx) * 16 + (isin(i * 213 + (int)(T * 652 / 1000) + dx * 163) * 26 >> 12);
                pts[i * 2 + 1] = sy * 16 - i * 35 - drift;
            }
            gfx_polyline(pts, 7, 22, RGB(0x7A5C3A), 192);
        }
    }
}

static void home_hook_draw(int pan) {
    (void)pan;
    draw_stink();
    draw_thought();
    draw_hud(hud_a);
}
static void home_hook_init(void) {
    if (G.has_pet) load_pet_art();
    greeted = 0;
    wseed = 0x9E3779B1u ^ (u32)G.coins * 2654435761u;
    if (G.has_pet && G.resumed && G.pet.asleep) { pet_bed = 1; pet_play(PA_SLEEP, 0, 0); pet_bed_cut(); }
}
static int home_hook_keep_awake(void) { return busy(); }

static const screen_def_t home_def = { .input_wheel = home_wheel, .input_button = home_button, .hints = home_hints, .hint_fade = 1, .edges = home_edges };
static const screen_def_t ring_def = { .input_wheel = ring_wheel, .input_button = ring_button, .draw = draw_ring, .hints = choose_hints };
static const screen_def_t feed_def = { .input_wheel = choice_wheel, .input_button = feed_button, .draw = draw_feed, .hints = choose_hints };
static const screen_def_t play_def = { .input_wheel = choice_wheel, .input_button = play_button, .draw = draw_play, .hints = choose_hints };
static const screen_def_t spirit_def = { .input_wheel = choice_wheel, .input_button = spirit_button, .draw = draw_spirit, .hints = choose_hints };
static const ui_hook_t home_hook = { .init = home_hook_init, .update = home_hook_update, .draw_base = home_hook_draw, .keep_awake = home_hook_keep_awake };

void ui_home_register(void) {
    ui_screen_register(SC_HOME, &home_def);
    ui_screen_register(SC_RING, &ring_def);
    ui_screen_register(SC_FEED, &feed_def);
    ui_screen_register(SC_PLAY, &play_def);
    ui_screen_register(SC_SPIRIT, &spirit_def);
    ui_seq_register(SEQ_FEED, seq_feed);
    ui_seq_register(SEQ_CLEAN, seq_clean);
    ui_seq_register(SEQ_MED, seq_med);
    ui_seq_register(SEQ_TOBED, seq_tobed);
    ui_seq_register(SEQ_WAKE, seq_wake);
    ui_seq_register(SEQ_GROW, seq_grow);
    ui_seq_register(SEQ_SPIRIT, seq_spirit);
    ui_hook_add(&home_hook);
}
