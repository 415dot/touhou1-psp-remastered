"""Reads the cards and obstacles of the stages, from STAGE?.DAT."""

from . import ConvertError

STAGES = 5  # in each scene, the last one belongs to the boss
COLUMNS, ROWS = 20, 10  # of 32x32 pixels
TILES = COLUMNS * ROWS
HEADER_SIZE = 22
CARDS_PER_BYTE = 4
CARD_BYTES = TILES // CARDS_PER_BYTE
# Cards that must be flipped more than once are listed among the obstacles.
CARD_TWO_FLIPS, CARD_FOUR_FLIPS = 14, 16
OBSTACLE_LAST = 21


class Stage:
    def __init__(self, cards, obstacles):
        self.cards = cards
        self.obstacles = obstacles


def read_scene(data):
    if data[:5] != b"STAGE" or len(data) < HEADER_SIZE + STAGES * (CARD_BYTES + TILES):
        raise ConvertError("A file with stages is damaged.")
    stages = []
    position = HEADER_SIZE
    for _ in range(STAGES):
        # The leftmost of 4 cards is the highest of the lower 4 bits.
        cards = bytearray(
            byte >> shift & 1
            for byte in data[position:position + CARD_BYTES]
            for shift in range(CARDS_PER_BYTE - 1, -1, -1)
        )
        position += CARD_BYTES
        obstacles = bytearray(data[position:position + TILES])
        position += TILES
        for i, kind in enumerate(obstacles):
            if CARD_TWO_FLIPS <= kind <= CARD_FOUR_FLIPS:
                if cards[i]:
                    cards[i] = kind - CARD_TWO_FLIPS + 2
                obstacles[i] = 0
            elif kind > OBSTACLE_LAST:
                obstacles[i] = 0  # the original ignores these
        stages.append(Stage(bytes(cards), bytes(obstacles)))
    return stages
