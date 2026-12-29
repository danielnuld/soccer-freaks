/* teams.h: the teams with their players, kits that can be told apart, the languages and the cup. */
#ifndef TEAMS_H
#define TEAMS_H

/* Colours are written 0xRRGGBB and kept 0xBBGGRR, as the console wants them. */
#define RGB(x) ((unsigned)(((x) & 255) << 16 | ((x) & 0xff00) | (x) >> 16))

/* On the pitch, 0 the goalkeeper. In the squad: 1 sweeper, 2 and 3 wings, 4 striker, 5 centre back, 6 midfielder, and
   from TEAM_SIZE on the bench. */
#define TEAM_SIZE 7
enum { SQUAD_SIZE = 10 };
enum { PLAYERS = 2 * TEAM_SIZE, PEOPLE = PLAYERS + 1 }; /* PEOPLE counts the referee, who comes last */

enum { LANG_ES, LANG_EN, LANG_PT, LANGUAGES };

/* 1..99. For a goalkeeper they mean diving, handling, kicking, reflexes, positioning and physical. */
enum { STAT_PACE, STAT_SHOT, STAT_PASS, STAT_DRIBBLE, STAT_DEFENCE, STAT_PHYSICAL, STATS };

/* What a player does better than their ratings say. */
enum {
    TRAIT_NONE,
    TRAIT_CURLER,     /* placed shots go where they are aimed */
    TRAIT_CANNON,     /* harder shots */
    TRAIT_SPEEDSTER,  /* higher top speed */
    TRAIT_MAGICIAN,   /* skill moves rarely fail */
    TRAIT_ROCK,       /* defenders: longer reach when tackling */
    TRAIT_AERIAL,     /* better headers and volleys */
    TRAIT_PASSER,     /* more accurate passes */
    TRAIT_BRICK_WALL, /* goalkeepers only: reaches more shots */
    TRAITS
};

/* PlayerInfo.hair */
enum {
    HAIR_QUIFF,
    HAIR_BUZZ,
    HAIR_LONG,
    HAIR_CURLS,
    HAIR_BALD,
    HAIR_AFRO,
    HAIR_MOHAWK,
    HAIR_PONYTAIL,
    HAIR_BRAIDS,
    HAIR_WAVY,
    HAIR_POMPADOUR,
    HAIR_FRINGE,
    HAIRSTYLES
};

/* PlayerInfo.face. One bit for each face that wears a modelled beard. */
enum { FACES = 24, BEARDED_FACES = 1 << 1 | 1 << 4 | 1 << 12 | 1 << 13 | 1 << 18 };

/* PlayerInfo.celebration */
enum {
    CEL_SIU,     /* jump and spin */
    CEL_CHOUCHA, /* "it's over" */
    CEL_ENZO,    /* "can't hear you" */
    CEL_PLANE,
    CEL_KNEES, /* knee slide */
    CEL_DANCE,
    CEL_LOTUS, /* meditation */
    CEL_HUSH,
    CEL_SKY,   /* points to the sky */
    CEL_SHIRT, /* takes the shirt off */
    CEL_PEACE, /* asks for peace, with a balloon */
    CEL_CHINA, /* rolls on the grass */
    CEL_BREAD, /* takes a bite */
    CEL_RING,
    CEL_KICKS, /* kick step */
    CEL_BINOCULARS,
    CEL_SNIPER, /* takes aim */
    CELEBRATIONS
};

typedef struct {
    const char *name;
    unsigned char number, face;
    unsigned char skin;      /* index in SKIN_COLORS */
    unsigned char hair;      /* HAIR_* */
    unsigned char hairColor; /* index in HAIR_COLORS */
    unsigned char stat[STATS], trait, celebration;
} PlayerInfo;

/* What the trim colour draws on the shirt. */
enum { PATTERN_PLAIN, PATTERN_STRIPES, PATTERN_HOOPS, PATTERN_SASH, PATTERN_CHECKS, PATTERNS };

typedef struct {
    const char *name[LANGUAGES], *code;                  /* code: three letters */
    unsigned shirt, sleeve, shorts, socks, trim, keeper; /* 0xBBGGRR */
    unsigned char pattern, flag;
    PlayerInfo players[SQUAD_SIZE];
} TeamInfo;

/* The countries, and the two special teams that have to be won. */
enum { COUNTRIES = 16, TEAM_LEGENDS = COUNTRIES, TEAM_STARS, TEAMS_COUNT };
extern TeamInfo TEAMS[TEAMS_COUNT]; /* only mod.c changes it */

/* 0xBBGGRR. After the common ones there is room for one per player of the countries, for mods. */
enum { SKIN_TONES = 8, HAIR_DYES = 16 };
extern unsigned SKIN_COLORS[SKIN_TONES + COUNTRIES * SQUAD_SIZE];
extern unsigned HAIR_COLORS[HAIR_DYES + COUNTRIES * SQUAD_SIZE];

int player_rating(const PlayerInfo *player, int isKeeper);
int team_rating(int team);

enum { RIGHT_FOOTED, LEFT_FOOTED, TWO_FOOTED };
int player_strong_foot(const PlayerInfo *player);

/* ---- kits ---- */

enum { KIT_AWAY = 1, KIT_KEEPER_CHANGED = 2 }; /* bits of Kit.alt */
typedef struct {
    unsigned shirt, sleeve, shorts, socks, trim, keeper; /* 0xBBGGRR */
    int pattern;                                         /* PATTERN_* */
    int alt;                                             /* the away kit, and a goalkeeper in another colour */
} Kit;
extern Kit AWAY_KITS[TEAMS_COUNT];

/* Fills kits so that both teams and their goalkeepers can be told apart. Returns who changed: bit 0 team a, bit 1 b. */
int kits_choose(int a, int b, Kit kits[2]);
unsigned kits_referee_color(const Kit kits[2]); /* a shirt unlike the other four */

/* ---- texts ---- */

#include "texts.h"
extern int language;
const char *text(int id); /* TXT_* in the current language, UTF-8 */

/* ---- cup of 16 ----
   A tree kept in arrays: nodes 0..15 are the teams in the order of the draw, and each node from 16 on is a match and
   holds its winner: 16..23 round of 16, 24..27 quarter-finals, 28..29 semi-finals and 30 the final. */

enum { CUP_ROUNDS = 4, CUP_FIRST_MATCH = 16, CUP_FINAL = 30, CUP_NODES = 31 };

/* The two that play match n come from nodes CUP_FEEDERS(n) and CUP_FEEDERS(n) + 1. */
#define CUP_FEEDERS(n) (((n) - CUP_FIRST_MATCH) * 2)

typedef struct {
    signed char teams[CUP_NODES];        /* -1: not known yet */
    signed char goals[CUP_NODES][2];     /* in the order of the feeders */
    signed char penalties[CUP_NODES][2]; /* -1: there was no shootout */
    int round;                           /* 0..3, CUP_ROUNDS when there is a champion */
    int mine[2];                         /* the player's team, and the round it reached (CUP_ROUNDS: champion) */
    int alive;                           /* 1 while the player has not been knocked out */
    unsigned seed;
} Cup;

void cup_start(Cup *cup, int mine, unsigned seed);
int cup_next_match(const Cup *cup, int *mine, int *rival); /* 0 when the player has no more matches */

/* Writes down the match of the player and simulates the rest of the round; if the player lost, the rest of the cup. */
void cup_report(Cup *cup, int myGoals, int rivalGoals, int myPenalties, int rivalPenalties);
#endif
