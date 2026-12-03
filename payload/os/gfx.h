#ifndef TAMA_GFX_H
#define TAMA_GFX_H
#include "base.h"

#define SW 320
#define SH 240
#define Q(x) ((int)((x) * 16))
#define RGB(hex) ((u16)((((hex) >> 8) & 0xF800) | (((hex) >> 5) & 0x07E0) | (((hex) >> 3) & 0x001F)))

typedef struct { u16 type, w, h; s16 x, y; u16 flags; } img_t;
typedef struct { u16 type, count, first, size16; u32 pad; } font_t;

enum { IMG_RGBA = 1, IMG_PLATE = 2, IMG_DUO = 4, IMG_MASK = 5 };
enum { AL_LEFT, AL_CENTER, AL_RIGHT };

#define XF_ONE 4096
#define XF_S(f) ((int)((f) * 4096))

void gfx_init(u16 *back, u16 *front);
u16 *gfx_fb(void);
const u16 *gfx_front(void);
void gfx_keep(void);
void gfx_alpha(int a);
int gfx_get_alpha(void);
void gfx_clip(int x, int y, int w, int h);
void gfx_noclip(void);
void gfx_hide(int on);
void gfx_img_changed(void);
void gfx_sprite_cache_stats(u32 *hits, u32 *miss);
int gfx_hidden(void);
void gfx_offset(int dx, int dy);

static inline const u16 *img_px(const img_t *im) { return (const u16 *)(im + 1); }
static inline const u8 *img_alpha(const img_t *im) {
    return im->type == IMG_MASK ? (const u8 *)(im + 1) : (const u8 *)(img_px(im) + im->w * im->h);
}
static inline const u8 *img_duo_mix(const img_t *im) { return (const u8 *)(im + 1) + im->w * im->h; }

u16 mix565(u16 a, u16 b, int t);

void gfx_xf_reset(void);
void gfx_xf_push(void);
void gfx_xf_pop(void);
void gfx_xf_translate(int tx, int ty);
void gfx_xf_scale(int sx, int sy);
void gfx_xf_rotate(int ang);
void gfx_xform(int tx, int ty, int sx, int sy);
void gfx_xform_rot(int tx, int ty, int sx, int sy, int ang);
int gfx_xf_is_identity(void);

void gfx_fill(int x, int y, int w, int h, u16 c, int a);
void gfx_rrect(int x, int y, int w, int h, int r, u16 c, int a);
void gfx_circle(int cx, int cy, int r, u16 c, int a);
void gfx_ring(int cx, int cy, int r, int width, u16 c, int a);
void gfx_ellipse(int cx, int cy, int rx, int ry, int rot, u16 c, int a);
void gfx_tri(int x0, int y0, int x1, int y1, int x2, int y2, u16 c, int a);
void gfx_line(int x0, int y0, int x1, int y1, int w, u16 c, int a);
void gfx_polyline(const int *pts, int n, int w, u16 c, int a);
void gfx_arc(int cx, int cy, int r, int a0, int a1, int w, u16 c, int a);
void gfx_panel(int x, int y, int w, int h, int r, u16 fill, u16 edge, int shadow);
void gfx_panel_s(int x, int y, int w, int h, int r, u16 fill, u16 edge, u16 sc, int sa);
void gfx_chip(int x, int y, int w, int h, int r, u16 fill, int shadow, int gloss);
void gfx_chip_s(int x, int y, int w, int h, int r, u16 fill, u16 sc, int sa, int gloss);

void gfx_img(const img_t *im, int x, int y, int a);
void gfx_img_tint(const img_t *im, int x, int y, int a, const u16 *tint);
void gfx_img_color(const img_t *im, int x, int y, u16 c, int a);
void gfx_img_duo(const img_t *im, int x, int y, u16 colA, u16 colB, int a);
void gfx_img_scaled(const img_t *im, int x, int y, int px, int py, int sx, int sy, int a, const u16 *tint);
void gfx_img_smooth(const img_t *im, int x, int y, int px, int py, int sx, int sy, int a, const u16 *tint);
void gfx_sprite(const img_t *im, int x, int y, int px, int py, int sx, int sy, int a, const u16 *tint, int mode);
void gfx_img_scaled_color(const img_t *im, int x, int y, int sx, int sy, u16 c, int a);
void gfx_img_rot(const img_t *im, int x, int y, int ang, int s12, int a, const u16 *tint);
void gfx_img_rot_color(const img_t *im, int x, int y, int ang, int s12, u16 c, int a);
void gfx_img_rot_duo(const img_t *im, int x, int y, int ang, int s12, u16 colA, u16 colB, int a);
void gfx_plate(const img_t *bg, int sx);

void gfx_pattern(const img_t *tile, int px, int py, u16 patA, u16 patB, int a);
void gfx_vgrad(int x, int y, int w, int h, u16 c0, u16 c1, int a);
void gfx_letterbox(int h_q4, u16 c, int a);
void gfx_flash(u16 c, int a);

int text_w(const font_t *f, const char *s, int ls);
void text(const font_t *f, const char *s, int x, int y, u16 c, int align, int a, int ls);
void text_outline(const font_t *f, const char *s, int x, int y, u16 c, u16 oc, int align, int a);
void text_q(const font_t *f, const char *s, int xq, int yq, u16 c, int a, int ls);
void text_stroke_q(const font_t *f, const char *s, int xq, int yq, u16 c, u16 oc, int sw2, int a, int ls);
int gfx_xf_snap(int *xq, int *yq);

int gfx_present(int force);
#ifdef TAMA_HOST
int gfx_present_legacy(int force);
void gfx_outline_flush(void);
#endif

#if defined(GFX_PROFILE) && !defined(GFX_IMPL) && defined(TAMA_USB) && TAMA_USB
#include "plat.h"
void dbg_prof(const char *name, int idx, u32 us);
#define gfx_fill(...) do { u32 _g0 = plat_us(); (gfx_fill)(__VA_ARGS__); dbg_prof("gfx_fill", 0, plat_us() - _g0); } while (0)
#define gfx_rrect(...) do { u32 _g0 = plat_us(); (gfx_rrect)(__VA_ARGS__); dbg_prof("gfx_rrect", 0, plat_us() - _g0); } while (0)
#define gfx_circle(...) do { u32 _g0 = plat_us(); (gfx_circle)(__VA_ARGS__); dbg_prof("gfx_circle", 0, plat_us() - _g0); } while (0)
#define gfx_ring(...) do { u32 _g0 = plat_us(); (gfx_ring)(__VA_ARGS__); dbg_prof("gfx_ring", 0, plat_us() - _g0); } while (0)
#define gfx_ellipse(...) do { u32 _g0 = plat_us(); (gfx_ellipse)(__VA_ARGS__); dbg_prof("gfx_ellipse", 0, plat_us() - _g0); } while (0)
#define gfx_tri(...) do { u32 _g0 = plat_us(); (gfx_tri)(__VA_ARGS__); dbg_prof("gfx_tri", 0, plat_us() - _g0); } while (0)
#define gfx_line(...) do { u32 _g0 = plat_us(); (gfx_line)(__VA_ARGS__); dbg_prof("gfx_line", 0, plat_us() - _g0); } while (0)
#define gfx_polyline(...) do { u32 _g0 = plat_us(); (gfx_polyline)(__VA_ARGS__); dbg_prof("gfx_polyline", 0, plat_us() - _g0); } while (0)
#define gfx_arc(...) do { u32 _g0 = plat_us(); (gfx_arc)(__VA_ARGS__); dbg_prof("gfx_arc", 0, plat_us() - _g0); } while (0)
#define gfx_panel(...) do { u32 _g0 = plat_us(); (gfx_panel)(__VA_ARGS__); dbg_prof("gfx_panel", 0, plat_us() - _g0); } while (0)
#define gfx_chip(...) do { u32 _g0 = plat_us(); (gfx_chip)(__VA_ARGS__); dbg_prof("gfx_chip", 0, plat_us() - _g0); } while (0)
#define gfx_panel_s(...) do { u32 _g0 = plat_us(); (gfx_panel_s)(__VA_ARGS__); dbg_prof("gfx_panel", 0, plat_us() - _g0); } while (0)
#define gfx_chip_s(...) do { u32 _g0 = plat_us(); (gfx_chip_s)(__VA_ARGS__); dbg_prof("gfx_chip", 0, plat_us() - _g0); } while (0)
#define gfx_img(...) do { u32 _g0 = plat_us(); (gfx_img)(__VA_ARGS__); dbg_prof("gfx_img", 0, plat_us() - _g0); } while (0)
#define gfx_img_tint(...) do { u32 _g0 = plat_us(); (gfx_img_tint)(__VA_ARGS__); dbg_prof("gfx_img_tint", 0, plat_us() - _g0); } while (0)
#define gfx_img_color(...) do { u32 _g0 = plat_us(); (gfx_img_color)(__VA_ARGS__); dbg_prof("gfx_img_color", 0, plat_us() - _g0); } while (0)
#define gfx_img_duo(...) do { u32 _g0 = plat_us(); (gfx_img_duo)(__VA_ARGS__); dbg_prof("gfx_img_duo", 0, plat_us() - _g0); } while (0)
#define gfx_img_scaled(...) do { u32 _g0 = plat_us(); (gfx_img_scaled)(__VA_ARGS__); dbg_prof("gfx_img_scaled", 0, plat_us() - _g0); } while (0)
#define gfx_img_smooth(...) do { u32 _g0 = plat_us(); (gfx_img_smooth)(__VA_ARGS__); dbg_prof("gfx_img_smooth", 0, plat_us() - _g0); } while (0)
#define gfx_sprite(...) do { u32 _g0 = plat_us(); (gfx_sprite)(__VA_ARGS__); dbg_prof("gfx_sprite", 0, plat_us() - _g0); } while (0)
#define gfx_img_scaled_color(...) do { u32 _g0 = plat_us(); (gfx_img_scaled_color)(__VA_ARGS__); dbg_prof("gfx_img_scaled_color", 0, plat_us() - _g0); } while (0)
#define gfx_img_rot(...) do { u32 _g0 = plat_us(); (gfx_img_rot)(__VA_ARGS__); dbg_prof("gfx_img_rot", 0, plat_us() - _g0); } while (0)
#define gfx_img_rot_color(...) do { u32 _g0 = plat_us(); (gfx_img_rot_color)(__VA_ARGS__); dbg_prof("gfx_img_rot_color", 0, plat_us() - _g0); } while (0)
#define gfx_img_rot_duo(...) do { u32 _g0 = plat_us(); (gfx_img_rot_duo)(__VA_ARGS__); dbg_prof("gfx_img_rot_duo", 0, plat_us() - _g0); } while (0)
#define gfx_plate(...) do { u32 _g0 = plat_us(); (gfx_plate)(__VA_ARGS__); dbg_prof("gfx_plate", 0, plat_us() - _g0); } while (0)
#define gfx_pattern(...) do { u32 _g0 = plat_us(); (gfx_pattern)(__VA_ARGS__); dbg_prof("gfx_pattern", 0, plat_us() - _g0); } while (0)
#define gfx_vgrad(...) do { u32 _g0 = plat_us(); (gfx_vgrad)(__VA_ARGS__); dbg_prof("gfx_vgrad", 0, plat_us() - _g0); } while (0)
#define gfx_letterbox(...) do { u32 _g0 = plat_us(); (gfx_letterbox)(__VA_ARGS__); dbg_prof("gfx_letterbox", 0, plat_us() - _g0); } while (0)
#define gfx_flash(...) do { u32 _g0 = plat_us(); (gfx_flash)(__VA_ARGS__); dbg_prof("gfx_flash", 0, plat_us() - _g0); } while (0)
#define text(...) do { u32 _g0 = plat_us(); (text)(__VA_ARGS__); dbg_prof("text", 0, plat_us() - _g0); } while (0)
#define text_outline(...) do { u32 _g0 = plat_us(); (text_outline)(__VA_ARGS__); dbg_prof("text_outline", 0, plat_us() - _g0); } while (0)
#define text_q(...) do { u32 _g0 = plat_us(); (text_q)(__VA_ARGS__); dbg_prof("text_q", 0, plat_us() - _g0); } while (0)
#define text_stroke_q(...) do { u32 _g0 = plat_us(); (text_stroke_q)(__VA_ARGS__); dbg_prof("text_stroke_q", 0, plat_us() - _g0); } while (0)
#endif

#endif
