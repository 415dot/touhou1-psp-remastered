"""Lists what the player's copy of the game holds: files, sprites and stages.

python -I game_info.py GAME.zip
"""

import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "converter"))
sys.stdout.reconfigure(encoding="utf-8")

from th01convert import archive, hdi, images, stages  # noqa: E402

READERS = {"ptn": images.read_ptn, "bos": images.read_bos, "grc": images.read_grc}

disk = {
    name.upper().rsplit("/", 1)[-1]: data
    for name, data in hdi.FatVolume(hdi.load_image(Path(sys.argv[1]))).files().items()
}
files = archive.find_and_unpack(disk)

print("On the disk, with sizes in bytes")
for name, data in sorted(disk.items()):
    print(f"  {name} {len(data)}")

print("\nIn the archive")
for name, data in sorted(files.items()):
    reader = READERS.get(name.rsplit(".", 1)[-1])
    if reader:
        cells = reader(data)
        print(f"  {name}: {len(cells)} sprites of {cells[0].width}x{cells[0].height}")
    else:
        print(f"  {name}: {len(data)} bytes")

print("\nStages: cards, most flips for one card, kinds of obstacles")
for name, data in sorted(files.items()):
    if re.fullmatch(r"stage\d\.dat", name):
        print(f"  {name}")
        for number, stage in enumerate(stages.read_scene(data), 1):
            kinds = sorted(set(stage.obstacles) - {0})
            print(f"    {number}: {sum(map(bool, stage.cards))}, {max(stage.cards)}, {kinds}")
