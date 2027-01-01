# PSP program

All 20 stages, both routes, the endings, the menus and Resume work.

| Part | Where |
| --- | --- |
| Game rules, free of PSP code | `src/game/`. Start with `world.hpp` |
| What each frame shows, also free of PSP code | `src/game/stage_art.cpp` fills a `DrawList` |
| Drawing, input, sound and timing for the PSP | `src/`. `main.cpp` ties it together |
| The port's own textures and lettering | `assets/`, made by `../tools/art/make_assets.py` |
| Logo, icon and background | `art/`, made by `../tools/art/make_art.py` |
| Music for the console's menu | `art/SND0.AT3`, made by `../tools/art/make_music.py` |
| Moving icon | `art/ICON1.PMF`, made by `../tools/art/make_icon_video.py` after the music. Needs ffmpeg |
| Tests that run on the PC | `tests/` |

The files in `art/` belong to Team Shanghai Alice and are not in this repository. Without that folder the program builds
without an icon, background and music.

## Test the rules

You need Linux, or Ubuntu in WSL, with `g++`:

```bash
bash port/test.sh
```

This takes about half a minute. `game_test` checks single rules on small stages of its own. `play_test` lets a bot play
every scene on every difficulty, and `run_test` plays both routes from Stage 1 to the ending. These two need the real data
from `dist/TH01PSP/TH01.DAT`, and are skipped without it.

## Build

This needs [PSPDEV](https://github.com/pspdev/pspdev) in `~/pspdev`. Version `v20261203` was used.

```bash
bash port/build.sh
```

This runs the tests first, then writes `dist/TH01PSP/EBOOT.PBP` and two test builds. It takes about a minute. `TH01.DAT` has to
be in that folder too, from the [converter](../tools/converter/README.md).

## Run on the PSP

1. Copy the `dist/TH01PSP` folder to `PSP/GAME/` on the Memory Stick.
2. Start "Touhou 1: Highly Responsive to Prayers" from the Game menu. Custom firmware is required.
3. In Settings, turn "Speed numbers" on. Then choose Start and a difficulty.
4. Move with the D-pad or the stick. Circle shoots, Cross swings, a direction with Cross slides, Triangle bombs and Start
   pauses. In menus Circle confirms and Cross goes back.
5. During SinGyoku and during a bomb, note the small numbers at the bottom right.
6. "Quit" on the title screen or HOME leaves the program.

A good result: about 59.9 fps, and the second number stays below 16 ms. High scores, settings and the stage to resume are
saved as `TH01.SAV` in the same folder.

## What was tested

| Console | State |
| --- | --- |
| PSP-2000 | Build 13 was tried on a real one |
| PSP-1000 | Not tested yet. It has half the memory, and the data needs up to 16.8 MB of it |
| PPSSPP | Every build |

If something is wrong or too slow, please [open an issue](https://github.com/Aischii/touhou1-psp-remastered/issues/new). Name the PSP model, the stage, and the speed numbers.

## Run in PPSSPP

Unpack [PPSSPP](https://www.ppsspp.org) into `tools/ppsspp`, then:

```powershell
pwsh -File port/run_ppsspp.ps1
```

It saves two screenshots to `build/` and closes the emulator. Two test builds press the buttons by themselves, with
`-Eboot` and the full path: `build\scripted\EBOOT.PBP` plays Stages 1 to 5 at three times the speed (about two and a half minutes), and
`build\menus\EBOOT.PBP` goes through the menus, the pause and game over screens (about a minute). Delete the `TH01.SAV` next to them
first, or they start on Resume. Do not start two emulators in the same moment. This shows whether a build starts and draws
correctly. Speed and memory numbers only count when they come from the real PSP.

## Credits

- Game, art and music: Team Shanghai Alice (ZUN) and Amusement Makers. English text: xJeePx.
- The game rules were written after studying [ReC98](https://github.com/nmlgc/ReC98).
- Logo and cover art files: uploaded to [SteamGridDB](https://www.steamgriddb.com/game/35777) by Julia.
- Lettering: Shippori Mincho, and Inter on the button pictures, both under the SIL Open Font License 1.1 (https://openfontlicense.org).
- The port's code was written with the help of AI.
