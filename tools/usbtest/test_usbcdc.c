#include <stdio.h>
#include <string.h>
#include "usbcdc.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static ucdc_t U;
static u8 setup[8];
static const u8 *rsp;
static int want;

static int req(int type, int r, int val, int idx, int len)
{
    setup[0] = type; setup[1] = r; setup[2] = val & 255; setup[3] = val >> 8;
    setup[4] = idx & 255; setup[5] = idx >> 8; setup[6] = len & 255; setup[7] = len >> 8;
    return ucdc_setup(&U, setup, &rsp, &want);
}

static void walk_config(const u8 *c, int total, int hs, int other)
{
    int i = 0, ifaces = 0, eps = 0, bulk_in = 0, bulk_out = 0, intr = 0, func = 0, cur_if = -1;
    CHECK(c[0] == 9 && c[1] == (other ? 7 : 2));
    CHECK((c[2] | (c[3] << 8)) == total);
    CHECK(c[4] == 2 && c[5] == 1);
    CHECK(c[7] & 0x80);
    while (i < total) {
        int l = c[i], t = c[i + 1];
        CHECK(l >= 2 && i + l <= total);
        if (i == 0) { i += l; continue; }
        if (t == 4) {
            CHECK(l == 9 && c[i + 2] == ifaces);
            cur_if = c[i + 2]; ifaces++;
            if (cur_if == 0) CHECK(c[i + 5] == 2 && c[i + 6] == 2);
            if (cur_if == 1) CHECK(c[i + 5] == 10 && c[i + 4] == 2);
        } else if (t == 5) {
            int ad = c[i + 2], at = c[i + 3] & 3, mp = c[i + 4] | (c[i + 5] << 8);
            CHECK(l == 7);
            eps++;
            if (at == 2) {
                CHECK(cur_if == 1);
                CHECK(mp == (hs ? 512 : 64));
                if (ad & 0x80) { bulk_in++; CHECK((ad & 15) == U.ep_in); } else { bulk_out++; CHECK(ad == U.ep_out); }
            } else if (at == 3) { CHECK(cur_if == 0); intr++; CHECK(ad == (0x80 | U.ep_int)); CHECK(mp <= 64); }
        } else if (t == 0x24) {
            func++;
            if (c[i + 2] == 6) CHECK(c[i + 3] == 0 && c[i + 4] == 1);
        } else CHECK(0);
        i += l;
    }
    CHECK(i == total);
    CHECK(ifaces == 2 && eps == 3 && bulk_in == 1 && bulk_out == 1 && intr == 1 && func == 4);
}

static int string_ascii(const u8 *d, char *out)
{
    int n = (d[0] - 2) / 2;
    CHECK(d[1] == 3 && (d[0] & 1) == 0);
    for (int i = 0; i < n; i++) { CHECK(d[3 + 2 * i] == 0); out[i] = d[2 + 2 * i]; }
    out[n] = 0;
    return n;
}

static void enumerate(int hs)
{
    u8 dd[18], cd[96];
    char s[40];
    int n;
    ucdc_init(&U, 1, 1, 2);
    U.hs = hs;
    ucdc_bus_reset(&U);
    n = req(0x80, 6, 0x0100, 0, 8);
    CHECK(n == 8 && rsp[0] == 18 && rsp[1] == 1 && rsp[7] == 64);
    n = req(0x00, 5, 7, 0, 0);
    CHECK(n == 0 && (U.events & UEV_ADDRESS) && U.addr == 7);
    U.events = 0;
    n = req(0x80, 6, 0x0100, 0, 18);
    CHECK(n == 18);
    memcpy(dd, rsp, 18);
    CHECK(dd[0] == 18 && dd[1] == 1 && dd[4] == 2);
    CHECK((dd[8] | (dd[9] << 8)) == 0x1209 && (dd[10] | (dd[11] << 8)) == 0x0001);
    CHECK(dd[17] == 1);
    if (hs) {
        n = req(0x80, 6, 0x0600, 0, 10);
        CHECK(n == 10 && rsp[1] == 6 && rsp[7] == 64 && rsp[8] == 1);
    }
    n = req(0x80, 6, 0x0200, 0, 9);
    CHECK(n == 9);
    int total = rsp[2] | (rsp[3] << 8);
    CHECK(total == 67);
    n = req(0x80, 6, 0x0200, 0, total);
    CHECK(n == total);
    memcpy(cd, rsp, total);
    walk_config(cd, total, hs, 0);
    n = req(0x80, 6, 0x0200, 0, 255);
    CHECK(n == 67);
    n = req(0x80, 6, 0x0700, 0, 255);
    CHECK(n == 67);
    memcpy(cd, rsp, n);
    walk_config(cd, n, !hs, 1);
    n = req(0x80, 6, 0x0300, 0, 255);
    CHECK(n == 4 && rsp[2] == 9 && rsp[3] == 4);
    for (int i = 1; i <= 3; i++) {
        n = req(0x80, 6, 0x0300 | i, 0x0409, 255);
        CHECK(n > 2 && n == rsp[0]);
        string_ascii(rsp, s);
        if (i == 1) CHECK(!strcmp(s, "GotchiPod"));
        if (i == 2) CHECK(!strcmp(s, "GotchiPod debug"));
        if (i == 3) CHECK(!strcmp(s, "TAMA0001"));
        CHECK(!strstr(s, "Apple") && strncmp(s, "iPod", 4) && !strstr(s, " iPod"));
    }
    n = req(0x80, 6, 0x0304, 0x0409, 255);
    CHECK(n == UCDC_STALL);
    n = req(0x80, 6, 0x0F00, 0, 5);
    CHECK(n == UCDC_STALL);
    n = req(0x80, 6, 0x0201, 0, 9);
    CHECK(n == UCDC_STALL);
    n = req(0x00, 9, 1, 0, 0);
    CHECK(n == 0 && (U.events & UEV_CONFIG) && U.config == 1);
    U.events = 0;
    n = req(0x80, 8, 0, 0, 1);
    CHECK(n == 1 && rsp[0] == 1);
    n = req(0x00, 9, 2, 0, 0);
    CHECK(n == UCDC_STALL);
    n = req(0x81, 10, 0, 1, 1);
    CHECK(n == 1 && rsp[0] == 0);
    n = req(0x01, 11, 0, 1, 0);
    CHECK(n == 0);
    n = req(0x01, 11, 1, 1, 0);
    CHECK(n == UCDC_STALL);
    n = req(0x80, 0, 0, 0, 2);
    CHECK(n == 2 && rsp[0] == 0 && rsp[1] == 0);
    n = req(0x82, 0, 0, 0x81, 2);
    CHECK(n == 2 && rsp[0] == 0);
    n = req(0x82, 0, 0, 0x85, 2);
    CHECK(n == UCDC_STALL);
    n = req(0x02, 1, 0, 0x81, 0);
    CHECK(n == 0 && (U.events & UEV_HALT_CLEAR) && U.ev_ep == 0x81);
    U.events = 0;
    n = req(0x02, 3, 0, 0x01, 0);
    CHECK(n == 0 && (U.events & UEV_HALT_SET) && U.halted[1] == 1);
    n = req(0x82, 0, 0, 0x01, 2);
    CHECK(n == 2 && rsp[0] == 1);
    n = req(0x02, 1, 0, 0x01, 0);
    CHECK(n == 0 && U.halted[1] == 0);
    U.events = 0;
    n = req(0xA1, 0x21, 0, 0, 7);
    CHECK(n == 7 && rsp[0] == 0x00 && rsp[1] == 0xC2 && rsp[2] == 0x01 && rsp[6] == 8);
    n = req(0x21, 0x20, 0, 0, 7);
    CHECK(n == UCDC_OUT_DATA && want == 7);
    { u8 lc[7] = { 0x00, 0x4B, 0x00, 0x00, 0, 0, 8 }; ucdc_out_data(&U, lc, 7); }
    CHECK(U.dte_rate == 19200 && U.data_bits == 8);
    n = req(0xA1, 0x21, 0, 0, 7);
    CHECK(n == 7 && rsp[1] == 0x4B);
    n = req(0x21, 0x22, 3, 0, 0);
    CHECK(n == 0 && U.dtr == 1 && U.rts == 1 && (U.events & UEV_LINES));
    n = req(0x21, 0x22, 0, 0, 0);
    CHECK(n == 0 && U.dtr == 0);
    n = req(0x21, 0x23, 0xFFFF, 0, 0);
    CHECK(n == 0);
    n = req(0x21, 0x22, 3, 5, 0);
    CHECK(n == UCDC_STALL);
    ucdc_bus_reset(&U);
    CHECK(U.addr == 0 && U.config == 0 && U.dtr == 0);
    n = req(0xC0, 1, 0, 0, 4);
    CHECK(n == UCDC_STALL);
    n = req(0x80, 99, 0, 0, 4);
    CHECK(n == UCDC_STALL);
}

int main(void)
{
    enumerate(1);
    enumerate(0);
    if (fails) { printf("%d failures\n", fails); return 1; }
    printf("usbcdc: all checks passed\n");
    return 0;
}
