#include "ui_int.h"
#include "catalog.h"
#include "room.h"
#include "wear.h"

#define TAKEOFF_CLEARS_PREVIEW 0

#define Z 4096
#define ROWS 5
#define PANEL_W 204
#define NO_PREVIEW (-2)

static const u8 STOP_CAT[CS_STOPS] = { CAT_ROOM, CAT_CLOTHES, CAT_ACC, CAT_HUD };
static const int ID_CAT_ICON[CAT_COUNT] = { A_I_CAT_SHIRT, A_I_CAT_HAT, A_I_CAT_LAMP, A_I_CAT_PALETTE };
static const int ID_EDGE_ICON[CAT_COUNT] = { A_I_EDGE_SHIRT, A_I_EDGE_HAT, A_I_EDGE_LAMP, A_I_EDGE_PALETTE };

typedef struct {
    int shop;
    int i;
    int scroll;
    int shake_ms, nudge_ms;
    int swap_ms;
    int swap_dir;
    int mem[CS_STOPS];
} cat_t;

static struct {
    int open;
    int n;
    int list[IT_COUNT];
    int covered;
    int at_spot;
    int buy;
    int swapped;
    s8 prev[SLOT_COUNT];
    s8 real[SLOT_COUNT];
    int theme;
    u32 rs;
} K = { .theme = -3, .rs = 2463534242u };

static cat_t *cat_of(scr_t *s) { return SCR_PRIV(s, cat_t); }
static scr_t *find_cat(void) {
    for (int i = nstack - 1; i >= 0; i--) if (stack[i].kind == SC_CATALOG) return &stack[i];
    return NULL;
}
static int cat_of_stop(const cat_t *c) { return STOP_CAT[c->i]; }
static int wearable(int slot) { return slot <= SLOT_NECK; }
static int closeup_of(int slot) { return slot == SLOT_PLANT ? CZ_PLANT : slot == SLOT_WALL ? CZ_WALL : slot == SLOT_FURN ? CZ_FURN : CZ_NONE; }

static void preview(scr_t *s) {
    cat_t *c = cat_of(s);
    for (int i = 0; i < SLOT_COUNT; i++) K.prev[i] = NO_PREVIEW;
    int it = s->sel < K.n ? K.list[s->sel] : -1;
    if (it >= 0) K.prev[ITEMS[it].slot] = (s8)it;
    cat_cam_goto(c->shop, c->i, it >= 0 ? closeup_of(ITEMS[it].slot) : CZ_NONE);
}
static void build(scr_t *s) {
    cat_t *c = cat_of(s);
    int all[IT_COUNT], n = items_in_cat(cat_of_stop(c), c->shop, all);
    K.n = 0;
    for (int i = 0; i < n; i++) {
        int it = all[i];
        if (wearable(ITEMS[it].slot) && !wear_available(it, G.pet.species, pet_dstage())) continue;
        K.list[K.n++] = it;
    }
    s->sel = iclamp(s->sel, 0, imax(0, K.n - 1));
    preview(s);
}
static void walk_pet(const cat_t *c) {
    if (!G.has_pet || G.pet.asleep || G.pet.sick) return;
    int x, z;
    if (cat_cam_pet_spot(c->shop, c->i, &x, &z)) { pet_walk_to_speed(x, z, 8602); K.at_spot = 1; }
    else if (K.at_spot || pet_walking()) { pet_walk_to_speed(c->shop ? 2048 : -2048, 614, 8602); K.at_spot = 0; }
}
static void go(scr_t *s, int d) {
    cat_t *c = cat_of(s);
    c->mem[c->i] = s->sel;
    c->i += d; s->sel = c->mem[c->i]; c->scroll = imax(0, s->sel - 2) * Z;
    c->swap_ms = 0; c->swap_dir = ((d > 0) == c->shop) ? 1 : -1;
    sfx(SFX_SWOOSH);
    build(s); walk_pet(c);
}

static void open_catalog(int shop) {
    scr_t *s = push(SC_CATALOG);
    cat_t *c = cat_of(s);
    c->shop = shop; c->swap_ms = 1000;
    K.open = 1; K.covered = 0; K.at_spot = 0;
    build(s);
    walk_pet(c);
}
void ui_open_catalog(int dir) { open_catalog(dir > 0); }
void ui_catalog_open(int shop, int stop, int sel) {
    while (find_cat()) pop();
    open_catalog(shop);
    scr_t *s = find_cat();
    cat_t *c = cat_of(s);
    c->i = iclamp(stop, 0, CS_STOPS - 1); s->sel = sel; c->scroll = 0;
    build(s); c->scroll = imax(0, s->sel - 2) * Z;
    walk_pet(c);
}

static void catalog_exit(void) {
    K.open = 0;
    for (int i = 0; i < SLOT_COUNT; i++) K.prev[i] = NO_PREVIEW;
    cat_cam_home();
    if (G.has_pet && !G.pet.asleep && (pet_act() == PA_WALK || pet_act() == PA_IDLE)) {
        K.rs ^= K.rs << 13; K.rs ^= K.rs >> 17; K.rs ^= K.rs << 5;
        pet_walk_to_speed((int)(K.rs % 3277) - 1638, 614, 8602);
    }
}

static void cat_wheel(scr_t *s, int d) {
    int n = iclamp(s->sel + d, 0, imax(0, K.n - 1));
    if (n != s->sel) { s->sel = n; sfx(SFX_TICK); preview(s); }
}
static void sparks_at_pet(int it) {
    int cat = ITEMS[it].cat;
    if (cat == CAT_HUD) return;
    int x = 70, y = 110;
    if (cat != CAT_ROOM) { x = body_x(); y = body_y(); cat_cam_point(&x, &y); y -= 10; }
    fx_sparks(x, y, 8, RGB(0xFFE08A));
}
static void cat_button(scr_t *s, int b) {
    cat_t *c = cat_of(s);
    int inward = c->shop ? UI_PREV : UI_NEXT, outward = c->shop ? UI_NEXT : UI_PREV;
    if (b == UI_MENU) { sfx(SFX_BACK); pop(); return; }
    if (b == inward) { if (c->i == 0) { sfx(SFX_SWOOSH); pop(); } else go(s, -1); return; }
    if (b == outward) { if (c->i < CS_STOPS - 1) go(s, 1); else { sfx(SFX_DENY); c->nudge_ms = 300; } return; }
    if (b != UI_CENTER || s->sel >= K.n) return;
    int it = K.list[s->sel];
    const item_t *I = &ITEMS[it];
    if (!item_owned(it)) {
        if (G.coins < I->price) {
            sfx(SFX_DENY); c->shake_ms = 350;
            toast(TRF("You need {n} more coins", "n", TI(I->price - G.coins)), A_I_TOAST_COIN, 2000);
            return;
        }
        sfx(SFX_SELECT);
        K.buy = it;
        open_dialog(DLG_BUY, TR(I->name), TRF("Buy this for {n} coins?", "n", TI(I->price)));
        K.covered = 1;
        return;
    }
    if (item_worn(it)) {
        if (slot_optional(I->slot)) {
            equip(I->slot, -1); sfx(SFX_BACK);
            if (TAKEOFF_CLEARS_PREVIEW) K.prev[I->slot] = NO_PREVIEW;
        } else { sfx(SFX_DENY); toast(TR("Already in use"), A_I_TOAST_CHECK, 2000); }
    } else {
        equip(I->slot, it); sfx(SFX_SELECT);
        sparks_at_pet(it);
    }
}
void ui_catalog_buy_confirmed(void) {
    int it = K.buy;
    if (it < 0 || it >= IT_COUNT || !buy_item(it)) return;
    const item_t *I = &ITEMS[it];
    sfx(SFX_COIN); fx_coins(250, 30, 8); fx_sparks(70, 110, 12, RGB(0xFFE08A));
    toast(TRF("{item} is yours!", "item", TR(I->name)), A_I_TOAST_GIFT, 2000);
    if (G.has_pet && pet_act() == PA_IDLE && I->cat != CAT_ROOM && I->cat != CAT_HUD) pet_play(PA_JOY, 900, 0);
}

static void cat_update(scr_t *s, int dt) {
    cat_t *c = cat_of(s);
    c->shake_ms = imax(0, c->shake_ms - dt); c->nudge_ms = imax(0, c->nudge_ms - dt); c->swap_ms = imin(10000, c->swap_ms + dt);
    int target = iclamp(s->sel - 2, 0, imax(0, K.n - ROWS)) * Z;
    c->scroll += (int)((s64)(target - c->scroll) * ease_k(dt, 16) >> 12);
    if (iabs(target - c->scroll) < 4) c->scroll = target;
}

static void apply_preview(void) {
    if (K.swapped || !K.open) return;
    for (int i = 0; i < SLOT_COUNT; i++) {
        K.real[i] = G.equip[i];
        if (K.prev[i] != NO_PREVIEW) G.equip[i] = K.prev[i];
    }
    K.swapped = 1;
}
static void remove_preview(void) {
    if (!K.swapped) return;
    for (int i = 0; i < SLOT_COUNT; i++) if (K.prev[i] != NO_PREVIEW || 1) G.equip[i] = K.real[i];
    K.swapped = 0;
}
static void pre_update(int dt) { (void)dt; apply_preview(); }
static void pre_draw(int pan) { (void)pan; apply_preview(); }
static void post_update(int dt) { (void)dt; remove_preview(); }
static void post_draw(int pan) { (void)pan; remove_preview(); }

static void cat_hook_update(int dt) {
    int hud = G.equip[SLOT_HUD];
    if (hud != K.theme) { K.theme = hud; if (hud >= HUD_FIRST && hud < HUD_FIRST + HUD_COUNT) theme_set(hud - HUD_FIRST); }
    if (K.open) {
        scr_t *s = find_cat();
        if (!s) catalog_exit();
        else if (busy()) { while (find_cat()) pop(); catalog_exit(); cat_cam_reset(); }
        else {
            if (K.covered && is_top(SC_CATALOG)) { K.covered = 0; build(s); }
            cat_update(s, dt);
        }
    }
    cat_cam_update(dt);
}
static void cat_hook_draw(int pan) {
    (void)pan;
    if (stage_on || life_scene_active() || !cat_cam_active()) return;
    cat_cam_draw_bg();
    cat_cam_draw_pet();
}

static void draw_catalog(scr_t *s, int v) {
    cat_t *c = cat_of(s);
    int shop = c->shop, k = ease_out(v), side = shop ? 1 : -1;
    int w = PANEL_W, sc = s->sel;
    int bump = side * ((isin(c->nudge_ms * 6519 / 1000) * c->nudge_ms * 7 * 16) / (4096 * 1000));
    int xq = Q(shop ? SW - 24 - w : 24) + side * (((Z - k) * 210 * 16) >> 12) + bump;
    const int py = 20, ph = 194;
    if (shop) {
        gfx_xf_push();
        gfx_xf_translate(-(((Z - k) * 60 * 16) >> 12), -(((Z - k) * 40 * 16) >> 12));
        coin_tag(8, 6, G.coins, 0);
        gfx_xf_pop();
    }
    panel_q(xq, Q(py), Q(w), Q(ph), Q(14));
    gfx_xf_push();
    gfx_xf_translate(xq & 15, -(((Z - k) * 40 * 16) >> 12));
    ribbon((xq >> 4) + w / 2, 2, TR(shop ? "SHOP" : "WARDROBE"), TY_HEAD, 22, 110);
    gfx_xf_pop();
    for (int j = 0; j < CS_STOPS; j++) {
        int idx = shop ? j : CS_STOPS - 1 - j, px = xq + Q(w - 14) - (CS_STOPS - 1 - j) * Q(9);
        if (idx == c->i) gfx_rrect(px - Q(4.5), Q(37.5), Q(9), Q(6), Q(3), ACC, 256);
        else gfx_circle(px, Q(40.5), Q(2.8), TRACK, 256);
    }
    int sk = ease_out(prog(c->swap_ms, 0, 280));
    int sx0 = c->swap_dir * (((Z - sk) * 22 * 16) >> 12);
    int px0 = (xq + 8) >> 4;
    gfx_clip(px0 + 3, py + 2, w - 6, ph - 4);
    int ga = gfx_get_alpha();
    gfx_alpha(ga * (64 + 192 * sk / Z) >> 8);
    gfx_xf_push();
    gfx_xf_translate(sx0, 0);
    chip_q(xq + Q(10), Q(28), Q(24), Q(24), Q(12), ACC, 1, 1);
    icon_f(ID_CAT_ICON[cat_of_stop(c)], xq + Q(22), Q(39.5));
    tx(TY_HEAD, TR(CAT_LABEL[cat_of_stop(c)]), xq + Q(40), Q(40.5), INK, AL_LEFT);
    gfx_rrect(xq + Q(10), Q(55.5), Q(w - 20), Q(1.5), Q(1), EDGE, 256);
    const int y0 = 59, rh = 26;
    {
        int sxp = (sx0 + 8) >> 4;
        int l0 = imax(px0 + 3, px0 + 4 + sxp), l1 = imin(px0 + w - 3, px0 + w - 4 + sxp);
        gfx_clip(l0, y0 - 1, imax(0, l1 - l0), rh * ROWS + 2);
    }
    if (!K.n) {
        char nl[3][48]; int nn = wrap_n(TY_BODY, TR("Nothing here yet."), w - 36, nl, 3);
        for (int i = 0; i < nn; i++) tx(TY_BODY, nl[i], xq + Q(w) / 2, Q(y0 + 36 + i * 18), SOFT, AL_CENTER);
        tx(TY_BODY, TR("Visit the Shop!"), xq + Q(w) / 2, Q(y0 + 44 + nn * 18), TH->text, AL_CENTER);
    }
    for (int i = 0; i < K.n; i++) {
        int y = Q(y0) + (int)((s64)(i * Z - c->scroll) * rh * 16 >> 12);
        if (y < Q(y0 - rh) || y > Q(y0 + rh * ROWS)) continue;
        int it = K.list[i];
        const item_t *I = &ITEMS[it];
        int on = i == sc, owned = item_owned(it), worn = item_worn(it);
        int sx = on ? (isin(c->shake_ms * 9778 / 1000) * c->shake_ms * 8 * 16) / (4096 * 1000) : 0;
        if (on) chip_q(xq + Q(6) + sx, y + Q(1), Q(w - 14), Q(rh - 3), Q(11), ACC, 1, 1);
        int cy = y + Q(rh) / 2 - Q(0.5);
        gfx_circle(xq + Q(18) + sx, cy, Q(7), on ? WHITE : EDGE, on ? 243 : 256);
        gfx_circle(xq + Q(18) + sx, cy, Q(5.4), RGB(I->sw), 256);
        gfx_ellipse(xq + Q(16.6) + sx, cy - Q(2.2), Q(2.4), Q(1.5), -81, WHITE, 90);
        if (on) tx_on(TY_BODY, TR(I->name), xq + Q(29) + sx, cy + Q(0.5), ACC, AL_LEFT, 0);
        else tx(TY_BODY, TR(I->name), xq + Q(29) + sx, cy + Q(0.5), INK, AL_LEFT);
        int rx = xq + Q(w - 13) + sx;
        if (worn) {
            chip_q(rx - Q(18), cy - Q(9), Q(18), Q(18), -1, on ? WHITE : RGB(0x2FAE5F), 0, 0);
            icon_f(on ? A_I_CHECK11_DEEP : A_I_CHECK11_W, rx - Q(9), cy);
        } else if (owned) {
            if (shop) icon_f(on ? A_I_CHECK12_INK : A_I_CHECK12_SOFT, rx - Q(9), cy);
        } else {
            const char *ps = TI(I->price);
            int pw = TWq(TY_SMALL, ps);
            int poor = G.coins < I->price;
            if (on) tx_on(TY_SMALL, ps, rx, cy + Q(0.5), ACC, AL_RIGHT, 0);
            else tx(TY_SMALL, ps, rx, cy + Q(0.5), poor ? RGB(0xC2364D) : INK, AL_RIGHT);
            icon_f(A_I_COIN12, rx - pw - Q(8), cy);
        }
    }
    gfx_clip(px0 + 3, py + 2, w - 6, ph - 4);
    if (K.n > ROWS) {
        int th = Q(rh * ROWS) * ROWS / K.n;
        int ty = Q(y0) + (int)((s64)(Q(rh * ROWS) - th) * c->scroll / ((K.n - ROWS) * Z));
        gfx_rrect(xq + Q(w - 5.5), Q(y0), Q(2.5), Q(rh * ROWS), Q(1.2), TRACK, 256);
        gfx_rrect(xq + Q(w - 5.5), ty, Q(2.5), th, Q(1.2), SOFT, 256);
    }
    gfx_xf_pop();
    gfx_noclip();
    gfx_alpha(ga);
    gfx_rrect(xq + Q(10), Q(y0 + rh * ROWS + 2), Q(w - 20), Q(1.5), Q(1), EDGE, 256);
    if (sc < K.n) {
        int it = K.list[sc];
        const item_t *I = &ITEMS[it];
        int owned = item_owned(it), worn = item_worn(it);
        const char *act = !owned ? TRF("Buy for {n}", "n", TI(I->price))
            : TR(worn ? (slot_optional(I->slot) ? "Take off" : "In use") : (I->cat == CAT_ROOM || I->cat == CAT_HUD) ? "Use this" : "Put on");
        int fy = Q(y0 + rh * ROWS) + Q(11.5);
        gfx_ring(xq + Q(18), fy, Q(5.5), Q(1.5), SOFT, 256);
        gfx_circle(xq + Q(18), fy, Q(2.4), SOFT, 256);
        tx(TY_BODY, act, xq + Q(29), fy + Q(0.5), INK, AL_LEFT);
        tx(TY_SMALL, TR(SLOT_LABEL[I->slot]), xq + Q(w - 12), fy + Q(0.5), SOFT, AL_RIGHT);
    }
}

static int cat_hints(scr_t *s, hint_t *h) {
    (void)s;
    int n = 0;
    HINT(G_WHEEL, "Choose"); HINT(G_CENTER, "OK"); HINT(G_MENU, "Back");
    return n;
}
static int cat_edges(scr_t *s, int ids[2]) {
    cat_t *c = cat_of(s);
    int out = c->i + 1 < CS_STOPS ? ID_EDGE_ICON[STOP_CAT[c->i + 1]] : -1;
    int inn = c->i > 0 ? ID_EDGE_ICON[STOP_CAT[c->i - 1]] : A_I_EDGE_HOUSE;
    ids[0] = c->shop ? inn : out;
    ids[1] = c->shop ? out : inn;
    return 1;
}

static const screen_def_t cat_def = { .input_wheel = cat_wheel, .input_button = cat_button, .draw = draw_catalog, .hints = cat_hints, .edges = cat_edges };
static const ui_hook_t pre_hook = { .update = pre_update, .draw_base = pre_draw };
static const ui_hook_t cat_hook = { .update = cat_hook_update, .draw_base = cat_hook_draw };
static const ui_hook_t post_hook = { .update = post_update, .draw_base = post_draw };

void ui_catalog_register_pre(void) { for (int i = 0; i < SLOT_COUNT; i++) K.prev[i] = NO_PREVIEW; ui_hook_add(&pre_hook); }
void ui_catalog_register(void) {
    ui_screen_register(SC_CATALOG, &cat_def);
    ui_hook_add(&cat_hook);
}
void ui_catalog_register_post(void) { ui_hook_add(&post_hook); }
