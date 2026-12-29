"""What the game has today, read from its own sources and assets."""
import re
from dataclasses import dataclass
from functools import cache
from pathlib import Path

import numpy as np

import csource
from errors import require
from images import CLOTH_COLORS, FACE_COLORS, FIRST_FACE_COLOR, hex_color, rgb, swap_palette_groups, zoom
from layout import BODY_HEIGHT, BODY_WIDTH, GARMENT_CELLS, flag_area
from names import AWAY, GARMENTS, HOME, KEEPER, KIT_PREFIXES, PATTERNS, PLAYER_COLUMNS, POSITIONS, TEAM_COLUMNS

REPOSITORY = Path(__file__).resolve().parents[2]
COUNTRIES = 16  # the teams a mod can change; the special ones come after them
STADIUMS = 4
PATTERN_NAMES = ["PATTERN_" + pattern.upper() for pattern in PATTERNS]

# Values of a team in the table TEAMS: three names, code, six colours, pattern and flag, and then the squad.
TEAM_VALUES = 12
# name, number, face, hair, skin, dye, six ratings, trait, celebration
PLAYER_VALUES = 14
KIT_VALUES = 7

# A recipe is the colour of a palette entry: a fixed part and how much it takes of each garment.
CLOTH_RECIPE_VALUES = 19
SKIN_AMOUNT = 6
FIRST_SHIRT_AMOUNT, FIRST_TRIM_AMOUNT = 9, 14  # one per pattern
BOOT_COLOR = "#ff3d7a"  # it touches the edge of the socks; folders made before keep matching while it is the same

FACE_SIZE = 128
PORTRAIT_SIZE = (384, 512)
IMAGE_ZOOM = 4  # small textures are written this much larger, to edit them in comfort


@dataclass
class Kit:
    colors: list  # "#rrggbb", in the order of GARMENTS
    pattern: int


@dataclass
class Team:
    id: str
    names: list
    kits: list  # home and away
    flag: int
    players: list  # rows of players.csv, in the order of POSITIONS

    def row(self):
        """The team as a row of teams.csv."""
        row = dict(zip(TEAM_COLUMNS, (self.id, *self.names, self.id)))
        for prefix, kit in zip(KIT_PREFIXES, self.kits):
            row.update({prefix + garment: color for garment, color in zip(GARMENTS, kit.colors)})
            row[prefix + "pattern"] = PATTERNS[kit.pattern]
        return row


class Asset:
    """A file of assets/ and the header that says where each thing is."""

    def __init__(self, header, binary):
        self.header = header
        self.data = (REPOSITORY / binary).read_bytes()
        source = read_source(header)
        self.offsets = {name: int(at) for name, at in re.findall(r"#define (\w+) \(?(?:\w+ \+ )?(\d+)\)?", source)}

    def array(self, name, shape, dtype=np.uint8):
        require(name in self.offsets, f"{self.header}: {name} not found")
        return np.frombuffer(self.data, dtype, int(np.prod(shape)), self.offsets[name]).reshape(shape)


class Game:
    def __init__(self):
        self.models = Asset("src/data/models.h", "assets/models.bin")
        self.stadium = Asset("src/data/stadium_data.h", "assets/stadium.bin")
        self.ui = Asset("src/data/ui_data.h", "assets/ui.bin")
        self.read_teams()
        path, self.stadium_names = find_table("STADIUM_NAMES")
        require(len(self.stadium_names) == STADIUMS, f"{path}: STADIUM_NAMES should have {STADIUMS} names")
        self.trophy_profile = read_trophy_profile()
        self.glyphs = read_glyphs()
        self.recipes = self.models.array("CLOTH_RECIPES", (CLOTH_COLORS, CLOTH_RECIPE_VALUES)).astype(float)
        self.body = [self.models.array(f"T_BODY{level}", (256 >> level, 512 >> level)) for level in range(3)]
        self.garment_mask = garment_mask()

    # ---- tables ----

    def read_teams(self):
        header = read_source("src/teams.h")
        self.faces = self.models.offsets.get("MODEL_FACES")
        require(self.faces, "src/data/models.h: MODEL_FACES not found")
        self.skins, self.dyes = read_colors("SKIN_COLORS"), read_colors("HAIR_COLORS")
        self.enums = {
            "hair": enum_starting_with(header, "HAIR_"),
            "trait": enum_starting_with(header, "TRAIT_"),
            "celebration": enum_starting_with(header, "CEL_"),
        }
        self.hairstyles, self.traits, self.celebrations = (
            [csource.without_prefix(name).lower() for name in names] for names in self.enums.values()
        )
        dyes_path, _ = find_table("HAIR_COLORS")
        self.dye_enums = csource.enums(read_source(dyes_path)) + csource.enums(header)

        team_width = TEAM_VALUES + PLAYER_VALUES * len(POSITIONS)
        teams = split_rows("TEAMS", team_width)
        away_kits = split_rows("AWAY_KITS", KIT_VALUES)
        self.teams = [self.read_team(team, away) for team, away in zip(teams[:COUNTRIES], away_kits)]

    def read_team(self, values, away):
        code = values[3]
        squad = values[TEAM_VALUES:]
        rows = [squad[start : start + PLAYER_VALUES] for start in range(0, len(squad), PLAYER_VALUES)]
        kits = [read_kit(code, values[4:11]), read_kit(code, away)]
        players = [self.read_player(code, position, row) for position, row in zip(POSITIONS, rows)]
        return Team(code, values[:3], kits, int(values[11]), players)

    def read_player(self, code, position, values):
        name, number, face, hair, skin, dye, *stats, trait, celebration = values
        where = f"TEAMS, {name}"
        hair, trait, celebration = (
            source_index(names, value, where) for names, value in zip(self.enums.values(), (hair, trait, celebration))
        )
        dye = next((index for names in self.dye_enums if (index := csource.index_in(names, dye)) is not None), None)
        require(dye is not None, f"{where}: its hair colour was not found in any enum")
        row = (code, position, name, number, face, skin, self.hairstyles[hair], dye, *stats)
        row += (self.traits[trait], self.celebrations[celebration])
        return dict(zip(PLAYER_COLUMNS, map(str, row)))

    # ---- images ----

    def kit_palette(self, colors, pattern):
        recipes = self.recipes
        shirt_and_trim = [FIRST_SHIRT_AMOUNT + pattern, FIRST_TRIM_AMOUNT + pattern]
        amounts = np.c_[recipes[:, 3:9], recipes[:, shirt_and_trim]]
        shirt, sleeve, shorts, socks, trim, _ = map(rgb, colors)
        skin = hair = np.zeros(3)  # they never reach what a mod can paint
        garments = np.array([sleeve, shorts, socks, skin, rgb(BOOT_COLOR), hair, shirt, trim])
        return np.round(np.clip(recipes[:, :3] + amounts @ garments / 255, 0, 255)).astype(np.uint8)

    def paint_kit(self, team, kit):
        """The kit as the game draws it, transparent where a mod cannot paint."""
        worn = team.kits[AWAY if kit == AWAY else HOME]
        colors, pattern = list(worn.colors), worn.pattern
        if kit == KEEPER:
            colors[GARMENTS.index("shirt")] = colors[GARMENTS.index("sleeve")] = colors[GARMENTS.index("keeper")]
            pattern = PATTERNS.index("plain")
        body = self.body[0]
        cloth = self.garment_mask & (self.recipes[body, SKIN_AMOUNT] < 0.3)
        image = np.zeros((BODY_HEIGHT, BODY_WIDTH, 4), np.uint8)
        image[..., :3] = self.kit_palette(colors, pattern)[body]
        image[..., 3] = 255
        image[~cloth] = 0
        return image

    def paint_face(self, face, celebrating, skin, dye):
        recipes = self.models.array(f"FACE_RECIPE_{face}", (FACE_COLORS, 9), np.int8) / 127
        colors = recipes[:, :3] * 255 + recipes[:, 3:6] * rgb(skin) + recipes[:, 6:] * rgb(dye)
        palette = np.round(np.clip(colors, 0, 255)).astype(np.uint8)
        texture = f"T_FACE_{face + self.faces * celebrating}_0"
        return palette[self.models.array(texture, (FACE_SIZE, FACE_SIZE)) - FIRST_FACE_COLOR]

    def paint_player_face(self, player, celebrating):
        """The face of a row of players.csv, in the size of a portrait."""
        skin, dye = self.skins[int(player["skin"])], self.dyes[int(player["dye"])]
        return zoom(self.paint_face(int(player["face"]), celebrating, skin, dye), PORTRAIT_SIZE)

    def props_atlas(self, stadium):
        """The texture of a stadium: red, green, blue, how much of each team's colour, and light."""
        indices = self.stadium.array(f"E{stadium}_TPROPS", (256, 256))
        return self.stadium.array(f"E{stadium}_PPROPS", (256, 8))[indices][..., :6].astype(np.float32)

    def paint_zone(self, atlas, zone):
        x, y, width, height = zone
        colors = np.clip(atlas[y : y + height, x : x + width, :3], 0, 255).astype(np.uint8)
        return zoom(colors, (width * IMAGE_ZOOM, height * IMAGE_ZOOM))

    def grass_palette(self, stadium):
        return self.stadium.array(f"E{stadium}_PGRASS", (16, 4))

    def grass_color(self, stadium):
        return hex_color(self.grass_palette(stadium)[:, :3].mean(0))

    def menu_sheet(self):
        """RGBA, with alpha from 0 to 128 as the console wants it."""
        return swap_palette_groups(self.ui.array("PAL_SHEET", (256, 4)))[self.ui.array("UI_SHEET", (256, 256))]

    def paint_ball(self):
        colors = swap_palette_groups(self.models.array("PAL_BALL", (256, 4)))[self.models.array("T_BALL", (64, 128))]
        return zoom(colors[..., :3], (128 * IMAGE_ZOOM, 64 * IMAGE_ZOOM))


def paint_flag(sheet, flag):
    image = sheet[flag_area(flag)].copy()
    image[..., 3] = np.minimum(image[..., 3].astype(int) * 2, 255)
    return image


def garment_mask(*garments):
    """Pixels of the texture of the body that belong to those garments, or to any."""
    mask = np.zeros((BODY_HEIGHT, BODY_WIDTH), bool)
    for cell in GARMENT_CELLS:
        if not garments or cell.garment in garments:
            mask[cell.y : cell.y + cell.height, cell.x : cell.x + cell.width] = True
    return mask


# ---- reading the sources ----


def source_paths():
    return [path.relative_to(REPOSITORY).as_posix() for path in sorted((REPOSITORY / "src").rglob("*.c"))]


@cache
def read_source(path):
    file = REPOSITORY / path
    require(file.is_file(), f"{path} is missing: modkit has to stay inside the repository of the game")
    return csource.strip_comments(file.read_text(encoding="utf-8"))


def find_table(name):
    """(path, values) of a table, in whatever source of the game it is."""
    for path in source_paths():
        source = read_source(path)
        if name in source:
            for found, values in csource.arrays(source):
                if found == name:
                    return path, values
    require(False, f"src: no .c file defines the table {name}")


def split_rows(name, width):
    path, values = find_table(name)
    rows = [values[start : start + width] for start in range(0, len(values), width)]
    complete = len(rows) >= COUNTRIES and len(rows[-1]) == width
    require(complete, f"{path}: {name} should have {width} values per team and it has {len(values)} in all")
    return rows


def source_color(token, where):
    require(re.fullmatch(r"0x[0-9a-fA-F]{6}", token), f'{where}: expected a colour like 0x1a2b3c, not "{token}"')
    return "#" + token[2:].lower()


def read_colors(name):
    path, values = find_table(name)
    return [source_color(value, f"{path}: {name}") for value in values]


def read_kit(code, values):
    where = f"src, kits of {code}"
    return Kit([source_color(value, where) for value in values[:6]], source_index(PATTERN_NAMES, values[6], where))


def source_index(names, token, where):
    index = csource.index_in(names, token)
    require(index is not None and index < len(names), f'{where}: "{token}" is not one of {", ".join(names)}')
    return index


def enum_starting_with(source, prefix):
    for names in csource.enums(source):
        if names and names[0].startswith(prefix):
            return [name for name in names if name.startswith(prefix)]
    require(False, f"src/teams.h: the enum of {prefix}* was not found")


def read_trophy_profile():
    """(radius, height, 1 metal or 0 base) in metres. It is known by its shape and not by its name."""
    for path in source_paths():
        for rows in csource.number_rows(read_source(path), 3):
            closed = rows[0][0] == rows[-1][0] == 0 and rows[0][1] == 0
            if closed and {row[2] for row in rows} == {0, 1}:
                return rows
    require(False, "src: no .c file has the outline of the trophy (rows of radius, height, metal)")


def read_glyphs():
    path, values_per_glyph = "src/data/ui_data.h", 8
    values = dict(csource.arrays(read_source(path))).get("GLYPHS_PLAIN")
    require(values, f"{path}: GLYPHS_PLAIN not found")
    return {chr(int(code)) for code in values[::values_per_glyph]} | {" "}
