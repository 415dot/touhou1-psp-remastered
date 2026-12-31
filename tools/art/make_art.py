"""Makes the icon and background for the console's own menu.

The results go to port/art, which is not part of the repository: the logo and
the cover art belong to ZUN and Amusement Makers. The program also builds
without them. Sources, both uploaded to SteamGridDB by Julia:

  port/art/source/logo30717.png   https://www.steamgriddb.com/logo/30717
  port/art/source/hero27584.png   https://www.steamgriddb.com/hero/27584
"""

from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ART = Path(__file__).resolve().parents[2] / "port" / "art"


def cover():
    """Reimu without the white paper around them."""
    image = Image.open(ART / "source" / "hero27584.png").convert("RGB")
    dark = image.convert("L").point(lambda v: 255 if v < 236 else 0)
    image = image.crop(dark.getbbox())
    image.thumbnail((1400, 1400), Image.LANCZOS)
    border = 8
    page = Image.new("RGB", (image.width + 2 * border, image.height + 2 * border), (255, 255, 255))
    page.paste(image, (border, border))
    outside = page.convert("L").point(lambda v: 255 if v > 226 else 0)
    ImageDraw.floodfill(outside, (0, 0), 128)
    mask = outside.point(lambda v: 0 if v == 128 else 255)
    # Small leftovers of the paper disappear, the outline becomes smooth.
    mask = mask.filter(ImageFilter.MedianFilter(9))
    page.putalpha(mask.filter(ImageFilter.GaussianBlur(1.2)))
    return page


def fit(image, width=None, height=None):
    factor = width / image.width if width else height / image.height
    size = round(image.width * factor), round(image.height * factor)
    # Scaled with premultiplied colours, so that hidden ones stay hidden.
    return image.convert("RGBa").resize(size, Image.LANCZOS).convert("RGBA")


def halo(image, color, grow, blur, strength):
    """A soft edge around a picture, for a busy background."""
    pad = grow + 3 * blur
    alpha = Image.new("L", (image.width + 2 * pad, image.height + 2 * pad))
    alpha.paste(image.getchannel("A"), (pad, pad))
    alpha = alpha.filter(ImageFilter.MaxFilter(2 * grow + 1)).filter(ImageFilter.GaussianBlur(blur))
    alpha = alpha.point(lambda v: min(255, round(v * strength)))
    result = Image.new("RGBA", alpha.size, color + (0,))
    result.putalpha(alpha)
    result.alpha_composite(image, (pad, pad))
    return result, pad


def place(target, item, x, y):
    picture, pad = item
    layer = Image.new("RGBA", target.size)
    layer.paste(picture, (x - pad, y - pad))
    return Image.alpha_composite(target, layer)


def background(reimu, logo):
    """The cover art was drawn on white paper, so it stays on white."""
    image = Image.new("RGBA", (480, 272), (255, 255, 255, 255))
    figure = fit(reimu, height=256)
    image.alpha_composite(figure, (474 - figure.width, 10))
    image.alpha_composite(fit(logo, width=226), (16, 22))
    return image.convert("RGB")


def icon(reimu, logo):
    image = Image.new("RGBA", (144, 80), (255, 255, 255, 255))
    # Close enough to see her face above the logo. The flag's top is cut off.
    figure = fit(reimu, height=142)
    image.alpha_composite(figure.crop((0, 25, figure.width, 105)), ((144 - figure.width) // 2 + 6, 0))
    # She fades into the paper behind the logo.
    fade = np.clip((np.arange(80) - 46) / 14, 0, 1)[:, None].repeat(144, 1)
    paper = Image.new("RGBA", image.size, (255, 255, 255, 0))
    paper.putalpha(Image.fromarray((fade * 255).astype(np.uint8)))
    image.alpha_composite(paper)
    title = halo(fit(logo, width=136), (255, 255, 255), 1, 1, 2.0)
    return place(image, title, 4, 52).convert("RGB")


def main():
    reimu = cover()
    logo = Image.open(ART / "source" / "logo30717.png").convert("RGBA")
    logo = logo.crop(logo.getchannel("A").getbbox())
    background(reimu, logo).save(ART / "PIC1.PNG", optimize=True)
    icon(reimu, logo).save(ART / "ICON0.PNG", optimize=True)


if __name__ == "__main__":
    main()
