# Converter

Turns your own copy of Touhou 1 into `TH01.DAT`, the data file the PSP port reads. It needs Python 3 and nothing else.
Your game file is only read, never changed.

`python setup.pyw` opens it as a window. This is the setup program, which can also find the PSP, check the files on the
memory stick and update the game. The command line does the conversion alone:

```bash
cd tools/converter
python3 -m th01convert "path/to/your game.hdi" ../../port/dist/TH01PSP
```

The first path can be the `.hdi` file or the `.zip` it came in. Add `--previews FOLDER` to save the game's pictures as PNG files.

**Do not share `TH01.DAT` or the previews.** They contain the original game's art.

## What it reads

| Files | Contents | Status |
| --- | --- | --- |
| `.hdi`, `東方靈異.伝` | Disk image and game archive | Done, sizes checked for every file |
| `.grp` | Pictures | Done |
| `.ptn`, `.bos`, `.grc` | Sprites | Done |
| `stage?.dat` | Cards and obstacles, 5 stages per file | Done |
| `.MDT`, `ZIGOKU.MDE` | Music and sound effects | All songs of the stages, bosses and endings, all 17 effects |
| `.grz` | Konngara's pictures | Done |
| `FUUIN.EXE` | Texts of the endings | Done |
| `.grf`, `touhou.dat` | Bar art, font | Not read, and not needed |

`TH01.DAT` holds the menu pictures and everything the stages and endings need, about 100 MB. `pack.py` describes its layout.
A file made for an earlier version doesn't work any more. Converting takes about two minutes on a fast PC, most of it for the music.

## How the music is made

1. `driver.py` starts the music driver on your disk image (`MDRV98.COM`) in a small 16-bit processor emulator (`x86.py`).
   The driver plays each song, and everything it sends to the sound chip is written down.
2. `chip.py` calculates what the YM2608 chip would play. The drums are our own sounds, because Yamaha owns the
   recordings inside the chip.
3. `sound.py` places the parts a little to the left and right and adds a soft echo. The original is mono.
4. `adpcm.py` packs the result into 4 bits per sample at 44,100 Hz.

Notes and tempo come from the original driver itself. The balance between the melody instruments, square waves and drums
is an estimate, and has not been compared with a recording of a real PC-98.

This driver doesn't tell when a song repeats, so `SONGS` in `sound.py` names the length of each loop. The converter
checks it against all FM notes, and stops when it is wrong. Lengths in seconds of the songs that are not used yet:

| Song | Length | Song | Length | Song | Length |
| --- | --- | --- | --- | --- | --- |
| `ST1` | 121.846 | `ST5` | 55.634 | `LEGEND` | 101.686 |
| `ST2` | 77.345 | `ST6` | 86.400 | `SHUGEN`, `SYUGEN` | 143.688 |
| `ST3` | 151.525 | `ALICE` | 97.960 | `TENSI` | 78.702 |
| `ST4` | 59.815 | `IRIS` | 51.951 | `ZIPANGU` | 74.437 |
| | | `KAMI`, `KAMI2` | 62.972 | | |

Sound effect 6 never sets its volume, so in the original it is as loud as whatever played before it. The converter plays
effect 1 first.
Five of the six bosses after SinGyoku use it, all but YuugenMagan.

Run the converter again whenever the PSP program says the file is from another version.

## Setup program

`Touhou1Setup.exe` is `setup.pyw` in one file, built by [build-setup.yml](../../.github/workflows/build-setup.yml).
`install.py` finds the memory stick, repairs and updates, `window.py` and `look.py` draw the window. For a release, raise
`VERSION` in `install.py` and keep the names `Touhou1-PSP-Remastered.zip` (with `Touhou1Setup.exe` and `EBOOT.PBP`) and
`EBOOT.PBP`, or updating breaks.

## Tests

```bash
python3 tools/converter/tests/test_convert.py
```

They use made-up data, so no game files are needed.
