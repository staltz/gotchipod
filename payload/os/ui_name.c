#include "ui_int.h"

typedef struct {
    char name[NAME_BYTES];
    int len;
    int sel, pos;
    int first;
} nm_t;
#define NM(s) SCR_PRIV(s, nm_t)
#define Z 4096

static const char FI_EXTRA[3][3] = { "\xC3\x85", "\xC3\x84", "\xC3\x96" };
static int glyph_count(void) { return 26 + (lang_get() == LANG_FI ? 3 : 0) + 2; }
static const char *glyph(int i, char buf[3]) {
    int n = glyph_count();
    if (i == n - 1) return "OK";
    if (i == n - 2) return "DEL";
    if (i < 26) { buf[0] = (char)('A' + i); buf[1] = 0; return buf; }
    return FI_EXTRA[i - 26];
}
static int is_special(int i) { return i >= glyph_count() - 2; }

static void letter_str(const char *s, int i, char out[4]) {
    int n = -1, k = 0;
    for (; *s; s++) {
        if (((u8)*s & 0xC0) != 0x80) n++;
        if (n == i && k < 3) out[k++] = *s;
        else if (n > i) break;
    }
    out[k] = 0;
}

static void del_last(nm_t *n) {
    if (!n->len) return;
    int b = (int)strlen_(n->name);
    do b--; while (b > 0 && ((u8)n->name[b] & 0xC0) == 0x80);
    n->name[b] = 0; n->len--;
}
static void add_letter(nm_t *n, const char *g) {
    char tmp[4]; int k = 0;
    for (; g[k]; k++) tmp[k] = g[k];
    tmp[k] = 0;
    if (n->len) {
        if (k == 1 && tmp[0] >= 'A' && tmp[0] <= 'Z') tmp[0] = (char)(tmp[0] + 32);
        else if (k == 2 && (u8)tmp[0] == 0xC3) tmp[1] = (char)(tmp[1] + 0x20);
    }
    int b = (int)strlen_(n->name);
    for (int i = 0; i < k; i++) n->name[b + i] = tmp[i];
    n->name[b + k] = 0; n->len++;
}

void ui_open_name_entry(int first) {
    if (!G.has_pet) return;
    scr_t *s = push(SC_NAME);
    nm_t *n = NM(s);
    const char *nm = G.pet.name[0] ? G.pet.name : species_random_name(G.pet.species);
    int k = 0;
    for (; nm[k] && k < NAME_BYTES - 1; k++) n->name[k] = nm[k];
    n->name[k] = 0;
    n->len = 0;
    for (const char *p = n->name; *p; p++) if (((u8)*p & 0xC0) != 0x80) n->len++;
    n->first = first;
    n->sel = glyph_count() - 1;
    n->pos = n->sel * Z;
    if (first) life_view(RV_NAME, 0);
}

static void finish(scr_t *s) {
    nm_t *n = NM(s);
    char nm[NAME_BYTES];
    memcpy(nm, n->name, NAME_BYTES);
    int first = n->first;
    pet_set_name(nm);
    sfx(SFX_FANFARE);
    pop();
    life_view(RV_HOME, 0);
    pet_play(PA_JOY, 1300, 0);
    int hx = head_x(), hy = head_y();
    life_view_point(&hx, &hy);
    fx_hearts(hx, hy, 4);
    toast(TRF(first ? "Welcome, {name}!" : "Hello, {name}!", "name", G.pet.name), A_I_TOAST_HEART, 2400);
}

static void name_wheel(scr_t *s, int d) {
    nm_t *n = NM(s);
    int c = glyph_count();
    n->sel = (n->sel + d + c) % c;
    s->bump0 = T;
    sfx(SFX_TICK);
}
static void name_button(scr_t *s, int b) {
    nm_t *n = NM(s);
    if (b == UI_MENU) {
        if (n->len) { del_last(n); sfx(SFX_BACK); }
        else if (!n->first) { sfx(SFX_BACK); pop(); }
        else sfx(SFX_DENY);
        return;
    }
    if (b != UI_CENTER) return;
    char buf[3];
    const char *g = glyph(n->sel, buf);
    int c = glyph_count();
    if (n->sel == c - 1) { if (n->len) finish(s); else sfx(SFX_DENY); }
    else if (n->sel == c - 2) { del_last(n); sfx(SFX_BACK); }
    else if (n->len < NAME_LETTERS) { add_letter(n, g); sfx(SFX_SELECT); s->bump0 = T; }
    else sfx(SFX_DENY);
}
static void name_update(scr_t *s, int dt) {
    nm_t *n = NM(s);
    int c = glyph_count(), ring = c * Z;
    int d = n->sel * Z - n->pos;
    if (d > ring / 2) d -= ring; else if (d < -ring / 2) d += ring;
    n->pos = (n->pos + (int)((s64)d * ease_k(dt, 16) >> 12) + ring) % ring;
}

static void draw_name(scr_t *s, int v) {
    nm_t *n = NM(s);
    int t = (int)(T - s->bump0);
    int yq = Q(108) + (int)(((s64)(Z - ease_out(v)) * 130 * 16) >> 12);
    int c = glyph_count(), ring = c * Z;
    gfx_xf_push();
    gfx_xf_translate(0, yq);
    panel(10, 0, 300, 106, 16);
    ribbon(160, -13, n->first ? TRF("Name your {baby}", "baby", TR(SPECIES_BABY[G.pet.species])) : TR("Change name"), TY_HEAD, 24, 0);
    int bk = ease_back(prog(t, 0, 200));
    for (int i = 0; i < NAME_LETTERS; i++) {
        int x = Q(53.5) + i * Q(27), has = i < n->len, cur = i == n->len;
        int b = has && i == n->len - 1 ? bk : Z;
        gfx_rrect(x, Q(17), Q(24), Q(28), Q(8), cur ? ACC : TRACK, 256);
        if (cur) gfx_rrect(x + Q(2), Q(19), Q(20), Q(24), Q(6.5), PANEL, 256);
        if (has) { char g[4]; letter_str(n->name, i, g); tx(TY_TITLE, g, x + Q(12), Q(32) - (((Z - b) * 4 * 16) >> 12), INK, AL_CENTER); }
        if (cur && isin((int)(ut() * 978 / 1000) & 1023) > 0) gfx_rrect(x + Q(7), Q(38), Q(10), Q(2.5), Q(1.2), ACC, 256);
    }
    int cy = Q(72);
    gfx_clip(14, (yq + 8) / 16 + 50, 292, 50);
    gfx_rrect(Q(14), Q(51), Q(292), Q(48), Q(12), TRACK, 256);
    int centre = ((n->pos + Z / 2) / Z) % c;
    for (int o = -6; o <= 6; o++) {
        int idx = ((centre + o) % c + c) % c;
        int d = idx * Z - n->pos;
        if (d > ring / 2) d -= ring; else if (d < -ring / 2) d += ring;
        int ad = iabs(d), x = Q(160) + (int)(((s64)d * 38 * 16) >> 12);
        int near = imax(0, Z - ad);
        int spec = is_special(idx), ok = idx == c - 1;
        u16 fill = spec ? (ok ? RGB(0x2FAE5F) : RGB(0xE0566B)) : ACC;
        char buf[3]; const char *g = glyph(idx, buf);
        if (near > 41) {
            int r = (int)(((s64)Q(spec ? 19 : 17) * near) >> 12) + (idx == n->sel ? (bk * 24) >> 12 : 0);
            gfx_circle(x, cy + Q(2), r, SHADE, SHADE_A);
            gfx_circle(x, cy, r, fill, 256);
        }
        int a = iclamp(5120 - (int)((s64)ad * 819 >> 12), 0, Z);
        if (a <= 4) continue;
        gfx_alpha(a >> 4);
        int f = spec ? TY_BODY : near > Z / 2 ? TY_TITLE : TY_BODY;
        if (near > Z / 2) tx_on(f, g, x, cy + Q(1), fill, AL_CENTER, 0);
        else tx(f, g, x, cy + Q(1), spec ? (ok ? RGB(0x1F7F44) : RGB(0xB93A50)) : INK, AL_CENTER);
        gfx_alpha(256);
    }
    gfx_noclip();
    gfx_xf_pop();
}

static int name_hints(scr_t *s, hint_t *h) {
    int n = 0;
    HINT(G_WHEEL, "Letter"); HINT(G_CENTER, "Pick"); HINT(G_MENU, NM(s)->len || NM(s)->first ? "Delete" : "Cancel");
    return n;
}

static const screen_def_t name_def = { .input_wheel = name_wheel, .input_button = name_button, .update = name_update, .draw = draw_name, .hints = name_hints };
void ui_name_register(void) { ui_screen_register(SC_NAME, &name_def); }
