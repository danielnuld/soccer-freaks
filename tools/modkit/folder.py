"""Reads a mod folder: files and tables by their English name, whatever language they are written in."""
import csv
import io
import re
from pathlib import Path

from errors import require
from images import fit, open_image, same_picture
from names import english

SYSTEM_FILES = ("thumbs.db", "desktop.ini", ".ds_store")


class ModFolder:
    def __init__(self, root):
        self.root = Path(root)
        require(self.root.is_dir(), f"the folder {root} does not exist")
        self.files = {}  # English name -> name on disk, with / and relative to the folder
        for path in sorted(self.root.rglob("*")):
            if path.is_file() and path.name.lower() not in SYSTEM_FILES:
                self.add(path.relative_to(self.root))

    def add(self, path):
        folders = [english("files", part) for part in path.parts[:-1]]
        name = "/".join([*folders, english("files", path.stem) + path.suffix.lower()])
        require(name not in self.files, f"{self.files.get(name)} and {path.as_posix()} are the same thing: leave one")
        self.files[name] = path.as_posix()

    def __contains__(self, name):
        return name.lower() in self.files

    def path(self, name):
        return self.root / self.files[name.lower()]

    def files_in(self, folder):
        """English name without the folder -> name on disk."""
        return {name[len(folder) + 1 :]: path for name, path in self.files.items() if name.startswith(folder + "/")}

    def read_text(self, name):
        """UTF-8, or what Excel saves in Windows."""
        data = self.path(name).read_bytes()
        try:
            return data.decode("utf-8-sig")
        except UnicodeDecodeError:
            return data.decode("cp1252", "replace")

    def read_table(self, name, columns, rows=None):
        """The rows of a CSV with commas or semicolons, as dictionaries by English column."""
        text = self.read_text(name)
        first_line = text.partition("\n")[0]
        delimiter = ";" if first_line.count(";") > first_line.count(",") else ","
        table = []
        for row in csv.DictReader(io.StringIO(text), delimiter=delimiter):
            row.pop(None, None)  # cells beyond the last column
            row = {english("columns", column): (value or "").strip() for column, value in row.items()}
            if any(row.values()):
                table.append(row)
        require(table, f"{name}: it has no rows")
        missing = [column for column in columns if column not in table[0]]
        require(not missing, f"{name}: missing columns: {', '.join(missing)}")
        require(rows is None or len(table) == rows, f"{name}: it should have {rows} rows and it has {len(table)}")
        return table

    def changed_image(self, name, size, original):
        """The picture in that size as RGBA, or None if it is missing or is still the one of the template.

        original: function that paints the one of the template.
        """
        if name not in self:
            return None
        image = open_image(self.path(name))
        return None if same_picture(image, original()) else fit(image, *size)


# ---- values of the tables. where: how to call the cell in the messages ----


def choice(kind, options, value, where):
    """The place of value in options, which are in English."""
    word = english(kind, value)
    require(word in options, f'{where}: "{value}" does not exist. Options: {", ".join(options)}')
    return options.index(word)


def color(value, where):
    word = value if value.startswith("#") else "#" + value
    require(re.fullmatch(r"#[0-9a-fA-F]{6}", word), f'{where}: "{value}" is not a colour like #1a2b3c')
    return word.lower()


def number(value, where):
    """Decimals can have a point or, as in a Spanish Excel, a comma."""
    require(re.fullmatch(r"[+-]?(\d+([.,]\d*)?|[.,]\d+)", value), f'{where}: "{value}" is not a number')
    return float(value.replace(",", "."))


def whole_number(value, low, high, where):
    valid = re.fullmatch(r"\d+([.,]\d*)?", value) and low <= int(number(value, where)) <= high
    require(valid, f'{where}: "{value}" should be a number from {low} to {high}')
    return int(number(value, where))
