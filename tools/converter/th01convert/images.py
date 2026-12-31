"""Decodes the game's 16-colour pictures and sprites.

Every decoder returns pixels as one palette index (0-15) per byte, row by row.
"""

import struct
import zlib

from . import ConvertError

PTN_SIZE = 32
TRANSPARENT = 15  # of sprites; colour 0 is a visible one
WHITE = 7


class Picture:
    def __init__(self, width, height, pixels, palette=None):
        if len(pixels) != width * height:
            raise ConvertError("A picture has the wrong number of pixels.")
        self.width = width
        self.height = height
        self.pixels = bytes(pixels)
        self.palette = palette


def palette_from_bytes(data, order="rgb"):
    """PC-98 colours have 4 bits per channel; the top half of each byte counts."""
    if len(data) != 48:
        raise ConvertError("A palette is cut short.")
    index = [order.index(c) for c in "rgb"]
    return [
        tuple((data[i * 3 + c] >> 4) * 17 for c in index) for i in range(16)
    ]


def read_rgb(data):
    """.rgb files store each channel as a plain 0-15 value."""
    if len(data) != 48:
        raise ConvertError("A palette file has the wrong size.")
    return [tuple((v & 15) * 17 for v in data[i:i + 3]) for i in range(0, 48, 3)]


class _Bits:
    def __init__(self, data, position):
        self.data = data
        self.position = position * 8
        self.end = len(data) * 8

    def bit(self):
        position = self.position
        if position >= self.end:
            raise ConvertError("A picture file is cut short.")
        self.position = position + 1
        return (self.data[position >> 3] >> (7 - (position & 7))) & 1

    def bits(self, count):
        value = 0
        for _ in range(count):
            value = (value << 1) | self.bit()
        return value


def read_pi(data):
    """Pi: colours come from a most-recently-used table chosen by the pixel to the
    left, and repeated areas are copied from one of five nearby positions."""
    # Touhou 1's .grp files are Pi pictures with other first letters, and their
    # palettes store each channel as a plain 0-15 value.
    if data[:2] not in (b"Pi", b"ZN"):
        raise ConvertError("Not a Pi picture.")
    read_palette = read_rgb if data[:2] == b"ZN" else palette_from_bytes
    position = data.index(b"\x1a", 2) + 1
    position = data.index(b"\0", position) + 1
    mode, _aspect_x, _aspect_y, depth = data[position:position + 4]
    if depth != 4:
        raise ConvertError("Only 16-colour Pi pictures are supported.")
    position += 4 + 4  # the four letters name the program that saved the file
    position += 2 + struct.unpack_from(">H", data, position)[0]
    width, height = struct.unpack_from(">HH", data, position)
    position += 4
    palette = None
    if not mode & 0x80:
        palette = read_palette(data[position:position + 48])
        position += 48
    if not (0 < width <= 1024 and 0 < height <= 1024 and width % 2 == 0):
        raise ConvertError("A Pi picture has an unexpected size.")

    stream = _Bits(data, position)
    # Most recent colour first.
    recent = [[(left - i) & 15 for i in range(16)] for left in range(16)]

    def colour(left):
        if stream.bit():
            index = stream.bits(1)
        elif not stream.bit():
            index = 2 + stream.bits(1)
        elif not stream.bit():
            index = 4 + stream.bits(2)
        else:
            index = 8 + stream.bits(3)
        row = recent[left]
        value = row.pop(index)
        row.insert(0, value)
        return value

    first = colour(0)
    second = colour(first)
    out = bytearray(bytes((first, second)) * width)  # two imaginary rows on top
    total = width * (height + 2)
    distances = (0, width, width * 2, width - 1, width + 1)
    last = None
    while len(out) < total:
        source = stream.bits(2)
        if source == 3:
            source += stream.bit()
        if source == last:
            while True:
                left = colour(out[-1])
                out.append(left)
                out.append(colour(left))
                if not stream.bit():
                    break
            last = None
            continue
        size = 0
        while stream.bit():
            size += 1
            if size > 24:
                raise ConvertError("A Pi picture is damaged.")
        length = 2 * ((1 << size) | stream.bits(size))
        distance = distances[source]
        if source == 0:
            distance = 2 if out[-1] == out[-2] else 4
        length = min(length, total - len(out))
        while length > 0:
            start = len(out) - distance
            piece = out[start:start + min(length, distance)]
            out += piece
            length -= len(piece)
        last = source
    return Picture(width, height, out[width * 2:total], palette)


def read_bfnt(data):
    """BFNT sprite sheet. Returns a list with one Picture per sprite."""
    if data[:5] != b"BFNT\x1a":
        raise ConvertError("Not a BFNT sprite file.")
    colour_flags = data[5]
    width, height, first, final = struct.unpack_from("<4H", data, 8)
    extended = struct.unpack_from("<H", data, 28)[0]
    position = 32 + extended
    palette = None
    if colour_flags & 0x80:
        palette = palette_from_bytes(data[position:position + 48], "brg")
        position += 48
    depth = (colour_flags & 0x7F) + 1
    if depth not in (1, 4):
        raise ConvertError("A sprite file has an unexpected colour depth.")
    size = width * height * depth // 8
    sprites = []
    for _ in range(final - first + 1):
        body = data[position:position + size]
        if len(body) != size:
            raise ConvertError("A sprite file is cut short.")
        position += size
        if depth == 4:
            pixels = bytes(v for b in body for v in (b >> 4, b & 15))
        else:
            pixels = bytes((b >> s) & 1 for b in body for s in range(7, -1, -1))
        sprites.append(Picture(width, height, pixels, palette))
    return sprites


def planar(planes, width, height, mask=None):
    """[planes] hold blue, red, green and bright, one bit for each pixel."""
    pixels = bytearray()
    for i in range(width * height // 8):
        for shift in range(7, -1, -1):
            if mask and mask[i] >> shift & 1:
                pixels.append(TRANSPARENT)
            else:
                pixels.append(
                    sum((plane[i] >> shift & 1) << p for p, plane in enumerate(planes))
                )
    return pixels


def _planes(data, position, size, count):
    planes = [data[position + p * size:position + (p + 1) * size] for p in range(count)]
    if len(planes[-1]) != size:
        raise ConvertError("A sprite file is cut short.")
    return planes


def read_ptn(data):
    """32x32 sprites. Colour 15 is transparent."""
    if data[:4] != b"HPTN":
        raise ConvertError("Not a PTN sprite file.")
    palette = read_rgb(data[6:54])
    size = PTN_SIZE * PTN_SIZE // 8
    sprites = []
    for i in range(data[5]):
        planes = _planes(data, 54 + i * (1 + size * 4) + 1, size, 4)
        sprites.append(
            Picture(PTN_SIZE, PTN_SIZE, planar(planes, PTN_SIZE, PTN_SIZE), palette)
        )
    return sprites


def read_bos(data):
    """Sprites of any size. A set bit in the mask in front of the colours is transparent."""
    if data[:4] != b"BOSS":
        raise ConvertError("Not a BOS sprite file.")
    width, height, count = data[4] * 8, data[6], data[8]
    palette = read_rgb(data[16:64])
    size = width * height // 8
    sprites = []
    for i in range(count):
        mask, *planes = _planes(data, 64 + i * size * 5, size, 5)
        sprites.append(
            Picture(width, height, planar(planes, width, height, mask), palette)
        )
    return sprites


def read_grc(data):
    """One-colour sprites, returned in white."""
    if data[:4] != b"GRCG":
        raise ConvertError("Not a GRC sprite file.")
    width, height, count = struct.unpack_from("<HHB", data, 4)
    width *= 8
    size = width * height // 8
    sprites = []
    for i in range(count):
        pixels = planar(_planes(data, 64 + i * size, size, 1), width, height)
        sprites.append(
            Picture(width, height, bytes(WHITE if p else TRANSPARENT for p in pixels))
        )
    return sprites


def composite_colorkey(base, overlay, key=15):
    """Overlays [overlay] onto [base], skipping pixels equal to [key]."""
    if (base.width, base.height) != (overlay.width, overlay.height):
        raise ConvertError("Pictures to composite have different sizes.")
    out = bytearray(base.pixels)
    for i, px in enumerate(overlay.pixels):
        if px != key:
            out[i] = px
    return Picture(base.width, base.height, out, base.palette)


def read_grz(data, base=None):
    """Decodes every 640x400 image inside an HGRZ pack (stream 0).

    Skipped runs leave pixels from [base] (if given) or color 0 untouched.
    """
    PLANE_BYTES = 640 * 400 // 8
    if len(data) < 96 or data[:4] != b"HGRZ":
        raise ConvertError("Not a GRZ image pack.")
    count = data[4]
    if count < 1 or count > 16:
        raise ConvertError("Invalid GRZ image count.")
    if base is not None and (base.width, base.height) != (640, 400):
        raise ConvertError("Expected a 640x400 base picture for GRZ.")
    offsets = struct.unpack_from("<16i", data, 8)
    pictures = []
    for index in range(count):
        offset = offsets[index]
        if offset < 0 or offset + 64 > len(data):
            raise ConvertError(f"GRZ image {index} offset is out of bounds.")
        if data[offset:offset + 4] != b"HGRX":
            raise ConvertError(f"GRZ image {index} is missing its HGRX header.")
        stream_count = data[offset + 4]
        rle_size, planar_size = struct.unpack_from("<HH", data, offset + 8)
        if stream_count < 1:
            raise ConvertError(f"GRZ image {index} has no pixel streams.")
        palette = read_rgb(data[offset + 16:offset + 64])
        rle_start = offset + 64
        rle_end = rle_start + rle_size
        planar_end = rle_end + stream_count * planar_size
        if planar_end > len(data):
            raise ConvertError(f"GRZ image {index} is cut short.")
        rle = data[rle_start:rle_end]
        planar = data[rle_end:rle_end + planar_size]
        pixels = bytearray(base.pixels) if base is not None else bytearray(640 * 400)
        vo = rp = pp = 0

        def put_group(pos, ppos):
            if pos >= PLANE_BYTES:
                return ppos
            if ppos + 4 > planar_size:
                raise ConvertError(f"GRZ image {index} planar stream cut short.")
            b, r, g, e = planar[ppos:ppos + 4]
            base_px = pos * 8
            for bit in range(8):
                shift = 7 - bit
                pixels[base_px + bit] = (
                    ((b >> shift) & 1)
                    | (((r >> shift) & 1) << 1)
                    | (((g >> shift) & 1) << 2)
                    | (((e >> shift) & 1) << 3)
                )
            return ppos + 4

        while vo < PLANE_BYTES:
            if rp >= rle_size:
                raise ConvertError(f"GRZ image {index} RLE stream cut short.")
            cmd = rle[rp]
            rp += 1
            if cmd == 1:
                if rp >= rle_size:
                    raise ConvertError(f"GRZ image {index} RLE stream cut short.")
                runs = rle[rp]
                rp += 1
                if runs:
                    if rp >= rle_size:
                        raise ConvertError(f"GRZ image {index} RLE stream cut short.")
                    cmd = rle[rp]
                    rp += 1
                    for _ in range(runs):
                        if cmd == 0:
                            pp = put_group(vo, pp)
                        vo += 1
            if cmd == 0:
                pp = put_group(vo, pp)
            vo += 1
        pictures.append(Picture(640, 400, bytes(pixels), palette))
    return pictures


def sheet(pictures, columns):
    """Lays equally sized pictures out in a grid."""
    width, height = pictures[0].width, pictures[0].height
    rows = -(-len(pictures) // columns)
    out = bytearray(width * columns * height * rows)
    stride = width * columns
    for i, picture in enumerate(pictures):
        left = (i % columns) * width
        top = (i // columns) * height
        for y in range(height):
            start = (top + y) * stride + left
            out[start:start + width] = picture.pixels[y * width:(y + 1) * width]
    return Picture(stride, height * rows, out, pictures[0].palette)


def to_png(picture, palette=None):
    palette = palette or picture.palette or [(i * 17,) * 3 for i in range(16)]

    def chunk(kind, body):
        return (
            struct.pack(">I", len(body)) + kind + body
            + struct.pack(">I", zlib.crc32(kind + body))
        )

    width = picture.width
    rows = b"".join(
        b"\0" + picture.pixels[y * width:(y + 1) * width]
        for y in range(picture.height)
    )
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", width, picture.height, 8, 3, 0, 0, 0))
        + chunk(b"PLTE", b"".join(bytes(c) for c in palette))
        + chunk(b"IDAT", zlib.compress(rows, 9))
        + chunk(b"IEND", b"")
    )

