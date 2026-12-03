# GotchiPod OS for the iPod nano 3G (A1236)

A small standalone OS payload for the iPod nano 3G, loaded into RAM over USB
using the wInd3x bootrom exploit. It draws an animal that ages on the 320x240
panel.

It is **tethered**: it lives in RAM only. Unplug the cable or press menu+select
and the device reboots into stock firmware, untouched.

## How unsigned code runs on the nano 3G

The official SCSI `0xC6` and DFU paths only boot Apple-signed images, so
running unsigned code requires bypassing BootROM signature enforcement.

[wInd3x](https://github.com/freemyipod/wInd3x) is a bootrom exploit for the
S5L87xx family, and the Nano 3G is listed as `Haxed DFU: YES`. It abuses an
unchecked `wIndex` index in the bootrom's USB SETUP packet parser:

- `bmRequestType` `0xa0` (class, device-to-host) and `wIndex` `6` causes the
  bootrom to index past the end of its one-entry handler array and dispatch
  through an adjacent `State` field.
- The bytes `a0 fe ff ea` are simultaneously a valid USB SETUP packet and a
  valid ARM `b` instruction branching backwards to the payload we staged.
- The payload rewrites `g_State->dfuOnImage` to point at a stub that copies the
  IMG1 header and body into place **without** the signature and AES checks.

All of this is SRAM. Nothing is written to NOR or NAND, which is why the brick
risk is essentially zero.

Note that the README says `bRequestType == 0x20`; the code sends `0xa0`. The
code is authoritative — `0x20` is the type bits, `0xa0` adds the direction bit.

## Memory map

All addresses verified against the exploit source and the S5L8702 map.

| Range | Size | Owner |
|---|---|---|
| `0x22000000`–`0x2201FFFF` | 128 KB | **our payload** (DFU image buffer) |
| `0x2201FFF8` | — | **our stack top** (grows down) |
| `0x220264F0` | — | live `DFUBoot` config — **do not touch** |
| `0x2202653C` | — | live DFU State/context — **do not touch** |
| `0x22028000` | — | bootrom heap base |
| `0x22028220` | — | DFU data buffer (exploit RCE stub) |
| `0x22028A20` | — | USB SETUP DMA buffer |
| `0x2203D800` | 256 B | relocated `on_image` hook |
| `0x2203FFF8` | 4 B | pointer to bootrom `g_State` |
| `0x08000000`–`0x09FFFFFF` | 32 MB | DRAM — **not usable** until MIU is initialised by hand |

`0x22000000` is internal SRAM, not DRAM. The DFU image buffer is `0x20000`
bytes; that is the real ceiling, not the `0x28220` distance to the exploit's
scratch buffer.

The haxed-DFU hook forces `entrypoint = 0`, so the first bytes of the flat
binary must be executable. `start.S` is therefore placed in `.text.start` and
linked first, and it sets `sp` before anything else.

**The stack lives at the top of our own 128 KB, not at `0x22028000`.** That
address is the bootrom's heap base; a stack growing down from it runs through
the bootrom's SVC stack and its `DFUBoot` config and State structures. It
happens not to collide at current call depth, which is luck rather than design.
Keeping the stack inside our own buffer means a deep call chain wastes our
memory instead of corrupting live bootrom state.

The `on_image` hook copies the body into place with **no length check**, so
nothing upstream stops an oversized payload from destroying those structures
mid-copy. The `ASSERT`s in `link.ld` are the only guard.

## Build

```
./tools/build_payload.sh
```

Needs `clang` (with `--target=arm-none-eabi`), `ld.lld`, and `llvm-objcopy`:

```
brew install lld llvm
```

Regenerate the sprite after editing `tools/gen_sprite.py`:

```
python3 tools/gen_sprite.py
```

Outputs:

- `build/tama.bin` — flat binary, loaded at `0x22000000`
- `build/tama.dfu` — IMG1-wrapped, ready for `wInd3x run`

## Run

The device must be in **DFU mode** (`05ac:1223`), not disk mode (`05ac:1262`):

1. Connect USB, hold **menu + select** until the screen blanks.
2. Keep holding through the Apple logo.
3. Release when the screen blanks a second time.

Then:

```
./wind3x run build/tama.dfu
```

## Recovering

Hold **menu + select** to reset. The exploit and the payload are both in RAM,
so the device returns to stock firmware. There is no persistent modification.

Do **not** run `wInd3x restore` (it rewrites NAND) or `cfw` (it hands flash
access to a payload). Every other subcommand is read-only with respect to
storage.

## Hardware notes

All register values trace to Rockbox's S5L8702 drivers:

- `firmware/export/s5l87xx.h` — register map (LCD `0x38300000`, I2C
  `0x3C600000`, clocks `0x3C500000`, GPIO `0x3CF00000`)
- `firmware/target/arm/s5l8702/lcd-s5l8702.c` — LCD controller protocol
- `firmware/target/arm/s5l8702/ipodnano3g/lcd-nano3g.c` — panel sequences
- `firmware/target/arm/s5l8702/i2c-s5l8702.c` — I2C master
- `firmware/target/arm/s5l8702/ipodnano3g/pmu-nano3g.c` — PMU / backlight

Four things worth knowing, each of which is a trap:

**Panel detection is not `PDAT6`.** That is the iPod Classic method. The nano 3G
reads a 4-byte display ID with command `0x04` and matches bytes 1 and 2. We
avoid needing it at all by using the shared awake sequence plus explicit
`COLMOD`/`MADCTL`; `MADCTL`'s mirror bit is the one per-variant difference that
affects us, and mirroring is invisible on a flat fill.

**The backlight is not on the LCD.** It is an LED driver inside the D1671B power
management IC, reached over I2C bus 0 at 7-bit address `0x73`. `0xE6` is the
8-bit *write* byte; shifting it again addresses the wrong slave and NAKs.

**`pmu_preinit()` ends by turning the backlight off.** Replicating it faithfully
and then initialising the LCD gives a perfectly initialised black screen.
We skip `pmu_preinit` entirely and write the enable byte directly.

**emcore's `ipodnano3g` directory is not a nano 3G driver — it is the iPod
Classic's**, shared through `#if defined(TARGET_ipodnano3g) || defined(TARGET_ipodclassic)`.
Its backlight uses PMU registers `0x28`/`0x29`/`0x2b`, which are the NXP
PCF5063x map, not this device's D1671B. Do not port anything from it. Rockbox's
nano 3G driver is the authority, and is validated on hardware.

**ECLK must be running before the I2C block selects it as a clock source.**
Setting `IICUNK14 = 1` alone gives the shifter a clock that does not exist, and
every byte then times out *silently*. Rockbox gets this right because it calls
`usec_timer_init()` (sets `PLLMODE` OSCSEL, configures `CG16_RTIME`) before
`i2c_preinit()`. Ordering is load-bearing; copy it.

**`LCD_PHTIME` is at `+0x20`, not `+0x6C`.** An easy one to get wrong.

**The awake sequence is shared across all nano 3G panel variants.** Only the
full *init* sequences differ per panel type. Rockbox can skip both because the
installed firmware already configured the panel and GRAM/register state
survives sleep. We *do* write `COLMOD` (`0x3A`) and `MADCTL` (`0x36`) anyway,
because our payload may be the first thing to touch the panel since power-on.

**`COLMOD` is `0x66`, not `0x55`.** The intuitive "RGB565" value is wrong here:
`0x55` selects 16bpp DBI, but `LCD_MODE_P9`'s two-transfer 9-bit path expects
18bpp DBI (`0x66`). Rockbox's `0x06`/`0x66` differ only in the unused DPI field.

**Window commands must be issued in command mode, before the switch to pixel
mode.** `CASET`/`PASET`/`RAMWR` are 8-bit commands; sending them after entering
`LCD_MODE_P9` pushes them down the 9-bit pixel path, where the panel reads them
as image data. This was a genuine bug in an earlier revision here.

The I2C "kick" (`IICCON = IICCON`) looks like a no-op and is not: on the
S5L8702, hardware sets bit 4 when a byte completes, and writing the read-back
value restarts the shifter. It is copied literally from Rockbox for that reason.

## Failure behaviour

Deliberately boring:

- **LCD controller never responds** — backlight is turned on, then the payload
  parks. A lit blank screen means "code running, panel not answering", which is
  diagnosable; a black brick is not.
- **PMU does not ACK** — drawing continues anyway. An image on a dim screen is
  a better diagnostic than nothing.
- **All LCD waits are bounded** — a mis-modelled register degrades to a blank
  screen instead of a multi-hour spin.

Delays are calibrated to be *at least* as long as claimed, never shorter. The
120 ms between sleep-out and display-on is a real panel constraint.

## Caches

At entry the bootrom hands us valid code, so no cache maintenance is needed to
start. The exploit's tiny RCE stub calls the bootrom's own I-cache disable at
`0x20000418` because DMA writes are not coherent with the ARM926 I-cache, but a
`run` payload does not share that hazard.

If this ever grows a loader that writes code and then executes it, the I-cache
must be invalidated (`mcr p15,0,r0,c7,c5,0`) after the write and before the
branch. Do not disable the I-cache globally "just in case" — wInd3x has a
comment noting that doing so breaks DFU on the S5L87xx family.
