/*
 * Derived from Rockbox (GNU General Public License, version 2 or later):
 *   firmware/drivers/usb-designware.c
 *     Copyright (C) 2009-2014 Michael Sparmann
 *     Copyright (C) 2010 Amaury Pouly
 *     Copyright (C) 2014 Marcin Bukat
 *     Copyright (C) 2016 Cástor Muñoz
 *   firmware/target/arm/s5l8702/usb-s5l8702.c
 *     Copyright (C) 2014 Michael Sparmann
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This software is distributed on an "AS IS" basis, WITHOUT WARRANTY OF ANY
 * KIND, either express or implied.
 *
 * Modified 2026 for GotchiPod: bare-metal polled DesignWare OTG device
 * driver with bounded waits and a CDC-ACM byte-stream API.
 */

#include "usbdev.h"
#include "usbcdc.h"
#include "dbgcmd.h"
#include "../soc.h"

#define OTG_BASE   0x38400000u
#define PHY_BASE   0x3C400000u
#define VIC0_BASE  0x38E00000u
#define IRQ_USB    19u

#define OPHYPWR  (PHY_BASE + 0x00u)
#define OPHYCLK  (PHY_BASE + 0x04u)
#define ORSTCON  (PHY_BASE + 0x08u)
#define OPHYUNK3 (PHY_BASE + 0x18u)
#define OPHYUNK1 (PHY_BASE + 0x1Cu)
#define OPHYUNK2 (PHY_BASE + 0x44u)

#define GAHBCFG   (OTG_BASE + 0x08u)
#define GUSBCFG   (OTG_BASE + 0x0Cu)
#define GRSTCTL   (OTG_BASE + 0x10u)
#define GINTSTS   (OTG_BASE + 0x14u)
#define GINTMSK   (OTG_BASE + 0x18u)
#define GRXFSIZ   (OTG_BASE + 0x24u)
#define GTX0FSIZ  (OTG_BASE + 0x28u)
#define GHWCFG2   (OTG_BASE + 0x48u)
#define GHWCFG3   (OTG_BASE + 0x4Cu)
#define GHWCFG4   (OTG_BASE + 0x50u)
#define DIEPTXF(i) (OTG_BASE + 0x104u + 4u * (u32)(i))
#define DCFG      (OTG_BASE + 0x800u)
#define DCTL      (OTG_BASE + 0x804u)
#define DSTS      (OTG_BASE + 0x808u)
#define DIEPMSK   (OTG_BASE + 0x810u)
#define DOEPMSK   (OTG_BASE + 0x814u)
#define DAINT     (OTG_BASE + 0x818u)
#define DAINTMSK  (OTG_BASE + 0x81Cu)
#define DTHRCTL   (OTG_BASE + 0x830u)
#define DIEPCTL(n)  (OTG_BASE + 0x900u + 0x20u * (u32)(n))
#define DIEPINT(n)  (OTG_BASE + 0x908u + 0x20u * (u32)(n))
#define DIEPTSIZ(n) (OTG_BASE + 0x910u + 0x20u * (u32)(n))
#define DIEPDMA(n)  (OTG_BASE + 0x914u + 0x20u * (u32)(n))
#define DOEPCTL(n)  (OTG_BASE + 0xB00u + 0x20u * (u32)(n))
#define DOEPINT(n)  (OTG_BASE + 0xB08u + 0x20u * (u32)(n))
#define DOEPTSIZ(n) (OTG_BASE + 0xB10u + 0x20u * (u32)(n))
#define DOEPDMA(n)  (OTG_BASE + 0xB14u + 0x20u * (u32)(n))
#define PCGCCTL   (OTG_BASE + 0xE00u)

#define GINT        (1u << 0)
#define DMAEN       (1u << 5)
#define HBSTLEN_INCR8 (5u << 1)
#define PHYIF16     (1u << 3)
#define TRDT(x)     ((u32)(x) << 10)
#define AHBIDL      (1u << 31)
#define TXFNUM(x)   ((u32)(x) << 6)
#define TXFFLSH     (1u << 5)
#define RXFFLSH     (1u << 4)
#define CSRST       (1u << 0)
#define G_USBRST    (1u << 12)
#define G_ENUMDNE   (1u << 13)
#define G_IEPINT    (1u << 18)
#define G_OEPINT    (1u << 19)
#define G_GOUTNAKEFF (1u << 7)
#define NZLSOHSK    (1u << 2)
#define DAD(x)      ((u32)(x) << 4)
#define SDIS        (1u << 1)
#define SGONAK      (1u << 9)
#define CGONAK      (1u << 10)
#define GONSTS      (1u << 3)
#define ARPEN       (1u << 27)
#define RXTHRLEN(x) ((u32)(x) << 17)
#define RXTHREN     (1u << 16)
#define EPENA       (1u << 31)
#define EPDIS       (1u << 30)
#define SETD0PIDEF  (1u << 28)
#define SNAK        (1u << 27)
#define CNAK        (1u << 26)
#define DTXFNUM(x)  ((u32)(x) << 22)
#define STALLBIT    (1u << 21)
#define EPTYP(x)    ((u32)(x) << 18)
#define USBAEP      (1u << 15)
#define E_XFRC      (1u << 0)
#define E_EPDISD    (1u << 1)
#define E_AHBERR    (1u << 2)
#define E_TOC       (1u << 3)
#define E_STUP      (1u << 3)
#define E_INEPNE    (1u << 6)
#define STUPCNT(x)  ((u32)(x) << 29)
#define PKTCNT(x)   ((u32)(x) << 19)

#define EPTYPE_BULK 2u
#define EPTYPE_INT  3u

#define FIFO_RX     0x360u
#define FIFO_TX0    0x40u
#define FIFO_PTX    0x180u

#define CLOCKGATE_USBOTG 2u
#define CLOCKGATE_USBPHY 35u

#define VBUS_CHECK_US 250000u
#define TX_TIMEOUT_MS 300u
#define EP0_TIMEOUT_US 30000u
#define BULK_CHUNK 32768u

static inline void dc_op_clean(u32 a) { __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" : : "r"(a) : "memory"); }
static inline void dc_op_inv(u32 a) { __asm__ volatile("mcr p15, 0, %0, c7, c6, 1" : : "r"(a) : "memory"); }
static inline void dc_op_cleaninv(u32 a) { __asm__ volatile("mcr p15, 0, %0, c7, c14, 1" : : "r"(a) : "memory"); }
static inline void dc_drain(void) { __asm__ volatile("mcr p15, 0, %0, c7, c10, 4" : : "r"(0) : "memory"); }
static void dc_clean(const void *p, u32 n) {
    for (u32 a = (u32)p & ~31u, e = ((u32)p + n + 31u) & ~31u; a < e; a += 32) dc_op_clean(a);
    dc_drain();
}
static void dc_cleaninv(const void *p, u32 n) {
    for (u32 a = (u32)p & ~31u, e = ((u32)p + n + 31u) & ~31u; a < e; a += 32) dc_op_cleaninv(a);
    dc_drain();
}
static void dc_inval(const void *p, u32 n) {
    for (u32 a = (u32)p & ~31u, e = ((u32)p + n + 31u) & ~31u; a < e; a += 32) dc_op_inv(a);
    dc_drain();
}

static inline u32 now_us(void) { return REG(TIMER_USEC); }
static void udelay(u32 us) { u32 t = now_us(); while ((u32)(now_us() - t) < us) {} }
static int wait_bits(u32 reg, u32 mask, u32 want, u32 us) {
    u32 t = now_us();
    while ((REG(reg) & mask) != want) if ((u32)(now_us() - t) > us) return 0;
    return 1;
}

static u8 ep0rx[64] __attribute__((aligned(32)));
static u8 ep0tx[64] __attribute__((aligned(32)));
static u8 rxbuf[512] __attribute__((aligned(32)));
static u8 txbuf[2048] __attribute__((aligned(32)));

static ucdc_t cdc;
static usb_stats_t st;

static struct {
    int hw;
    int off;
    int in_service;
    int cfg;
    int enumerated;
    int hs, mps;
    int ep_in, ep_out, ep_int;
    int n_txfifo;
    u32 in_mask, out_mask;
    u32 next_vbus, retry_at;
    int vbus_armed, retry_armed;
    u32 gate0, gate1;
    int rx_seen;
    int dtr_seen;
    int rx_armed, rx_done, rx_len, rx_pos;
    u32 rx_remaining;
    int tx_done, tx_err;
    int tx_zlp;
    u32 tx_dead_until;
    u32 last_ahb_err;
    const char *err;
} U;

const usb_stats_t *usb_stats(void) { return &st; }

static void irq_wake(int on) {
    if (on) REG(VIC0_BASE + 0x10u) = 1u << IRQ_USB;
    else REG(VIC0_BASE + 0x14u) = 1u << IRQ_USB;
}

static void phy_up(void) {
    U.gate0 = REG(CLK_PWRCON0); U.gate1 = REG(CLK_PWRCON1);
    clockgate_enable(CLOCKGATE_USBOTG, 1);
    clockgate_enable(CLOCKGATE_USBPHY, 1);
    REG(OPHYPWR) = 0;
    udelay(10);
    REG(OPHYUNK1) = 1;
    REG(OPHYUNK2) = 0xE3F;
    REG(ORSTCON) = 1;
    udelay(10);
    REG(ORSTCON) = 0;
    udelay(10);
    REG(OPHYUNK3) = 0x600;
    REG(OPHYCLK) = 0;
    udelay(400);
}

static void phy_down(void) {
    REG(OPHYPWR) = 0xF;
    udelay(10);
    REG(ORSTCON) = 7;
    udelay(10);
    u32 b0 = 1u << (CLOCKGATE_USBOTG & 31u), b1 = 1u << (CLOCKGATE_USBPHY & 31u);
    REG(CLK_PWRCON0) = (REG(CLK_PWRCON0) & ~b0) | (U.gate0 & b0);
    REG(CLK_PWRCON1) = (REG(CLK_PWRCON1) & ~b1) | (U.gate1 & b1);
}

static void set_address(u32 a) { REG(DCFG) = (REG(DCFG) & ~0x7F0u) | DAD(a); }

static int flush_fifo(u32 which, u32 num) {
    if (!wait_bits(GRSTCTL, AHBIDL, AHBIDL, 5000)) return 0;
    REG(GRSTCTL) = TXFNUM(num) | which;
    int ok = wait_bits(GRSTCTL, which, 0, 5000);
    udelay(1);
    return ok;
}

static void in_disable(int ep, int fifo) {
    if (REG(DIEPCTL(ep)) & EPENA) {
        if (!(REG(DIEPCTL(ep)) & (1u << 17))) {
            REG(DIEPCTL(ep)) |= SNAK;
            wait_bits(DIEPINT(ep), E_INEPNE, E_INEPNE, 200);
        }
        REG(DIEPCTL(ep)) |= EPDIS;
        wait_bits(DIEPCTL(ep), EPDIS, 0, 200);
    }
    REG(DIEPCTL(ep)) |= SNAK;
    REG(DIEPINT(ep)) = REG(DIEPINT(ep));
    flush_fifo(TXFFLSH, (u32)fifo);
}

static void out_disable(int ep) {
    if (REG(DOEPCTL(ep)) & EPENA) {
        if (!(REG(DCTL) & GONSTS)) REG(DCTL) |= SGONAK;
        wait_bits(GINTSTS, G_GOUTNAKEFF, G_GOUTNAKEFF, 200);
        REG(DOEPCTL(ep)) |= EPDIS;
        wait_bits(DOEPCTL(ep), EPDIS, 0, 200);
        if (REG(DCTL) & GONSTS) REG(DCTL) |= CGONAK;
    }
    REG(DOEPCTL(ep)) |= SNAK;
    REG(DOEPINT(ep)) = REG(DOEPINT(ep));
}

static void eps_deconfigure(void) {
    if (U.ep_in > 0) { in_disable(U.ep_in, 1); REG(DIEPCTL(U.ep_in)) = 0; }
    if (U.ep_int > 0) { in_disable(U.ep_int, U.n_txfifo >= 2 ? 2 : 1); REG(DIEPCTL(U.ep_int)) = 0; }
    if (U.ep_out > 0) { out_disable(U.ep_out); REG(DOEPCTL(U.ep_out)) = 0; }
    U.cfg = 0;
    U.rx_armed = U.rx_done = U.rx_len = U.rx_pos = 0;
    U.tx_done = U.tx_err = U.tx_zlp = 0;
    U.rx_seen = 0;
}

static void eps_configure(void) {
    U.mps = U.hs ? 512 : 64;
    REG(DIEPCTL(U.ep_in)) = SETD0PIDEF | EPTYP(EPTYPE_BULK) | USBAEP | (u32)U.mps | DTXFNUM(1) | SNAK;
    REG(DIEPCTL(U.ep_int)) = SETD0PIDEF | EPTYP(EPTYPE_INT) | USBAEP | 16u | DTXFNUM(U.n_txfifo >= 2 ? 2 : 1) | SNAK;
    REG(DOEPCTL(U.ep_out)) = SETD0PIDEF | EPTYP(EPTYPE_BULK) | USBAEP | (u32)U.mps | SNAK;
    U.cfg = 1;
    U.rx_armed = U.rx_done = U.rx_len = U.rx_pos = 0;
    U.tx_done = U.tx_err = U.tx_zlp = 0;
    U.rx_seen = 0;
}

static void ep0_arm_setup(void) {
    dc_cleaninv(ep0rx, sizeof ep0rx);
    REG(DOEPDMA(0)) = (u32)ep0rx;
    REG(DOEPTSIZ(0)) = STUPCNT(1) | PKTCNT(1) | 64u;
    REG(DOEPCTL(0)) |= EPENA | SNAK;
}

static void hw_down(void) {
    if (!U.hw) return;
    irq_wake(0);
    if (U.cfg) dbg_log("usb: link down");
    REG(DCTL) = SDIS;
    udelay(10);
    REG(GINTMSK) = 0;
    REG(GAHBCFG) = 0;
    REG(PCGCCTL) = 1;
    phy_down();
    U.hw = 0; U.cfg = 0; U.enumerated = 0;
    U.rx_armed = U.rx_done = U.rx_len = U.rx_pos = 0;
    U.tx_done = U.tx_err = U.tx_zlp = 0;
    U.rx_seen = 0; U.dtr_seen = 0;
    cdc.dtr = cdc.rts = 0;
    ucdc_bus_reset(&cdc);
}

static int hw_up(void) {
    U.err = 0;
    phy_up();
    REG(PCGCCTL) = 0;
    u32 g2 = REG(GHWCFG2), g3 = REG(GHWCFG3), g4 = REG(GHWCFG4);
    REG(GUSBCFG) = PHYIF16;
    if ((REG(GUSBCFG) & PHYIF16) == 0) U.err = "16-bit UTMI PHY not available";
    else if (((g2 >> 3) & 3u) != 2u) U.err = "no internal DMA";
    else if (!((g4 >> 25) & 1u)) U.err = "no dedicated TX FIFOs";
    int fifomem = (int)(g3 >> 16), maxtx = (int)((g4 >> 26) & 15u);
    int n = (fifomem - (int)FIFO_RX - (int)FIFO_TX0) / (int)FIFO_PTX;
    if (n > maxtx) n = maxtx;
    if (n > 2) n = 2;
    if (!U.err && n < 1) U.err = "FIFO memory too small";
    int numeps = (int)((g2 >> 10) & 15u) + 1;
    if (!U.err && numeps < 3) U.err = "too few endpoints";
    if (U.err) { phy_down(); st.errors++; dbg_log("usb: hw: %s", U.err); return 0; }
    U.n_txfifo = n;

    REG(DCTL) = SDIS;
    udelay(10);
    u32 gusbcfg = PHYIF16 | TRDT(5);
    REG(GUSBCFG) = gusbcfg;
    udelay(100);
    if (!wait_bits(GRSTCTL, AHBIDL, AHBIDL, 20000)) { U.err = "AHB not idle"; goto fail; }
    REG(GRSTCTL) = CSRST;
    if (!wait_bits(GRSTCTL, CSRST, 0, 20000)) { U.err = "core reset stuck"; goto fail; }
    if (!wait_bits(GRSTCTL, AHBIDL, AHBIDL, 20000)) { U.err = "AHB not idle after reset"; goto fail; }

    REG(GRXFSIZ) = FIFO_RX;
    REG(GTX0FSIZ) = (FIFO_TX0 << 16) | FIFO_RX;
    for (int i = 0; i < n; i++) REG(DIEPTXF(i)) = (FIFO_PTX << 16) | (FIFO_TX0 + FIFO_RX + FIFO_PTX * (u32)i);
    if (!flush_fifo(TXFFLSH | RXFFLSH, 0x10)) { U.err = "FIFO flush stuck"; goto fail; }
    REG(GUSBCFG) = gusbcfg;
    REG(GAHBCFG) = GINT | HBSTLEN_INCR8 | DMAEN;
    REG(DCFG) = NZLSOHSK;
    REG(DTHRCTL) = ARPEN | RXTHRLEN(8) | RXTHREN;
    REG(DOEPMSK) = E_STUP | E_XFRC;
    REG(DIEPMSK) = E_TOC | E_XFRC;
    REG(DAINTMSK) = 0xFFFFFFFFu;
    u32 m = REG(DAINTMSK);
    U.in_mask = m & 0xFFFFu; U.out_mask = m >> 16;
    U.ep_in = U.ep_out = U.ep_int = 0;
    for (int e = 1; e < 16; e++) {
        if ((U.in_mask >> e) & 1u) { if (!U.ep_in) U.ep_in = e; else if (!U.ep_int) U.ep_int = e; }
        if (((U.out_mask >> e) & 1u) && !U.ep_out) U.ep_out = e;
    }
    if (!U.ep_in || !U.ep_int || !U.ep_out) { U.err = "endpoints missing"; goto fail; }
    REG(GINTSTS) = 0xFFFFFFFFu;
    REG(GINTMSK) = G_USBRST | G_ENUMDNE | G_IEPINT | G_OEPINT;
    for (int e = 1; e < 16; e++) {
        if ((U.in_mask >> e) & 1u) REG(DIEPCTL(e)) = 0;
        if ((U.out_mask >> e) & 1u) REG(DOEPCTL(e)) = 0;
    }
    ucdc_init(&cdc, U.ep_in, U.ep_out, U.ep_int);
    cdc.hs = 1;
    ucdc_bus_reset(&cdc);
    U.hw = 1; U.cfg = 0; U.enumerated = 0;
    REG(DCTL) = SDIS;
    udelay(3000);
    REG(DCTL) &= ~SDIS;
    irq_wake(1);
    dbg_log("usb: core up, ep in %d out %d int %d, %d tx fifos", U.ep_in, U.ep_out, U.ep_int, n);
    return 1;
fail:
    dbg_log("usb: hw: %s", U.err);
    st.errors++;
    REG(DCTL) = SDIS;
    REG(PCGCCTL) = 1;
    phy_down();
    return 0;
}

static void ep0_in_abort(void) {
    if (REG(DIEPCTL(0)) & EPENA) {
        REG(DIEPCTL(0)) |= SNAK;
        wait_bits(DIEPINT(0), E_INEPNE, E_INEPNE, 200);
        REG(DIEPCTL(0)) |= EPDIS;
        wait_bits(DIEPCTL(0), EPDIS, 0, 200);
    }
    REG(DIEPINT(0)) = REG(DIEPINT(0));
    flush_fifo(TXFFLSH, 0);
}

static int ep0_send(const u8 *p, int n) {
    if (n) { memcpy(ep0tx, p, (unsigned)n); dc_clean(ep0tx, 64); }
    REG(DIEPINT(0)) = REG(DIEPINT(0));
    REG(DIEPDMA(0)) = (u32)ep0tx;
    REG(DIEPTSIZ(0)) = PKTCNT(1) | (u32)n;
    REG(DIEPCTL(0)) |= EPENA | CNAK;
    u32 t = now_us();
    for (;;) {
        u32 s = REG(DIEPINT(0));
        if (s & E_XFRC) { REG(DIEPINT(0)) = s; return 0; }
        if ((s & E_TOC) || (REG(GINTSTS) & G_USBRST) || (u32)(now_us() - t) > EP0_TIMEOUT_US) {
            ep0_in_abort();
            st.errors++;
            return -1;
        }
    }
}

static void ep0_arm_status_out(void) {
    REG(DOEPDMA(0)) = (u32)ep0rx;
    REG(DOEPTSIZ(0)) = STUPCNT(1) | PKTCNT(1) | 64u;
    REG(DOEPCTL(0)) |= EPENA | CNAK;
}

static void ep0_stall(void) {
    REG(DIEPCTL(0)) |= STALLBIT;
    REG(DOEPCTL(0)) |= STALLBIT;
    st.stalls++;
}

static void apply_events(void) {
    u8 ev = cdc.events;
    cdc.events = 0;
    if (ev & UEV_CONFIG) {
        eps_deconfigure();
        if (cdc.config == 1) {
            eps_configure();
            dbg_log("usb: configured (%s speed)", U.hs ? "high" : "full");
        }
    }
    if (ev & (UEV_HALT_CLEAR | UEV_HALT_SET)) {
        u32 a = cdc.ev_ep;
        u32 reg = (a & 0x80u) ? DIEPCTL(a & 15u) : DOEPCTL(a & 15u);
        if (ev & UEV_HALT_SET) REG(reg) |= STALLBIT;
        else { REG(reg) &= ~STALLBIT; REG(reg) |= SETD0PIDEF; }
    }
    if (ev & UEV_LINES) {
        if (cdc.dtr != U.dtr_seen) {
            U.dtr_seen = cdc.dtr;
            if (!cdc.dtr) U.rx_seen = 0;
            dbg_log("usb: host %s the port", cdc.dtr ? "opened" : "closed");
        }
    }
}

static void handle_setup(void) {
    u8 s[8];
    dc_inval(ep0rx, sizeof ep0rx);
    memcpy(s, ep0rx, 8);
    st.setups++;
    ep0_in_abort();
    ep0_arm_setup();
    const u8 *d = 0;
    int want = 0;
    int r = ucdc_setup(&cdc, s, &d, &want);
    int wlen = s[6] | (s[7] << 8);
    if (r == UCDC_STALL) {
        dbg_log("usb: stall req %x/%x v%x i%x", s[0], s[1], s[2] | (s[3] << 8), s[4] | (s[5] << 8));
        cdc.events = 0;
        ep0_stall();
        return;
    }
    if (cdc.events & UEV_ADDRESS) { set_address(cdc.addr); cdc.events &= (u8)~UEV_ADDRESS; }
    if (r == UCDC_OUT_DATA) {
        REG(DOEPDMA(0)) = (u32)ep0rx;
        REG(DOEPTSIZ(0)) = STUPCNT(1) | PKTCNT(1) | 64u;
        dc_cleaninv(ep0rx, sizeof ep0rx);
        REG(DOEPCTL(0)) |= EPENA | CNAK;
        u32 t = now_us();
        int got = 0;
        for (;;) {
            u32 o = REG(DOEPINT(0));
            if (o & E_XFRC) {
                REG(DOEPINT(0)) = o;
                u32 left = REG(DOEPTSIZ(0)) & 0x7Fu;
                got = 64 - (int)left;
                break;
            }
            if ((REG(GINTSTS) & G_USBRST) || (u32)(now_us() - t) > EP0_TIMEOUT_US) { st.errors++; ep0_stall(); return; }
        }
        dc_inval(ep0rx, sizeof ep0rx);
        ucdc_out_data(&cdc, ep0rx, got);
        apply_events();
        ep0_send(0, 0);
        ep0_arm_setup();
        return;
    }
    apply_events();
    if ((s[0] & 0x80) && wlen > 0) {
        int off = 0;
        while (off < r) {
            int k = r - off > 64 ? 64 : r - off;
            if (ep0_send(d + off, k) < 0) return;
            off += k;
        }
        if (r < wlen && r > 0 && (r % 64) == 0 && ep0_send(0, 0) < 0) return;
        if (r == 0 && ep0_send(0, 0) < 0) return;
        ep0_arm_status_out();
    } else {
        ep0_send(0, 0);
    }
}

static void on_reset(void) {
    st.resets++;
    eps_deconfigure();
    set_address(0);
    ucdc_bus_reset(&cdc);
    U.enumerated = 0;
    U.dtr_seen = 0;
    dbg_log("usb: bus reset");
}

static void on_enum(void) {
    st.enums++;
    U.hs = ((REG(DSTS) >> 1) & 3u) == 0;
    cdc.hs = (u8)U.hs;
    U.enumerated = 1;
    ep0_arm_setup();
    dbg_log("usb: enumerated %s", U.hs ? "high speed" : "full speed");
}

static void service(void) {
    u32 g = REG(GINTSTS) & REG(GINTMSK);
    if (!g) return;
    if (g & G_USBRST) { REG(GINTSTS) = G_USBRST; on_reset(); }
    if (g & G_ENUMDNE) { REG(GINTSTS) = G_ENUMDNE; on_enum(); }
    if (g & (G_IEPINT | G_OEPINT)) {
        u32 d = REG(DAINT) & REG(DAINTMSK);
        for (int e = 0; e < 16; e++) {
            if ((d >> e) & 1u) {
                u32 s = REG(DIEPINT(e));
                REG(DIEPINT(e)) = s;
                if (e == U.ep_in && U.cfg) {
                    if (s & E_XFRC) U.tx_done = 1;
                    if (s & (E_TOC | E_AHBERR)) U.tx_err = 1;
                }
            }
            if ((d >> (16 + e)) & 1u) {
                u32 s = REG(DOEPINT(e));
                REG(DOEPINT(e)) = s;
                if (e == 0) {
                    if (s & E_STUP) handle_setup();
                    else if (s & E_XFRC) ep0_arm_setup();
                } else if (e == U.ep_out && U.cfg) {
                    if (s & E_XFRC) { U.rx_remaining = REG(DOEPTSIZ(e)) & 0x7FFFFu; U.rx_done = 1; U.rx_armed = 0; }
                    if (s & E_AHBERR) st.errors++;
                }
            }
        }
    }
}

void usb_init(void) {
    memset(&U, 0, sizeof U);
    memset(&st, 0, sizeof st);
    ucdc_init(&cdc, 1, 2, 3);
}

void usb_poll(void) {
    if (U.in_service) return;
    st.polls++;
    u32 t0 = now_us();
    if (!U.hw) {
        if (U.off || (U.vbus_armed && (s32)(t0 - U.next_vbus) < 0)) return;
        U.vbus_armed = 1;
        U.next_vbus = t0 + VBUS_CHECK_US;
        if (U.retry_armed && (s32)(t0 - U.retry_at) < 0) return;
        U.retry_armed = 0;
        int v = plat_usb_vbus();
        st.vbus_checks++;
        if (v) {
            dbg_log("usb: VBUS present");
            if (!hw_up()) { U.retry_at = now_us() + 5000000u; U.retry_armed = 1; }
            u32 dt = now_us() - t0;
            if (dt > st.vbus_us_max) st.vbus_us_max = dt;
        }
        return;
    }
    if ((s32)(t0 - U.next_vbus) >= 0) {
        U.next_vbus = t0 + VBUS_CHECK_US;
        st.vbus_checks++;
        int v = plat_usb_vbus();
        u32 dt = now_us() - t0;
        if (dt > st.vbus_us_max) st.vbus_us_max = dt;
        if (!v) { dbg_log("usb: VBUS gone"); hw_down(); return; }
    }
    if (!(REG(GINTSTS) & REG(GINTMSK))) return;
    U.in_service = 1;
    service();
    U.in_service = 0;
    u32 dt = now_us() - t0;
    st.work_polls++;
    st.work_us_total += dt;
    if (dt > st.work_us_max) st.work_us_max = dt;
}

int usb_powered(void) { return U.hw; }
int usb_configured(void) { return U.hw && U.cfg; }
int usb_connected(void) { return U.hw && U.cfg && (cdc.dtr || U.rx_seen); }

void usb_shutdown(void) {
    U.off = 1;
    hw_down();
}
void usb_resume(void) { U.off = 0; U.vbus_armed = 0; }

void usb_recover(void) {
    if (!U.hw) return;
    U.in_service = 0;
    U.tx_done = U.tx_err = 0;
    if (U.cfg) {
        U.rx_armed = U.rx_done = U.rx_len = U.rx_pos = 0;
        in_disable(U.ep_in, 1);
        out_disable(U.ep_out);
        REG(DIEPCTL(U.ep_in)) |= SNAK;
    }
}

static void rx_arm(void) {
    dc_cleaninv(rxbuf, sizeof rxbuf);
    REG(DOEPDMA(U.ep_out)) = (u32)rxbuf;
    REG(DOEPTSIZ(U.ep_out)) = PKTCNT(1) | (u32)U.mps;
    REG(DOEPCTL(U.ep_out)) |= EPENA | CNAK;
    U.rx_armed = 1; U.rx_done = 0;
}

int usb_cdc_read(u8 *p, int max) {
    if (!U.hw || !U.cfg) return -1;
    if (!U.in_service) { U.in_service = 1; service(); U.in_service = 0; }
    if (!U.cfg) return -1;
    if (U.rx_done) {
        if (U.rx_pos == 0 && U.rx_len == 0) {
            dc_inval(rxbuf, sizeof rxbuf);
            U.rx_len = U.mps - (int)U.rx_remaining;
            if (U.rx_len < 0) U.rx_len = 0;
            if (U.rx_len > (int)sizeof rxbuf) U.rx_len = (int)sizeof rxbuf;
            if (U.rx_len) U.rx_seen = 1;
        }
        int n = U.rx_len - U.rx_pos;
        if (n > max) n = max;
        if (n > 0) { memcpy(p, rxbuf + U.rx_pos, (unsigned)n); U.rx_pos += n; st.rx_bytes += (u32)n; }
        if (U.rx_pos >= U.rx_len) { U.rx_done = 0; U.rx_len = U.rx_pos = 0; }
        return n > 0 ? n : 0;
    }
    if (!U.rx_armed) rx_arm();
    return 0;
}

static void rx_cancel(void) {
    if (U.rx_armed) { out_disable(U.ep_out); U.rx_armed = 0; }
}

int usb_cdc_raw_read(void *dstv, u32 len, u32 timeout_ms) {
    u8 *dst = dstv;
    u32 got = 0;
    if (!U.hw || !U.cfg) return -1;
    if (!U.in_service) { U.in_service = 1; service(); U.in_service = 0; }
    if (U.rx_done) {
        if (U.rx_pos == 0 && U.rx_len == 0) {
            dc_inval(rxbuf, sizeof rxbuf);
            U.rx_len = U.mps - (int)U.rx_remaining;
            if (U.rx_len < 0) U.rx_len = 0;
        }
        u32 n = (u32)(U.rx_len - U.rx_pos);
        if (n > len) n = len;
        memcpy(dst, rxbuf + U.rx_pos, n);
        got += n; U.rx_pos += (int)n;
        if (U.rx_pos >= U.rx_len) { U.rx_done = 0; U.rx_len = U.rx_pos = 0; }
    }
    rx_cancel();
    while (got < len) {
        u32 left = len - got;
        u32 pk = (left + (u32)U.mps - 1) / (u32)U.mps;
        if (pk > BULK_CHUNK / (u32)U.mps) pk = BULK_CHUNK / (u32)U.mps;
        u32 prog = pk * (u32)U.mps;
        int direct = (((u32)(dst + got)) & 31u) == 0 && left >= (u32)U.mps;
        u8 *target = direct ? dst + got : rxbuf;
        if (!direct) { pk = 1; prog = (u32)U.mps; }
        dc_cleaninv(target, prog);
        U.rx_done = 0;
        REG(DOEPDMA(U.ep_out)) = (u32)target;
        REG(DOEPTSIZ(U.ep_out)) = PKTCNT(pk) | prog;
        REG(DOEPCTL(U.ep_out)) |= EPENA | CNAK;
        U.rx_armed = 1;
        u32 t = now_us();
        while (!U.rx_done) {
            if (!U.in_service) { U.in_service = 1; service(); U.in_service = 0; }
            if (!U.cfg || !U.hw) { st.errors++; return -1; }
            if (!U.rx_done && (u32)(now_us() - t) > timeout_ms * 1000u) {
                out_disable(U.ep_out); U.rx_armed = 0; st.rx_timeouts++;
                return -2;
            }
        }
        u32 n = prog - U.rx_remaining;
        if (n > prog) n = prog;
        dc_inval(target, prog);
        if (!direct) { if (n > left) n = left; memcpy(dst + got, rxbuf, n); }
        else if (n > left) n = left;
        got += n; st.rx_bytes += n;
        U.rx_done = 0;
        if (n == 0) continue;
    }
    U.rx_done = 0; U.rx_len = U.rx_pos = 0;
    return 0;
}

static int bulk_send(const u8 *p, u32 n) {
    u32 pk = (n + (u32)U.mps - 1) / (u32)U.mps;
    dc_clean(p, n);
    U.tx_done = U.tx_err = 0;
    REG(DIEPDMA(U.ep_in)) = (u32)p;
    REG(DIEPTSIZ(U.ep_in)) = PKTCNT(pk) | n;
    REG(DIEPCTL(U.ep_in)) |= EPENA | CNAK;
    u32 t = now_us();
    while (!U.tx_done) {
        if (!U.in_service) { U.in_service = 1; service(); U.in_service = 0; }
        if (!U.cfg || U.tx_err || (u32)(now_us() - t) > TX_TIMEOUT_MS * 1000u) {
            st.tx_timeouts++;
            if (U.cfg) { in_disable(U.ep_in, 1); U.tx_dead_until = (now_us() + 1000000u) | 1u; }
            return -1;
        }
    }
    REG(DIEPCTL(U.ep_in)) |= SNAK;
    return 0;
}

int usb_cdc_write(const u8 *p, u32 n) {
    if (!n) return 0;
    if (!U.hw || !U.cfg || !(cdc.dtr || U.rx_seen) || (U.tx_dead_until && (s32)(now_us() - U.tx_dead_until) < 0)) {
        st.tx_drops += n;
        return -1;
    }
    u32 off = 0;
    while (off < n) {
        u32 k = n - off;
        const u8 *src = p + off;
        if (k > BULK_CHUNK) k = BULK_CHUNK;
        if ((((u32)src) & 3u) || k < 64) {
            if (k > sizeof txbuf) k = sizeof txbuf;
            memcpy(txbuf, src, k);
            src = txbuf;
        }
        if (bulk_send(src, k) < 0) { st.tx_drops += n - off; return -1; }
        off += k;
        st.tx_bytes += k;
        U.tx_zlp = (k % (u32)U.mps) == 0;
    }
    return 0;
}

void usb_cdc_drain(void) {
    if (U.tx_zlp && U.hw && U.cfg) {
        U.tx_zlp = 0;
        U.tx_done = U.tx_err = 0;
        REG(DIEPDMA(U.ep_in)) = (u32)txbuf;
        REG(DIEPTSIZ(U.ep_in)) = PKTCNT(1) | 0u;
        REG(DIEPCTL(U.ep_in)) |= EPENA | CNAK;
        u32 t = now_us();
        while (!U.tx_done) {
            if (!U.in_service) { U.in_service = 1; service(); U.in_service = 0; }
            if (!U.cfg || U.tx_err || (u32)(now_us() - t) > 100000u) { in_disable(U.ep_in, 1); return; }
        }
        REG(DIEPCTL(U.ep_in)) |= SNAK;
    }
}

const char *usb_state_name(void) {
    if (U.off) return "off";
    if (!U.hw) return U.err ? "error" : "no VBUS";
    if (!U.enumerated) return "waiting for a host";
    if (!U.cfg) return "enumerating";
    return (cdc.dtr || U.rx_seen) ? "connected" : "configured";
}

int usb_status_line(char *buf, int n) {
    char t[160], *p = t;
    p = fmt_s(p, "USB ");
    p = fmt_s(p, usb_state_name());
    if (U.err) { p = fmt_s(p, " ("); p = fmt_s(p, U.err); p = fmt_s(p, ")"); }
    if (U.hw && U.enumerated) p = fmt_s(p, U.hs ? ", high speed" : ", full speed");
    p = fmt_s(p, ", resets "); p = fmt_u(p, st.resets);
    p = fmt_s(p, ", setups "); p = fmt_u(p, st.setups);
    p = fmt_s(p, ", rx "); p = fmt_u(p, st.rx_bytes);
    p = fmt_s(p, ", tx "); p = fmt_u(p, st.tx_bytes);
    if (st.errors) { p = fmt_s(p, ", errors "); p = fmt_u(p, st.errors); }
    *p = 0;
    int len = (int)(p - t);
    if (len >= n) len = n - 1;
    memcpy(buf, t, (unsigned)len);
    buf[len] = 0;
    return len;
}
