<div align="center">

<img src="docs/icon.png" alt="Yin-yang orb" width="128">

# Touhou 1 PSP Remastered

An unofficial fan port of **Touhou 1: The Highly Responsive to Prayers** (PC-98, 1997) that runs natively on the **PSP**, by **415.**

![Platform](https://img.shields.io/badge/platform-PSP%20%7C%20PPSSPP-b01c28)
![Engine](https://img.shields.io/badge/engine-C%2B%2B17%20%2F%20libgu-00599C)
[![Release](https://img.shields.io/github/v/release/Aischii/touhou1-psp-remastered?color=blue)](https://github.com/Aischii/touhou1-psp-remastered/releases/latest)
![Game files](https://img.shields.io/badge/game%20files-not%20included-green)
[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)

</div>

> [!IMPORTANT]
> **You need your own copy of the game.** The setup program reads its PC-98 disk image (`.hdi`) and makes the data file for
> the PSP. It was made for and tested with xJeePx's English version. Other versions may not work.
>
> This project is not made or endorsed by Team Shanghai Alice.

Looking for the second game? See [Touhou 2 PSP Remastered](https://github.com/Aischii/touhou2-psp-remastered).

---

## Screenshots

<p align="center">
  <img src="docs/screenshots/title.png" width="48%" alt="Title screen">
  <img src="docs/screenshots/stage2.png" width="48%" alt="Stage 2, flipping cards with the orb">
</p>
<p align="center">
  <img src="docs/screenshots/stage4_time_up.png" width="48%" alt="Stage 4, pellets fall when the time is up">
  <img src="docs/screenshots/stage5_singyoku.png" width="48%" alt="Stage 5, SinGyoku">
</p>
<p align="center">
  <img src="docs/screenshots/stage10_mima.png" width="48%" alt="Jigoku, Stage 10, Mima">
  <img src="docs/screenshots/stage10_yuugenmagan.png" width="48%" alt="Makai, Stage 10, YuugenMagan">
</p>
<p align="center">
  <img src="docs/screenshots/stage15_kikuri.png" width="48%" alt="Jigoku, Stage 15, Kikuri">
  <img src="docs/screenshots/stage15_elis.png" width="48%" alt="Makai, Stage 15, Elis">
</p>
<p align="center">
  <img src="docs/screenshots/stage20_konngara.png" width="48%" alt="Jigoku, Stage 20, Konngara">
  <img src="docs/screenshots/stage20_sariel.png" width="48%" alt="Makai, Stage 20, Sariel">
</p>
<p align="center">
  <img src="docs/screenshots/stage11.png" width="48%" alt="Jigoku, Stage 11">
  <img src="docs/screenshots/staff.png" width="48%" alt="The staff roll after an ending">
</p>
<p align="center">
  <img src="docs/screenshots/bomb.png" width="48%" alt="A bomb">
  <img src="docs/screenshots/stage_clear.png" width="48%" alt="Stage Clear">
</p>
<p align="center">
  <img src="docs/screenshots/game_over.png" width="48%" alt="The Continue screen">
  <img src="docs/screenshots/settings.png" width="48%" alt="Settings">
</p>

---

## Features

- **The whole game:** all 20 stages, both routes (Jigoku and Makai) with all their bosses, and all four endings
- **60 fps** at the original's speed, and no emulator: the rules were rewritten in C++ for the PSP
- **Full width:** the game fills the PSP's 480x272 screen without black borders at the sides, with a slim bar on top
- **A bit easier than the original:** smaller hit areas for pellets and most other attacks, and a bomb right after a hit saves the life. The orb is as deadly as ever
- **New effects around the original art:** glowing pellets, a health line for bosses, cards that turn smoothly
- **The original's music** in stereo, made from the notes of your own copy
- **Resume:** the game saves when a stage begins
- **Saved** high scores and settings

Patterns and scoring stay as they were.

## Quick Setup

You need a PSP with custom firmware, or [PPSSPP](https://www.ppsspp.org), and about 100 MB of space.

1. Download `Touhou1-PSP-Remastered.zip` from the **[latest release](https://github.com/Aischii/touhou1-psp-remastered/releases/latest)** and unpack it.
2. Connect the PSP over USB and start **`Touhou1Setup.exe`**.
3. Choose your copy of the game, press **Detect PSP**, then **Convert & Prepare**. This takes a few minutes.
4. Eject the memory stick and start the game from the PSP's Game menu.

<p align="center">
  <img src="docs/screenshots/setup.png" width="75%" alt="The setup program">
</p>

- **Check & Fix** finds missing, damaged or misplaced files on the memory stick.
- **Update PSP** installs the newest version. Scores and settings stay.
- **Check Updates** finds a newer setup program, downloads it and starts it.
- Windows may warn about an unknown publisher, because the program is not signed.
  [GitHub builds it](https://github.com/Aischii/touhou1-psp-remastered/actions) from the source here.
- For PPSSPP, choose a normal folder in step 3 and open the `EBOOT.PBP` in it.

### Without Windows, or without the window

Python 3 is enough. Copy `EBOOT.PBP` from the release into the same `TH01PSP` folder afterwards.

```bash
cd tools/converter
python3 -m th01convert "Touhou 1.hdi" /path/to/memory-stick/PSP/GAME/TH01PSP
```

**Please don't share the `TH01.DAT` it makes.** It contains the original game's art and music.

## Controls

| Button | In the game | In menus |
| --- | --- | --- |
| D-pad or stick | Move | Choose |
| Circle | Shoot | Confirm |
| Cross | Swing, or slide with a direction | Back |
| Triangle | Bomb | |
| START | Pause | |

## What was tested

| Device | Status |
| --- | --- |
| PSP-2000 | Build 11 was played on the real console by 415., without frame drops. Version 1.0 is Build 12, which only corrects how Konngara's head is drawn |
| PSP-1000 | **Not tested yet.** It has half the memory, and the port needs most of it |
| PPSSPP | Build 12 starts and draws correctly. The rules pass automatic runs of both routes on a PC |

**Found a problem, or does it run slowly on your PSP?** Please
[open an issue](https://github.com/Aischii/touhou1-psp-remastered/issues/new). Say which PSP model and firmware you have, and
the stage where it happens. Reports from a PSP-1000 are very welcome.

The rules were checked against ReC98, but the port has not been played side by side with the original, so small differences are possible.

## Build it yourself

See [port/README.md](port/README.md) for the PSP program, [tools/converter/README.md](tools/converter/README.md) for the
converter, and [docs/](docs/README.md) for the decisions and research behind the port.

---

## License & Credits

- **Original game, characters, art and music:** ZUN (Team Shanghai Alice) and Amusement Makers
- **PSP port:** 415.
- **English text:** xJeePx, read from your own copy
- **Game logic:** written after studying [ReC98](https://github.com/nmlgc/ReC98)
- **Logo and cover art files:** uploaded to [SteamGridDB](https://www.steamgriddb.com/game/35777) by Julia
- **Lettering:** [Shippori Mincho](https://github.com/fontdasu/ShipporiMincho) and [Inter](https://github.com/rsms/inter), both SIL Open Font License 1.1
- **Lettering of the setup program:** [DotGothic16](https://github.com/fontworks-fonts/DotGothic16), SIL Open Font License 1.1

The port's code was written with the help of AI.

The project's own code is under the [MIT License](LICENSE). The license does not cover anything that comes from ReC98, nor Team Shanghai
Alice's logo, art and music, which appear in the released `EBOOT.PBP` and the screenshots.
