#ifndef TAMA_USBCDC_H
#define TAMA_USBCDC_H
#include "base.h"

#define UCDC_VID 0x1209
#define UCDC_PID 0x0001

enum { UCDC_STALL = -1, UCDC_ACK = 0, UCDC_OUT_DATA = -2 };

enum { UEV_ADDRESS = 1, UEV_CONFIG = 2, UEV_HALT_CLEAR = 4, UEV_LINES = 8, UEV_HALT_SET = 16 };

typedef struct {
    u8 ep_in, ep_out, ep_int;
    u8 hs;
    u8 addr;
    u8 config;
    u8 events;
    u8 ev_ep;
    u8 halted[3];
    u32 dte_rate;
    u8 stop_bits, parity, data_bits;
    u8 dtr, rts;
    u8 line_coding[7];
    u8 buf[96];
} ucdc_t;

void ucdc_init(ucdc_t *u, int ep_in, int ep_out, int ep_int);
void ucdc_bus_reset(ucdc_t *u);

int ucdc_setup(ucdc_t *u, const u8 *setup, const u8 **data, int *want);
void ucdc_out_data(ucdc_t *u, const u8 *data, int n);

int ucdc_device_desc(const ucdc_t *u, u8 *out);
int ucdc_config_desc(const ucdc_t *u, u8 *out, int hs, int other_speed_type);
int ucdc_string_desc(u8 *out, int index);

#endif
