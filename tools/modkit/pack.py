"""Checks a mod folder and turns it into the bytes of MOD.BIN."""
import struct
import zlib

import images
import trophy
from errors import require
from folder import choice, color, whole_number
from game import STADIUMS, garment_mask, paint_flag
from layout import BODY_HEIGHT, BODY_WIDTH, STADIUM_ZONES, flag_area
from modfile import MAX_SIZE, ModFile, Section
from names import (
    AWAY, GARMENTS, HOME, KEEPER, KIT_PREFIXES, KITS, PATTERNS, PLAYER_COLUMNS, POSITIONS, STADIUM_COLUMNS, STATS,
    TEAM_COLUMNS, english,
)  # fmt: skip

LONGEST_MOD_NAME = 24  # characters; the header holds 31 bytes
LONGEST_NAME = 40  # bytes in UTF-8
LONGEST_CODE = 6
FEWEST_PAINTED_PIXELS = 500
FACE_SIZE = (128, 128)
KIT_SIZE = (BODY_WIDTH, BODY_HEIGHT)
BALL_SIZE = (128, 64)


def pack_folder(folder, game):
    check_file_names(folder, game)
    packer = Packer(folder, game)
    name = packer.pack_everything()
    data = packer.file.to_bytes(name, zlib.crc32(game.body[0].tobytes()))
    limit = f"the mod takes {len(data) / 1e6:.1f} MB and the game accepts up to {MAX_SIZE >> 20} MB"
    require(len(data) <= MAX_SIZE, f"{limit}: remove some celebration faces or kits")
    print(packer.summary(name, len(data)))
    for warning in packer.warnings:
        print("WARNING:", warning)
    return data


def check_file_names(folder, game):
    """A picture with a wrong name would be left out in silence."""
    ids = [team.id.lower() for team in game.teams]
    faces = {f"{team}_{position}{end}.png" for team in ids for position in POSITIONS for end in ("", "_celebration")}
    kits = {f"{team}_{kit}.png" for team in ids for kit in KITS}
    zones = {f"{stadium}/{zone}.png" for stadium in range(1, STADIUMS + 1) for zone in STADIUM_ZONES}
    known = {"faces": faces, "kits": kits, "flags": {team + ".png" for team in ids}, "stadiums": zones}
    for kind, names in known.items():
        for name, path in folder.files_in(kind).items():
            require(name in names, f"{path}: that name belongs to nothing. Use the ones of the template")


class Packer:
    def __init__(self, folder, game):
        self.folder, self.game = folder, game
        self.file = ModFile()
        self.warnings = []
        self.flags = 0

    def pack_everything(self):
        name = self.pack_mod_name()
        self.pack_teams()
        self.pack_stadiums()
        self.pack_ball()
        self.pack_trophy()
        return name

    def summary(self, name, size):
        count = self.file.count
        extras = (", ball" if count(Section.BALL) else "") + (", trophy" if count(Section.TROPHY) else "")
        return (
            f'mod "{name}": {count(Section.FACE)} faces, {count(Section.KIT)} kits, {self.flags} flags, '
            f"{count(Section.PROPS)} stadiums with pictures, {count(Section.GRASS)} grass colours{extras}; "
            f"{size / 1e6:.2f} MB"
        )

    # ---- texts ----

    def add_text(self, text, longest, where):
        require(text, f"{where}: the name is missing")
        glyphs = self.game.glyphs
        unknown = [letter for letter in text if letter not in glyphs and letter.upper() not in glyphs]
        require(not unknown, f'{where}: "{text}" has letters the game cannot draw: {" ".join(unknown)}')
        require(len(text.encode()) <= longest, f'{where}: "{text}" is too long')
        return self.file.add_text(text)

    def pack_mod_name(self):
        lines = self.folder.read_text("mod.txt").strip().splitlines() if "mod.txt" in self.folder else ["MOD"]
        name = lines[0].strip()[:LONGEST_MOD_NAME] if lines else ""
        self.add_text(name, 31, "mod.txt")
        return name

    # ---- teams ----

    def pack_teams(self):
        team_rows, player_rows = self.read_team_rows(), self.read_player_rows()
        sheet = self.game.menu_sheet().copy()
        data = b""
        for index, team in enumerate(self.game.teams):
            data += self.pack_team(index, team, team_rows[team.id])
            for place, original in enumerate(team.players):
                row = player_rows[team.id, original["position"]]
                data += self.pack_player(index * len(POSITIONS) + place, row, original)
            self.replace_flag(sheet, team)
        self.file.add(Section.TEAMS, 0, data)
        if self.flags:
            self.file.add(Section.SHEET, 0, images.encode_sheet(sheet))

    def read_team_rows(self):
        rows = {team.id: team.row() for team in self.game.teams}
        if "teams.csv" in self.folder:
            table = self.folder.read_table("teams.csv", TEAM_COLUMNS, len(rows))
            read = {row["id"].upper(): row for row in table}
            message = f"teams.csv: the id column does not change; it should have {' '.join(rows)}"
            require(set(read) == set(rows), message)
            rows = read
        return rows

    def read_player_rows(self):
        """By team and position. The players missing from the table stay as they are in the game."""
        rows = {(player["id"], player["position"]): player for team in self.game.teams for player in team.players}
        if "players.csv" not in self.folder:
            return rows
        read = {}
        for row in self.folder.read_table("players.csv", PLAYER_COLUMNS):
            key = row["id"].upper(), english("files", row["position"])
            where = f"players.csv, {row['id']} {row['position']}"
            require(key in rows, f"{where}: id and position do not change (positions: {', '.join(POSITIONS)})")
            require(key not in read, f"{where}: it is there twice")
            read[key] = row
        return rows | read

    def pack_team(self, index, team, row):
        where = f"teams.csv, {team.id}"
        painted = self.pack_kits(index, team)
        colors = [*self.kit_colors(HOME, team, row, painted), *self.kit_colors(AWAY, team, row, painted)]
        names = [self.add_text(row[column], LONGEST_NAME, f"{where}, {column}") for column in TEAM_COLUMNS[1:4]]
        code = self.add_text(row["code"], LONGEST_CODE, where + ", code")
        columns = [prefix + "pattern" for prefix in KIT_PREFIXES]
        patterns = [choice("patterns", PATTERNS, row[column], f"{where}, {column}") for column in columns]
        return struct.pack("<16I2B2x", *names, code, *map(images.console_color, colors), *patterns)

    def pack_kits(self, index, team):
        """Returns the pictures of the kits the mod paints, by kit."""
        painted = {}
        for kit, kit_name in enumerate(KITS):
            name = f"kits/{team.id}_{kit_name}.png"
            image = self.folder.changed_image(name, KIT_SIZE, lambda: self.game.paint_kit(team, kit))
            if image is None:
                continue
            pixels = (self.game.garment_mask & (image[..., 3] > 127)).sum()
            message = f"{self.folder.path(name)}: nothing is painted inside the garments (look at guides/kit.png)"
            require(pixels > FEWEST_PAINTED_PIXELS, message)
            data = images.encode_kit(image, self.game.garment_mask, self.game.body)
            self.file.add(Section.KIT, index * len(KITS) + kit, data)
            painted[kit] = image
        return painted

    def kit_colors(self, kit, team, row, painted):
        """The six colours for menus and fans. With a painted kit, the ones left as they were come from the picture."""
        drawn = {}
        if kit in painted:
            shirt = images.main_color(painted[kit], garment_mask("shirt"))
            drawn = {"shirt": shirt, "sleeve": shirt}
            drawn |= {name: images.main_color(painted[kit], garment_mask(name)) for name in ("shorts", "socks")}
        if KEEPER in painted:
            drawn["keeper"] = images.main_color(painted[KEEPER], garment_mask("keeper shirt"))
        colors = []
        for garment, original in zip(GARMENTS, team.kits[kit].colors):
            column = KIT_PREFIXES[kit] + garment
            value = row[column]
            if drawn.get(garment) and value.lower() in ("", "auto", original):
                value = drawn[garment]
            colors.append(color(value, f"teams.csv, {team.id}, {column}"))
        return colors

    def pack_player(self, index, row, original):
        who = f"{original['id']} {original['position']}"
        where = f"players.csv, {who}"
        portraits = self.read_portraits(original)
        skin = self.skin_color(row["skin"], original, portraits, where)
        dye = indexed_color(row["dye"], self.game.dyes, where + ", dye")
        if portraits:
            self.file.add(Section.FACE, index, images.encode_face(portraits, skin))
        name = self.add_text(row["name"], LONGEST_NAME, where)
        looks = (
            whole_number(row["number"], 1, 99, where + ", number"),
            whole_number(row["face"], 0, self.game.faces - 1, where + ", face"),
            choice("hair", self.game.hairstyles, row["hair"], where + ", hair"),
            choice("traits", self.game.traits, row["trait"], where + ", trait"),
            choice("celebrations", self.game.celebrations, row["celebration"], where + ", celebration"),
        )
        stats = [whole_number(row[stat], 1, 99, f"{where}, {stat}") for stat in STATS]
        return struct.pack("<3I5Bx6B", name, images.console_color(skin), images.console_color(dye), *looks, *stats)

    def read_portraits(self, player):
        """The face the mod brings for a player, and the celebrating one if there is."""
        stem = f"faces/{player['id']}_{player['position']}"
        serious, celebrating = (
            self.folder.changed_image(stem + end, FACE_SIZE, lambda: self.game.paint_player_face(player, mood))
            for mood, end in enumerate((".png", "_celebration.png"))
        )
        if serious is None and celebrating is not None:
            self.warnings.append(f"{stem}_celebration.png: it also needs the normal face; it is ignored")
        if serious is None:
            return []
        return [serious] if celebrating is None else [serious, celebrating]

    def skin_color(self, value, original, portraits, where):
        """With a new face and the skin as it was, neck and hands take the tone of the picture."""
        automatic = value.lower() == "auto"
        if portraits and (automatic or value == original["skin"]):
            return images.skin_of(portraits[0], where)
        if automatic or not value:
            value = original["skin"]
        return indexed_color(value, self.game.skins, where + ", skin")

    def replace_flag(self, sheet, team):
        original = paint_flag(sheet, team.flag)
        image = self.folder.changed_image(f"flags/{team.id}.png", images.FLAG_SOURCE_SIZE, lambda: original)
        if image is not None:
            sheet[flag_area(team.flag)] = images.wave_flag(image[..., :3])
            self.flags += 1

    # ---- the rest ----

    def read_stadium_rows(self):
        if "stadiums.csv" not in self.folder:
            return [{"name": name, "grass": ""} for name in self.game.stadium_names]
        table = self.folder.read_table("stadiums.csv", STADIUM_COLUMNS, STADIUMS)
        rows = {whole_number(row["number"], 1, STADIUMS, "stadiums.csv, number"): row for row in table}
        require(len(rows) == STADIUMS, f"stadiums.csv: the numbers from 1 to {STADIUMS} should be there once each")
        return [rows[number] for number in sorted(rows)]

    def pack_stadiums(self):
        rows = self.read_stadium_rows()
        names = [self.add_text(row["name"], LONGEST_NAME, "stadiums.csv, name") for row in rows]
        self.file.add(Section.STADIUMS, 0, struct.pack(f"<{STADIUMS}I", *names))
        for stadium, row in enumerate(rows):
            self.pack_grass(stadium, row["grass"])
            self.pack_zones(stadium)

    def pack_grass(self, stadium, value):
        if not value:
            return
        grass = color(value, "stadiums.csv, grass")
        if grass != self.game.grass_color(stadium):
            self.file.add(Section.GRASS, stadium, images.tint_palette(self.game.grass_palette(stadium), grass))

    def pack_zones(self, stadium):
        atlas = self.game.props_atlas(stadium)
        pictures = {}
        for zone, area in STADIUM_ZONES.items():
            name = f"stadiums/{stadium + 1}/{zone}.png"
            image = self.folder.changed_image(name, area[2:], lambda: self.game.paint_zone(atlas, area))
            if image is not None:
                pictures[zone] = image[..., :3]
        if pictures:
            self.file.add(Section.PROPS, stadium, images.encode_props(atlas, pictures))

    def pack_ball(self):
        image = self.folder.changed_image("ball.png", BALL_SIZE, self.game.paint_ball)
        if image is not None:
            self.file.add(Section.BALL, 0, images.encode_ball(image[..., :3]))

    def pack_trophy(self):
        outline = trophy.read_outline(self.folder) if "trophy.csv" in self.folder else self.game.trophy_profile
        data = trophy.encode_trophy(outline, trophy.read_settings(self.folder))
        if data != trophy.encode_trophy(self.game.trophy_profile, trophy.DEFAULTS):
            self.file.add(Section.TROPHY, 0, data)


def indexed_color(value, colors, where):
    """value: a place in the colours of the game, or a colour."""
    if value.isdigit() and int(value) < len(colors):
        return colors[int(value)]
    return color(value, where)
