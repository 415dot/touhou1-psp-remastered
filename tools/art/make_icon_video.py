"""Makes the moving icon for the console's own menu.

  python make_icon_video.py [preview.png]

The view starts on the still icon, glides to the big orb, up to Reimu's gohei and
back. Then a small orb bounces over the logo. Paper charms fall behind her, and the
loop has no seam. The result is port/art/ICON1.PMF, which is not part of the
repository: see make_art.py. It needs ffmpeg with libx264.
"""

import math
import random
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

sys.path.insert(0, str(Path(__file__).parent))
import pmf
from make_art import ART, cover, fit, halo

WIDTH, HEIGHT = 144, 80
FRAMES = 240
# The console ignores its menu's music and moving icon above about 500 KB together.
SIZE_MAX = 500_000
DETAIL = 4
LOGO_LEFT, LOGO_TOP = 4, 52

STILL_HEIGHT = 142  # of the whole figure, as in make_art.icon()
STILL_TOP = 25
# The view's stops after the still icon: a point of the cover, and where it is shown.
ORB = (190, 925), (62, 27), 0.140
GOHEI = (670, 425), (72, 27), 0.145  # with her face
# The first frame and the last of each way, and where it leads.
WAYS = ((24, 66, 1), (92, 138, 2), (160, 198, 0))

CHARMS = 9
RED = (206, 32, 48)
WHITE = (255, 255, 255)

BOUNCE_START, BOUNCE_END = 190, 238
BOUNCES = 5  # one for each character of the logo
BALL = 13


def ease(t):
    return t * t * t * (t * (6 * t - 15) + 10)


def view(reimu, frame):
    """Left, top and scale of the cover art."""
    still = STILL_HEIGHT / reimu.height
    left = (WIDTH - round(reimu.width * still)) // 2 + 6
    stops = [(-left / still, STILL_TOP / still, WIDTH / still)]
    for (x, y), (at_x, at_y), scale in (ORB, GOHEI):
        stops.append((x - at_x / scale, y - at_y / scale, WIDTH / scale))
    at = 0
    for first, last, to in WAYS:
        if frame < first:
            break
        if frame < last:
            t = ease((frame - first) / (last - first))
            x, y, width = (a + (b - a) * t for a, b in zip(stops[at], stops[to]))
            return x, y, WIDTH / width
        at = to
    x, y, width = stops[at]
    return x, y, WIDTH / width


def figure(reimu, frame):
    left, top, scale = view(reimu, frame)
    # Averaged from a larger picture, so that slow movement stays smooth.
    size = WIDTH * DETAIL, HEIGHT * DETAIL
    step = 1 / (scale * DETAIL)
    image = reimu.transform(
        size, Image.AFFINE, (step, 0, left, 0, step, top), Image.BICUBIC,
    )
    return image.resize((WIDTH, HEIGHT), Image.LANCZOS).convert("RGBA")


def make_charms():
    chance = random.Random(5)
    return [
        (
            (i + chance.random()) * WIDTH / CHARMS, chance.random(), 1 + i % 2,
            chance.random() * math.tau, i % 3 != 0,
        )
        for i in range(CHARMS)
    ]


def draw_charms(image, charms, frame):
    layer = Image.new("RGBA", (WIDTH * DETAIL, HEIGHT * DETAIL), RED + (0,))
    draw = ImageDraw.Draw(layer)
    t = frame / FRAMES
    for x, start, speed, phase, red in charms:
        # Whole swings and falls per loop, so that the end meets the start.
        swing = math.sin(math.tau * 2 * t + phase)
        at_x = x + 5 * swing
        at_y = -8 + (HEIGHT + 16) * ((start + speed * t) % 1)
        turn = 0.5 * math.cos(math.tau * 2 * t + phase)

        def box(w, h, color):
            draw.polygon([
                ((at_x + u * math.cos(turn) - v * math.sin(turn)) * DETAIL,
                 (at_y + u * math.sin(turn) + v * math.cos(turn)) * DETAIL)
                for u, v in ((-w, -h), (w, -h), (w, h), (-w, h))
            ], fill=color + (255,))

        box(3.0, 5.0, RED)
        if red:
            box(0.7, 3.4, WHITE)
        else:
            box(2.1, 4.1, WHITE)
            box(0.7, 2.8, RED)
    image.alpha_composite(layer.convert("RGBa").resize(image.size, Image.LANCZOS).convert("RGBA"))


def make_ball():
    size = BALL * 16
    ball = Image.new("RGBA", (size, size), (30, 22, 30, 0))
    draw = ImageDraw.Draw(ball)
    dark, light = (30, 22, 30, 255), (255, 255, 255, 255)
    edge = 10
    low, high, middle = edge, size - edge, size / 2
    half = (high - low) / 4
    draw.ellipse((0, 0, size - 1, size - 1), fill=dark)
    draw.pieslice((low, low, high, high), 90, 270, fill=light)
    for y, color, dot in ((middle - half, light, dark), (middle + half, dark, light)):
        draw.ellipse((middle - half, y - half, middle + half, y + half), fill=color)
        draw.ellipse((middle - half / 3, y - half / 3, middle + half / 3, y + half / 3), fill=dot)
    return ball


def draw_ball(image, ball, frame):
    if not BOUNCE_START <= frame <= BOUNCE_END:
        return
    t = (frame - BOUNCE_START) / (BOUNCE_END - BOUNCE_START)
    x = -BALL + (WIDTH + 2 * BALL) * t
    hop = (x - LOGO_LEFT) / (136 / BOUNCES) % 1
    y = LOGO_TOP - BALL / 2 + 2 - 14 * 4 * hop * (1 - hop)
    turned = ball.rotate(-math.degrees((x / (BALL / 2))), Image.BICUBIC)
    layer = Image.new("RGBA", (WIDTH * 16, HEIGHT * 16), (30, 22, 30, 0))
    layer.paste(turned, (round((x - BALL / 2) * 16), round((y - BALL / 2) * 16)))
    image.alpha_composite(layer.convert("RGBa").resize(image.size, Image.BOX).convert("RGBA"))


def light(shape, frame):
    """A band of light that crosses the logo once, while the view rests on the icon."""
    band = Image.new("L", shape.size, 0)
    x = -20 + (shape.width + 40) * (frame - 2) / 34
    if frame < 38:
        height = shape.height
        ImageDraw.Draw(band).polygon(
            [(x + 6, 0), (x + 18, 0), (x + 8, height), (x - 4, height)], fill=120)
        band = band.filter(ImageFilter.GaussianBlur(2))
    return ImageChops.multiply(band, shape)


def frames():
    # Premultiplied colours, so that hidden ones stay hidden.
    reimu = cover().convert("RGBa")
    logo = Image.open(ART / "source" / "logo30717.png").convert("RGBA")
    logo = fit(logo.crop(logo.getchannel("A").getbbox()), width=136)
    title, pad = halo(logo, (255, 255, 255), 1, 1, 2.0)
    fade = np.clip((np.arange(HEIGHT) - 46) / 14, 0, 1)[:, None].repeat(WIDTH, 1)
    paper = Image.new("RGBA", (WIDTH, HEIGHT), (255, 255, 255, 0))
    paper.putalpha(Image.fromarray((fade * 255).astype(np.uint8)))
    charms = make_charms()
    ball = make_ball()
    for frame in range(FRAMES):
        image = Image.new("RGBA", (WIDTH, HEIGHT), (255, 255, 255, 255))
        draw_charms(image, charms, frame)
        image.alpha_composite(figure(reimu, frame))
        image.alpha_composite(paper)
        layer = Image.new("RGBA", image.size)
        layer.paste(title, (LOGO_LEFT - pad, LOGO_TOP - pad))
        image.alpha_composite(layer)
        image.paste(WHITE, (LOGO_LEFT, LOGO_TOP), light(logo.getchannel("A"), frame))
        draw_ball(image, ball, frame)
        yield image.convert("RGB")


def main():
    pictures = list(frames())
    room = SIZE_MAX - (ART / "SND0.AT3").stat().st_size
    with tempfile.TemporaryDirectory() as folder:
        source = Path(folder) / "icon.mkv"
        subprocess.run(
            ["ffmpeg", "-v", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s",
             f"{WIDTH}x{HEIGHT}", "-r", "30000/1001", "-i", "-", "-c:v", "ffv1", source],
            input=b"".join(p.tobytes() for p in pictures), check=True,
        )
        video, rate = pmf.make(source, Path(folder), room)
        (ART / "ICON1.PMF").write_bytes(video)
        print(f"ICON1.PMF: {len(video)} bytes of {room}, {FRAMES} frames, {rate} kbit/s")
        if len(sys.argv) > 1:
            pmf.preview(video, Path(folder), sys.argv[1])


if __name__ == "__main__":
    main()
