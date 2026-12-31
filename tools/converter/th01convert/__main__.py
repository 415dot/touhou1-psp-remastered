import argparse
import sys
from pathlib import Path

from . import ConvertError, archive, driver, hdi, images, pack, sound, stages

DATA_FILE = "TH01.DAT"
SCENES = 1  # the port only has the Shrine so far

# Names of the entries, and the files on the disk.
PICTURES = {
    "title": "REIIDEN2.GRP",
    "title.logo": "REIIDEN3.GRP",
    "menu": "OP_WIN.GRP",
    "gameover": "GAME_O.GRP",
    "clear": "CLEAR3.GRP",
    "scene0": "ST0.GRP",
    "scene0.boss": "BOSS1.GRP",
}
# The same for sprites, which are in the game's archive.
SPRITES = {
    "stage": "stg.ptn",
    "player": "miko.ptn",
    "player.48x48": "miko_ac.bos",
    "player.48x32": "miko_ac2.bos",
    "numbers": "numb.ptn",
    "singyoku": "boss1.bos",
    "singyoku.flash": "boss1_2.bos",
    "singyoku.form": "boss1_3.bos",
}
BOMB_SIGNS = ("kuzi1.grc", "kuzi2.grc")
READERS = {"ptn": images.read_ptn, "bos": images.read_bos, "grc": images.read_grc}


def read_sprites(files, name):
    return READERS[name.rsplit(".", 1)[-1]](files[name])


def write_previews(disk, files, folder):
    folder.mkdir(parents=True, exist_ok=True)
    count = 0
    for name, data in {**disk, **files}.items():
        extension = name.rsplit(".", 1)[-1].lower()
        if extension == "grp":
            picture = images.read_pi(data)
        elif extension in READERS:
            picture = images.sheet(read_sprites(files, name), 8)
        else:
            continue
        (folder / f"{name}.png").write_bytes(images.to_png(picture))
        count += 1
    return count


def convert(source, output, previews=None):
    disk = {
        name.upper().rsplit("/", 1)[-1]: data
        for name, data in hdi.FatVolume(hdi.load_image(source)).files().items()
    }
    files = archive.find_and_unpack(disk)
    print(f"Read {len(files)} game files.")
    entries = {}
    try:
        for name, file in PICTURES.items():
            picture = images.read_pi(disk[file])
            entries[name] = pack.picture_entry(picture, picture.palette)
        for name, file in SPRITES.items():
            entries[name] = pack.sheet_entry(read_sprites(files, file))
        entries["bomb.signs"] = pack.sheet_entry(
            [sign for file in BOMB_SIGNS for sign in read_sprites(files, file)]
        )
        for number in range(SCENES):
            entries[f"scene{number}.stages"] = pack.scene_entry(
                stages.read_scene(files[f"stage{number}.dat"])
            )
        music_driver = disk[driver.DRIVER]
    except KeyError as missing:
        raise ConvertError(f"The game file {missing} is missing.") from None
    print("Converting the music. This can take a few minutes.")
    songs, effects = sound.convert(music_driver, disk)
    entries["song.title"] = songs.pop("title")
    entries.update((f"effect{i}", effect) for i, effect in zip(sound.EFFECTS_USED, effects))
    # Last, because the PSP program only loads those of the current scene.
    entries.update(songs)
    output.mkdir(parents=True, exist_ok=True)
    target = output / DATA_FILE
    target.write_bytes(pack.build(entries))
    print(f"Wrote {target} ({target.stat().st_size:,} bytes).")
    if previews:
        print(f"Wrote {write_previews(disk, files, previews)} preview pictures to {previews}.")


def main():
    parser = argparse.ArgumentParser(
        prog="python -m th01convert",
        description="Converts your own copy of Touhou 1 for the PSP port.",
    )
    parser.add_argument("game", type=Path, help="your .hdi file, or the .zip it came in")
    parser.add_argument("folder", type=Path, help="the TH01PSP folder for the PSP")
    parser.add_argument(
        "--previews", type=Path, metavar="FOLDER",
        help="also save the game's pictures as PNG files",
    )
    options = parser.parse_args()
    try:
        convert(options.game, options.folder, options.previews)
    except (ConvertError, OSError) as error:
        print(f"Error: {error}", file=sys.stderr)
        return 1
    return 0


# Processes that help with the music load this file, too.
if __name__ == "__main__":
    sys.exit(main())
