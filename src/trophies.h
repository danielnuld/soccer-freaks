/* trophies.h: the game's own trophies, and the balls and teams they unlock. Except for TR_VERSUS they only count
   against the CPU. */
#ifndef TROPHIES_H
#define TROPHIES_H
#include "match.h"

/* The saved game keeps them as bits: never change the order, only add at the end. */
enum {
    /* bronze */
    TR_GOAL,
    TR_WIN,
    TR_DRIBBLE,
    TR_SAVE,
    TR_POST,
    TR_PARTY,
    TR_GALLERY,
    TR_VERSUS,
    TR_SHOOTOUT,
    TR_HEADER,
    TR_PLACED,
    TR_ROCKET,
    /* silver */
    TR_CHIP,
    TR_OUTSIDE,
    TR_FREE_KICK,
    TR_LONG_SHOT,
    TR_HAT_TRICK,
    TR_THRASHING,
    TR_CLEAN_SHEET,
    TR_COMEBACK,
    TR_LAST_GASP,
    TR_POSSESSION,
    TR_FAIR_PLAY,
    TR_TEN_MEN,
    TR_TOUR,
    TR_ALL_PARTIES,
    /* gold */
    TR_BICYCLE_KICK,
    TR_CUP,
    TR_LEGEND,
    TR_ALL_FLAGS,
    TR_HUNDRED_GOALS,
    /* all the others */
    TR_PLATINUM,
    TROPHIES_COUNT
};

typedef struct {
    unsigned done;           /* a bit for each trophy */
    unsigned celebrations;   /* celebrations done in a match */
    unsigned seen;           /* celebrations watched in the gallery */
    unsigned short goals;    /* goals scored */
    unsigned short teams;    /* countries that have won a match */
    unsigned short stadiums; /* stadiums where a match was won */
    unsigned short unused;
} Trophies;

typedef struct {
    int user; /* side of the player, -1 nobody */
    int cpu;  /* 1: the rival is the CPU */
    int level, team, stadium;
    int shootout; /* 1: the match is only a shootout */
    int isCupFinal;
} TrophyContext;

extern Trophies trophies;

enum { BALL_CLASSIC, BALL_FIRE, BALL_ICE, BALL_NEON, BALL_GOLD, BALL_FREAK, BALLS_COUNT };
int trophies_ball_unlocked(int ball);

enum { STARS_NEED_COUNTRIES = 4 }; /* countries to win with for the team of stars */
int trophies_team_unlocked(int team);

int trophy_grade(int trophy);                 /* 0 bronze, 1 silver, 2 gold, 3 platinum */
int trophy_progress(int trophy, int *target); /* how far it is, out of target */

void trophies_award(int trophy);
void trophies_celebration_seen(int celebration);
void trophies_merge(const Trophies *other); /* keeps the best of both */

/* The trophy being announced, or -1. progress: 0..1 of its notice. */
int trophies_notice(float dt, float *progress);

/* Every frame of a match, and once at the end. ballZ: where the ball is along the pitch. */
void trophies_match_step(const MatchState *s, int events, float ballZ, float dt, const TrophyContext *context);
void trophies_match_end(const MatchState *s, const TrophyContext *context);
#endif
