# GotchiPod

A cozy virtual pet that replaces the whole operating system of an **iPod nano (3rd generation)**.

<p align="center"><img src="docs/images/hero.png" alt="GotchiPod running on three iPod nanos: a bunny, a dog and a parrot" width="800"></p>

You raise a soft 3D animal on the iPod's 320×240 screen with the click wheel. The pet lives on the real clock: it sleeps at night, gets hungry at mealtimes and is glad when you come back. It never dies. When it grows old it retires to the family tree and a surprise animal arrives in a basket, so over months you raise a lineage.

- **Eight animals**: dog, bunny, lion, squirrel, capybara, llama, panda, parrot, each with baby, youngster and adult forms.
- **Six needs**: hunger, happiness, energy, cleanliness, health and spirit.
- **Coins** for a day of good care, spent on clothes, hats and themes in the shop.
- **Two mini-games**, Catch and Rhythm, with no way to lose.

The game was designed and built as an HTML prototype first, then ported to bare-metal C that runs on the iPod at 30 fps.

## Screenshots

<table>
<tr>
<td><img src="docs/images/home.png" alt="Home"><br><sub>Home: turn the wheel to stroke</sub></td>
<td><img src="docs/images/ring.png" alt="Care ring"><br><sub>Centre opens the care ring</sub></td>
<td><img src="docs/images/catch.png" alt="Catch mini-game"><br><sub>Catch: turn to move</sub></td>
<td><img src="docs/images/status.png" alt="Status"><br><sub>Status</sub></td>
</tr>
<tr>
<td><img src="docs/images/shop.png" alt="Shop"><br><sub>Next: walk right to the shop</sub></td>
<td><img src="docs/images/wardrobe.png" alt="Wardrobe"><br><sub>Previous: walk left to the wardrobe</sub></td>
<td><img src="docs/images/tree.png" alt="Family tree"><br><sub>Family tree</sub></td>
<td><img src="docs/images/night.png" alt="Night"><br><sub>Night falls with the real clock</sub></td>
</tr>
</table>

## Controls

| Click wheel | Home screen | Keyboard (prototype) |
|---|---|---|
| Scroll | Stroke the pet | ← → |
| Centre | Care ring: status, feed, play, clean, medicine, spirit, sleep | Enter |
| Menu | Family tree and settings; inside a screen, back | M or Esc |
| Previous / Next | Walk to the wardrobe / the shop | `,` / `.` |
| Play/Pause | Boo! Sneak up on the pet | P |

## Try the prototype

```bash
python3 prototype/serve.py
```

Open <http://localhost:5173>. The panel beside the iPod can fast-forward time, fill or drain needs, swap species and change the shell colour. Add `?screen=1` to show only the screen.

## Install it on an iPod

Supported today: the **iPod nano 3rd generation** (A1236), from a Mac. `./install models` lists the other iPods and why they aren't supported yet.

Plug in the iPod and run:

```bash
./install
```

It identifies the iPod, copies the game over, and installs the [Rockbox](https://www.rockbox.org/) bootloader, asking you to hold MENU and the centre button for about 12 seconds. Apple's software stays: hold MENU at start-up to use it, or run `./install uninstall`.

`./install update` copies a new build, and `--dry-run` shows what any command would do. From a clone, build first with Node.js and LLVM (`brew install llvm lld node`):

```bash
./tools/build_os.sh          # the game: build/os/rockbox.ipod and TAMAART.BIN
./tools/build_mks5lboot.sh   # Rockbox's installer tool, from a pinned Rockbox commit
./tools/make_release.sh      # optional: a zip with everything, for others
```

More detail is in [docs/FIRMWARE-PORT.md](docs/FIRMWARE-PORT.md#building-and-installing).

## How it works

The iPod has no graphics chip, so it can't render 3D. Instead:

1. **Prototype** ([`prototype/`](prototype)): the game in three.js, the source of truth for design and art.
2. **Bake** ([`tools/bake/`](tools/bake)): headless Chromium renders the prototype's own room, pets, clothes, icons and fonts into sprites, dithered to the panel's colours and packed with LZMA.
3. **Firmware** ([`payload/os/`](payload/os)): the same game in C with a 2D compositor, loaded by the Rockbox bootloader. A desktop simulator runs the same code, and an opt-in USB debug link (`TAMA_USB=1`, [`tools/tama.py`](tools/tama.py)) takes screenshots and presses buttons on the device.

Firmware architecture, build details, and hardware notes are in [docs/FIRMWARE-PORT.md](docs/FIRMWARE-PORT.md).

## License

[GPL-2.0-or-later](LICENSE), the same as Rockbox, which GotchiPod's storage and USB drivers are ported from and whose bootloader it uses ([vendor/rockbox/](vendor/rockbox)). Third-party notices (including the SIL OFL 1.1 license for the baked M PLUS Rounded 1c font) are in [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).

GotchiPod is an original game. It is not affiliated with Bandai or Apple: Tamagotchi is a trademark of Bandai, and iPod is a trademark of Apple.
