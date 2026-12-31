"""Reads Touhou 1's English ending captions, boss names and verdict titles from FUUIN.EXE."""

from . import ConvertError

FIELD_SIZE = 32
STRING_COUNT = 45
ENTRY_SIZE = FIELD_SIZE * STRING_COUNT

# Exact file offsets inside the retail English-patched FUUIN.EXE (strings are
# null-terminated Shift-JIS/ASCII with optional fullwidth space padding 0x81 0x40).
_TITLE_OFFSETS = (
    # Group 0: Monkey..Titan (0x13B0E 'iens  ' and 0x13B2D '  ' are unused leftovers)
    (0x13AF0, 0x13AFD, 0x13B06, 0x13B15, 0x13B1C, 0x13B25),
    # Group 1: Child Gamer..Peerless Gamer
    (0x13B30, 0x13B3F, 0x13B4E, 0x13B5F, 0x13B6E, 0x13B7F),
    # Group 2: Moldy Orange..Ambrosia
    (0x13B8E, 0x13B9B, 0x13BAA, 0x13BB5, 0x13BC0, 0x13BCF),
)
_STRING_OFFSETS = (
    0x13C21,  # bad_line1
    0x13C38,  # bad_line2_jigoku
    0x13C6F,  # bad_line2_makai
    0x13C98,  # good_line1
    0x13CA9,  # good_line2_jigoku
    0x13CEC,  # good_line2_makai
    0x13D21,  # slide_title_5
    0x13D44,  # slide_title_10
    0x13D8F,  # slide_title_15
    0x13DD4,  # slide_title_20
    0x13D2E,  # slide_boss_5
    0x13D52,  # slide_boss_10_makai
    0x13D77,  # slide_boss_10_jigoku
    0x13D9D,  # slide_boss_15_makai
    0x13DC2,  # slide_boss_15_jigoku
    0x13DE2,  # slide_boss_20_makai
    0x13E07,  # slide_boss_20_jigoku
    0x1401C,  # thankyou
)
_SCENE_OFFSETS = (
    0x13ED3,  # Shrine
    0x13EF8,  # Gate
    0x13F1D,  # Wayside Shrine
    0x13F42,  # Vina Ruins
    0x13F67,  # Cesspool
    0x13F8C,  # Fallen Temple
    0x13FB1,  # Quiet Temple
)
_TOTAL_OFFSETS = (
    0x13FD6,  # Makai Total
    0x13FF9,  # Hell Total
)


def _read_clean(exe, offset, stop_at_sjis=False):
    if offset < 0 or offset >= len(exe):
        raise ConvertError(f"FUUIN.EXE is too short for ending text at 0x{offset:X}.")
    end = exe.find(b"\x00", offset)
    if end < 0 or (end - offset) > 128:
        raise ConvertError(f"Unterminated ending string at 0x{offset:X}.")
    raw = exe[offset:end].replace(b"\x81\x40", b" ")
    if stop_at_sjis:
        cut = len(raw)
        for i, b in enumerate(raw):
            if b >= 0x80 or b == ord("%"):
                cut = i
                break
        raw = raw[:cut]
    text = raw.decode("ascii", errors="ignore").strip()
    if not text:
        raise ConvertError(f"Empty ending string at 0x{offset:X}.")
    return text


def _pack_field(text):
    encoded = text.encode("ascii")[: FIELD_SIZE - 1]
    return encoded.ljust(FIELD_SIZE, b"\0")


def read_ending_text(exe):
    """Extracts and packs the 45-field EndingText block from FUUIN.EXE."""
    fields = []
    for group in _TITLE_OFFSETS:
        for offset in group:
            fields.append(_read_clean(exe, offset))
    for offset in _STRING_OFFSETS:
        fields.append(_read_clean(exe, offset))
    for offset in _SCENE_OFFSETS:
        fields.append(_read_clean(exe, offset, stop_at_sjis=True))
    for offset in _TOTAL_OFFSETS:
        fields.append(_read_clean(exe, offset, stop_at_sjis=True))
    if len(fields) != STRING_COUNT:
        raise ConvertError("Unexpected ending string count.")
    if "Konngara" not in fields[34] or "SinGyoku" not in fields[28]:
        raise ConvertError("FUUIN.EXE ending strings did not match expected layout.")
    return b"".join(_pack_field(f) for f in fields)
