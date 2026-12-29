"""Where things are in the textures of the game. The images only exist packed in assets/, so nothing else says it.

Every rectangle is x, y, width, height in pixels.
"""
from typing import NamedTuple

BODY_WIDTH, BODY_HEIGHT = 512, 256


class GarmentCell(NamedTuple):
    garment: str
    side: str
    x: int
    y: int
    width: int
    height: int


# Parts of the texture of the body a mod can paint. The rest is skin, gloves and boots.
GARMENT_CELLS = (
    GarmentCell("keeper shirt", "front", 0, 0, 225, 120),
    GarmentCell("keeper shirt", "back", 225, 0, 225, 120),
    GarmentCell("shirt", "front", 0, 120, 148, 120),
    GarmentCell("shirt", "back", 148, 120, 148, 120),
    GarmentCell("shorts", "front", 296, 120, 79, 60),
    GarmentCell("shorts", "back", 375, 120, 79, 60),
    GarmentCell("socks", "front", 450, 0, 31, 63),
    GarmentCell("socks", "back", 481, 0, 31, 63),
)

# Parts of the 256x256 texture of each stadium a mod can change.
STADIUM_ZONES = {
    "board1": (0, 0, 128, 24),
    "board2": (128, 0, 128, 24),
    "board3": (0, 24, 128, 24),
    "board4": (128, 24, 128, 24),
    "board5": (0, 48, 128, 24),
    "board6": (128, 48, 128, 24),
    "sign": (0, 72, 128, 24),
    "frieze": (128, 72, 128, 24),
    "screen": (0, 96, 96, 64),
    "stairs": (96, 96, 32, 64),
    "boxes": (0, 160, 128, 32),
    "wall": (0, 192, 64, 64),
    "roof": (64, 192, 64, 64),
    "seats": (224, 224, 32, 16),
}

FLAG_WIDTH, FLAG_HEIGHT, FLAGS_PER_ROW = 64, 44, 4


def flag_area(flag):
    """Slices of the menu sheet that hold a flag."""
    row, column = divmod(flag, FLAGS_PER_ROW)
    top, left = row * FLAG_HEIGHT, column * FLAG_WIDTH
    return slice(top, top + FLAG_HEIGHT), slice(left, left + FLAG_WIDTH)
