#include "usbcdc.h"

#define REQ_GET_STATUS     0
#define REQ_CLEAR_FEATURE  1
#define REQ_SET_FEATURE    3
#define REQ_SET_ADDRESS    5
#define REQ_GET_DESCRIPTOR 6
#define REQ_GET_CONFIG     8
#define REQ_SET_CONFIG     9
#define REQ_GET_INTERFACE  10
#define REQ_SET_INTERFACE  11

#define CDC_SET_LINE_CODING   0x20
#define CDC_GET_LINE_CODING   0x21
#define CDC_SET_CONTROL_LINES 0x22
#define CDC_SEND_BREAK        0x23

#define DT_DEVICE 1
#define DT_CONFIG 2
#define DT_STRING 3
#define DT_QUALIFIER 6
#define DT_OTHER_SPEED 7

static void line_default(ucdc_t *u)
{
    u->dte_rate = 115200; u->stop_bits = 0; u->parity = 0; u->data_bits = 8;
    u->line_coding[0] = 115200 & 255; u->line_coding[1] = (115200 >> 8) & 255;
    u->line_coding[2] = (115200 >> 16) & 255; u->line_coding[3] = 0;
    u->line_coding[4] = 0; u->line_coding[5] = 0; u->line_coding[6] = 8;
}

void ucdc_bus_reset(ucdc_t *u)
{
    u->addr = 0; u->config = 0; u->events = 0; u->ev_ep = 0;
    u->halted[0] = u->halted[1] = u->halted[2] = 0;
    u->dtr = u->rts = 0;
}

void ucdc_init(ucdc_t *u, int ep_in, int ep_out, int ep_int)
{
    memset(u, 0, sizeof *u);
    u->ep_in = (u8)ep_in; u->ep_out = (u8)ep_out; u->ep_int = (u8)ep_int;
    line_default(u);
}

int ucdc_device_desc(const ucdc_t *u, u8 *o)
{
    (void)u;
    static const u8 d[18] = {
        18, DT_DEVICE,
        0x00, 0x02,
        0x02, 0x00, 0x00,
        64,
        UCDC_VID & 255, UCDC_VID >> 8, UCDC_PID & 255, UCDC_PID >> 8,
        0x00, 0x01,
        1, 2, 3,
        1
    };
    memcpy(o, d, 18);
    return 18;
}

static int qualifier_desc(u8 *o)
{
    static const u8 d[10] = { 10, DT_QUALIFIER, 0x00, 0x02, 0x02, 0x00, 0x00, 64, 1, 0 };
    memcpy(o, d, 10);
    return 10;
}

int ucdc_config_desc(const ucdc_t *u, u8 *o, int hs, int other_speed_type)
{
    int bulk = hs ? 512 : 64;
    u8 *p = o;
    *p++ = 9; *p++ = other_speed_type ? DT_OTHER_SPEED : DT_CONFIG; *p++ = 67; *p++ = 0;
    *p++ = 2; *p++ = 1; *p++ = 0; *p++ = 0x80; *p++ = 50;
    *p++ = 9; *p++ = 4; *p++ = 0; *p++ = 0; *p++ = 1; *p++ = 0x02; *p++ = 0x02; *p++ = 0x00; *p++ = 0;
    *p++ = 5; *p++ = 0x24; *p++ = 0x00; *p++ = 0x10; *p++ = 0x01;
    *p++ = 5; *p++ = 0x24; *p++ = 0x01; *p++ = 0x00; *p++ = 1;
    *p++ = 4; *p++ = 0x24; *p++ = 0x02; *p++ = 0x02;
    *p++ = 5; *p++ = 0x24; *p++ = 0x06; *p++ = 0; *p++ = 1;
    *p++ = 7; *p++ = 5; *p++ = 0x80 | u->ep_int; *p++ = 3; *p++ = 16; *p++ = 0; *p++ = hs ? 9 : 255;
    *p++ = 9; *p++ = 4; *p++ = 1; *p++ = 0; *p++ = 2; *p++ = 0x0A; *p++ = 0x00; *p++ = 0x00; *p++ = 0;
    *p++ = 7; *p++ = 5; *p++ = u->ep_out; *p++ = 2; *p++ = bulk & 255; *p++ = bulk >> 8; *p++ = 0;
    *p++ = 7; *p++ = 5; *p++ = 0x80 | u->ep_in; *p++ = 2; *p++ = bulk & 255; *p++ = bulk >> 8; *p++ = 0;
    return (int)(p - o);
}

int ucdc_string_desc(u8 *o, int index)
{
    static const char *const s[] = { 0, "GotchiPod", "GotchiPod debug", "TAMA0001" };
    if (index == 0) { o[0] = 4; o[1] = DT_STRING; o[2] = 0x09; o[3] = 0x04; return 4; }
    if (index < 1 || index > 3) return 0;
    int n = 0;
    for (const char *c = s[index]; *c; c++, n++) { o[2 + 2 * n] = (u8)*c; o[3 + 2 * n] = 0; }
    o[0] = (u8)(2 + 2 * n); o[1] = DT_STRING;
    return 2 + 2 * n;
}

static int ep_slot(const ucdc_t *u, int addr)
{
    if (addr == (0x80 | u->ep_in)) return 0;
    if (addr == u->ep_out) return 1;
    if (addr == (0x80 | u->ep_int)) return 2;
    return -1;
}

static int answer(const u8 **data, const u8 *p, int n, int wlen)
{
    *data = p;
    return n > wlen ? wlen : n;
}

int ucdc_setup(ucdc_t *u, const u8 *s, const u8 **data, int *want)
{
    int type = s[0], req = s[1];
    int val = s[2] | (s[3] << 8), idx = s[4] | (s[5] << 8), wlen = s[6] | (s[7] << 8);
    int n;
    *want = 0;
    *data = u->buf;
    switch (type & 0x60) {
    case 0x00:
        switch (type) {
        case 0x80:
            if (req == REQ_GET_STATUS) { u->buf[0] = u->buf[1] = 0; return answer(data, u->buf, 2, wlen); }
            if (req == REQ_GET_CONFIG) { u->buf[0] = u->config; return answer(data, u->buf, 1, wlen); }
            if (req == REQ_GET_DESCRIPTOR) {
                int dt = val >> 8, di = val & 255;
                if (dt == DT_DEVICE && di == 0) return answer(data, u->buf, ucdc_device_desc(u, u->buf), wlen);
                if (dt == DT_CONFIG && di == 0) return answer(data, u->buf, ucdc_config_desc(u, u->buf, u->hs, 0), wlen);
                if (dt == DT_OTHER_SPEED && di == 0) return answer(data, u->buf, ucdc_config_desc(u, u->buf, !u->hs, 1), wlen);
                if (dt == DT_QUALIFIER && di == 0) return answer(data, u->buf, qualifier_desc(u->buf), wlen);
                if (dt == DT_STRING) {
                    n = ucdc_string_desc(u->buf, di);
                    return n ? answer(data, u->buf, n, wlen) : UCDC_STALL;
                }
            }
            return UCDC_STALL;
        case 0x81:
            if (req == REQ_GET_STATUS && idx < 2) { u->buf[0] = u->buf[1] = 0; return answer(data, u->buf, 2, wlen); }
            if (req == REQ_GET_INTERFACE && idx < 2) { u->buf[0] = 0; return answer(data, u->buf, 1, wlen); }
            return UCDC_STALL;
        case 0x82:
            if (req == REQ_GET_STATUS) {
                n = ep_slot(u, idx);
                if (n < 0) return UCDC_STALL;
                u->buf[0] = u->halted[n]; u->buf[1] = 0;
                return answer(data, u->buf, 2, wlen);
            }
            return UCDC_STALL;
        case 0x00:
            if (req == REQ_SET_ADDRESS && val < 128) { u->addr = (u8)val; u->events |= UEV_ADDRESS; return 0; }
            if (req == REQ_SET_CONFIG && val <= 1) { u->config = (u8)val; u->events |= UEV_CONFIG; return 0; }
            if (req == REQ_CLEAR_FEATURE && val == 1) return 0;
            if (req == REQ_SET_FEATURE && val == 1) return 0;
            return UCDC_STALL;
        case 0x01:
            if (req == REQ_SET_INTERFACE && val == 0 && idx < 2) return 0;
            return UCDC_STALL;
        case 0x02:
            n = ep_slot(u, idx);
            if (n < 0 || val != 0) return UCDC_STALL;
            if (req == REQ_CLEAR_FEATURE) { u->halted[n] = 0; u->ev_ep = (u8)idx; u->events |= UEV_HALT_CLEAR; return 0; }
            if (req == REQ_SET_FEATURE) { u->halted[n] = 1; u->ev_ep = (u8)idx; u->events |= UEV_HALT_SET; return 0; }
            return UCDC_STALL;
        }
        return UCDC_STALL;
    case 0x20:
        if (idx > 1) return UCDC_STALL;
        if (type == 0x21) {
            if (req == CDC_SET_LINE_CODING) {
                if (wlen != 7) return UCDC_STALL;
                *want = 7;
                return UCDC_OUT_DATA;
            }
            if (req == CDC_SET_CONTROL_LINES) {
                u->dtr = val & 1; u->rts = (val >> 1) & 1; u->events |= UEV_LINES;
                return 0;
            }
            if (req == CDC_SEND_BREAK) return 0;
        } else if (type == 0xA1 && req == CDC_GET_LINE_CODING) {
            return answer(data, u->line_coding, 7, wlen);
        }
        return UCDC_STALL;
    }
    return UCDC_STALL;
}

void ucdc_out_data(ucdc_t *u, const u8 *d, int n)
{
    if (n < 7) return;
    for (int i = 0; i < 7; i++) u->line_coding[i] = d[i];
    u->dte_rate = d[0] | (d[1] << 8) | (d[2] << 16) | ((u32)d[3] << 24);
    u->stop_bits = d[4]; u->parity = d[5]; u->data_bits = d[6];
}
