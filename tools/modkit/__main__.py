#!/usr/bin/env python3
"""Makes mods of Soccer Freaks: faces, kits, names, flags, ball, stadiums and trophy, without compiling the game.

    python tools/modkit template <folder>                      writes a folder with what the game has today, to edit
    python tools/modkit pack <folder> <game.iso> <output.iso>  checks the folder and writes a new ISO with it inside

Needs numpy, Pillow and scipy. docs/MODS.md explains the folder and the format of MOD.BIN.
"""
import argparse
import os
import sys
from pathlib import Path

from errors import ModError, require
from folder import ModFolder
from game import Game
from iso import insert_mod
from pack import pack_folder
from template import write_template


def pack_into_iso(folder, base, output):
    require(base.is_file(), f"cannot find the ISO of the game: {base}")
    same_file = output.exists() and os.path.samefile(base, output)
    require(not same_file, "the output must be another file: the ISO of the game is not touched")
    iso = base.read_bytes()
    game = Game()
    mod = pack_folder(ModFolder(folder), game)
    if game.body[0].tobytes() not in iso:
        print("WARNING: this ISO was made with other models; the game will ignore the kits of the mod")
    output.write_bytes(insert_mod(iso, mod))
    print("ready:", output)


def parse_arguments():
    parser = argparse.ArgumentParser(
        prog="modkit", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    commands = parser.add_subparsers(dest="command", required=True)
    template = commands.add_parser("template", help="write a folder ready to edit")
    template.add_argument("folder", type=Path)
    pack = commands.add_parser("pack", help="put a folder inside a copy of the game")
    pack.add_argument("folder", type=Path)
    pack.add_argument("game_iso", type=Path)
    pack.add_argument("output_iso", type=Path)
    return parser.parse_args()


def main():
    arguments = parse_arguments()
    sys.stdout.reconfigure(errors="replace")  # a console without some letter of a name should not stop the work
    try:
        if arguments.command == "template":
            write_template(arguments.folder, Game())
            print("template ready in", arguments.folder)
        else:
            pack_into_iso(arguments.folder, arguments.game_iso, arguments.output_iso)
    except (ModError, OSError) as error:
        sys.exit(f"ERROR: {error}")


if __name__ == "__main__":
    main()
