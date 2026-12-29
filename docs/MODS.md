# Mods

A mod changes faces, kits, names, ratings, flags, ball, stadiums and trophy without compiling the game. It is one file,
`MOD.BIN`, in the root of the disc. The game turns it on and off in Options > MOD, and ignores it if it is damaged.

## Making one

It needs Python 3.10 or later with numpy, Pillow and scipy, and an ISO of the game.

```sh
python tools/modkit template my-mod
python tools/modkit pack my-mod "Soccer Freaks.iso" "My mod.iso"
```

`template` writes a folder with everything the game has today. Edit what you like and leave or delete the rest: `pack`
compares each picture with the one of the game and only takes the ones that changed. The ISO of the game is never
touched. An ISO that already had a mod gets the new one in its place.

If something is wrong, `pack` says which file, row and column, and writes nothing.

## The folder

`README.txt`, inside the template, explains each file to whoever draws, in English and Spanish.

| File | Size in the game | What it is |
|---|---|---|
| `mod.txt` | | First line: name of the mod, up to 24 characters |
| `teams.csv` | | Names in three languages, code, colours and pattern of both kits. Always 16 rows |
| `players.csv` | | Name, number, looks and ratings. Rows can be missing |
| `faces/MEX_striker.png` | 128x128 | Portrait, 3 to 4. `MEX_striker_celebration.png` is optional |
| `kits/MEX_home.png`, `_away`, `_keeper` | 512x256 | Clothes unrolled as in `guides/kit.png`. Transparent: as in the game |
| `flags/MEX.png` | 64x44 | A flat flag; the program waves it |
| `ball.png` | 128x64 | The ball unrolled like a map of the world |
| `stadiums.csv` | | Name and colour of the grass |
| `stadiums/1/board1.png`... | see `layout.py` | Advertising boards, sign, frieze, screen, stairs, boxes, wall, roof and seats |
| `trophy.csv` | | Outline of the cup from the bottom up: radius and height in centimetres |
| `trophy_colors.csv` | | Colours of the cup, and whether it has handles and a ball |

The name of a file says who it replaces: `MEX` is always the first team, even if the mod gives it another name. The
positions are `keeper`, `sweeper`, `centreback`, `wing1`, `wing2`, `midfielder`, `striker` and `bench1` to `bench3`.

Pictures can have any size. Tables can use commas or semicolons, in UTF-8 or as Excel saves them.

Colours are written `#1a2b3c`. In `players.csv`, `skin` and `dye` also take the number of a colour of the game, and
`skin` can be `auto`: the tone of the new face. In `teams.csv`, a colour left as it was, empty or `auto` comes from the
kit picture, if there is one.

The first mods were made with Spanish names (`jugadores.csv`, `caras/MEX_pivote.png`, `rayas`). They still work, and
both languages can be mixed. The table is `SPANISH` in `tools/modkit/names.py`.

## Limits

| What | Limit |
|---|---|
| `MOD.BIN` | 16 MB. All 320 faces and 48 kits fit |
| Names | 40 bytes in UTF-8 (an accented letter takes 2), and only letters the font of the game has |
| Team code | 6 bytes |
| Numbers and ratings | 1 to 99 |
| A face | 96 colours, shared with its celebrating face |
| A kit | the colours the rest of the body leaves free, about 115 |
| Pictures of a stadium | 256 colours, shared with the rest of its texture |
| Flags | 256 colours, shared with the menu |
| Trophy | 2 to 24 points, radius up to 30 cm, height up to 80 cm |

The two special teams (legends and stars) cannot be changed.

## MOD.BIN

Version 2. Little endian. `tools/modkit/modfile.py` writes it and `src/mod.c` reads it, trusting nothing.

Header, 64 bytes:

| Offset | Type | Field |
|---|---|---|
| 0 | char[4] | `SFMD` |
| 4 | u32 | Version, 2 |
| 8 | u32 | Size of the file |
| 12 | u32 | CRC-32 from byte 64 to the end |
| 16 | u32 | Number of sections, up to 400 |
| 20 | u32 | CRC-32 of the body texture (`T_BODY0`) the kits were made for. If it is another, the game ignores the kits |
| 24 | char[32] | Name, UTF-8, ending in 0 |
| 56 | u32[2] | 0 |

Then one entry of 16 bytes per section: kind, index, offset from the start of the file, size. All are u32. The data of
each section starts at a multiple of 64. Only the first three kinds are always there.

| Kind | Section | Index | Bytes | Data |
|---|---|---|---|---|
| 1 | Text | 0 | any | Strings in UTF-8, each ending in 0. The others name them by their offset here |
| 2 | Teams | 0 | 16 x 308 | See below |
| 3 | Stadiums | 0 | 16 | u32[4]: names |
| 4 | Face | team x 10 + position | 21888 or 43392 | Palette of 96 colours for entries 160 to 255, then 128x128, 64x64 and 32x32. The large one has the celebrating face after, at the three sizes |
| 5 | Kit | team x 3 + 0 home, 1 away, 2 keeper | 172672 | Palette of 160 (alpha 0: the game fills it in), then 512x256, 256x128 and 128x64 |
| 6 | Ball | 0 | 9216 | Palette of 256, then 128x64 |
| 7 | Stadium texture | stadium | 67584 | 256 entries of 8 bytes (r, g, b, amount of each team's colour, light, 0, 0), then 256x256 |
| 8 | Grass | stadium | 64 | Palette of 16 |
| 9 | Trophy | 0 | 320 | See below |
| 10 | Menu sheet | 0 | 66560 | Palette of 256, then 256x256. It has the flags |

Palettes are r, g, b, a with 128 as opaque. The ones of ball and menu sheet are in the order of the GS (CSM1), with the
two middle groups of 8 swapped in every 32 colours. Pixels are one byte.

A team, 308 bytes. Colours are u32 `0xBBGGRR`:

| Offset | Type | Field |
|---|---|---|
| 0 | u32[3] | Names in Spanish, English and Portuguese |
| 12 | u32 | Code |
| 16 | u32[6] | Home colours: shirt, sleeve, shorts, socks, trim, keeper |
| 40 | u32[6] | Away colours |
| 64 | u8[2] | Home and away pattern: 0 plain, 1 stripes, 2 hoops, 3 sash, 4 checks |
| 66 | u8[2] | 0 |
| 68 | 10 x 24 | Players, in the order of `src/teams.c` |

A player, 24 bytes:

| Offset | Type | Field |
|---|---|---|
| 0 | u32 | Name |
| 4 | u32 | Skin colour |
| 8 | u32 | Hair colour |
| 12 | u8[5] | Number, face, hair, trait, celebration |
| 17 | u8 | 0 |
| 18 | u8[6] | Pace, shot, pass, dribble, defence, physical |

The trophy, 320 bytes:

| Offset | Type | Field |
|---|---|---|
| 0 | i32 | Points in the outline |
| 4 | i32[2] | Handles, ball: 0 or 1 |
| 12 | u32[5] | Colours: metal, base, handles, ball, patches of the ball |
| 32 | float[24][3] | Radius and height in metres, and 1 metal or 0 base |

## Working on modkit

It reads names, colours and textures from the sources and assets of the repository it is in, so the template follows
the game. Sizes and places inside the textures are in `tools/modkit/layout.py`.

```sh
python tools/modkit/test_modkit.py
```

If the format changes, change `VERSION` in `tools/modkit/modfile.py` and `MOD_VERSION` in `src/mod.h` together.
