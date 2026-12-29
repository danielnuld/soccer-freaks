/* The teams, kits that can be told apart, and the cup. The players are real, with the numbers they wore in official
   tournaments; their ratings are our own opinion. */
#include "teams.h"
#include <string.h>

/* ---- colours of skin and hair. A mod writes its own ones after these ---- */

/* From light to dark. */
unsigned SKIN_COLORS[SKIN_TONES + COUNTRIES * SQUAD_SIZE] = {RGB(0xf1c39c), RGB(0xecbb90), RGB(0xe2ab82),
                                                             RGB(0xc98a5c), RGB(0xab7048), RGB(0x8a5636),
                                                             RGB(0x74462c), RGB(0x5f3a24)};

enum {
    DYE_SOOT,
    DYE_DARK_BROWN,
    DYE_GOLDEN,
    DYE_JET,
    DYE_BLOND,
    DYE_AUBURN,
    DYE_GINGER,
    DYE_RED,
    DYE_WHITE,
    DYE_MAHOGANY,
    DYE_ESPRESSO,
    DYE_BLACK,
    DYE_CHESTNUT,
    DYE_LIGHT_BROWN,
    DYE_CHARCOAL,
    DYE_SANDY
};

unsigned HAIR_COLORS[HAIR_DYES + COUNTRIES * SQUAD_SIZE] = {
    [DYE_SOOT] = RGB(0x1f1719),     [DYE_DARK_BROWN] = RGB(0x38231a),  [DYE_GOLDEN] = RGB(0xd2a85c),
    [DYE_JET] = RGB(0x15141a),      [DYE_BLOND] = RGB(0xe2c88c),       [DYE_AUBURN] = RGB(0x7c3320),
    [DYE_GINGER] = RGB(0xa65a2c),   [DYE_RED] = RGB(0x8a3018),         [DYE_WHITE] = RGB(0xd8d4cf),
    [DYE_MAHOGANY] = RGB(0x5e2a18), [DYE_ESPRESSO] = RGB(0x2a1c16),    [DYE_BLACK] = RGB(0x17131c),
    [DYE_CHESTNUT] = RGB(0x4a2c1a), [DYE_LIGHT_BROWN] = RGB(0x74492c), [DYE_CHARCOAL] = RGB(0x2c2a2e),
    [DYE_SANDY] = RGB(0xc9a06a)};

/* ---- teams ----
   Each team: its name in the three languages and its code; then shirt, sleeve, shorts, socks, trim and goalkeeper
   colours, pattern and place in the flag sheet; then the squad.

   PLAYER columns:
     name, number
     face         index of the face texture, below FACES
     hair         HAIR_*
     skin         0 the lightest .. 7 the darkest
     dye          DYE_*, the hair colour
     six ratings  pace, shot, pass, dribble, defence, physical; for a goalkeeper: diving, handling, kicking,
                  reflexes, positioning, physical. 1..99
     trait        TRAIT_*, what they do better than their ratings say
     celebration  CEL_*, their favourite

   Order of the squad: goalkeeper, sweeper, left wing, right wing, striker, centre back, midfielder, and the bench. */
#define PLAYER(name, number, face, hair, skin, dye, r0, r1, r2, r3, r4, r5, trait, celebration)                        \
    {                                                                                                                  \
        name, number, face, skin, HAIR_##hair, DYE_##dye, {r0, r1, r2, r3, r4, r5}, TRAIT_##trait, CEL_##celebration   \
    }

/* clang-format off */
TeamInfo TEAMS[TEAMS_COUNT] = {
    {{"México", "Mexico", "México"}, "MEX",
     RGB(0x0b7a4b), RGB(0x0b7a4b), RGB(0xf5f5f2), RGB(0xc8202f), RGB(0xffffff), RGB(0xff8a1f), PATTERN_PLAIN, 0, {
    PLAYER("Guillermo Ochoa",    13,  8, WAVY,      2, CHESTNUT,    82, 77, 72, 86, 78, 70, BRICK_WALL, PLANE),
    PLAYER("Edson Álvarez",       4,  8, BUZZ,      4, BLACK,       68, 60, 75, 68, 82, 82, ROCK,       KICKS),
    PLAYER("Hirving Lozano",     22,  8, POMPADOUR, 3, BLACK,       88, 79, 74, 83, 42, 68, SPEEDSTER,  DANCE),
    PLAYER("Orbelín Pineda",     17, 15, QUIFF,     3, BLACK,       76, 70, 77, 80, 62, 66, PASSER,     LOTUS),
    PLAYER("Raúl Jiménez",        9, 12, QUIFF,     3, BLACK,       72, 83, 74, 78, 44, 79, AERIAL,     CHOUCHA),
    PLAYER("César Montes",        3,  8, POMPADOUR, 2, BLACK,       66, 48, 66, 58, 80, 83, ROCK,       CHOUCHA),
    PLAYER("Luis Chávez",        24, 10, QUIFF,     3, BLACK,       70, 80, 79, 74, 68, 72, CURLER,     SHIRT),
    PLAYER("Johan Vásquez",       5,  8, MOHAWK,    2, CHESTNUT,    70, 46, 68, 60, 80, 80, ROCK,       SKY),
    PLAYER("Luis Romo",           7, 10, QUIFF,     3, BLACK,       68, 70, 76, 72, 74, 76, PASSER,     CHINA),
    PLAYER("Santiago Giménez",   11,  8, POMPADOUR, 2, CHESTNUT,    77, 82, 66, 74, 36, 78, CANNON,     DANCE),
    }},
    {{"Argentina", "Argentina", "Argentina"}, "ARG",
     RGB(0xf6f8fb), RGB(0xf6f8fb), RGB(0x1a2038), RGB(0xf6f8fb), RGB(0x74b9e8), RGB(0x2fb56a), PATTERN_STRIPES, 1, {
    PLAYER("Emiliano Martínez",  23, 12, BUZZ,      1, CHESTNUT,    87, 84, 80, 90, 86, 86, BRICK_WALL, DANCE),
    PLAYER("Cristian Romero",    13, 10, BUZZ,      2, BLACK,       77, 50, 72, 66, 89, 87, ROCK,       SKY),
    PLAYER("Julián Álvarez",      9,  6, FRINGE,    1, CHESTNUT,    84, 86, 81, 85, 56, 78, SPEEDSTER,  HUSH),
    PLAYER("Ángel Di María",     11, 22, BUZZ,      2, BLACK,       80, 82, 86, 88, 46, 62, CURLER,     PLANE),
    PLAYER("Lionel Messi",       10, 12, QUIFF,     1, MAHOGANY,    78, 90, 92, 95, 34, 62, MAGICIAN,   SKY),
    PLAYER("Nicolás Otamendi",   19, 12, MOHAWK,    2, BLACK,       62, 56, 70, 62, 86, 85, AERIAL,     KNEES),
    PLAYER("Enzo Fernández",     24,  8, BUZZ,      2, CHESTNUT,    72, 78, 88, 82, 78, 77, PASSER,     ENZO),
    PLAYER("Nicolás Tagliafico",  3,  8, BUZZ,      1, CHESTNUT,    78, 60, 74, 72, 82, 78, NONE,       PEACE),
    PLAYER("A. Mac Allister",    20, 13, QUIFF,     0, GINGER,      72, 80, 87, 84, 78, 78, PASSER,     SHIRT),
    PLAYER("Rodrigo De Paul",     7, 10, MOHAWK,    2, BLACK,       76, 76, 84, 82, 77, 82, PASSER,     BREAD),
    }},
    {{"Brasil", "Brazil", "Brasil"}, "BRA",
     RGB(0xffd91a), RGB(0xffd91a), RGB(0x2350b5), RGB(0xffffff), RGB(0x12924a), RGB(0x8f9bb0), PATTERN_PLAIN, 2, {
    PLAYER("Alisson",             1, 12, QUIFF,     1, CHESTNUT,    88, 86, 86, 90, 90, 86, BRICK_WALL, DANCE),
    PLAYER("Marquinhos",          4,  8, BUZZ,      3, BLACK,       78, 50, 76, 68, 88, 79, ROCK,       RING),
    PLAYER("Vinícius",            7, 15, BUZZ,      6, BLACK,       95, 85, 81, 92, 32, 70, SPEEDSTER,  DANCE),
    PLAYER("Rodrygo",            21, 15, MOHAWK,    5, BLACK,       88, 82, 80, 87, 42, 64, SPEEDSTER,  CHOUCHA),
    PLAYER("Neymar",             10, 15, MOHAWK,    3, CHESTNUT,    80, 85, 87, 93, 34, 60, MAGICIAN,   BREAD),
    PLAYER("Éder Militão",        3, 16, BUZZ,      4, BLACK,       86, 50, 70, 68, 87, 83, ROCK,       ENZO),
    PLAYER("Casemiro",            5, 10, POMPADOUR, 3, BLACK,       60, 74, 76, 72, 86, 87, AERIAL,     SIU),
    PLAYER("Danilo",             13, 10, BUZZ,      4, BLACK,       72, 58, 76, 70, 81, 79, NONE,       LOTUS),
    PLAYER("Lucas Paquetá",      20, 15, CURLS,     2, CHESTNUT,    74, 77, 83, 86, 68, 76, MAGICIAN,   CHOUCHA),
    PLAYER("Bruno Guimarães",     8, 10, QUIFF,     2, BLACK,       68, 73, 86, 83, 81, 82, PASSER,     ENZO),
    }},
    {{"Francia", "France", "França"}, "FRA",
     RGB(0x2346b8), RGB(0x2346b8), RGB(0xf6f6f2), RGB(0xd42a36), RGB(0xffffff), RGB(0xf2d330), PATTERN_HOOPS, 3, {
    PLAYER("Mike Maignan",       16, 17, BUZZ,      6, BLACK,       88, 86, 88, 90, 87, 85, BRICK_WALL, PEACE),
    PLAYER("Dayot Upamecano",     4, 18, BUZZ,      6, BLACK,       82, 44, 74, 68, 85, 89, ROCK,       CHINA),
    PLAYER("Antoine Griezmann",   7, 11, POMPADOUR, 1, GOLDEN,      74, 84, 88, 86, 58, 71, CURLER,     ENZO),
    PLAYER("Ousmane Dembélé",    11, 15, BUZZ,      6, BLACK,       92, 84, 85, 92, 40, 62, MAGICIAN,   LOTUS),
    PLAYER("Kylian Mbappé",      10, 16, BUZZ,      5, BLACK,       97, 91, 81, 92, 34, 77, CANNON,     SIU),
    PLAYER("William Saliba",     17, 14, BUZZ,      6, BLACK,       82, 40, 72, 70, 89, 83, ROCK,       HUSH),
    PLAYER("A. Tchouaméni",       8, 17, BUZZ,      6, BLACK,       74, 71, 80, 77, 85, 84, AERIAL,     SIU),
    PLAYER("Theo Hernández",     19, 15, BUZZ,      3, GOLDEN,      93, 73, 77, 83, 79, 83, SPEEDSTER,  DANCE),
    PLAYER("Eduardo Camavinga",   6, 16, BRAIDS,    6, BLACK,       82, 68, 83, 85, 81, 80, PASSER,     BREAD),
    PLAYER("Marcus Thuram",       9, 17, BUZZ,      6, BLACK,       88, 82, 74, 82, 40, 84, CANNON,     SHIRT),
    }},
    {{"Alemania", "Germany", "Alemanha"}, "GER",
     RGB(0xf4f4f2), RGB(0x17171c), RGB(0x17171c), RGB(0xf4f4f2), RGB(0x17171c), RGB(0x22b8c9), PATTERN_PLAIN, 4, {
    PLAYER("Manuel Neuer",        1, 21, POMPADOUR, 0, GOLDEN,      82, 85, 92, 86, 88, 80, BRICK_WALL, KNEES),
    PLAYER("Antonio Rüdiger",     2, 18, BALD,      6, BLACK,       82, 52, 71, 66, 88, 87, ROCK,       SIU),
    PLAYER("Jamal Musiala",      10,  6, CURLS,     4, BLACK,       85, 80, 82, 92, 60, 62, MAGICIAN,   DANCE),
    PLAYER("Florian Wirtz",      17,  7, QUIFF,     0, CHESTNUT,    80, 82, 89, 90, 52, 64, CURLER,     HUSH),
    PLAYER("Kai Havertz",         7,  7, QUIFF,     0, CHESTNUT,    78, 81, 79, 82, 48, 74, AERIAL,     RING),
    PLAYER("Jonathan Tah",        4, 17, BUZZ,      6, BLACK,       76, 42, 72, 62, 87, 88, ROCK,       HUSH),
    PLAYER("Joshua Kimmich",      6, 11, QUIFF,     0, CHESTNUT,    70, 74, 90, 84, 82, 78, PASSER,     PLANE),
    PLAYER("David Raum",         22,  9, POMPADOUR, 0, GOLDEN,      82, 62, 81, 76, 75, 76, CURLER,     ENZO),
    PLAYER("Leon Goretzka",       8, 11, POMPADOUR, 0, CHESTNUT,    76, 82, 81, 79, 78, 86, CANNON,     CHOUCHA),
    PLAYER("Alex Pavlovic",       5,  8, QUIFF,     1, CHESTNUT,    66, 68, 83, 78, 78, 75, PASSER,     LOTUS),
    }},
    {{"España", "Spain", "Espanha"}, "ESP",
     RGB(0xc81e2b), RGB(0xc81e2b), RGB(0x1c2f6b), RGB(0x1c2f6b), RGB(0xf7c51e), RGB(0x5fd13a), PATTERN_PLAIN, 5, {
    PLAYER("Unai Simón",         23,  8, POMPADOUR, 1, CHESTNUT,    84, 84, 84, 86, 85, 80, BRICK_WALL, SKY),
    PLAYER("Aymeric Laporte",    14, 10, QUIFF,     1, CHESTNUT,    64, 48, 79, 68, 85, 80, ROCK,       KNEES),
    PLAYER("Nico Williams",      17, 15, BRAIDS,    6, GOLDEN,      93, 79, 80, 89, 36, 65, SPEEDSTER,  DANCE),
    PLAYER("Lamine Yamal",       19,  6, CURLS,     4, GOLDEN,      88, 83, 87, 94, 36, 56, MAGICIAN,   SHIRT),
    PLAYER("Álvaro Morata",       7, 23, QUIFF,     1, CHESTNUT,    80, 82, 74, 78, 38, 77, AERIAL,     HUSH),
    PLAYER("Robin Le Normand",    3, 11, POMPADOUR, 0, GOLDEN,      68, 42, 72, 62, 84, 84, ROCK,       SKY),
    PLAYER("Rodri",              16,  8, QUIFF,     1, CHESTNUT,    64, 82, 91, 85, 88, 86, PASSER,     SKY),
    PLAYER("Marc Cucurella",     24,  8, WAVY,      1, CHESTNUT,    78, 56, 80, 80, 83, 78, NONE,       SIU),
    PLAYER("Mikel Merino",        6, 10, QUIFF,     1, CHESTNUT,    68, 78, 81, 78, 79, 83, AERIAL,     SKY),
    PLAYER("Pedri",              20,  6, QUIFF,     1, CHESTNUT,    78, 74, 90, 92, 72, 66, PASSER,     ENZO),
    }},
    {{"Portugal", "Portugal", "Portugal"}, "POR",
     RGB(0x9e1836), RGB(0x0e6b3c), RGB(0x0e6b3c), RGB(0x9e1836), RGB(0x0e6b3c), RGB(0xf2d330), PATTERN_SASH, 6, {
    PLAYER("Diogo Costa",         1,  8, POMPADOUR, 2, BLACK,       86, 84, 88, 88, 85, 80, BRICK_WALL, SIU),
    PLAYER("Rúben Dias",          3, 10, POMPADOUR, 1, CHESTNUT,    66, 42, 74, 66, 90, 88, ROCK,       PEACE),
    PLAYER("Rafael Leão",        17, 15, BRAIDS,    6, BLACK,       93, 80, 77, 88, 30, 76, SPEEDSTER,  DANCE),
    PLAYER("Bernardo Silva",     10, 12, QUIFF,     1, CHESTNUT,    70, 78, 88, 91, 66, 68, MAGICIAN,   CHOUCHA),
    PLAYER("Cristiano Ronaldo",   7, 23, POMPADOUR, 2, BLACK,       78, 90, 75, 80, 34, 76, CANNON,     SIU),
    PLAYER("João Cancelo",       20, 10, QUIFF,     2, BLACK,       82, 73, 87, 86, 77, 72, CURLER,     DANCE),
    PLAYER("Bruno Fernandes",     8, 10, QUIFF,     1, CHESTNUT,    72, 86, 91, 83, 70, 77, PASSER,     CHINA),
    PLAYER("Nuno Mendes",        25, 15, BRAIDS,    5, BLACK,       93, 68, 80, 85, 83, 78, SPEEDSTER,  DANCE),
    PLAYER("Vitinha",            23,  8, QUIFF,     1, CHESTNUT,    76, 80, 90, 91, 76, 66, PASSER,     CHINA),
    PLAYER("Gonçalo Ramos",       9,  8, POMPADOUR, 1, CHESTNUT,    80, 83, 68, 77, 42, 76, CANNON,     SHIRT),
    }},
    {{"Inglaterra", "England", "Inglaterra"}, "ENG",
     RGB(0xffffff), RGB(0xffffff), RGB(0x1c2c5c), RGB(0xffffff), RGB(0xc8202f), RGB(0x39b54a), PATTERN_SASH, 7, {
    PLAYER("Jordan Pickford",     1,  7, QUIFF,     0, GOLDEN,      86, 82, 90, 87, 82, 78, BRICK_WALL, KNEES),
    PLAYER("John Stones",         5,  9, QUIFF,     0, CHESTNUT,    70, 54, 82, 76, 85, 78, ROCK,       LOTUS),
    PLAYER("Jude Bellingham",    10, 15, BUZZ,      3, BLACK,       82, 87, 85, 89, 78, 85, CANNON,     PLANE),
    PLAYER("Bukayo Saka",         7, 16, BUZZ,      6, BLACK,       87, 84, 85, 89, 60, 70, CURLER,     ENZO),
    PLAYER("Harry Kane",          9, 11, POMPADOUR, 0, CHESTNUT,    66, 94, 86, 83, 48, 83, CANNON,     SIU),
    PLAYER("Kyle Walker",         2, 14, BUZZ,      5, BLACK,       87, 62, 76, 76, 80, 82, SPEEDSTER,  BREAD),
    PLAYER("Declan Rice",         4,  9, POMPADOUR, 0, CHESTNUT,    75, 76, 84, 79, 86, 85, PASSER,     KICKS),
    PLAYER("Harry Maguire",       6,  9, POMPADOUR, 0, CHESTNUT,    50, 52, 68, 60, 82, 87, AERIAL,     KICKS),
    PLAYER("Phil Foden",         11,  7, POMPADOUR, 0, CHESTNUT,    84, 86, 87, 90, 56, 62, MAGICIAN,   SIU),
    PLAYER("Cole Palmer",        24,  7, FRINGE,    2, CHESTNUT,    78, 88, 89, 88, 46, 65, CURLER,     LOTUS),
    }},
    {{"Italia", "Italy", "Itália"}, "ITA",
     RGB(0x1e74c9), RGB(0x1e74c9), RGB(0xffffff), RGB(0x1e74c9), RGB(0xffffff), RGB(0xf08a24), PATTERN_PLAIN, 8, {
    PLAYER("Gigio Donnarumma",    1,  8, QUIFF,     1, CHESTNUT,    92, 85, 74, 93, 87, 90, BRICK_WALL, KNEES),
    PLAYER("Alessandro Bastoni", 23,  8, QUIFF,     1, CHESTNUT,    74, 42, 83, 76, 88, 83, ROCK,       HUSH),
    PLAYER("Federico Chiesa",    14,  8, POMPADOUR, 1, CHESTNUT,    86, 81, 77, 85, 44, 70, SPEEDSTER,  CHOUCHA),
    PLAYER("Nicolo Barella",     18,  8, MOHAWK,    1, CHESTNUT,    79, 77, 86, 85, 80, 82, PASSER,     SKY),
    PLAYER("Mateo Retegui",      19, 12, POMPADOUR, 2, BLACK,       77, 84, 66, 75, 38, 80, CANNON,     PLANE),
    PLAYER("G. Di Lorenzo",       2, 10, QUIFF,     1, BLACK,       78, 68, 79, 78, 82, 82, NONE,       ENZO),
    PLAYER("Sandro Tonali",      16,  8, POMPADOUR, 1, CHESTNUT,    82, 73, 82, 79, 82, 82, CANNON,     RING),
    PLAYER("Federico Dimarco",    3, 11, POMPADOUR, 0, CHESTNUT,    82, 80, 87, 81, 77, 74, CURLER,     SIU),
    PLAYER("Jorginho",            8, 10, POMPADOUR, 1, CHESTNUT,    52, 66, 85, 78, 72, 64, PASSER,     DANCE),
    PLAYER("Giacomo Raspadori",  11,  8, QUIFF,     1, CHESTNUT,    78, 80, 77, 83, 40, 66, MAGICIAN,   ENZO),
    }},
    {{"Países Bajos", "Netherlands", "Holanda"}, "NED",
     RGB(0xff7a14), RGB(0xff7a14), RGB(0x1b1b30), RGB(0xff7a14), RGB(0x1b1b30), RGB(0x2f7be0), PATTERN_PLAIN, 9, {
    PLAYER("Bart Verbruggen",     1,  7, CURLS,     0, CHESTNUT,    83, 80, 85, 84, 81, 80, BRICK_WALL, SHIRT),
    PLAYER("Virgil van Dijk",     4, 18, PONYTAIL,  4, BLACK,       76, 60, 74, 72, 91, 88, ROCK,       SIU),
    PLAYER("Cody Gakpo",         11, 16, BUZZ,      5, BLACK,       85, 85, 81, 85, 40, 79, CURLER,     KICKS),
    PLAYER("Denzel Dumfries",    22, 14, BUZZ,      6, BLACK,       85, 72, 74, 75, 80, 86, SPEEDSTER,  SIU),
    PLAYER("Memphis Depay",      10, 15, BUZZ,      5, BLACK,       76, 83, 82, 86, 32, 78, CANNON,     HUSH),
    PLAYER("Matthijs de Ligt",    3,  9, POMPADOUR, 0, GOLDEN,      69, 56, 69, 66, 86, 87, AERIAL,     PEACE),
    PLAYER("Frenkie de Jong",    21,  7, QUIFF,     0, GOLDEN,      77, 70, 88, 90, 78, 76, PASSER,     LOTUS),
    PLAYER("Tijjani Reijnders",  14,  6, CURLS,     3, BLACK,       80, 80, 84, 85, 74, 76, PASSER,     ENZO),
    PLAYER("Ryan Gravenberch",    8, 17, BUZZ,      6, BLACK,       79, 74, 84, 86, 82, 82, PASSER,     CHINA),
    PLAYER("Wout Weghorst",       9,  9, POMPADOUR, 0, GOLDEN,      62, 79, 66, 68, 42, 87, AERIAL,     KNEES),
    }},
    {{"Croacia", "Croatia", "Croácia"}, "CRO",
     RGB(0xffffff), RGB(0xffffff), RGB(0xffffff), RGB(0x2b4fa6), RGB(0xd8202f), RGB(0x5fd13a), PATTERN_CHECKS, 10, {
    PLAYER("Dominik Livakovic",   1, 10, POMPADOUR, 1, BLACK,       85, 82, 76, 87, 82, 81, BRICK_WALL, CHINA),
    PLAYER("Josko Gvardiol",      4,  8, BUZZ,      1, CHESTNUT,    80, 72, 80, 80, 86, 84, ROCK,       PLANE),
    PLAYER("Ivan Perisic",       14, 11, POMPADOUR, 1, CHESTNUT,    73, 77, 80, 79, 72, 76, CURLER,     SIU),
    PLAYER("Mateo Kovacic",       8,  9, QUIFF,     0, GOLDEN,      73, 70, 85, 88, 77, 75, MAGICIAN,   LOTUS),
    PLAYER("Andrej Kramaric",     9, 11, POMPADOUR, 0, GOLDEN,      68, 83, 80, 81, 38, 68, CANNON,     SIU),
    PLAYER("Josip Sutalo",        6,  8, QUIFF,     0, CHESTNUT,    72, 40, 70, 66, 80, 80, ROCK,       CHOUCHA),
    PLAYER("Luka Modric",        10, 21, PONYTAIL,  0, GOLDEN,      64, 76, 90, 90, 70, 62, PASSER,     ENZO),
    PLAYER("Borna Sosa",         19,  9, QUIFF,     0, GOLDEN,      76, 60, 78, 74, 72, 70, CURLER,     KNEES),
    PLAYER("Marcelo Brozovic",   11, 10, BUZZ,      1, CHESTNUT,    66, 74, 84, 80, 78, 73, PASSER,     KNEES),
    PLAYER("Mario Pasalic",      15,  8, QUIFF,     1, CHESTNUT,    70, 78, 78, 77, 66, 76, AERIAL,     DANCE),
    }},
    {{"Japón", "Japan", "Japão"}, "JPN",
     RGB(0x2b3fa6), RGB(0x2b3fa6), RGB(0xffffff), RGB(0x2b3fa6), RGB(0xffffff), RGB(0xf4b6d2), PATTERN_STRIPES, 11, {
    PLAYER("Zion Suzuki",         1, 16, BUZZ,      5, BLACK,       82, 75, 82, 81, 74, 82, BRICK_WALL, PLANE),
    PLAYER("Takehiro Tomiyasu",  22, 19, QUIFF,     1, BLACK,       78, 50, 74, 70, 82, 80, ROCK,       KNEES),
    PLAYER("Kaoru Mitoma",        7, 19, FRINGE,    1, BLACK,       87, 77, 79, 88, 48, 66, SPEEDSTER,  HUSH),
    PLAYER("Takefusa Kubo",       8, 19, FRINGE,    1, BLACK,       83, 77, 82, 88, 40, 60, MAGICIAN,   ENZO),
    PLAYER("Ayase Ueda",         18, 20, POMPADOUR, 2, BLACK,       76, 81, 65, 71, 36, 78, CANNON,     DANCE),
    PLAYER("Ko Itakura",          4, 19, POMPADOUR, 1, BLACK,       69, 50, 72, 66, 80, 79, AERIAL,     DANCE),
    PLAYER("Wataru Endo",         6, 20, QUIFF,     1, BLACK,       61, 65, 75, 72, 82, 82, ROCK,       CHOUCHA),
    PLAYER("Yuto Nagatomo",       5, 20, BUZZ,      2, GOLDEN,      70, 52, 68, 68, 72, 73, NONE,       SKY),
    PLAYER("Daichi Kamada",      15, 19, QUIFF,     1, BLACK,       69, 77, 80, 79, 64, 70, PASSER,     KICKS),
    PLAYER("Takumi Minamino",    10, 19, FRINGE,    1, CHESTNUT,    79, 77, 76, 81, 46, 64, SPEEDSTER,  CHOUCHA),
    }},
    {{"Nigeria", "Nigeria", "Nigéria"}, "NGA",
     RGB(0x12b04e), RGB(0xd8f5e2), RGB(0x12b04e), RGB(0xd8f5e2), RGB(0xd8f5e2), RGB(0xe0369a), PATTERN_HOOPS, 12, {
    PLAYER("Stanley Nwabali",    23, 17, BUZZ,      7, BLACK,       82, 76, 72, 83, 76, 80, BRICK_WALL, SKY),
    PLAYER("W. Troost-Ekong",     5, 18, BUZZ,      5, BLACK,       63, 58, 64, 58, 79, 83, ROCK,       SHIRT),
    PLAYER("Ademola Lookman",     7, 14, BRAIDS,    6, BLACK,       88, 84, 80, 87, 38, 66, SPEEDSTER,  PEACE),
    PLAYER("Samuel Chukwueze",   11, 16, BUZZ,      6, BLACK,       87, 76, 74, 84, 34, 62, MAGICIAN,   LOTUS),
    PLAYER("Victor Osimhen",      9, 16, BUZZ,      6, GOLDEN,      90, 88, 66, 79, 38, 82, AERIAL,     SIU),
    PLAYER("Calvin Bassey",      21, 17, BUZZ,      6, BLACK,       76, 42, 68, 66, 80, 85, ROCK,       ENZO),
    PLAYER("Wilfred Ndidi",       4, 16, BUZZ,      7, BLACK,       68, 62, 72, 69, 82, 84, ROCK,       PLANE),
    PLAYER("Ola Aina",            2, 17, BRAIDS,    6, BLACK,       82, 56, 72, 76, 79, 79, NONE,       KICKS),
    PLAYER("Frank Onyeka",        8, 16, BUZZ,      7, BLACK,       75, 66, 70, 71, 75, 81, NONE,       SHIRT),
    PLAYER("Alex Iwobi",         17, 16, BUZZ,      6, BLACK,       76, 74, 82, 82, 64, 75, PASSER,     DANCE),
    }},
    {{"Marruecos", "Morocco", "Marrocos"}, "MAR",
     RGB(0xc4222e), RGB(0xc4222e), RGB(0x0c7a45), RGB(0xc4222e), RGB(0x0c7a45), RGB(0xf2d330), PATTERN_HOOPS, 13, {
    PLAYER("Yassine Bounou",      1, 10, QUIFF,     2, BLACK,       87, 83, 80, 90, 85, 82, BRICK_WALL, PLANE),
    PLAYER("Nayef Aguerd",        5,  8, QUIFF,     2, BLACK,       70, 46, 70, 62, 83, 79, ROCK,       RING),
    PLAYER("Brahim Díaz",        10,  8, QUIFF,     2, BLACK,       83, 80, 81, 90, 38, 56, MAGICIAN,   DANCE),
    PLAYER("Hakim Ziyech",        7, 22, QUIFF,     3, BLACK,       68, 80, 87, 84, 46, 60, CURLER,     CHINA),
    PLAYER("Youssef En-Nesyri",  19,  8, BUZZ,      3, BLACK,       82, 82, 58, 70, 38, 81, AERIAL,     CHOUCHA),
    PLAYER("Achraf Hakimi",       2, 15, BUZZ,      3, BLACK,       94, 80, 84, 85, 80, 78, SPEEDSTER,  KNEES),
    PLAYER("Sofyan Amrabat",      4, 10, BALD,      3, BLACK,       66, 60, 78, 78, 80, 83, ROCK,       RING),
    PLAYER("Noussair Mazraoui",   3, 10, BUZZ,      3, BLACK,       76, 60, 79, 80, 82, 74, NONE,       ENZO),
    PLAYER("Azzedine Ounahi",     8,  8, CURLS,     3, BLACK,       76, 68, 80, 85, 64, 66, PASSER,     BREAD),
    PLAYER("Sofiane Boufal",     17, 10, CURLS,     3, BLACK,       78, 74, 77, 88, 34, 62, MAGICIAN,   PLANE),
    }},
    {{"Colombia", "Colombia", "Colômbia"}, "COL",
     RGB(0xfcd21c), RGB(0xfcd21c), RGB(0x1f3c9b), RGB(0xc8202f), RGB(0x1f3c9b), RGB(0x39b54a), PATTERN_SASH, 14, {
    PLAYER("David Ospina",        1,  8, POMPADOUR, 3, BLACK,       82, 78, 72, 84, 78, 72, BRICK_WALL, LOTUS),
    PLAYER("Yerry Mina",         13, 16, BUZZ,      7, BLACK,       62, 56, 60, 56, 80, 85, AERIAL,     DANCE),
    PLAYER("Luis Díaz",           7, 15, CURLS,     4, BLACK,       91, 84, 77, 89, 40, 74, SPEEDSTER,  CHOUCHA),
    PLAYER("Juan Cuadrado",      11, 15, BRAIDS,    6, BLACK,       76, 70, 78, 82, 62, 64, MAGICIAN,   PLANE),
    PLAYER("Radamel Falcao",      9, 22, PONYTAIL,  2, CHESTNUT,    60, 82, 66, 74, 36, 74, AERIAL,     ENZO),
    PLAYER("Davinson Sánchez",   23, 16, BUZZ,      6, BLACK,       80, 44, 64, 60, 82, 84, ROCK,       LOTUS),
    PLAYER("James Rodríguez",    10,  8, POMPADOUR, 2, BLACK,       60, 83, 91, 85, 44, 62, CURLER,     DANCE),
    PLAYER("Daniel Muñoz",        2,  8, BUZZ,      3, BLACK,       82, 68, 73, 74, 79, 81, NONE,       SHIRT),
    PLAYER("Jefferson Lerma",    16, 14, BUZZ,      6, BLACK,       68, 70, 74, 71, 79, 84, CANNON,     RING),
    PLAYER("Juanfer Quintero",   20, 15, POMPADOUR, 3, BLACK,       62, 80, 87, 83, 38, 62, CURLER,     SIU),
    }},
    {{"Estados Unidos", "United States", "Estados Unidos"}, "USA",
     RGB(0xffffff), RGB(0x1c2a5e), RGB(0x1c2a5e), RGB(0xc8202f), RGB(0xc8202f), RGB(0xf2d330), PATTERN_HOOPS, 15, {
    PLAYER("Matt Turner",         1, 13, BUZZ,      0, CHESTNUT,    79, 73, 68, 80, 73, 76, BRICK_WALL, SKY),
    PLAYER("Tim Ream",           13, 13, BUZZ,      0, WHITE,       46, 42, 74, 60, 75, 70, ROCK,       PLANE),
    PLAYER("Christian Pulisic",  10,  9, POMPADOUR, 0, CHESTNUT,    85, 82, 81, 87, 40, 64, SPEEDSTER,  SHIRT),
    PLAYER("Timothy Weah",       21, 15, BUZZ,      5, BLACK,       87, 68, 71, 75, 58, 68, SPEEDSTER,  SIU),
    PLAYER("Folarin Balogun",    20, 16, BUZZ,      5, BLACK,       85, 80, 66, 78, 34, 71, CANNON,     KICKS),
    PLAYER("Antonee Robinson",    5, 15, BUZZ,      4, BLACK,       88, 52, 74, 74, 80, 78, SPEEDSTER,  CHOUCHA),
    PLAYER("Weston McKennie",     8, 15, CURLS,     3, CHESTNUT,    74, 72, 74, 74, 74, 80, AERIAL,     CHOUCHA),
    PLAYER("Sergiño Dest",        2, 15, MOHAWK,    4, BLACK,       83, 60, 74, 82, 69, 64, MAGICIAN,   PLANE),
    PLAYER("Tyler Adams",         4, 14, BUZZ,      4, BLACK,       70, 54, 74, 71, 81, 77, ROCK,       SIU),
    PLAYER("Giovanni Reyna",      7,  6, QUIFF,     1, CHESTNUT,    72, 74, 81, 82, 42, 62, CURLER,     DANCE),
    }},
    {{"Leyendas", "Legends", "Lendas"}, "LEY",
     RGB(0xf4ecd6), RGB(0xf4ecd6), RGB(0x17131c), RGB(0xf4ecd6), RGB(0xd9a520), RGB(0x2a2a34), PATTERN_SASH, 16, {
    PLAYER("Lev Yashin",          1,  8, QUIFF,     0, BLACK,       95, 93, 82, 97, 94, 88, BRICK_WALL, SKY),
    PLAYER("Franz Beckenbauer",   5,  9, QUIFF,     1, CHESTNUT,    80, 78, 94, 88, 96, 86, PASSER,     HUSH),
    PLAYER("Johan Cruyff",       14,  9, FRINGE,    1, CHESTNUT,    92, 91, 95, 96, 50, 74, MAGICIAN,   PLANE),
    PLAYER("Garrincha",           7,  8, BUZZ,      4, BLACK,       95, 86, 86, 98, 40, 72, SPEEDSTER,  DANCE),
    PLAYER("Pelé",               10, 16, BUZZ,      6, BLACK,       95, 98, 94, 97, 52, 86, AERIAL,     KNEES),
    PLAYER("Paolo Maldini",       3,  9, POMPADOUR, 1, BLACK,       87, 58, 84, 80, 98, 89, ROCK,       SHIRT),
    PLAYER("Diego Maradona",     10,  8, CURLS,     2, BLACK,       92, 94, 96, 99, 45, 80, MAGICIAN,   PEACE),
    PLAYER("Roberto Carlos",      6,  8, BALD,      4, BLACK,       95, 90, 86, 85, 86, 88, CANNON,     PLANE),
    PLAYER("Zinedine Zidane",    21, 11, BALD,      2, CHESTNUT,    80, 89, 96, 96, 68, 87, PASSER,     SKY),
    PLAYER("Ronaldo Nazário",     9,  8, BALD,      4, BLACK,       97, 97, 82, 97, 38, 86, CANNON,     PLANE),
    }},
    {{"Estrellas de hoy", "Stars of Today", "Estrelas de hoje"}, "HOY",
     RGB(0x24194f), RGB(0x24194f), RGB(0x24194f), RGB(0x24194f), RGB(0x22d3ee), RGB(0xc8f02a), PATTERN_HOOPS, 17, {
    PLAYER("David Raya",          1, 10, BUZZ,      1, BLACK,       87, 85, 90, 88, 88, 78, BRICK_WALL, SKY),
    PLAYER("Pau Cubarsí",         5,  8, FRINGE,    1, CHESTNUT,    76, 46, 88, 76, 89, 80, PASSER,     HUSH),
    PLAYER("Kylian Mbappé",       7, 16, BUZZ,      5, BLACK,       97, 91, 81, 92, 34, 77, CANNON,     SIU),
    PLAYER("Lamine Yamal",       19,  6, CURLS,     4, GOLDEN,      88, 83, 87, 94, 36, 56, MAGICIAN,   SHIRT),
    PLAYER("Harry Kane",          9, 11, POMPADOUR, 0, CHESTNUT,    66, 94, 86, 83, 48, 83, CANNON,     SIU),
    PLAYER("Achraf Hakimi",       2, 15, BUZZ,      3, BLACK,       94, 80, 84, 85, 80, 78, SPEEDSTER,  KNEES),
    PLAYER("Rodri",              16,  8, QUIFF,     1, CHESTNUT,    64, 82, 91, 85, 88, 86, PASSER,     SKY),
    PLAYER("Nuno Mendes",        25, 15, BRAIDS,    5, BLACK,       93, 68, 80, 85, 83, 78, SPEEDSTER,  DANCE),
    PLAYER("Lionel Messi",       10, 12, QUIFF,     1, MAHOGANY,    78, 90, 92, 95, 34, 62, MAGICIAN,   SKY),
    PLAYER("Erling Haaland",     17,  9, PONYTAIL,  0, BLOND,       89, 95, 68, 80, 46, 92, CANNON,     LOTUS),
    }},
};
/* clang-format on */

/* The strong foot is looked up by name; whoever is not here is right-footed. A mod with the real names keeps it. */
static const char *const LEFT_FOOTERS[] = {"Luis Chávez",        "Johan Vásquez",     "Santiago Giménez",
                                           "Ángel Di María",     "Lionel Messi",      "Nicolás Tagliafico",
                                           "Lucas Paquetá",      "Antoine Griezmann", "Theo Hernández",
                                           "Eduardo Camavinga",  "Kai Havertz",       "David Raum",
                                           "Aymeric Laporte",    "Lamine Yamal",      "Marc Cucurella",
                                           "Mikel Merino",       "Bernardo Silva",    "Nuno Mendes",
                                           "Bukayo Saka",        "Phil Foden",        "Cole Palmer",
                                           "Alessandro Bastoni", "Federico Dimarco",  "Josko Gvardiol",
                                           "Borna Sosa",         "Takefusa Kubo",     "Samuel Chukwueze",
                                           "Calvin Bassey",      "Yassine Bounou",    "Nayef Aguerd",
                                           "Hakim Ziyech",       "James Rodríguez",   "Juanfer Quintero",
                                           "Tim Ream",           "Antonee Robinson",  "Diego Maradona",
                                           "Roberto Carlos",     "Erling Haaland",    0};
static const char *const TWO_FOOTERS[]  = {"Ousmane Dembélé", "Ivan Perisic",      "João Cancelo",
                                           "Brahim Díaz",     "Takehiro Tomiyasu", "Pelé",
                                           "Paolo Maldini",   "Zinedine Zidane",   0};

static int is_listed(const char *name, const char *const *list)
{
    for (; *list; list++) {
        if (!strcmp(*list, name)) return 1;
    }
    return 0;
}

int player_strong_foot(const PlayerInfo *player)
{
    if (is_listed(player->name, LEFT_FOOTERS)) return LEFT_FOOTED;
    return is_listed(player->name, TWO_FOOTERS) ? TWO_FOOTED : RIGHT_FOOTED;
}

/* ---- ratings ---- */

/* Reflexes and diving weigh the most. */
static int keeper_rating(const unsigned char *stat)
{
    return (3 * stat[0] + 2 * stat[1] + stat[2] + 3 * stat[3] + 2 * stat[4] + stat[5] + 6) / 12;
}

/* The mean of the best four, so that a striker is not punished for not defending. */
int player_rating(const PlayerInfo *player, int isKeeper)
{
    if (isKeeper) return keeper_rating(player->stat);
    int sum    = 0;
    int lowest = 255;
    int second = 255;
    for (int i = 0; i < STATS; i++) {
        int value = player->stat[i];
        sum += value;
        if (value < lowest) {
            second = lowest;
            lowest = value;
        } else if (value < second) {
            second = value;
        }
    }
    return (sum - lowest - second + 2) / 4;
}

static int lineup_sum(int team)
{
    int sum = 0;
    for (int i = 0; i < TEAM_SIZE; i++)
        sum += player_rating(&TEAMS[team].players[i], !i);
    return sum;
}

int team_rating(int team)
{
    return (lineup_sum(team) + TEAM_SIZE / 2) / TEAM_SIZE;
}

/* ---- kits ---- */

#define KIT(shirt, sleeve, shorts, socks, trim, keeper, pattern)                                                       \
    {                                                                                                                  \
        RGB(shirt), RGB(sleeve), RGB(shorts), RGB(socks), RGB(trim), RGB(keeper), PATTERN_##pattern, 0                 \
    }

/* clang-format off */
/* shirt, sleeve, shorts, socks, trim, goalkeeper, pattern */
Kit AWAY_KITS[TEAMS_COUNT] = {
    /* MEX */ KIT(0xf5f5f2, 0xc8202f, 0x0b7a4b, 0xf5f5f2, 0x0b7a4b, 0xff8a1f, SASH),
    /* ARG */ KIT(0x2a2a72, 0x2a2a72, 0x2a2a72, 0x74b9e8, 0x74b9e8, 0x2fb56a, PLAIN),
    /* BRA */ KIT(0x2350b5, 0x2350b5, 0xffffff, 0x2350b5, 0xffd91a, 0x8f9bb0, PLAIN),
    /* FRA */ KIT(0xf6f6f2, 0xf6f6f2, 0x2346b8, 0xf6f6f2, 0xd42a36, 0xf2d330, PLAIN),
    /* GER */ KIT(0x1d2b2a, 0x1d2b2a, 0xf4f4f2, 0x1d2b2a, 0xd42a36, 0x22b8c9, HOOPS),
    /* ESP */ KIT(0xf7efc0, 0xf7efc0, 0xf7efc0, 0xf7efc0, 0xc81e2b, 0x5fd13a, SASH),
    /* POR */ KIT(0xf2f2ee, 0xf2f2ee, 0xf2f2ee, 0x0e6b3c, 0x14b8a0, 0xf2d330, HOOPS),
    /* ENG */ KIT(0xd21f35, 0xd21f35, 0xffffff, 0xd21f35, 0xffffff, 0x39b54a, PLAIN),
    /* ITA */ KIT(0xffffff, 0xffffff, 0x1e74c9, 0xffffff, 0x1e74c9, 0xf08a24, PLAIN),
    /* NED */ KIT(0x18224e, 0x18224e, 0xff7a14, 0x18224e, 0xff7a14, 0x2f7be0, HOOPS),
    /* CRO */ KIT(0x1b2a6b, 0x1b2a6b, 0x1b2a6b, 0x1b2a6b, 0x3f63c9, 0x5fd13a, CHECKS),
    /* JPN */ KIT(0xffffff, 0xffffff, 0x2b3fa6, 0xffffff, 0xe0304a, 0xf4b6d2, PLAIN),
    /* NGA */ KIT(0x20262e, 0x12b04e, 0x20262e, 0x12b04e, 0x12b04e, 0xe0369a, STRIPES),
    /* MAR */ KIT(0xffffff, 0x0c7a45, 0xffffff, 0xffffff, 0xc4222e, 0xf2d330, PLAIN),
    /* COL */ KIT(0x1d2348, 0x1d2348, 0x1d2348, 0xfcd21c, 0xfcd21c, 0x39b54a, PLAIN),
    /* USA */ KIT(0x1c2a5e, 0x1c2a5e, 0x1c2a5e, 0xffffff, 0xc8202f, 0xf2d330, SASH),
    /* LEY */ KIT(0x17131c, 0x17131c, 0x17131c, 0x17131c, 0xd9a520, 0x8f9bb0, SASH),
    /* HOY */ KIT(0x22d3ee, 0x22d3ee, 0x24194f, 0x22d3ee, 0x24194f, 0xff8a1f, PLAIN),
};
/* clang-format on */

static Kit home_kit(int team)
{
    const TeamInfo *info = TEAMS + team;
    return (Kit){info->shirt, info->sleeve, info->shorts, info->socks, info->trim, info->keeper, info->pattern, 0};
}

/* The colour of the upper body from the stands: shirt, pattern and sleeves mixed. */
static unsigned color_from_afar(const Kit *kit)
{
    static const int TRIM_SHARE[PATTERNS] = {0, 40, 30, 20, 45}; /* % of the shirt that each pattern covers */
    int share                             = TRIM_SHARE[kit->pattern];
    unsigned mix                          = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        int shirt  = kit->shirt >> shift & 255;
        int trim   = kit->trim >> shift & 255;
        int sleeve = kit->sleeve >> shift & 255;
        mix |= (unsigned)(((shirt * (100 - share) + trim * share) * 4 + sleeve * 100) / 500) << shift;
    }
    return mix;
}

/* The whole player: upper body, shorts and socks. */
static unsigned whole_color(unsigned upper, const Kit *kit)
{
    unsigned mix = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        unsigned sum =
            (upper >> shift & 255) * 50 + (kit->shorts >> shift & 255) * 32 + (kit->socks >> shift & 255) * 18;
        mix |= sum / 100 << shift;
    }
    return mix;
}

/* Squared and weighted as the eye sees it ("redmean"): 0..585225. */
static int color_distance(unsigned a, unsigned b)
{
    int red   = (int)(a & 255) - (int)(b & 255);
    int green = (int)(a >> 8 & 255) - (int)(b >> 8 & 255);
    int blue  = (int)(a >> 16 & 255) - (int)(b >> 16 & 255);
    int mean  = ((a & 255) + (b & 255)) / 2;
    return ((512 + mean) * red * red >> 8) + 4 * green * green + ((767 - mean) * blue * blue >> 8);
}

static int luma(unsigned color)
{
    return ((int)(color & 255) * 30 + (int)(color >> 8 & 255) * 59 + (int)(color >> 16 & 255) * 11) / 100;
}

/* How different two teams look from the stands: upper body, whole player, and light against dark. */
static int kit_contrast(const Kit *a, const Kit *b)
{
    unsigned upperA = color_from_afar(a);
    unsigned upperB = color_from_afar(b);
    unsigned wholeA = whole_color(upperA, a);
    unsigned wholeB = whole_color(upperB, b);
    int light       = luma(wholeA) - luma(wholeB);
    int upper       = color_distance(upperA, upperB);
    int contrast    = (3 * upper + 2 * color_distance(wholeA, wholeB)) / 5 + 5 * light * light;
    int limit       = upper * 6 / 5; /* shorts cannot make up for shirts that look alike */
    return contrast < limit ? contrast : limit;
}

/* Least contrast, as color_distance: between teams, and for goalkeepers and referee against everybody else. */
enum { TEAMS_CONTRAST = 290 * 290, SINGLE_CONTRAST = 150 * 150 };

static int nearest_distance(unsigned color, const unsigned *others, int count)
{
    int nearest = 1 << 30;
    for (int i = 0; i < count; i++) {
        int distance = color_distance(color, others[i]);
        if (distance < nearest) nearest = distance;
    }
    return nearest;
}

/* The first option that stands out from the others; if none does, the one that comes closest to it. */
static unsigned pick_distinct(const unsigned *options, int optionCount, const unsigned *others, int count)
{
    int best         = 0;
    int bestDistance = -1;
    for (int i = 0; i < optionCount; i++) {
        int distance = nearest_distance(options[i], others, count);
        if (distance >= SINGLE_CONTRAST) return options[i];
        if (distance > bestDistance) {
            bestDistance = distance;
            best         = i;
        }
    }
    return options[best];
}

static void choose_keeper_colors(Kit kits[2])
{
    enum { OPTIONS = 8 };
    unsigned taken[3] = {color_from_afar(&kits[0]), color_from_afar(&kits[1])};
    for (int i = 0; i < 2; i++) {
        const unsigned options[OPTIONS] = {kits[i].keeper, RGB(0xff8a1f), RGB(0xc8f02a), RGB(0xe0369a),
                                           RGB(0x22c7d9),  RGB(0x7a3bd0), RGB(0x8f9bb0), RGB(0x2b2b36)};
        kits[i].keeper                  = pick_distinct(options, OPTIONS, taken, 2 + i);
        if (kits[i].keeper != options[0]) kits[i].alt |= KIT_KEEPER_CHANGED;
        taken[2] = kits[i].keeper;
    }
}

int kits_choose(int a, int b, Kit kits[2])
{
    enum { AWAY_A = 1, AWAY_B = 2, CHOICES = 4 };
    static const char ORDER[CHOICES] = {0, AWAY_B, AWAY_A, AWAY_A | AWAY_B}; /* the visitor is the first to change */
    int chosen                       = 0;
    int bestContrast                 = -1;
    for (int i = 0; i < CHOICES && bestContrast < TEAMS_CONTRAST; i++) {
        Kit kitA     = ORDER[i] & AWAY_A ? AWAY_KITS[a] : home_kit(a);
        Kit kitB     = ORDER[i] & AWAY_B ? AWAY_KITS[b] : home_kit(b);
        int contrast = kit_contrast(&kitA, &kitB);
        if (contrast <= bestContrast) continue;
        bestContrast = contrast;
        chosen       = ORDER[i];
        kits[0]      = kitA;
        kits[1]      = kitB;
    }
    kits[0].alt = chosen & AWAY_A ? KIT_AWAY : 0;
    kits[1].alt = chosen & AWAY_B ? KIT_AWAY : 0;
    choose_keeper_colors(kits);
    return chosen;
}

unsigned kits_referee_color(const Kit kits[2])
{
    enum { OPTIONS = 5 };
    static const unsigned SHIRTS[OPTIONS] = {RGB(0x1a1a22), RGB(0xe8f03a), RGB(0xf05aa8), RGB(0x3fd0e8), RGB(0xf4f4f4)};
    const unsigned taken[4] = {color_from_afar(&kits[0]), color_from_afar(&kits[1]), kits[0].keeper, kits[1].keeper};
    return pick_distinct(SHIRTS, OPTIONS, taken, 4);
}

/* ---- cup ---- */

/* xorshift32: 0..sides-1. */
static int roll(Cup *cup, unsigned sides)
{
    unsigned s = cup->seed;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    cup->seed = s;
    return (s >> 8) % sides;
}

/* Five times the mean rating of the lineup, to tell apart teams that team_rating rounds to the same number. */
static int team_strength(int team)
{
    return lineup_sum(team) * 5 / TEAM_SIZE;
}

/* Kicks a side can still count on: up to five, and then only to answer the rival's. */
static int kicks_left(int taken, int takenByRival)
{
    int left = taken < 5 ? 5 - taken : takenByRival - taken;
    return left > 0 ? left : 0;
}

/* Until one side cannot be caught. advantage: difference of strength in favour of the first side. */
static void simulate_shootout(Cup *cup, int advantage, int goals[2])
{
    int taken[2] = {0, 0};
    goals[0]     = 0;
    goals[1]     = 0;
    for (int side = 0;; side = !side) {
        goals[side] += roll(cup, 1000) < 740 + (side ? -advantage : advantage) * 2;
        taken[side]++;
        if (goals[0] > goals[1] + kicks_left(taken[1], taken[0])) return;
        if (goals[1] > goals[0] + kicks_left(taken[0], taken[1])) return;
    }
}

/* Writes down the match of a node and returns who goes through. */
static int record_match(Cup *cup, int node, const int goals[2], const int penalties[2])
{
    int isTied   = goals[0] == goals[1];
    int isSecond = isTied ? penalties[1] > penalties[0] : goals[1] > goals[0];
    for (int i = 0; i < 2; i++) {
        cup->goals[node][i]     = goals[i];
        cup->penalties[node][i] = isTied ? penalties[i] : -1;
    }
    cup->teams[node] = cup->teams[CUP_FEEDERS(node) + isSecond];
    return cup->teams[node];
}

static void simulate_match(Cup *cup, int node)
{
    enum { ATTACKS = 20, SCORE_CHANCE = 105, LEAST_CHANCE = 20 }; /* chances in 1000: about 2 goals between equals */
    int feeders      = CUP_FEEDERS(node);
    int advantage    = team_strength(cup->teams[feeders]) - team_strength(cup->teams[feeders + 1]);
    int goals[2]     = {0, 0};
    int penalties[2] = {0, 0};
    for (int side = 0; side < 2; side++) {
        int chance = SCORE_CHANCE + (side ? -advantage : advantage);
        if (chance < LEAST_CHANCE) chance = LEAST_CHANCE;
        for (int i = 0; i < ATTACKS; i++)
            goals[side] += roll(cup, 1000) < chance;
    }
    if (goals[0] == goals[1]) simulate_shootout(cup, advantage, penalties);
    record_match(cup, node, goals, penalties);
}

static const signed char FIRST_NODE[CUP_ROUNDS + 1] = {CUP_FIRST_MATCH, 24, 28, CUP_FINAL, CUP_NODES};

/* The match of the player in this round, or -1. */
static int my_node(const Cup *cup)
{
    for (int node = FIRST_NODE[cup->round]; node < FIRST_NODE[cup->round + 1]; node++) {
        int feeders = CUP_FEEDERS(node);
        if (cup->teams[feeders] == cup->mine[0] || cup->teams[feeders + 1] == cup->mine[0]) return node;
    }
    return -1;
}

static void clear_cup(Cup *cup, int mine, unsigned seed)
{
    for (int node = 0; node < CUP_NODES; node++) {
        cup->teams[node] = -1;
        for (int i = 0; i < 2; i++) {
            cup->goals[node][i]     = -1;
            cup->penalties[node][i] = -1;
        }
    }
    cup->round   = 0;
    cup->mine[0] = mine;
    cup->mine[1] = 0;
    cup->alive   = 1;
    cup->seed    = seed * 2654435761u ^ 0x9e3779b9u;
    if (!cup->seed) cup->seed = 1; /* xorshift never leaves zero */
    for (int i = 0; i < 8; i++)
        roll(cup, 2);
}

/* The countries from strongest to weakest. A special team takes the place of the weakest, as top seed. */
static void rank_teams(int ranking[COUNTRIES], int mine)
{
    for (int team = 0; team < COUNTRIES; team++) {
        int place    = team;
        int strength = team_strength(team);
        while (place && team_strength(ranking[place - 1]) < strength) {
            ranking[place] = ranking[place - 1];
            place--;
        }
        ranking[place] = team;
    }
    if (mine < COUNTRIES) return;
    memmove(ranking + 1, ranking, (COUNTRIES - 1) * sizeof *ranking);
    ranking[0] = mine;
}

static void shuffle(Cup *cup, int *teams, int count)
{
    for (int i = count - 1; i > 0; i--) {
        int other    = roll(cup, i + 1);
        int team     = teams[i];
        teams[i]     = teams[other];
        teams[other] = team;
    }
}

/* Three pots: teams 1 to 4 go to different quarters, 5 to 8 to the other match of those quarters, and the rest are
   their rivals. */
void cup_start(Cup *cup, int mine, unsigned seed)
{
    enum { QUARTERS = 4 };
    int ranking[COUNTRIES];
    clear_cup(cup, mine, seed);
    rank_teams(ranking, mine);
    shuffle(cup, ranking, 4);
    shuffle(cup, ranking + 4, 4);
    shuffle(cup, ranking + 8, 8);
    for (int quarter = 0; quarter < QUARTERS; quarter++) {
        int swapsMatches = roll(cup, 2);
        for (int pot = 0; pot < 2; pot++) {
            int first                     = quarter * 4 + (swapsMatches ^ pot) * 2;
            int isSecond                  = roll(cup, 2);
            cup->teams[first + isSecond]  = ranking[quarter + pot * 4];
            cup->teams[first + !isSecond] = ranking[8 + quarter + pot * 4];
        }
    }
}

static int is_over(const Cup *cup)
{
    return !cup->alive || cup->round >= CUP_ROUNDS;
}

int cup_next_match(const Cup *cup, int *mine, int *rival)
{
    if (is_over(cup)) return 0;
    int feeders = CUP_FEEDERS(my_node(cup));
    *mine       = cup->mine[0];
    *rival      = cup->teams[feeders] == *mine ? cup->teams[feeders + 1] : cup->teams[feeders];
    return 1;
}

static void simulate_round(Cup *cup, int except)
{
    for (int node = FIRST_NODE[cup->round]; node < FIRST_NODE[cup->round + 1]; node++) {
        if (node != except) simulate_match(cup, node);
    }
    cup->round++;
}

void cup_report(Cup *cup, int myGoals, int rivalGoals, int myPenalties, int rivalPenalties)
{
    if (is_over(cup)) return;
    int node             = my_node(cup);
    int isSecond         = cup->teams[CUP_FEEDERS(node)] != cup->mine[0];
    int penalties[2]     = {myPenalties, rivalPenalties};
    int goals[2]         = {0, 0};
    int nodePenalties[2] = {0, 0};
    if (myGoals == rivalGoals && myPenalties == rivalPenalties) simulate_shootout(cup, 0, penalties);
    goals[isSecond]          = myGoals;
    goals[!isSecond]         = rivalGoals;
    nodePenalties[isSecond]  = penalties[0];
    nodePenalties[!isSecond] = penalties[1];

    cup->alive = record_match(cup, node, goals, nodePenalties) == cup->mine[0];
    simulate_round(cup, node);
    if (cup->alive) cup->mine[1] = cup->round;
    while (!cup->alive && cup->round < CUP_ROUNDS) /* the player is out: play it to the end */
        simulate_round(cup, node);
}
