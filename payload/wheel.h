#ifndef TAMA_WHEEL_H
#define TAMA_WHEEL_H

#include "runtime.h"
#include "soc.h"

#define BTN_SELECT  0x01u
#define BTN_MENU    0x02u
#define BTN_LEFT    0x04u
#define BTN_RIGHT   0x08u
#define BTN_PLAY    0x40u

typedef struct {
    u32 buttons;
    u32 pressed;
    u32 released;
    s32 wheel_delta;
    s32 wheel_pos;
    int touching;
} wheel_state_t;

static void wheel_decode_pkt(wheel_state_t *st, u32 pkt) {
    u32 prev = st->buttons;
    u32 tag = pkt & 0x800000FFu;

    if (tag == 0x8000001Au) {
        u32 btn = 0;
        if (pkt & 0x0100u) btn |= BTN_SELECT;
        if (pkt & 0x0200u) btn |= BTN_RIGHT;
        if (pkt & 0x0400u) btn |= BTN_LEFT;
        if (pkt & 0x0800u) btn |= BTN_PLAY;
        if (pkt & 0x1000u) btn |= BTN_MENU;

        st->buttons   = btn;
        st->pressed  |= (btn & ~prev);
        st->released |= (prev & ~btn);

        if (pkt & 0x40000000u) {
            s32 pos = (s32)((pkt >> 16) & 0x7Fu);
            if (st->touching && st->wheel_pos >= 0) {
                s32 d = pos - st->wheel_pos;
                if (d < -48) d += 96;
                else if (d > 48) d -= 96;
                st->wheel_delta += d;
            }
            st->wheel_pos = pos;
            st->touching  = 1;
        } else {
            st->touching  = 0;
            st->wheel_pos = -1;
        }
    } else if ((pkt & 0x8000FFFFu) == 0x8000023Au) {
        u32 btn = 0;
        if (pkt & 0x00010000u) btn |= BTN_SELECT;
        if (pkt & 0x00020000u) btn |= BTN_RIGHT;
        if (pkt & 0x00040000u) btn |= BTN_LEFT;
        if (pkt & 0x00080000u) btn |= BTN_PLAY;
        if (pkt & 0x00100000u) btn |= BTN_MENU;

        st->buttons   = btn;
        st->touching  = 0;
        st->wheel_pos = -1;
    }
}

MAYBE_UNUSED
static void wheel_poll(wheel_state_t *st) {
    st->pressed     = 0;
    st->released    = 0;
    st->wheel_delta = 0;

    for (u32 guard = 0; guard < 16; guard++) {
        u32 intstat = REG(WHEEL_INTSTAT);
        if ((intstat & 7u) == 0) break;

        if (intstat & 4u) REG(WHEEL_INTSTAT) = 4u;
        if (intstat & 2u) REG(WHEEL_INTSTAT) = 2u;
        if (intstat & 1u) REG(WHEEL_INTSTAT) = 1u;
        barrier();

        u32 pkt = REG(WHEEL_RXDATA);
        wheel_decode_pkt(st, pkt);
    }
}

MAYBE_UNUSED
static void wheel_init(wheel_state_t *st) {
    st->buttons     = 0;
    st->pressed     = 0;
    st->released    = 0;
    st->wheel_delta = 0;
    st->wheel_pos   = -1;
    st->touching    = 0;

    clockgate_enable(CLOCKGATE_WHEEL, 1);
    REG(GPIO_PCON(14)) = (REG(GPIO_PCON(14)) & ~0x00FFFF00u) | 0x00222200u;
    barrier();

    REG(WHEEL_CON)     = 0;
    REG(WHEEL_INTSTAT) = 7u;
    REG(WHEEL_INTEN)   = 1u;
    REG(WHEEL_CON)     = 0x00380000u;
    REG(WHEEL_UNK08)   = 0x00020000u;
    REG(WHEEL_TXDATA)  = 0x8000023Au;
    REG(WHEEL_TXCON)  |= 1u;
    barrier();

    for (u32 i = 0; i < 20; i++) {
        if (REG(WHEEL_INTSTAT) & 7u) {
            wheel_poll(st);
            break;
        }
        delay_ms(5);
    }
}

#endif
