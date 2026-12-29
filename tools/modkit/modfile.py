"""The container of a mod, MOD.BIN. src/mod.c reads it and docs/MODS.md describes it."""
import struct
import zlib
from enum import IntEnum

MAGIC = b"SFMD"
VERSION = 2
MAX_SIZE = 16 << 20
ALIGNMENT = 64
HEADER_SIZE = 64
SECTION_SIZE = 16


class Section(IntEnum):
    TEXT = 1
    TEAMS = 2
    STADIUMS = 3
    FACE = 4
    KIT = 5
    BALL = 6
    PROPS = 7
    GRASS = 8
    TROPHY = 9
    SHEET = 10


class ModFile:
    def __init__(self):
        self.sections = []
        self.text = bytearray()

    def add(self, kind, index, data):
        self.sections.append((kind, index, data))

    def add_text(self, text):
        """Returns where it starts, which is how the other sections name it."""
        start = len(self.text)
        self.text += text.encode() + b"\0"
        return start

    def count(self, kind):
        return sum(section[0] == kind for section in self.sections)

    def to_bytes(self, name, body_checksum):
        sections = [(Section.TEXT, 0, bytes(self.text)), *self.sections]
        start = HEADER_SIZE + SECTION_SIZE * len(sections)
        table, body = bytearray(), bytearray()
        for kind, index, data in sections:
            body += bytes(-(start + len(body)) % ALIGNMENT)
            table += struct.pack("<4I", kind, index, start + len(body), len(data))
            body += data
        body += bytes(-(start + len(body)) % ALIGNMENT)
        content = bytes(table + body)
        header = struct.pack(
            "<4s5I32s8x", MAGIC, VERSION, HEADER_SIZE + len(content), zlib.crc32(content), len(sections), body_checksum,
            name.encode(),
        )  # fmt: skip
        return header + content
