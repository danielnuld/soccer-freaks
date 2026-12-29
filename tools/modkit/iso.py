"""Puts MOD.BIN in the root of an ISO of the game."""
import struct

from errors import require

SECTOR = 2048
VOLUME_DESCRIPTOR = 16 * SECTOR
VOLUME_NAME = slice(VOLUME_DESCRIPTOR + 40, VOLUME_DESCRIPTOR + 72)
VOLUME_SECTORS = VOLUME_DESCRIPTOR + 80
ROOT_RECORD = VOLUME_DESCRIPTOR + 156
MOD_NAME = b"MOD.BIN;1"


def both_endian(value):
    return struct.pack("<I", value) + struct.pack(">I", value)


def record_extent(record):
    """(first sector, bytes) of a directory record."""
    return struct.unpack_from("<I", record, 2)[0], struct.unpack_from("<I", record, 10)[0]


def record_name(record):
    return record[33 : 33 + record[32]]


def make_record(name, sector, size, like):
    """A record with the date, flags and volume of another one."""
    length = 33 + len(name)
    assert length % 2 == 0, "ISO 9660 wants records of even length"
    return bytes([length, 0]) + both_endian(sector) + both_endian(size) + like[18:32] + bytes([len(name)]) + name


def root_records(iso):
    is_game = iso[VOLUME_DESCRIPTOR + 1 : VOLUME_DESCRIPTOR + 6] == b"CD001" and b"SOCCERFREAKS" in iso[VOLUME_NAME]
    require(is_game, "the ISO is not one of Soccer Freaks")
    sector, size = record_extent(iso[ROOT_RECORD : ROOT_RECORD + 34])
    require(size == SECTOR, "the root folder of the ISO is not as expected: it should take one sector")
    records, at, end = [], sector * SECTOR, sector * SECTOR + size
    while at < end and iso[at]:
        records.append(bytes(iso[at : at + iso[at]]))
        at += iso[at]
    return records


def sectors_of(size):
    return (size + SECTOR - 1) // SECTOR


def insert_mod(iso, mod):
    """Returns the ISO with the mod at its end, in place of the one it had."""
    records = root_records(iso)
    old = [record for record in records if record_name(record) == MOD_NAME]
    records = [record for record in records if record_name(record) != MOD_NAME]
    start = record_extent(old[0])[0] if old else sectors_of(len(iso))
    ends = [sector + sectors_of(size) for sector, size in map(record_extent, records)]
    require(max(ends) <= start, "the ISO has files after its old mod: use the original one of the game")

    boot = [record for record in records if record_name(record).startswith(b"SYSTEM.CNF")]
    require(boot, "the ISO has no SYSTEM.CNF")
    here_and_parent, files = records[:2], records[2:]
    files.append(make_record(MOD_NAME, start, len(mod), like=boot[0]))
    folder = b"".join(here_and_parent + sorted(files, key=record_name))
    require(len(folder) <= SECTOR, "there is no room for another file in the root folder of the ISO")

    output = bytearray(iso[: start * SECTOR].ljust(start * SECTOR, b"\0"))
    root = record_extent(iso[ROOT_RECORD : ROOT_RECORD + 34])[0] * SECTOR
    output[root : root + SECTOR] = folder.ljust(SECTOR, b"\0")
    output += mod.ljust(sectors_of(len(mod)) * SECTOR, b"\0")
    output[VOLUME_SECTORS : VOLUME_SECTORS + 8] = both_endian(len(output) // SECTOR)
    return bytes(output)
