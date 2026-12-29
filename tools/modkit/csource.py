"""Reads constants and tables from the C sources, whatever their line breaks, comments and helper macros."""
import re

COMMENT_OR_STRING = re.compile(r'"(?:[^"\\]|\\.)*"|/\*.*?\*/|//[^\n]*', re.S)
STRING_ESCAPE = re.compile(rb"\\(?:([0-7]{1,3})|x([0-9a-fA-F]{2})|(.))")
TOKEN = re.compile(
    r"""(?P<string>"(?:[^"\\]|\\.)*")
      | (?P<designator>\[\s*\w+\s*\]\s*= | \.[A-Za-z_]\w*\s*=)
      | (?P<macro>[A-Za-z_]\w*(?=\s*\())
      | (?P<value>-?[\w.]+)
      | (?P<open>\{)
      | (?P<close>\})
      | (?P<comma>,)""",
    re.X,
)
ARRAY = re.compile(r"\b(\w+)\s*(?:\[[^\]]*\]\s*)+=\s*(?=\{)")


def strip_comments(source):
    return COMMENT_OR_STRING.sub(lambda match: match[0] if match[0].startswith('"') else " ", source)


def string_bytes(literal):
    def unescape(match):
        octal, hexadecimal, character = match.groups()
        if octal:
            return bytes([int(octal, 8)])
        return bytes([int(hexadecimal, 16)]) if hexadecimal else character

    return STRING_ESCAPE.sub(unescape, literal[1:-1].encode())


def flat_values(source, start):
    """Every value of the initializer that opens at start, in order and without braces. Macros give their arguments."""
    values, depth, previous = [], 0, None
    for token in TOKEN.finditer(source, start):
        kind = token.lastgroup
        if kind == "string" and previous == "string":  # "a" "b" is one string in C
            values[-1] += string_bytes(token[0])
        elif kind == "string":
            values.append(string_bytes(token[0]))
        elif kind == "value":
            values.append(token[0])
        depth += (kind == "open") - (kind == "close")
        if depth == 0:
            break
        previous = kind
    return [value.decode() if isinstance(value, bytes) else value for value in values]


def arrays(source):
    """(name, values) of each array with an initializer. source has no comments."""
    return [(match[1], flat_values(source, match.end())) for match in ARRAY.finditer(source)]


def number_rows(source, width):
    """Tables inside any initializer made only of {numbers}, width in each row and at least three rows."""
    row = r"\{\s*" + r"\s*,\s*".join([r"(?:\d+\.?\d*|\.\d+)[fF]?"] * width) + r"\s*,?\s*\}"
    tables = re.findall(rf"{row}(?:\s*,\s*{row}){{2,}}", source)
    return [
        [tuple(float(value.rstrip("fF ")) for value in body.split(",") if value.strip()) for body in bodies]
        for bodies in (re.findall(r"\{([^{}]*)\}", table) for table in tables)
    ]


def enums(source):
    """The names of each enum, in order."""
    bodies = re.findall(r"\benum\s*\w*\s*\{([^}]*)\}", source)
    return [[item.split("=")[0].strip() for item in body.split(",") if item.strip()] for body in bodies]


def without_prefix(name):
    return name.partition("_")[2]


def index_in(names, token):
    """token: a number, one of the names, or one of them without its prefix. None if it is not there."""
    if token.isdigit():
        return int(token)
    if token in names:
        return names.index(token)
    short_names = [without_prefix(name) for name in names]
    return short_names.index(token) if token in short_names else None
