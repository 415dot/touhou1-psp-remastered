import argparse
import sys
from pathlib import Path

from . import (
    ConvertError, archive, driver, ending, hdi, images, install, pack, sound, stages,
)

SCENES = (0, 1, 2, 3, 4, 5, 6)  # Shrine, all Makai and Jigoku scenes

# Names of the entries, and the files on the disk.
RESIDENT_PICTURES = {
    "title": "REIIDEN2.GRP",
    "title.logo": "REIIDEN3.GRP",
    "menu": "OP_WIN.GRP",
    "gameover": "GAME_O.GRP",
    "clear": "CLEAR3.GRP",
}
SCENE_PICTURES = {
    0: {
        "scene0": "ST0.GRP",
        "scene0.boss": "BOSS1.GRP",
    },
    1: {
        "scene1": "ST1.GRP",
        "scene1.boss": "BOSS2.GRP",
    },
    2: {
        "scene2": "ST2.GRP",
        "scene2.boss": "BOSS3.GRP",
    },
    3: {
        "scene3": "ST3.GRP",
        "scene3.boss": "BOSS5.GRP",
    },
    4: {
        "scene4": "ST4.GRP",
        "scene4.boss": "BOSS4.GRP",
    },
    5: {
        "scene5": "ST5.GRP",
        "scene5.boss": "BOSS6_A1.GRP",
        "sariel.a2": "BOSS6_A2.GRP",
        "sariel.a3": "BOSS6_A3.GRP",
        "sariel.a4": "BOSS6_A4.GRP",
        "sariel.a5": "BOSS6_A5.GRP",
        "sariel.a6": "BOSS6_A6.GRP",
    },
    6: {
        "scene6": "ST6.GRP",
    },
}
# The same for sprites, which are in the game's archive.
RESIDENT_SPRITES = {
    "stage": "stg.ptn",
    "player": "miko.ptn",
    "player.48x48": "miko_ac.bos",
    "player.48x32": "miko_ac2.bos",
    "numbers": "numb.ptn",
    "missiles": "boss3_m.ptn",
}
SCENE_SPRITES = {
    0: {
        "singyoku": "boss1.bos",
        "singyoku.flash": "boss1_2.bos",
        "singyoku.form": "boss1_3.bos",
    },
    1: {
        "yuugenmagan": "boss2.bos",
    },
    2: {
        "mima": "boss3_1.bos",
        "mima.anim": "boss3_2.bos",
    },
    3: {
        "elis": "boss5.bos",
        "elis.attack": "boss5_2.bos",
        "elis.bat": "boss5_3.bos",
        "elis.grc": "boss5_gr.grc",
    },
    4: {
        "kikuri.soul": "tamasii.bos",
        "kikuri.tear": "tamasii2.bos",
        "kikuri.ripple": "tamayen.ptn",
    },
    5: {
        "sariel.shield": "boss6_1.bos",
        "sariel.wand": "boss6_2.bos",
        "sariel.dress": "boss6_3.bos",
        "sariel.vortex": "boss6gr1.grc",
        "sariel.bird": "boss6gr2.grc",
        "sariel.cross": "boss6gr3.grc",
        "sariel.leaf": "boss6gr4.grc",
    },
    6: {
        "konngara.head": "boss8_1.bos",
        "konngara.face": "boss8_e1.bos",
        "konngara.aim": "boss8_e2.bos",
    },
}
BOMB_SIGNS = ("kuzi1.grc", "kuzi2.grc")
ENDING_JIGOKU_PICTURES = {
    "ed1a": "ED1A.GRP",
    "ed1b": "ED1B.GRP",
    "ed1c": "ED1C.GRP",
    "ed1d": "ED1D.GRP",
    "ed1e": "ED1E.GRP",
    "ed2a": "ED2A.GRP",
    "ed3a": "ED3A.GRP",
    "ed3b": "ED3B.GRP",
    "endb_b": "ENDB_B.GRP",
    "endm_a": "ENDM_A.GRP",
}
ENDING_MAKAI_PICTURES = {
    "ed1a": "ED1A.GRP",
    "ed1b": "ED1B.GRP",
    "ed1c": "ED1C.GRP",
    "ed1d": "ED1D.GRP",
    "ed1e": "ED1E.GRP",
    "ed2a": "ED2A.GRP",
    "ed3a": "ED3A.GRP",
    "ed4a": "ED4A.GRP",
    "ed5a": "ED5A.GRP",
    "ed5b": "ED5B.GRP",
    "ed5c": "ED5C.GRP",
    "endb_a": "ENDB_A.GRP",
    "endm_a": "ENDM_A.GRP",
}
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


def print_progress():
    """Prints every new line of text once."""
    last = None

    def report(_done, text):
        nonlocal last
        if text != last:
            last = text
            print(f"{text}.", flush=True)

    return report


def convert(source, output, previews=None, report=None):
    """Tells [report] how far it is, from 0 to 1, and what it is doing."""
    report = report or print_progress()
    report(0, "Reading the disk image")
    disk = {
        name.upper().rsplit("/", 1)[-1]: data
        for name, data in hdi.FatVolume(hdi.load_image(source)).files().items()
    }
    files = archive.find_and_unpack(disk)
    report(0.02, f"Converting the pictures and text of {len(files)} game files")
    resident = {}
    scene_groups = {number: {} for number in SCENES}
    try:
        for name, file in RESIDENT_PICTURES.items():
            picture = images.read_pi(disk[file])
            resident[name] = pack.picture_entry(picture, picture.palette)
        for name, file in RESIDENT_SPRITES.items():
            resident[name] = pack.sheet_entry(read_sprites(files, file))
        resident["bomb.signs"] = pack.sheet_entry(
            [sign for file in BOMB_SIGNS for sign in read_sprites(files, file)]
        )
        for number in SCENES:
            group = scene_groups[number]
            for name, file in SCENE_PICTURES[number].items():
                picture = images.read_pi(disk[file])
                group[name] = pack.picture_entry(picture, picture.palette)
            for name, file in SCENE_SPRITES[number].items():
                group[name] = pack.sheet_entry(read_sprites(files, file))
            group[f"scene{number}.stages"] = pack.scene_entry(
                stages.read_scene(files[f"stage{number}.dat"])
            )
        if 6 in scene_groups:
            boss_bg = images.read_pi(disk["BOSS8_A1.GRP"])
            for overlay in ("BOSS8_D1.GRP", "BOSS8_D2.GRP", "BOSS8_D3.GRP", "BOSS8_D4.GRP"):
                boss_bg = images.composite_colorkey(boss_bg, images.read_pi(disk[overlay]), key=15)
            scene_groups[6]["scene6.boss"] = pack.picture_entry(boss_bg, boss_bg.palette)
            slash_frames = images.read_grz(disk["BOSS8.GRZ"], base=boss_bg)
            kuji_frames = images.read_grz(disk["BOSS8.GRZ"])
            if len(slash_frames) < 16:
                raise ConvertError("BOSS8.GRZ has fewer than 16 images.")
            for i in range(7):
                scene_groups[6][f"konngara.{i}"] = pack.picture_entry(slash_frames[i], boss_bg.palette)
            for i in range(7, 16):
                scene_groups[6][f"konngara.{i}"] = pack.picture_entry(kuji_frames[i], boss_bg.palette)
        ending_jigoku = {}
        for name, file in ENDING_JIGOKU_PICTURES.items():
            picture = images.read_pi(disk[file])
            ending_jigoku[name] = pack.picture_entry(picture, picture.palette)
        ending_text = ending.read_ending_text(disk["FUUIN.EXE"])
        ending_jigoku["end.text"] = ending_text
        ending_makai = {}
        for name, file in ENDING_MAKAI_PICTURES.items():
            picture = images.read_pi(disk[file])
            ending_makai[name] = pack.picture_entry(picture, picture.palette)
        ending_makai["end.text"] = ending_text
        music_driver = disk[driver.DRIVER]
    except KeyError as missing:
        raise ConvertError(f"The game file {missing} is missing.") from None
    text = "Converting the music. This can take a few minutes"
    songs, effects = sound.convert(
        music_driver, disk, lambda done: report(0.1 + done * 0.75, text)
    )
    resident.update((f"effect{i}", effect) for i, effect in zip(sound.EFFECTS_USED, effects))
    title_group = {"song.title": songs.pop("title")}
    for name, clip in songs.items():
        if name.startswith("song"):
            dot = name.find(".")
            number = int(name[4:dot])
            scene_groups[number][name] = clip
        elif name.startswith("end."):
            ending_jigoku[name] = clip
            ending_makai[name] = clip
    groups = (
        [(pack.GROUP_TITLE, title_group)]
        + [(pack.GROUP_SCENE_0 + number, scene_groups[number]) for number in SCENES]
        + [
            (pack.GROUP_ENDING_JIGOKU, ending_jigoku),
            (pack.GROUP_ENDING_MAKAI, ending_makai),
        ]
    )
    data = pack.build(resident, groups)
    target = output / install.DATA_FILE
    text = f"Writing {target} ({len(data):,} bytes)"
    install.write_file(target, data, lambda done: report(0.85 + done * 0.14, text))
    if previews:
        print(f"Wrote {write_previews(disk, files, previews)} preview pictures to {previews}.")


def main():
    if len(sys.argv) == 1:
        from . import window
        window.open_window(convert)
        return 0
    parser = argparse.ArgumentParser(
        prog="python -m th01convert",
        description="Converts your own copy of Touhou 1 for the PSP port. "
        "Without anything behind it, a window opens.",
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
