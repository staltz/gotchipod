#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <termios.h>
#include <sys/select.h>
#include <sys/time.h>
#include "plat.h"
#include "os.h"
#include "game.h"
#include "gfx.h"
#include "ui.h"
#include "items.h"
#include "room.h"
#include "wear.h"
#include "theme.h"
#include "i18n.h"
#include "assets.h"
#include "audio.h"
#include "petart.h"
#include "wear.h"
#include "catalog.h"
#include "dbgcmd.h"
#include "dbglink.h"

static u32 vms = 1000;
static u32 rtc_base = 0;
static u32 hold_sw;
static int batt_mv = 3950, batt_usb = 0, batt_chg = 0;
static u8 *heap_mem;
static u8 *asset_buf;
static u32 asset_len;
static long pushed;

void plat_init(void) {}
u8 *plat_heap(u32 *size) { *size = 0x09E00000u - 0x08800000u; if (!heap_mem) heap_mem = malloc(*size); return heap_mem; }
const u8 *plat_assets(u32 *size) {
    if (!asset_buf) {
        const char *path = getenv("TAMA_ASSETS") ? getenv("TAMA_ASSETS") : "payload/os/assets.bin";
        FILE *f = fopen(path, "rb");
        if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(1); }
        fseek(f, 0, SEEK_END); asset_len = (u32)ftell(f); fseek(f, 0, SEEK_SET);
        asset_buf = malloc(asset_len);
        if (fread(asset_buf, 1, asset_len, f) != asset_len) exit(1);
        fclose(f);
    }
    *size = asset_len;
    return asset_buf;
}

static u8 *art_buf;
static u32 art_len;
int plat_art_open(u32 *size, const char **why) {
    const char *e = getenv("TAMA_ART"), *ap = getenv("TAMA_ASSETS");
    char alt[512] = "payload/os/tamaart.bin";
    if (e && !strcmp(e, "none")) { *why = "file not found"; return -1; }
    if (ap && strrchr(ap, '/')) snprintf(alt, sizeof alt, "%.*stamaart.bin", (int)(strrchr(ap, '/') - ap + 1), ap);
    const char *cand[3] = { e, "build/os/TAMAART.BIN", alt };
    for (int i = e ? 0 : 1; i < (e ? 1 : 3); i++) {
        FILE *f = fopen(cand[i], "rb");
        if (!f) continue;
        fseek(f, 0, SEEK_END); art_len = (u32)ftell(f); fseek(f, 0, SEEK_SET);
        art_buf = malloc(art_len ? art_len : 1);
        if (fread(art_buf, 1, art_len, f) != art_len) { fclose(f); *why = "read error"; return -2; }
        fclose(f);
        *size = art_len;
        return 0;
    }
    *why = "file not found";
    return -1;
}
int plat_art_read(u32 off, void *dst, u32 len) {
    if (!art_buf || off > art_len || len > art_len - off) return -1;
    memcpy(dst, art_buf + off, len);
    return 0;
}
u32 plat_ms(void) { return vms; }
u32 plat_us(void) { return vms * 1000u; }

static u32 au_origin, au_done;
static s16 *wav;
static size_t wav_frames, wav_cap;
static void wav_write(void) {
    const char *path = getenv("TAMA_WAV");
    if (!path || !wav) return;
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return; }
    u32 bytes = (u32)(wav_frames * 4), rate = 44100, br = rate * 4;
    unsigned char h[44] = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 16, 0, 'd', 'a', 't', 'a' };
    u32 riff = 36 + bytes;
    memcpy(h + 4, &riff, 4); memcpy(h + 24, &rate, 4); memcpy(h + 28, &br, 4); memcpy(h + 40, &bytes, 4);
    fwrite(h, 1, 44, f);
    fwrite(wav, 4, wav_frames, f);
    fclose(f);
}
static void audio_render_to(u32 ms) {
    if (!au_origin) { au_origin = ms ? ms : 1; if (getenv("TAMA_WAV")) atexit(wav_write); }
    u64 target = (u64)(ms - au_origin) * 44100 / 1000;
    while (au_done < target) {
        s16 buf[2 * 1024];
        int n = (int)((target - au_done) < 1024 ? (target - au_done) : 1024);
        audio_mix(buf, n);
        au_done += (u32)n;
        if (getenv("TAMA_WAV")) {
            if (wav_frames + (size_t)n > wav_cap) { wav_cap = wav_cap ? wav_cap * 2 : 1u << 20; wav = realloc(wav, wav_cap * 4); }
            memcpy(wav + wav_frames * 2, buf, (size_t)n * 4);
            wav_frames += (size_t)n;
        }
    }
}
int plat_audio_ready(void) { return 1; }
void plat_audio_pump(void) { audio_render_to(vms); }
int host_clicks;
void plat_click(void) { host_clicks++; }
void plat_wait_until(u32 ms) { if ((s32)(ms - vms) > 0) vms = ms; audio_render_to(vms); }
void plat_input(input_t *in) { dbg_input(in); }
static u16 lcd[SW * SH];
void plat_present(const u16 *fb, int x, int y, int w, int h) {
    pushed += (long)w * h;
    if (x < 0 || y < 0 || x + w > SW || y + h > SH) { fprintf(stderr, "plat_present out of range %d,%d %dx%d\n", x, y, w, h); return; }
    for (int j = y; j < y + h; j++) memcpy(&lcd[j * SW + x], &fb[j * SW + x], (size_t)w * 2);
}
void plat_present_rects(const u16 *fb, const u16 (*r)[4], int n) { for (int i = 0; i < n; i++) plat_present(fb, r[i][0], r[i][1], r[i][2], r[i][3]); }
int plat_present_poll(void) { return 0; }
void plat_present_wait(void) {}
int plat_present_stats(char *buf, int max) { if (max > 0) buf[0] = 0; return 0; }
int plat_rtc_get(datetime_t *t) {
    const char *e = getenv("TAMA_RTC");
    return e && sscanf(e, "%d-%d-%d %d:%d:%d", &t->year, &t->month, &t->day, &t->hour, &t->min, &t->sec) == 6;
}
void plat_rtc_set(const datetime_t *t) { (void)t; }
void plat_battery(int *mv, int *usb, int *charging) { *mv = batt_mv; *usb = batt_usb; *charging = batt_chg; }
void plat_backlight(int level) { (void)level; }
void plat_display(int on) { (void)on; }
int plat_hold(void) { return (int)hold_sw; }
void plat_power_off(void) { printf("power off\n"); exit(0); }
int plat_debug(char *buf, int n) {
    u32 hs; plat_heap(&hs);
    int w = snprintf(buf, (size_t)n, "Simulator, heap %u MB, virtual time. Sleep none, sound idle.\n", (unsigned)(hs >> 20));
    if (w < 0 || w >= n) return n > 0 ? n - 1 : 0;
    w += assets_art_status(buf + w, n - w);
    int v = snprintf(buf + w, (size_t)(n - w), "\nUSB debug link: the simulator's pseudo-terminal (build/tama_sim --serve).");
    return v < 0 || v >= n - w ? n - 1 : w + v;
}
void plat_save_flush(int force) { (void)force; }
int plat_save_status(char *buf, int n) { return snprintf(buf, (size_t)n, "Saving: %s.", getenv("TAMA_SAVE") ? "to a file (simulator)" : "off (simulator)"); }

int plat_save_load(u8 *buf, int max) {
    const char *path = getenv("TAMA_SAVE");
    if (!path) return 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(buf, 1, (size_t)max, f);
    fclose(f);
    return (int)n;
}
void plat_save_store(const u8 *buf, int n) {
    const char *path = getenv("TAMA_SAVE");
    if (!path) return;
    char tmp[512];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return;
    size_t w = fwrite(buf, 1, (size_t)n, f);
    fclose(f);
    if (w == (size_t)n) rename(tmp, path);
}

static int gfxtest_mode;
static int pa_fy;
static int pa_sc = 102;
static void pa_cell(int col, int row, int cw, int chh, int body, int ov, int ov2) {
    const img_t *im = body >= 0x1000 ? petart_img(body) : PWALK(body & 255);
    if (!im) return;
    if (!pa_fy) pa_fy = im->y + im->h - 6;
    int dx = col * cw + cw / 2 - 160, dy = row * chh + chh - 6 - pa_fy;
    int ids[3] = { body, ov, ov2 };
    for (int k = 0; k < 3; k++) {
        int id = ids[k];
        if (id < 0) continue;
        const img_t *m = id >= 0x1000 ? petart_img(id) : id & 0x100 ? PWALK(id & 255) : PET(id);
        if (!m) continue;
        if (k == 0) gfx_sprite(m, dx, dy, 160 + dx, pa_fy + dy, pa_sc, pa_sc, 256, NULL, 2);
        gfx_sprite(m, dx, dy, 160 + dx, pa_fy + dy, pa_sc, pa_sc, 256, NULL, 1);
        int w = petart_wear_pose(id);
        if (k == 0 && w >= 0) wear_draw(w, dx, dy, 160 + dx, pa_fy + dy, pa_sc, pa_sc, 256, NULL);
    }
}
static void cmd_pastrip(const char *what, const char *a, const char *b) {
    gfxtest_mode = 1;
    gfx_xf_reset(); gfx_noclip(); gfx_alpha(256); gfx_offset(0, 0);
    for (int i = 0; i < SW * SH; i++) gfx_fb()[i] = RGB(0xD6DECC);
    int sp = G.pet.species, st = G.pet.stage, coat = G.pet.coat;
    pa_fy = 0; pa_sc = 102;
    assets_load_pet(sp, coat, st); assets_load_pwalk(sp, coat, st); assets_load_portraits();
    wear_load(sp, st, G.equip);
    wear_set_sick(G.pet.sick);
    if (!strcmp(what, "walk")) {
        int mood = atoi(a), blink = atoi(b);
        pa_sc = 120;
        for (int y = 0; y < PX_YAWS; y++) for (int r = 0; r < 3; r++) {
            int ph = r == 0 ? 0 : r == 1 ? 2 : 4;
            int body = -1, fo = -1, ice = -1;
            for (int tries = 0; tries < 400; tries++) {
                int ok = petart_walk(sp, coat, st, px_yaw_deg[y] * 1024 / 360, ph, mood, blink, &body, &fo, &ice);
                int internal = px_yaw_deg[y] == 90 || px_yaw_deg[y] == -90;
                if (ok && (!internal || ((!blink && mood != 4) || fo >= 0)) && (internal || PA_IS(body))) break;
                body = -1;
            }
            if (body >= 0) pa_cell(y, r, 40, 80, body, fo, ice);
            else fprintf(stderr, "pastrip: no walk frame for yaw %d phase %d\n", px_yaw_deg[y], ph);
        }
    } else if (!strcmp(what, "run")) {
        int eat = atoi(a);
        pa_sc = 140;
        for (int t = 0; t < 400 && !petart_game_ready(sp, coat, st, 0); t++) petart_pump();
        for (int l = 0; l < 3; l++) for (int ph = 0; ph < 5; ph++) {
            int ov = -1, body = petart_run((l - 1) * 3 * 4096, ph, eat, &ov);
            pa_cell(ph, l, 64, 80, body, ov, -1);
        }
    } else if (!strcmp(what, "dance")) {
        int state = atoi(a);
        pa_sc = 140;
        for (int t = 0; t < 400 && !petart_game_ready(sp, coat, st, 1); t++) petart_pump();
        for (int r = -1; r <= 1; r++) for (int tl = -1; tl <= 1; tl++) {
            int ov = -1, body = petart_dance(state == 0, r, tl, state == 2, &ov);
            pa_cell(r + 1, tl + 1, 100, 80, body, ov, -1);
        }
    } else if (!strcmp(what, "extras")) {
        pa_sc = 120;
        for (int t = 0; t < 400; t++) { int bd, ov; if (petart_turn(sp, coat, st, 0, 0, 0, &bd, &ov)) break; }
        for (int side = 0; side < 2; side++) for (int bl = 0; bl < 2; bl++) for (int mood = 0; mood < 5; mood++) {
            int bd, ov;
            if (petart_turn(sp, coat, st, side, mood, bl, &bd, &ov)) pa_cell(mood + 5 * bl, side, 32, 80, bd, ov, -1);
        }
        for (int mood = 0; mood < 4; mood++) for (int k = 0; k < 4; k++) {
            int ang = (k - 1) * pe_tail_amp_q12[mood];
            int id = petart_tail(sp, coat, st, mood, k == 3 ? pe_tail_base_q12[mood] : ang);
            if (id < 0) id = mood == 0 ? P_IDLE : mood == 1 ? P_SMILE : mood == 2 ? P_SAD : P_TIRED;
            pa_cell(mood * 4 + k, 2, 20, 80, id, -1, -1);
        }
        pa_cell(0, 3, 40, 80, P_JOY, petart_ice_joy(sp, coat, st), -1);
        pa_cell(1, 3, 40, 80, P_JOY, -1, -1);
    } else if (!strcmp(what, "spirit")) {
        pa_sc = 120;
        for (int t = 0; t < 400; t++) { int bd; if (petart_spirit(sp, coat, st, 0, &bd)) break; petart_pump(); }
        for (int k = 0; k < 2; k++) { int bd; if (petart_spirit(sp, coat, st, k, &bd)) pa_cell(k, 0, 160, 80, bd, -1, -1); else fprintf(stderr, "pastrip: no spirit frame %d\n", k); }
    } else if (!strcmp(what, "portrait")) {
        for (int t = 0; t < 400; t++) { if (petart_portrait(sp, coat, st, G.equip)) break; petart_pump(); }
        const img_t *bare = PORTRAIT(sp, coat, st), *wp = petart_portrait(sp, coat, st, G.equip);
        gfx_xf_push(); gfx_xform(Q(80), Q(120), 2 * 4096, 2 * 4096); if (bare) gfx_img(bare, 0, 0, 256); gfx_xf_pop();
        gfx_xf_push(); gfx_xform(Q(240), Q(120), 2 * 4096, 2 * 4096); if (wp) gfx_img(wp, 0, 0, 256); else if (bare) gfx_img(bare, 0, 0, 256); gfx_xf_pop();
    } else if (!strcmp(what, "food")) {
        assets_load_food();
        int bad = 0;
        for (int q = 0; q < PET_SPECIES; q++) for (int w = 0; w < PET_STAGES; w++) {
            const img_t *bowl = FOOD(q, w, FOOD_BOWL);
            int dy = pet_food_pt[q * PET_STAGES + w][0][1] + 4 - (bowl->y + bowl->h);
            if (dy) { bad++; printf("food: species %d stage %d compensation %d\n", q, w, dy); }
        }
        printf("food: %d of %d bowls need a shift\n", bad, PET_SPECIES * PET_STAGES);
    } else fprintf(stderr, "pastrip: unknown sheet %s\n", what);
}

static void shot(const char *path) {
    int was_test = gfxtest_mode;
    gfxtest_mode = 0;
    if (!was_test) {
        int bad = 0;
        for (int i = 0; i < SW * SH; i++) if (lcd[i] != gfx_fb()[i]) bad++;
        if (bad) fprintf(stderr, "PRESENT BUG: %d pixels of %s never reached the panel\n", bad, path);
    }
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return; }
    fprintf(f, "P6\n%d %d\n255\n", SW, SH);
    const u16 *fb = gfx_fb();
    for (int i = 0; i < SW * SH; i++) {
        u16 c = fb[i];
        unsigned char rgb[3] = { (unsigned char)((c >> 11) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63), (unsigned char)((c & 31) * 255 / 31) };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

static int Qf(double v) { return (int)floor(v * 16 + 0.5); }
static int Af(double r) { return (int)floor(r * 1024 / (2 * M_PI) + 0.5); }
static int A256f(double a) { return (int)floor(a * 256 + 0.5); }
static u16 colp(const char *s) { return RGB((unsigned)strtoul(s + 1, NULL, 16)); }

static struct { u8 raw[sizeof(img_t) + 60 * 60 * 2]; } duo_ring_buf, duo_gear_buf, tile_dots_buf, tile_checks_buf;
static int tests_ready;

static double circ_cov(double dx, double dy, double r) { return dx * dx + dy * dy <= r * r ? 1 : 0; }
static void make_test_images(void) {
    if (tests_ready) return;
    tests_ready = 1;
    for (int which = 0; which < 2; which++) {
        img_t *im = (img_t *)(which ? &duo_gear_buf : &duo_ring_buf);
        int w = 28, h = 28;
        im->type = IMG_DUO; im->w = (u16)w; im->h = (u16)h; im->x = -14; im->y = -14; im->flags = 0;
        u8 *al = (u8 *)(im + 1), *mx = al + w * h;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            int na = 0, nb = 0;
            for (int sy = 0; sy < 4; sy++) for (int sx = 0; sx < 4; sx++) {
                double px = x + (sx + .5) / 4 - 14, py = y + (sy + .5) / 4 - 14;
                int in_outer = circ_cov(px, py, 12) > 0;
                int in_inner = which ? (fabs(px) < 4 || fabs(py) < 4) : circ_cov(px, py, 6.5) > 0;
                if (in_outer) { if (in_inner) nb++; else na++; }
            }
            int tot = na + nb;
            al[y * w + x] = (u8)(tot * 255 / 16);
            mx[y * w + x] = (u8)(tot ? na * 255 / tot : 0);
        }
    }
    for (int which = 0; which < 2; which++) {
        img_t *im = (img_t *)(which ? &tile_checks_buf : &tile_dots_buf);
        int w = 56, h = which ? 56 : 28;
        im->type = IMG_MASK; im->w = (u16)w; im->h = (u16)h; im->x = 0; im->y = 0; im->flags = 0;
        u8 *al = (u8 *)(im + 1);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            int n = 0;
            for (int sy = 0; sy < 4; sy++) for (int sx = 0; sx < 4; sx++) {
                double px = x + (sx + .5) / 4, py = y + (sy + .5) / 4;
                int in = 0;
                if (!which) {
                    for (int r = -2; r <= 3 && !in; r++) {
                        double off = (r & 1) ? 14 : 0, y0 = 14.0 * r;
                        for (int k = -2; k <= 3 && !in; k++) in = circ_cov(px - (off + 28.0 * k), py - y0, 4.5) > 0;
                    }
                } else in = (((int)floor(px / 28) + (int)floor(py / 28)) & 1) == 0;
                n += in;
            }
            al[y * w + x] = (u8)(n * 255 / 16);
        }
    }
}

static const img_t *img_named(const char *n) {
    make_test_images();
    if (!strcmp(n, "heart")) return IMG(A_I_P_HEART);
    if (!strcmp(n, "note")) return IMG(A_I_P_NOTE);
    if (!strcmp(n, "star4")) return IMG(A_I_P_STAR4);
    if (!strcmp(n, "coin")) return IMG(A_I_P_COIN);
    if (!strcmp(n, "bubble")) return IMG(A_I_P_BUBBLE);
    if (!strcmp(n, "portrait_dog")) return IMG(A_I_PORTRAIT_DOG);
    if (!strcmp(n, "paw_big")) return IMG(A_I_PAW_BIG);
    if (!strcmp(n, "duo_ring")) return (const img_t *)&duo_ring_buf;
    if (!strcmp(n, "duo_gear")) return (const img_t *)&duo_gear_buf;
    if (!strcmp(n, "tile_dots")) return (const img_t *)&tile_dots_buf;
    if (!strcmp(n, "tile_checks")) return (const img_t *)&tile_checks_buf;
    fprintf(stderr, "gfxtest: unknown image %s\n", n);
    return NULL;
}
static const font_t *font_named(const char *n) {
    if (!strcmp(n, "f900_8")) return FONT(A_F900_8);
    if (!strcmp(n, "f900_12")) return FONT(A_F900_12);
    if (!strcmp(n, "f900_16")) return FONT(A_F900_16);
    if (!strcmp(n, "f900_24")) return FONT(A_F900_24);
    if (!strcmp(n, "f800_10")) return FONT(A_F800_10);
    if (!strcmp(n, "f700_10")) return FONT(A_F700_10);
    fprintf(stderr, "gfxtest: unknown font %s\n", n);
    return NULL;
}

static void dumpimg(const char *name, const char *path) {
    const img_t *im = img_named(name);
    if (!im) return;
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return; }
    unsigned char hd[10] = { (unsigned char)im->w, (unsigned char)(im->w >> 8), (unsigned char)im->h, (unsigned char)(im->h >> 8),
        (unsigned char)im->x, (unsigned char)((unsigned)im->x >> 8), (unsigned char)im->y, (unsigned char)((unsigned)im->y >> 8), (unsigned char)im->type, 0 };
    fwrite(hd, 1, 10, f);
    int n = im->w * im->h;
    if (im->type == IMG_RGBA) {
        const u16 *px = img_px(im); const u8 *al = img_alpha(im);
        for (int i = 0; i < n; i++) {
            u16 c = px[i];
            unsigned char o[4] = { (unsigned char)((c >> 11) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63), (unsigned char)((c & 31) * 255 / 31), al[i] };
            fwrite(o, 1, 4, f);
        }
    } else if (im->type == IMG_DUO) fwrite(im + 1, 1, (size_t)n * 2, f);
    else fwrite(im + 1, 1, (size_t)n, f);
    fclose(f);
}

static int tokenize(char *line, char **tok, int max) {
    int n = 0;
    char *p = line;
    while (*p && n < max) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        if (!*p) break;
        if (*p == '"') { tok[n++] = ++p; while (*p && *p != '"') p++; if (*p) *p++ = 0; }
        else { tok[n++] = p; while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') p++; if (*p) *p++ = 0; }
    }
    return n;
}

static void gfxtest_line(char *line) {
    char *t[300];
    int n = tokenize(line, t, 300);
    if (n == 0 || t[0][0] == '#') return;
    const char *c = t[0];
#define F(i) atof(t[i])
    if (!strcmp(c, "bg")) { u16 col = colp(t[1]); for (int i = 0; i < SW * SH; i++) gfx_fb()[i] = col; }
    else if (!strcmp(c, "push")) gfx_xf_push();
    else if (!strcmp(c, "pop")) gfx_xf_pop();
    else if (!strcmp(c, "xlate")) gfx_xf_translate(Qf(F(1)), Qf(F(2)));
    else if (!strcmp(c, "scale")) gfx_xf_scale((int)floor(F(1) * 4096 + .5), (int)floor(F(2) * 4096 + .5));
    else if (!strcmp(c, "rot")) gfx_xf_rotate(Af(F(1)));
    else if (!strcmp(c, "xf")) gfx_xform(Qf(F(1)), Qf(F(2)), (int)floor(F(3) * 4096 + .5), (int)floor(F(4) * 4096 + .5));
    else if (!strcmp(c, "xfrot")) gfx_xform_rot(Qf(F(1)), Qf(F(2)), (int)floor(F(3) * 4096 + .5), (int)floor(F(4) * 4096 + .5), Af(F(5)));
    else if (!strcmp(c, "fill")) gfx_fill((int)F(1), (int)F(2), (int)F(3), (int)F(4), colp(t[5]), A256f(F(6)));
    else if (!strcmp(c, "rrect")) gfx_rrect(Qf(F(1)), Qf(F(2)), Qf(F(3)), Qf(F(4)), Qf(F(5)), colp(t[6]), A256f(F(7)));
    else if (!strcmp(c, "circle")) gfx_circle(Qf(F(1)), Qf(F(2)), Qf(F(3)), colp(t[4]), A256f(F(5)));
    else if (!strcmp(c, "ring")) gfx_ring(Qf(F(1)), Qf(F(2)), Qf(F(3)), Qf(F(4)), colp(t[5]), A256f(F(6)));
    else if (!strcmp(c, "ellipse")) gfx_ellipse(Qf(F(1)), Qf(F(2)), Qf(F(3)), Qf(F(4)), Af(F(5)), colp(t[6]), A256f(F(7)));
    else if (!strcmp(c, "tri")) gfx_tri(Qf(F(1)), Qf(F(2)), Qf(F(3)), Qf(F(4)), Qf(F(5)), Qf(F(6)), colp(t[7]), A256f(F(8)));
    else if (!strcmp(c, "line")) gfx_line(Qf(F(1)), Qf(F(2)), Qf(F(3)), Qf(F(4)), Qf(F(5)), colp(t[6]), A256f(F(7)));
    else if (!strcmp(c, "poly")) {
        int np = atoi(t[4]), p[128 * 2];
        for (int i = 0; i < np * 2 && i < 256; i++) p[i] = Qf(F(5 + i));
        gfx_polyline(p, np, Qf(F(1)), colp(t[2]), A256f(F(3)));
    }
    else if (!strcmp(c, "arc")) gfx_arc(Qf(F(1)), Qf(F(2)), Qf(F(3)), Af(F(4)), Af(F(5)), Qf(F(6)), colp(t[7]), A256f(F(8)));
    else if (!strcmp(c, "text")) {
        const font_t *f = font_named(t[1]);
        int al = t[6][0] == 'c' ? AL_CENTER : t[6][0] == 'r' ? AL_RIGHT : AL_LEFT;
        if (n > 8) text_outline(f, t[2], (int)F(3), (int)F(4), colp(t[5]), colp(t[8]), al, A256f(F(7)));
        else text(f, t[2], (int)F(3), (int)F(4), colp(t[5]), al, A256f(F(7)), 0);
    }
    else if (!strcmp(c, "img")) gfx_img(img_named(t[1]), (int)F(2), (int)F(3), A256f(F(4)));
    else if (!strcmp(c, "imgsc")) {
        int sx = (int)floor(F(6) * 256 + .5), sy = (int)floor(F(7) * 256 + .5);
        if (atoi(t[9])) gfx_img_smooth(img_named(t[1]), (int)F(2), (int)F(3), (int)F(4), (int)F(5), sx, sy, A256f(F(8)), NULL);
        else gfx_img_scaled(img_named(t[1]), (int)F(2), (int)F(3), (int)F(4), (int)F(5), sx, sy, A256f(F(8)), NULL);
    }
    else if (!strcmp(c, "imgrot")) gfx_img_rot(img_named(t[1]), Qf(F(2)), Qf(F(3)), Af(F(4)), (int)floor(F(5) * 4096 + .5), A256f(F(6)), NULL);
    else if (!strcmp(c, "imgcolor")) gfx_img_color(img_named(t[1]), (int)F(2), (int)F(3), colp(t[4]), A256f(F(5)));
    else if (!strcmp(c, "duo")) gfx_img_duo(img_named(t[1]), (int)F(2), (int)F(3), colp(t[4]), colp(t[5]), A256f(F(6)));
    else if (!strcmp(c, "duorot")) gfx_img_rot_duo(img_named(t[1]), Qf(F(2)), Qf(F(3)), Af(F(4)), (int)floor(F(5) * 4096 + .5), colp(t[6]), colp(t[7]), A256f(F(8)));
    else if (!strcmp(c, "pattern")) gfx_pattern(img_named(t[1]), (int)F(2), (int)F(3), colp(t[4]), colp(t[5]), A256f(F(6)));
    else if (!strcmp(c, "grad")) gfx_vgrad((int)F(1), (int)F(2), (int)F(3), (int)F(4), colp(t[5]), colp(t[6]), A256f(F(7)));
    else if (!strcmp(c, "letterbox")) gfx_letterbox(Qf(F(1)), colp(t[2]), A256f(F(3)));
    else if (!strcmp(c, "clip")) gfx_clip((int)F(1), (int)F(2), (int)F(3), (int)F(4));
    else if (!strcmp(c, "noclip")) gfx_noclip();
    else if (!strcmp(c, "alpha")) gfx_alpha(A256f(F(1)));
    else fprintf(stderr, "gfxtest: unknown command %s\n", c);
#undef F
}

static void gfxtest_run(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f && getenv("TAMA_SIM_DIR")) {
        char full[512];
        snprintf(full, sizeof full, "%s/gfx/%s", getenv("TAMA_SIM_DIR"), path);
        f = fopen(full, "r");
    }
    if (!f) { perror(path); return; }
    gfxtest_mode = 1;
    gfx_xf_reset(); gfx_noclip(); gfx_alpha(256); gfx_offset(0, 0);
    char line[2048];
    while (fgets(line, sizeof line, f)) gfxtest_line(line);
    fclose(f);
    gfx_xf_reset(); gfx_noclip(); gfx_alpha(256);
}

static void gfxscroll(double secs, int panel) {
    make_test_images();
    gfxtest_mode = 1;
    static u16 saved[SW * SH];
    memcpy(saved, gfx_fb(), sizeof saved);
    long pushed_tile = 0, pushed_old = 0, keep = pushed;
    static u16 spare[SW * SH];
    for (int variant = 0; variant < 2; variant++) {
        gfx_init(gfx_fb(), spare);
        gfx_present(1); pushed = 0;
        int frames = (int)(secs * 30);
        for (int fr = 0; fr < frames; fr++) {
            int o = (int)(fr * 33 / 1000.0 * 7);
            gfx_pattern((const img_t *)&tile_dots_buf, o, o / 2, RGB(0xFFE3B8), RGB(0xFFC98A), 256);
            if (panel) { gfx_rrect(Q(28), Q(28), Q(264), Q(184), Q(14), RGB(0xFFF7E6), 256); gfx_rrect(Q(33), Q(36), Q(254), Q(24), Q(10), RGB(0xFF8A3D), 256); }
            if (variant == 0) gfx_present(0); else gfx_present_legacy(0);
        }
        if (variant == 0) pushed_tile = pushed; else pushed_old = pushed;
    }
    pushed = keep;
    printf("gfxscroll %.1fs panel=%d: tile present %ld px, legacy present %ld px (%.1f%% less)\n", secs, panel, pushed_tile, pushed_old, 100.0 - 100.0 * (double)pushed_tile / (double)(pushed_old ? pushed_old : 1));
    memcpy(gfx_fb(), saved, sizeof saved);
}

void dbgp_hold_switch(dbg_out_t *o, int on) { (void)o; hold_sw = on ? 1 : 0; }

void dbgp_shot(dbg_out_t *o, const char *arg) {
    if (o->bin) {
        o->bin(o, "shot", gfx_fb(), SW * SH * 2);
        return;
    }
    shot(arg);
}

static int quit_req;

int dbgp_cmd(dbg_out_t *o, int argc, char **argv, const char *line) {
    (void)line;
    const char *cmd = argv[0];
    const char *a = argc > 1 ? argv[1] : "", *b = argc > 2 ? argv[2] : "", *c = argc > 3 ? argv[3] : "";
    (void)c;
#define IS(s) !strcmp(cmd, s)
    if (IS("battery")) { batt_mv = 3500 + atoi(a) * 7; batt_chg = batt_usb = atoi(b); }
    else if (IS("gfxtest")) gfxtest_run(a);
    else if (IS("gfxscroll")) gfxscroll(atof(a), atoi(b));
    else if (IS("dumpimg")) dumpimg(a, b);
    else if (IS("pastrip")) cmd_pastrip(a, b, c);
    else if (IS("stats")) dbg_printf(o, "pixels pushed so far: %ld\n", pushed);
    else if (IS("clicks")) dbg_printf(o, "clicks %d\n", host_clicks);
    else if (IS("quit")) quit_req = 1;
    else if (IS("run")) {
        u32 size = dbg_strtoul(a, NULL, 0), crc = dbg_strtoul(b, NULL, 0);
        if (!o->raw_rx || size == 0 || size > (8u << 20)) { dbg_eprintf(o, "run: needs the link and a size up to 8 MiB\n"); return 1; }
        u8 *buf = malloc(size);
        dbg_printf(o, ".READY\n");
        if (o->flush) o->flush(o);
        if (o->raw_rx(o, buf, size, 10000)) { dbg_eprintf(o, "run: upload timed out\n"); free(buf); return 1; }
        u32 got = dbg_crc32(buf, size, 0);
        free(buf);
        if (got != crc) dbg_eprintf(o, "run: crc mismatch (got %08x, expected %08x)\n", got, crc);
        else dbg_printf(o, "simulator: received %u bytes, crc %08x ok; not started\n", size, got);
    }
    else return 0;
#undef IS
    return 1;
}

static void std_put(dbg_out_t *o, const char *s, int n, int err) { (void)o; fwrite(s, 1, (size_t)n, err ? stderr : stdout); }
static dbg_out_t std_out = { .put = std_put };

static int pty_m = -1;

static int pty_rx(void *ctx, u8 *p, int max) {
    (void)ctx;
    ssize_t n = read(pty_m, p, (size_t)max);
    return n > 0 ? (int)n : 0;
}
static int pty_tx(void *ctx, const u8 *p, u32 n) {
    (void)ctx;
    while (n) {
        ssize_t k = write(pty_m, p, n);
        if (k > 0) { p += k; n -= (u32)k; continue; }
        if (k < 0 && errno != EAGAIN && errno != EINTR) return -1;
        fd_set w; FD_ZERO(&w); FD_SET(pty_m, &w);
        struct timeval tv = { 2, 0 };
        if (select(pty_m + 1, NULL, &w, NULL, &tv) <= 0) return -1;
    }
    return 0;
}
static int pty_raw_rx(void *ctx, void *dst, u32 len, u32 timeout_ms) {
    (void)ctx;
    u8 *d = dst;
    while (len) {
        ssize_t k = read(pty_m, d, len);
        if (k > 0) { d += k; len -= (u32)k; continue; }
        fd_set r; FD_ZERO(&r); FD_SET(pty_m, &r);
        struct timeval tv = { (long)(timeout_ms / 1000), (int)(timeout_ms % 1000) * 1000 };
        if (select(pty_m + 1, &r, NULL, NULL, &tv) <= 0) return -1;
    }
    return 0;
}

static int serve(void) {
    pty_m = posix_openpt(O_RDWR | O_NOCTTY);
    if (pty_m < 0 || grantpt(pty_m) || unlockpt(pty_m)) { perror("pty"); return 1; }
    const char *name = ptsname(pty_m);
    int sl = open(name, O_RDWR | O_NOCTTY);
    struct termios t;
    if (sl >= 0 && tcgetattr(sl, &t) == 0) { cfmakeraw(&t); tcsetattr(sl, TCSANOW, &t); }
    fcntl(pty_m, F_SETFL, O_NONBLOCK);
    static const dbglink_io_t io = { pty_rx, pty_tx, pty_raw_rx, NULL, NULL };
    dbglink_init(&io, NULL);
    printf("serving on %s\n", name);
    fflush(stdout);
    while (!quit_req || dbglink_busy()) {
        dbglink_poll();
        if (dbglink_busy()) { os_frame(); continue; }
        if (quit_req) break;
        fd_set r; FD_ZERO(&r); FD_SET(pty_m, &r);
        struct timeval tv = { 0, 20000 };
        select(pty_m + 1, &r, NULL, NULL, &tv);
    }
    return 0;
}

int main(int argc, char **argv) {
    (void)rtc_base;
    if (!os_init()) { fprintf(stderr, "os_init failed (assets?)\n"); return 1; }
    if (argc > 1 && !strcmp(argv[1], "--serve")) return serve();
    FILE *f = argc > 1 ? fopen(argv[1], "r") : stdin;
    if (!f) { perror(argv[1]); return 1; }
    char line[256];
    while (!quit_req && fgets(line, sizeof line, f)) {
        dbg_exec(&std_out, line);
        while (dbg_busy()) os_frame();
    }
    return 0;
}
