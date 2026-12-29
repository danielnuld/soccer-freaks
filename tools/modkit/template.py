"""Writes a mod folder with everything the game has today. What nobody edits is left out when packing."""
import csv
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

from errors import require
from game import STADIUMS, paint_flag
from layout import BODY_HEIGHT, BODY_WIDTH, GARMENT_CELLS, STADIUM_ZONES
from names import (
    KITS, NO_YES, PATTERNS, PLAYER_COLUMNS, STADIUM_COLUMNS, TEAM_COLUMNS, TROPHY_COLOR_COLUMNS, TROPHY_COLUMNS,
    TROPHY_PARTS,
)  # fmt: skip
from trophy import DEFAULTS

FOLDERS = ("faces", "kits", "flags", "guides", *(f"stadiums/{number}" for number in range(1, STADIUMS + 1)))
WRITERS = 4
README = Path(__file__).with_name("readme.txt")

GUIDE_ZOOM = 3
GUIDE_BACKGROUND, GUIDE_LINE = "#181420", "#ffe020"
GUIDE_FONT, GUIDE_SMALL_FONT = 20, 14
FACE_LINE_COLOR = "#ff2040"
FACE_GUIDES = ((0.42, "eyes"), (0.68, "base of the nose"), (0.76, "mouth"), (0.95, "chin"))  # height, 0 the top


def write_template(folder, game):
    empty = not folder.exists() or folder.is_dir() and not any(folder.iterdir())
    require(empty, f"{folder} already has things in it; use a new folder")
    for name in FOLDERS:
        (folder / name).mkdir(parents=True, exist_ok=True)
    (folder / "mod.txt").write_text("My mod\n", encoding="utf-8")
    write_readme(folder, game)
    write_tables(folder, game)
    sheet = game.menu_sheet()
    with ThreadPoolExecutor(WRITERS) as pool:  # almost all the time goes in compressing the faces
        list(pool.map(lambda team: write_team_images(folder, game, team, sheet), game.teams))
    save(folder / "ball.png", game.paint_ball())
    for stadium in range(STADIUMS):
        atlas = game.props_atlas(stadium)
        for zone, area in STADIUM_ZONES.items():
            save(folder / f"stadiums/{stadium + 1}/{zone}.png", game.paint_zone(atlas, area))
    draw_kit_guide(game).save(folder / "guides/kit.png")
    draw_face_guide(game).save(folder / "guides/face.png")


def save(path, pixels):
    Image.fromarray(pixels).save(path, compress_level=3)


def write_team_images(folder, game, team, sheet):
    for player in team.players:
        for celebrating, end in enumerate(("", "_celebration")):
            path = folder / f"faces/{team.id}_{player['position']}{end}.png"
            save(path, game.paint_player_face(player, celebrating))
    for kit, name in enumerate(KITS):
        save(folder / f"kits/{team.id}_{name}.png", game.paint_kit(team, kit))
    save(folder / f"flags/{team.id}.png", paint_flag(sheet, team.flag))


# ---- tables and readme ----


def write_csv(path, columns, rows):
    with open(path, "w", encoding="utf-8-sig", newline="") as file:  # Excel needs the mark at the start
        writer = csv.writer(file)
        writer.writerow(columns)
        writer.writerows(rows)


def write_tables(folder, game):
    teams = [[team.row()[column] for column in TEAM_COLUMNS] for team in game.teams]
    write_csv(folder / "teams.csv", TEAM_COLUMNS, teams)
    players = [[player[column] for column in PLAYER_COLUMNS] for team in game.teams for player in team.players]
    write_csv(folder / "players.csv", PLAYER_COLUMNS, players)
    stadiums = [[index + 1, name, game.grass_color(index)] for index, name in enumerate(game.stadium_names)]
    write_csv(folder / "stadiums.csv", STADIUM_COLUMNS, stadiums)
    outline = [
        [f"{radius * 100:.1f}", f"{height * 100:.1f}", TROPHY_PARTS[int(metal)]]
        for radius, height, metal in game.trophy_profile
    ]
    write_csv(folder / "trophy.csv", TROPHY_COLUMNS, outline)
    write_csv(folder / "trophy_colors.csv", TROPHY_COLOR_COLUMNS, DEFAULTS.items())


def write_readme(folder, game):
    def numbered(colors):
        return "  ".join(f"{index} {color}" for index, color in enumerate(colors))

    text = README.read_text(encoding="utf-8").format(
        last_face=game.faces - 1,
        patterns=", ".join(PATTERNS),
        hair=", ".join(game.hairstyles),
        traits=", ".join(game.traits),
        celebrations=", ".join(game.celebrations),
        skins=numbered(game.skins),
        dyes=numbered(game.dyes),
        no_yes="/".join(NO_YES),
    )
    (folder / "README.txt").write_text(text, encoding="utf-8-sig", newline="\r\n")


# ---- guides ----


def draw_kit_guide(game):
    size = BODY_WIDTH * GUIDE_ZOOM, BODY_HEIGHT * GUIDE_ZOOM
    kit = Image.fromarray(game.paint_kit(game.teams[0], 0)).resize(size, Image.NEAREST)
    guide = Image.new("RGB", size, GUIDE_BACKGROUND)
    guide.paste(kit.convert("RGB"), mask=kit.getchannel("A"))
    draw = ImageDraw.Draw(guide)
    fonts = ImageFont.load_default(GUIDE_FONT), ImageFont.load_default(GUIDE_SMALL_FONT)
    for cell in GARMENT_CELLS:
        x, y, width, height = np.array(cell[2:]) * GUIDE_ZOOM
        draw.rectangle((x, y, x + width - 1, y + height - 1), outline=GUIDE_LINE, width=3)
        label = f"{cell.garment} {cell.side}".upper()
        inside = [font for font in fonts if font.getlength(label) + 12 <= width]
        if not inside:
            label = label.replace(" ", "\n")
        font = inside[0] if inside else fonts[-1]
        draw.text((x + 6, y + 4), label, fill="#ffffff", font=font, stroke_width=3, stroke_fill="#000000")
    return guide


def draw_face_guide(game):
    face = game.teams[0].players[0] | {"face": "0", "skin": "2", "dye": "0"}
    guide = Image.fromarray(game.paint_player_face(face, False))
    width, height = guide.size
    draw = ImageDraw.Draw(guide)
    font = ImageFont.load_default(GUIDE_FONT)
    for level, label in FACE_GUIDES:
        y = level * height
        draw.line((0, y, width, y), fill=FACE_LINE_COLOR, width=2)
        draw.text((6, y - 20), label, fill=FACE_LINE_COLOR, font=font)
    draw.line((width // 2, 0, width // 2, height), fill="#2060ff", width=2)
    draw.rectangle((26, 36, 357, 475), outline="#20c040", width=2)  # what stays whole when the edges melt
    return guide
