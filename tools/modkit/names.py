"""The words of a mod folder: names of files, columns and values, and the Spanish ones the first mods used."""

GARMENTS = ("shirt", "sleeve", "shorts", "socks", "trim", "keeper")
PATTERNS = ("plain", "stripes", "hoops", "sash", "checks")
STATS = ("pace", "shot", "pass", "dribble", "defence", "physical")
KITS = ("home", "away", "keeper")
HOME, AWAY, KEEPER = range(3)
KIT_PREFIXES = ("", "away_")  # of the columns with the colours of each kit

# In the order of the squads in src/teams.c.
POSITIONS = (
    "keeper", "sweeper", "wing1", "wing2", "striker", "centreback", "midfielder", "bench1", "bench2", "bench3"
)  # fmt: skip

TEAM_COLUMNS = (
    "id", "name_es", "name_en", "name_pt", "code",
    *GARMENTS, "pattern",
    *("away_" + garment for garment in GARMENTS), "away_pattern",
)  # fmt: skip
PLAYER_COLUMNS = (
    "id", "position", "name", "number", "face", "skin", "hair", "dye", *STATS, "trait", "celebration"
)  # fmt: skip
STADIUM_COLUMNS = ("number", "name", "grass")
TROPHY_COLUMNS = ("radius_cm", "height_cm", "part")
TROPHY_COLOR_COLUMNS = ("item", "value")
TROPHY_PARTS = ("base", "metal")
NO_YES = ("no", "yes")

# Spanish -> English, by where the word appears. Words made of several (alt_camisa) are translated piece by piece.
SPANISH = {
    "files": {
        "equipos": "teams", "jugadores": "players", "estadios": "stadiums", "trofeo": "trophy", "colores": "colors",
        "balon": "ball", "caras": "faces", "uniformes": "kits", "banderas": "flags", "guias": "guides",
        "leeme": "readme", "cara": "face", "uniforme": "kit", "festejo": "celebration",
        "titular": "home", "alterno": "away", "portero": "keeper",
        "cierre": "sweeper", "ala1": "wing1", "ala2": "wing2", "pivote": "striker", "central": "centreback",
        "medio": "midfielder", "banca1": "bench1", "banca2": "bench2", "banca3": "bench3",
        "valla1": "board1", "valla2": "board2", "valla3": "board3", "valla4": "board4", "valla5": "board5",
        "valla6": "board6", "letrero": "sign", "friso": "frieze", "pantalla": "screen", "escalera": "stairs",
        "palcos": "boxes", "muro": "wall", "techo": "roof", "butacas": "seats",
    },
    "columns": {
        "nombre": "name", "siglas": "code", "alt": "away",
        "camisa": "shirt", "manga": "sleeve", "pantalon": "shorts", "media": "socks", "vivo": "trim",
        "portero": "keeper", "patron": "pattern",
        "puesto": "position", "numero": "number", "cara": "face", "piel": "skin", "peinado": "hair", "tinte": "dye",
        "ritmo": "pace", "tiro": "shot", "pase": "pass", "regate": "dribble", "defensa": "defence",
        "fisico": "physical", "tecnica": "trait", "festejo": "celebration",
        "pasto": "grass", "radio": "radius", "altura": "height", "parte": "part", "que": "item", "valor": "value",
    },
    "patterns": {"liso": "plain", "rayas": "stripes", "franjas": "hoops", "banda": "sash", "cuadros": "checks"},
    "hair": {
        "copete": "quiff", "rapado": "buzz", "melena": "long", "rizos": "curls", "calvo": "bald", "cresta": "mohawk",
        "coleta": "ponytail", "trenzas": "braids", "chino": "wavy", "tupe": "pompadour", "flequillo": "fringe",
    },
    "traits": {
        "ninguna": "none", "rosca": "curler", "canon": "cannon", "veloz": "speedster", "mago": "magician",
        "muro": "rock", "aereo": "aerial", "pase": "passer", "pared": "brick_wall",
    },
    "celebrations": {
        "siuu": "siu", "avion": "plane", "rodillas": "knees", "baile": "dance", "loto": "lotus", "silencio": "hush",
        "cielo": "sky", "camiseta": "shirt", "paz": "peace", "rueda": "china", "pan": "bread", "aro": "ring",
        "patada": "kicks", "prisma": "binoculars",
    },
    "trophy": {"asas": "handles", "balon": "ball", "manchas": "patches", "si": "yes", "sí": "yes"},
}  # fmt: skip


def english(kind, word):
    """The word as this program knows it: lower case, and translated if it is one of the Spanish names."""
    aliases = SPANISH.get(kind, {})
    return "_".join(aliases.get(piece, piece) for piece in word.strip().lower().split("_"))
