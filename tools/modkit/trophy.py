"""The cup, turned as on a lathe: an outline of (radius, height) points, two handles and a ball on top."""
import struct

from errors import require
from folder import choice, color, number
from images import console_color
from names import NO_YES, TROPHY_COLOR_COLUMNS, TROPHY_COLUMNS, TROPHY_PARTS, english

MAX_POINTS = 24
MAX_RADIUS, MAX_HEIGHT = 0.3, 0.8  # metres
SWITCHES = ("handles", "ball")
COLORS = ("metal", "base", "handles_color", "ball_color", "patches")

# What the drawing of the trophy in src/ui/art.c uses without a mod.
DEFAULTS = {
    "metal": "#ffbc28",
    "base": "#2e2440",
    "handles_color": "#f0a420",
    "ball_color": "#ffd850",
    "patches": "#c8561c",
    "handles": "yes",
    "ball": "yes",
}


def encode_trophy(outline, settings):
    file = "trophy_colors.csv"
    switches = [choice("trophy", NO_YES, settings[name], f"{file}, {name}") for name in SWITCHES]
    colors = [console_color(color(settings[name], f"{file}, {name}")) for name in COLORS]
    numbers = [value for point in outline for value in point]
    numbers += [0.0] * (MAX_POINTS * 3 - len(numbers))
    return struct.pack(f"<3i5I{MAX_POINTS * 3}f", len(outline), *switches, *colors, *numbers)


def read_outline(folder):
    outline = []
    for line, row in enumerate(folder.read_table("trophy.csv", TROPHY_COLUMNS), start=1):
        where = f"trophy.csv, point {line}"
        radius = number(row["radius_cm"], where + ", radius_cm") / 100
        height = number(row["height_cm"], where + ", height_cm") / 100
        in_range = 0 <= radius <= MAX_RADIUS and 0 <= height <= MAX_HEIGHT
        require(in_range, f"{where}: the radius goes from 0 to 30 cm and the height from 0 to 80 cm")
        outline.append((radius, height, choice("trophy", TROPHY_PARTS, row["part"], where + ", part")))
    require(2 <= len(outline) <= MAX_POINTS, f"trophy.csv: it should have from 2 to {MAX_POINTS} rows")
    return outline


def read_settings(folder):
    settings = dict(DEFAULTS)
    if "trophy_colors.csv" not in folder:
        return settings
    for row in folder.read_table("trophy_colors.csv", TROPHY_COLOR_COLUMNS):
        item = "_".join(english("trophy", english("columns", piece)) for piece in row["item"].split("_"))
        require(item in DEFAULTS, f'trophy_colors.csv: "{row["item"]}" does not exist. Items: {", ".join(DEFAULTS)}')
        settings[item] = row["value"]
    return settings
