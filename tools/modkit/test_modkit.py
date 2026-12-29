#!/usr/bin/env python3
"""Makes a template, changes it, puts it in a tiny ISO and reads it back; then Spanish names and mistakes.

    python tools/modkit/test_modkit.py
"""
import csv
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

import numpy as np
from PIL import Image

import iso
import layout
import names
from errors import ModError
from folder import ModFolder
from game import Game
from images import swap_palette_groups
from modfile import Section
from pack import pack_folder
from template import write_template

ROOT_SECTOR, BOOT_SECTOR, GAME_SECTOR = 18, 19, 20
BASIC_SECTIONS = {(Section.TEXT, 0), (Section.TEAMS, 0), (Section.STADIUMS, 0)}
TEAM_SIZE, PLAYER_SIZE = 308, 24
RED, BLUE = (200, 30, 40), (20, 60, 210)


# ---- a disc and a reader ----


def tiny_iso(game_data):
    """A volume with SYSTEM.CNF and one file, as mkisofs would lay it out."""
    boot = b"BOOT2 = cdrom0:\\GAME.ELF;1\r\n"
    blank = bytes(18) + bytes([126, 12, 29, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1])
    here, parent = (iso.make_record(name, ROOT_SECTOR, iso.SECTOR, blank) for name in (b"\0", b"\1"))
    game = iso.make_record(b"GAME.ELF;1\0", GAME_SECTOR, len(game_data), blank)
    game = game[:32] + bytes([10]) + game[33:]  # an even name takes a byte of padding, which does not count
    cnf = iso.make_record(b"SYSTEM.CNF;1\0", BOOT_SECTOR, len(boot), blank)
    cnf = cnf[:32] + bytes([12]) + cnf[33:]
    sectors = GAME_SECTOR + iso.sectors_of(len(game_data))
    disc = bytearray(sectors * iso.SECTOR)
    disc[iso.VOLUME_DESCRIPTOR : iso.VOLUME_DESCRIPTOR + 6] = b"\1CD001"
    disc[iso.VOLUME_NAME] = b"SOCCERFREAKS".ljust(32)
    disc[iso.VOLUME_SECTORS : iso.VOLUME_SECTORS + 8] = iso.both_endian(sectors)
    disc[iso.ROOT_RECORD : iso.ROOT_RECORD + len(here)] = here
    for sector, data in ((ROOT_SECTOR, here + parent + game + cnf), (BOOT_SECTOR, boot), (GAME_SECTOR, game_data)):
        disc[sector * iso.SECTOR : sector * iso.SECTOR + len(data)] = data
    return bytes(disc)


def read_file(disc, name):
    for record in iso.root_records(disc):
        if iso.record_name(record) == name:
            sector, size = iso.record_extent(record)
            return disc[sector * iso.SECTOR : sector * iso.SECTOR + size]
    raise AssertionError(f"{name} is not in the disc")


def read_mod(data):
    """(name, sections by kind and index). Checks what src/mod.c checks of the container."""
    magic, version, size, checksum, count, _, name = struct.unpack_from("<4s5I32s", data)
    assert (magic, version, size, checksum) == (b"SFMD", 2, len(data), zlib.crc32(data[64:]))
    sections = {}
    for entry in range(count):
        kind, index, start, length = struct.unpack_from("<4I", data, 64 + 16 * entry)
        assert start % 64 == 0 and start + length <= len(data)
        sections[kind, index] = data[start : start + length]
    return name.rstrip(b"\0").decode(), sections


def text_at(sections, offset):
    return sections[Section.TEXT, 0][offset:].split(b"\0")[0].decode()


def player_of(sections, team, place):
    start = team * TEAM_SIZE + 68 + place * PLAYER_SIZE
    name, skin, dye, *rest = struct.unpack_from("<3I12B", sections[Section.TEAMS, 0], start)
    return text_at(sections, name), skin, dye, rest


# ---- edits ----


def edit_csv(path, edit):
    with open(path, encoding="utf-8-sig", newline="") as file:
        rows = list(csv.DictReader(file))
    edit(rows)
    with open(path, "w", encoding="utf-8", newline="") as file:
        writer = csv.DictWriter(file, rows[0], delimiter=";")
        writer.writeheader()
        writer.writerows(rows)


def save_flat(path, size, color):
    path.parent.mkdir(parents=True, exist_ok=True)
    Image.new("RGB", size, color).save(path)


def near(pixels, color, tolerance=6):
    return np.abs(np.asarray(pixels, int) - color).max() <= tolerance


def edit_template(folder):
    def edit_players(rows):
        del rows[20:]
        rows[4].update(name="Ñandú Peña", number="77", hair="mohawk", trait="cannon", dye="#102030")

    def edit_stadiums(rows):
        rows.reverse()  # the number says which one it is, and not the order
        rows[-1].update(name="Moon Dome", grass="#3a8f8a")

    def edit_trophy(rows):
        rows[2]["radius_cm"] = "9,5"  # as a Spanish Excel writes it

    (folder / "mod.txt").write_text("Test mod\n", encoding="utf-8")
    edit_csv(folder / "players.csv", edit_players)
    edit_csv(folder / "stadiums.csv", edit_stadiums)
    edit_csv(folder / "trophy.csv", edit_trophy)
    save_flat(folder / "faces/MEX_striker.png", (600, 800), RED)
    save_flat(folder / "kits/MEX_home.png", (1024, 512), BLUE)
    save_flat(folder / "flags/BRA.png", (300, 200), RED)
    save_flat(folder / "ball.png", (512, 256), BLUE)
    save_flat(folder / "stadiums/2/board3.png", (512, 96), RED)


# ---- tests ----


def test_names(game):
    known = {
        "columns": {piece for column in all_columns() for piece in column.split("_")},
        "patterns": set(names.PATTERNS),
        "hair": set(game.hairstyles),
        "traits": set(game.traits),
        "celebrations": set(game.celebrations),
    }
    for kind, words in known.items():
        unknown = set(names.SPANISH[kind].values()) - words
        assert not unknown, f"{kind}: Spanish names for something that does not exist: {unknown}"
    file_words = set(names.SPANISH["files"].values())
    assert {*names.POSITIONS, *names.KITS, *layout.STADIUM_ZONES} <= file_words
    assert not {team.id.lower() for team in game.teams} & set(names.SPANISH["files"])


def all_columns():
    tables = names.TEAM_COLUMNS, names.PLAYER_COLUMNS, names.STADIUM_COLUMNS, names.TROPHY_COLUMNS
    return [column for table in (*tables, names.TROPHY_COLOR_COLUMNS) for column in table]


def test_template(folder, game):
    write_template(folder, game)
    assert len(ModFolder(folder).files_in("faces")) == 320
    expect_error("already has things", lambda: write_template(folder, game))
    for path in (folder / "faces").iterdir():  # two teams are enough, and faster
        if path.name[:3] not in ("MEX", "ARG"):
            path.unlink()
    _, sections = read_mod(pack_folder(ModFolder(folder), game))
    assert set(sections) == BASIC_SECTIONS, "a template nobody has edited should not bring any picture"
    assert player_of(sections, 0, 0)[0] == game.teams[0].players[0]["name"]


def test_edited(folder, disc, game):
    edit_template(folder)
    edited = iso.insert_mod(disc, pack_folder(ModFolder(folder), game))
    name, sections = read_mod(read_file(edited, iso.MOD_NAME))
    assert name == "Test mod"
    assert read_file(edited, b"GAME.ELF;1") == read_file(disc, b"GAME.ELF;1")
    pictures = {(Section.FACE, 4), (Section.KIT, 0), (Section.SHEET, 0), (Section.BALL, 0), (Section.PROPS, 1)}
    assert set(sections) == BASIC_SECTIONS | pictures | {(Section.GRASS, 0), (Section.TROPHY, 0)}

    player, skin, dye, rest = player_of(sections, 0, 4)
    assert (player, dye, rest[0]) == ("Ñandú Peña", 0x302010, 77)
    assert (game.hairstyles[rest[2]], game.traits[rest[3]]) == ("mohawk", "cannon")
    assert skin == RED[0] | RED[1] << 8 | RED[2] << 16, "the skin should come from the new face"
    assert player_of(sections, 15, 9)[0] == game.teams[15].players[9]["name"], "rows deleted stay as in the game"
    stadiums = struct.unpack("<4I", sections[Section.STADIUMS, 0])
    assert [text_at(sections, at) for at in stadiums] == ["Moon Dome", *game.stadium_names[1:]]
    points, _, _, *_ = struct.unpack_from("<3i5I", sections[Section.TROPHY, 0])
    assert points == len(game.trophy_profile)
    assert abs(struct.unpack_from("<f", sections[Section.TROPHY, 0], 32 + 2 * 12)[0] - 0.095) < 1e-6
    check_pictures(sections)
    return edited


def check_pictures(sections):
    face = sections[Section.FACE, 4]
    palette = np.frombuffer(face, np.uint8, 384).reshape(96, 4)
    assert near(palette[np.frombuffer(face, np.uint8, offset=384) - 160][:, :3], RED)
    kit = sections[Section.KIT, 0]
    palette = np.frombuffer(kit, np.uint8, 640).reshape(160, 4)
    texture = np.frombuffer(kit, np.uint8, 256 * 512, 640).reshape(256, 512)
    assert near(palette[texture[130:230, 60:90]][..., :3], BLUE), "the front of the shirt"
    assert not palette[texture[-1, -1], 3], "outside of the garments the game keeps its own colours"
    ball = sections[Section.BALL, 0]
    palette = swap_palette_groups(np.frombuffer(ball, np.uint8, 1024).reshape(256, 4))
    assert near(palette[np.frombuffer(ball, np.uint8, offset=1024)][:, :3], BLUE)
    props = sections[Section.PROPS, 1]
    palette = np.frombuffer(props, np.uint8, 2048).reshape(256, 8)
    x, y, width, height = layout.STADIUM_ZONES["board3"]
    atlas = np.frombuffer(props, np.uint8, offset=2048).reshape(256, 256)
    assert near(palette[atlas[y : y + height, x : x + width]][..., :3], RED)


def test_spanish(folder, edited, disc, game):
    """A folder with the old names, put in a disc that already has a mod."""
    folder.mkdir()
    (folder / "jugadores.csv").write_text(
        "id;puesto;nombre;numero;cara;piel;peinado;tinte;ritmo;tiro;pase;regate;defensa;fisico;tecnica;festejo\n"
        "ARG;ala1;Peña;8;3;#aabbcc;tupe;2;70;71;72;73;74;75;muro;avion\n",
        encoding="cp1252",
    )
    (folder / "trofeo_colores.csv").write_text("que,valor\nmanchas,#010203\nasas_color,#040506\nasas,no\n")
    save_flat(folder / "caras/ARG_ala1.png", (384, 512), RED)
    save_flat(folder / "caras/ARG_ala1_festejo.png", (384, 512), BLUE)
    save_flat(folder / "uniformes/USA_portero.png", (512, 256), BLUE)
    save_flat(folder / "estadios/4/letrero.png", (512, 96), BLUE)
    data = pack_folder(ModFolder(folder), game)
    replaced = iso.insert_mod(edited, data)
    assert replaced == iso.insert_mod(disc, data), "the old mod should leave no trace"

    _, sections = read_mod(read_file(replaced, iso.MOD_NAME))
    pictures = {(Section.FACE, 12), (Section.KIT, 15 * 3 + 2), (Section.PROPS, 3)}
    assert set(sections) == BASIC_SECTIONS | pictures | {(Section.TROPHY, 0)}
    assert len(sections[Section.FACE, 12]) == 384 + 2 * 21504, "both faces"
    name, skin, _, rest = player_of(sections, 1, 2)
    assert (name, skin, rest[6:]) == ("Peña", 0xCCBBAA, [70, 71, 72, 73, 74, 75])
    looks = game.hairstyles[rest[2]], game.traits[rest[3]], game.celebrations[rest[4]]
    assert looks == ("pompadour", "rock", "plane")
    _, handles, ball, _, _, handles_color, _, patches = struct.unpack_from("<3i5I", sections[Section.TROPHY, 0])
    assert (handles, ball, handles_color, patches) == (0, 1, 0x060504, 0x030201)


def expect_error(words, action):
    try:
        action()
    except ModError as error:
        assert words in str(error), f'expected "{words}" and it said: {error}'
    else:
        raise AssertionError(f'expected the error "{words}"')


def test_mistakes(folder, disc, game):
    header = ",".join(names.PLAYER_COLUMNS)
    player = "MEX,wing1,{},{},3,2,{},2,70,71,72,73,74,{},none,plane"

    def players(name="Ana", number=9, hair="buzz", physical=75, table_header=header):
        return "players.csv", f"{table_header}\n{player.format(name, number, hair, physical)}\n"

    trophy = "trophy.csv", "radius_cm,height_cm,part\n0,0,base\n{},5,{}\n"
    cases = (
        ("missing columns: physical", *players(table_header=header.replace("physical", "x"))),
        ('number: "100" should be a number from 1 to 99', *players(number=100)),
        ('physical: "inf" should be a number', *players(physical="inf")),
        ('hair: "beehive" does not exist. Options: quiff', *players(hair="beehive")),
        ("letters the game cannot draw: 猫", *players(name="猫")),
        ("is too long", *players(name="a" * 41)),
        ("the name is missing", *players(name="")),
        ("id and position do not change", "players.csv", players()[1].replace("wing1", "wing9")),
        ("it is there twice", "players.csv", players()[1] + player.format("Eva", 8, "buzz", 5) + "\n"),
        ("should have 16 rows and it has 1", "teams.csv", ",".join(names.TEAM_COLUMNS) + "\nMEX" + ",a" * 18 + "\n"),
        ("it has no rows", "stadiums.csv", "number,name,grass\n"),
        ('grass: "green" is not a colour', "stadiums.csv", "number,name,grass\n1,A,green\n2,B,\n3,C,\n4,D,\n"),
        ("should be there once each", "stadiums.csv", "number,name,grass\n1,A,\n1,B,\n3,C,\n4,D,\n"),
        ('"wide" is not a number', trophy[0], trophy[1].format("wide", "metal")),
        ("the radius goes from 0 to 30 cm", trophy[0], trophy[1].format(31, "metal")),
        ('"gold" does not exist. Options: base, metal', trophy[0], trophy[1].format(5, "gold")),
        ("that name belongs to nothing", "faces/MEX_wing9.png", ""),
        ("that name belongs to nothing", "stadiums/5/roof.png", ""),
        ("it cannot be read as an image", "faces/MEX_wing1.png", "not a picture"),
    )
    for number, (words, name, content) in enumerate(cases):
        path = folder / str(number) / name
        path.parent.mkdir(parents=True)
        path.write_text(content, encoding="utf-8")
        expect_error(words, lambda: pack_folder(ModFolder(folder / str(number)), game))

    empty = folder / "empty"
    empty.mkdir()
    Image.new("RGBA", (512, 256)).save(empty / "MEX_home.png")
    (empty / "kits").mkdir()
    shutil.move(empty / "MEX_home.png", empty / "kits")
    expect_error("nothing is painted inside the garments", lambda: pack_folder(ModFolder(empty), game))
    save_flat(empty / "uniformes/MEX_titular.png", (512, 256), RED)
    expect_error("are the same thing", lambda: ModFolder(empty))
    expect_error("does not exist", lambda: ModFolder(folder / "nowhere"))
    another = disc.replace(b"SOCCERFREAKS", b"ANOTHER GAME")
    expect_error("not one of Soccer Freaks", lambda: iso.insert_mod(another, b""))


def test_command(folder, disc):
    """The program from outside: it writes the new disc and refuses to write over the game."""
    program = [sys.executable, str(Path(__file__).parent), "pack", str(folder)]
    game_iso, output = folder.parent / "game.iso", folder.parent / "output.iso"
    game_iso.write_bytes(disc)
    done = subprocess.run([*program, game_iso, output], capture_output=True, text=True)
    assert done.returncode == 0 and "WARNING" not in done.stdout, done.stdout + done.stderr
    assert read_file(output.read_bytes(), iso.MOD_NAME)
    refused = subprocess.run([*program, game_iso, game_iso], capture_output=True, text=True)
    assert refused.returncode == 1 and "ERROR: the output must be another file" in refused.stderr
    assert game_iso.read_bytes() == disc


def main():
    game = Game()
    disc = tiny_iso(b"code" + game.body[0].tobytes())
    with tempfile.TemporaryDirectory() as temporary:
        work = Path(temporary)
        test_names(game)
        test_template(work / "template", game)
        edited = test_edited(work / "template", disc, game)
        test_spanish(work / "spanish", edited, disc, game)
        test_mistakes(work / "mistakes", disc, game)
        test_command(work / "spanish", disc)
    print("modkit: all tests passed")


if __name__ == "__main__":
    main()
