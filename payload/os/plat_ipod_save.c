#include "../runtime.h"
#include "../soc.h"
#include "plat.h"
#include "rbcompat.h"
#include "nand.h"
#include "ftl.h"
#include "savestore.h"
#include "fatfile.h"
#include "artfile.h"

#ifndef TAMA_SAVE_MODE
#define TAMA_SAVE_MODE 1
#endif

static const char *last_log;
static int panicked;

void rb_logf(const char *fmt, ...) { last_log = fmt; }
void rb_panicf(const char *fmt, ...) { last_log = fmt; panicked = 1; }

__attribute__((weak)) int memcmp(const void *a, const void *b, unsigned n) {
    const u8 *x = a, *y = b;
    while (n--) { if (*x != *y) return *x < *y ? -1 : 1; x++; y++; }
    return 0;
}

extern u8 __ftlbss_start[], __ftlbss_end[];

static int up;
static int tried;
static int flash_tried, flash_rc;
static struct ftl_info flash_fi __attribute__((unused));
static const struct nand_geometry *flash_geo __attribute__((unused));

u32 sd_now_ms(void) { return plat_ms(); }
u32 sd_sectors(void) { return up ? ftl_num_sectors() : 0; }

int sd_read(u32 sector, u32 count, void *buf) {
    if (!up) return -1;
    int r = ftl_read(sector, count, buf);
    if (panicked) { ss_note_panic(); return -2; }
    return r;
}

int sd_write(u32 sector, u32 count, const void *buf) {
#if TAMA_SAVE_MODE >= 2
    if (!up || panicked) return -1;
    for (u32 i = 0; i < count; i++)
        if (!ss_may_write(sector + i)) return -3;
    int r = ftl_write(sector, count, buf);
    if (panicked) { ss_note_panic(); return -2; }
    return r;
#else
    (void)sector; (void)count; (void)buf;
    return -3;
#endif
}

int sd_sync(void) {
#if TAMA_SAVE_MODE >= 2
    if (!up || panicked) return -1;
    int r = ftl_sync();
    if (panicked) { ss_note_panic(); return -2; }
    return r;
#else
    return -3;
#endif
}

static char *hex8(char *p, u32 v) {
    for (int i = 28; i >= 0; i -= 4) *p++ = "0123456789ABCDEF"[(v >> i) & 15];
    *p = 0;
    return p;
}

int sd_info(char *buf, int n) {
    char t[80], *p = t;
    if (!flash_tried || !nand_get_id()) { if (n > 0) buf[0] = 0; return 0; }
    p = fmt_s(p, "[NAND ");
    p = hex8(p, nand_get_id());
    p = fmt_s(p, " x");
    p = fmt_u(p, nand_get_bank_count());
    if (up) {
        struct ftl_info fi;
        ftl_mount_info(&fi);
        p = fmt_s(p, fi.writable ? " rw" : " ro");
        if (fi.restored) p = fmt_s(p, " unclean");
    }
    if (panicked && last_log) {
        p = fmt_s(p, " !");
        for (int i = 0; i < 20 && last_log[i]; i++) *p++ = last_log[i];
        *p = 0;
    }
    p = fmt_s(p, "]");
    int len = (int)(p - t);
    if (len >= n) len = n - 1;
    memcpy(buf, t, (unsigned)len);
    buf[len] = 0;
    return len;
}

static void flash_start(void) {
    if (flash_tried) return;
    flash_tried = 1;
    memset(__ftlbss_start, 0, (unsigned)(__ftlbss_end - __ftlbss_start));
    ftl_set_write_allowed(TAMA_SAVE_MODE >= 2);
    flash_rc = nand_init();
    if (flash_rc == 0) { up = 1; ftl_mount_info(&flash_fi); flash_geo = nand_get_geometry(); }
}

static void bring_up(void) {
    if (tried) return;
    tried = 1;
#if TAMA_SAVE_MODE == 0
    ss_fail(SSR_BUILD_OFF, 0);
    return;
#else
    flash_start();
    ss_after_mount(flash_rc, TAMA_SAVE_MODE, flash_geo && flash_geo->validated, flash_fi.restored, flash_fi.writable);
#endif
}

int plat_art_open(u32 *size, const char **why) {
    flash_start();
    if (!up) { *why = "flash did not start"; return -1; }
    int r = art_open(ART_FILE_NAME);
    if (panicked) { ss_note_panic(); *why = "flash error"; return -2; }
    if (r) { *why = ff_errstr(r); return r; }
    *size = art_size();
    return 0;
}

int plat_art_read(u32 off, void *dst, u32 len) {
    int r = art_read(off, dst, len);
    if (panicked) { ss_note_panic(); return -2; }
    return r;
}

int plat_save_load(u8 *buf, int max) {
    bring_up();
    return ss_load(buf, max);
}

void plat_save_store(const u8 *buf, int n) {
    bring_up();
    ss_store(buf, n);
}

void plat_save_flush(int force) {
    if (tried) ss_flush(force);
}

int plat_save_status(char *buf, int n) {
    bring_up();
    return ss_status(buf, n);
}
