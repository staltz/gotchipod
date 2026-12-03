# Rockbox pieces used by the installer

GotchiPod boots through the [Rockbox](https://www.rockbox.org/) bootloader. Both
files here come from Rockbox, which is licensed under the GNU GPL version 2 or
later (see `../../LICENSE`).

| File | What it is | Source |
|---|---|---|
| `bootloader-ipodnano3g.ipod` | The Rockbox bootloader for the iPod nano 3G, scrambled for `mks5lboot` | Rockbox commit [`4b1a197304df1ee05f2dd59432fb726adae66d9b`](https://github.com/Rockbox/rockbox/tree/4b1a197304df1ee05f2dd59432fb726adae66d9b), target `ipodnano3g`, bootloader build |
| `mks5lboot` (not committed; built by `tools/build_mks5lboot.sh` into `build/rockbox/`) | The host tool that sends the bootloader installer to the iPod over DFU | Same commit, `utils/mks5lboot/` |

`bootloader-ipodnano3g.ipod` is the exact file that was installed on the
development iPod and tested there (SHA-256
`25e205503590ad7a6a0334cb6af6436ebc0a95d6169755e4376b68c01a432bd4`). Its ELF
and link map are in `../../reference/`.

## Rebuilding the bootloader from source

```bash
git clone https://github.com/Rockbox/rockbox.git && cd rockbox
git checkout 4b1a197304df1ee05f2dd59432fb726adae66d9b
tools/rockboxdev.sh            # builds the arm-elf-eabi toolchain (choose "a" for ARM)
mkdir build-bl && cd build-bl
../tools/configure             # target: ipodnano3g, build type: B (bootloader)
make && make zip               # writes bootloader-ipodnano3g.ipod
```

## The installer never single-boots

`mks5lboot --bl-inst` installs Rockbox's bootloader next to Apple's original
NOR boot code (dual boot). The installer never passes `--single`, which would
erase Apple's boot code. With dual boot:

- holding **MENU** while the iPod starts boots Apple's firmware,
- holding **SELECT+PLAY** while it starts enters Apple's disk mode,
- `mks5lboot --bl-uninst ipodnano3g` (or `./install uninstall`) removes the
  Rockbox bootloader again.
