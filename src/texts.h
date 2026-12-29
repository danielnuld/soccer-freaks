/* texts.h: the texts of the game. text(TXT_*) gives one in the current language (UTF-8).
   Where a comment says "+ X (n)", that name is the first of n texts in the order of X. */
#ifndef TEXTS_H
#define TEXTS_H

enum {
    /* menus */
    TXT_TITLE,
    TXT_PRESS_START,
    TXT_MATCH,
    TXT_CUP_MODE,
    TXT_PENALTIES,
    TXT_TEAMS,
    TXT_OPTIONS,
    TXT_CONTROLS,
    TXT_VS_CPU,
    TXT_VS_PLAYER,
    TXT_CPU,
    TXT_P1,
    TXT_P2,
    TXT_VS,
    TXT_YOUR_TEAM,
    TXT_RIVAL,
    TXT_PICK_TEAM,
    TXT_PICK_RIVAL,
    TXT_PICK_STADIUM,
    TXT_LINEUP,
    TXT_RANDOM,
    TXT_PLAY,
    TXT_READY,
    TXT_WAITING,
    TXT_ACCEPT,
    TXT_BACK,
    TXT_CHANGE,
    TXT_YES,
    TXT_NO,
    TXT_LOADING,
    TXT_CONNECT_PAD,

    /* pause, end of a match and credits */
    TXT_PAUSE,
    TXT_RESUME,
    TXT_RESTART,
    TXT_QUIT,
    TXT_QUIT_SURE,
    TXT_LOSES_PROGRESS,
    TXT_LOSES_CUP,
    TXT_REMATCH,
    TXT_SKIP,
    TXT_REPLAY,
    TXT_CREDITS,
    TXT_CREDIT_AUTHOR,
    TXT_CREDIT_BODIES,
    TXT_CREDIT_CAPTURE,
    TXT_CREDIT_BICYCLE,
    TXT_CREDIT_TRAP,
    TXT_CREDIT_FONT,
    TXT_CREDIT_NOTE,

    /* options */
    TXT_VIDEO,
    TXT_VIDEO_MODE, /* + VIDEO_* (3) */
    TXT_480P,
    TXT_720P,
    TXT_VIDEO_CABLE,
    TXT_VIDEO_SURE,
    TXT_VIDEO_REVERTS,
    TXT_LANGUAGE,
    TXT_LANGUAGE_NAME, /* + LANG_* (3) */
    TXT_LANGUAGE_EN,
    TXT_LANGUAGE_PT,
    TXT_MINUTES,
    TXT_DIFFICULTY,
    TXT_LEVEL, /* + difficulty (5) */
    TXT_LEVEL_AMATEUR,
    TXT_LEVEL_PRO,
    TXT_LEVEL_WORLD,
    TXT_LEVEL_LEGEND,
    TXT_STADIUM,
    TXT_SMOOTH,
    TXT_RUMBLE,
    TXT_ON,
    TXT_OFF,
    TXT_MOD_BROKEN,

    /* notices of the match */
    TXT_GOAL,
    TXT_OWN_GOAL,
    TXT_FOUL,
    TXT_YELLOW_CARD,
    TXT_SECOND_YELLOW,
    TXT_RED_CARD,
    TXT_HALF_TIME,
    TXT_FULL_TIME,
    TXT_PENALTY,
    TXT_FREE_KICK,
    TXT_CORNER,
    TXT_THROW_IN,
    TXT_GOAL_KICK,
    TXT_KICK_OFF,
    TXT_ADVANTAGE,
    TXT_HALF1,
    TXT_HALF2,
    TXT_ADDED,
    TXT_OUT,
    TXT_POST,
    TXT_KEEPER_SAVE,
    TXT_TO_PENALTIES,
    TXT_SUDDEN_DEATH,
    TXT_YOU_WIN,
    TXT_YOU_LOSE,
    TXT_DRAW,
    TXT_WINS, /* before the name of a team */
    TXT_MAN_OF_THE_MATCH,

    /* statistics */
    TXT_STATISTICS,
    TXT_GOALS,
    TXT_POSSESSION,
    TXT_SHOTS,
    TXT_ON_TARGET,
    TXT_PASSES,
    TXT_ACCURACY,
    TXT_FOULS,
    TXT_YELLOWS,
    TXT_REDS,

    /* player cards */
    TXT_RATING,
    TXT_TRAIT,
    TXT_STAT,                               /* + STAT_* (6) */
    TXT_STAT_KEEPER  = TXT_STAT + 6,        /* the same six, for a goalkeeper */
    TXT_SHORT        = TXT_STAT_KEEPER + 6, /* + STAT_*, in three letters */
    TXT_SHORT_KEEPER = TXT_SHORT + 6,
    TXT_POSITION     = TXT_SHORT_KEEPER + 6, /* + place in the squad, 7 for the whole bench (8) */
    TXT_TRAITS       = TXT_POSITION + 8,     /* + TRAIT_* (9) */
    TXT_TRAITS_ABOUT = TXT_TRAITS + 9,       /* + TRAIT_* (9): what it does */

    /* cup */
    TXT_CUP = TXT_TRAITS_ABOUT + 9,
    TXT_DRAW_CEREMONY,
    TXT_BRACKET,
    TXT_ROUND, /* + Cup.round (4) */
    TXT_QUARTERS,
    TXT_SEMIFINAL,
    TXT_GRAND_FINAL,
    TXT_NEXT,
    TXT_YOU_ADVANCE,
    TXT_KNOCKED_OUT,
    TXT_CHAMPION,
    TXT_CHAMPIONS,
    TXT_RUNNER_UP,
    TXT_PEN,
    TXT_CUP_MODE_NEW,
    TXT_CUP_MODE_CONTINUES,
    TXT_OTHER_MATCHES,

    /* help with the controls: the interface draws the button */
    TXT_WITH_BALL,
    TXT_WITHOUT_BALL,
    TXT_C_MOVE,
    TXT_C_AIM,
    TXT_C_PASS,
    TXT_C_THROUGH,
    TXT_C_CROSS,
    TXT_C_SHOOT,
    TXT_C_RUN,
    TXT_C_SKILL,
    TXT_C_SHIELD,
    TXT_C_PLACED,
    TXT_C_CHIP,
    TXT_C_PRESS,
    TXT_C_MATE,
    TXT_C_SLIDE,
    TXT_C_TACKLE,
    TXT_C_SWITCH,
    TXT_C_KEEPER,
    TXT_C_PAUSE,

    /* penalties */
    TXT_KICK, /* + kind of shot (6) */
    TXT_KICK_PLACED,
    TXT_KICK_KNUCKLE,
    TXT_KICK_POWER,
    TXT_KICK_CHIP,
    TXT_KICK_OUTSIDE,
    TXT_STRENGTH,
    TXT_CURL,
    TXT_AIM_HERE,
    TXT_HOLD,
    TXT_DIVE,
    TXT_YOU_SHOOT,
    TXT_YOU_SAVE,
    TXT_SCREAMER,
    TXT_CAUGHT,
    TXT_SAVED,
    TXT_OFF_THE_POST,
    TXT_WENT_WIDE,
    TXT_MISSED,
    TXT_ANOTHER_SHOOTOUT,

    /* more options */
    TXT_VOLUME,
    TXT_CUP_CONTINUES,

    /* memory card */
    TXT_SAVE, /* + state - FK_SAVE_LOADING (10), in the order of save.h */
    TXT_SAVE_STORING,
    TXT_SAVE_LOADED,
    TXT_SAVE_READY,
    TXT_SAVE_NO_CARD,
    TXT_SAVE_UNFORMATTED,
    TXT_SAVE_FULL,
    TXT_SAVE_DAMAGED,
    TXT_SAVE_ERROR,
    TXT_SAVE_OTHER_CUP,

    /* skill moves with the right stick */
    TXT_STICK,
    TXT_SKILLS,                        /* + move (5): from forward to backward, and the nutmeg */
    TXT_SKILLS_ABOUT = TXT_SKILLS + 5, /* + move (5): where to push the stick */
    TXT_SKILLS_NOTE  = TXT_SKILLS_ABOUT + 5,

    /* celebrations */
    TXT_C_CELEBRATION,
    TXT_CELEBRATIONS, /* + button combination (15), not CEL_*: see gallery.c */
    TXT_CELEBRATIONS_NOTE = TXT_CELEBRATIONS + 15,
    TXT_PEACE, /* + line of the balloon (3) */
    TXT_GALLERY = TXT_PEACE + 3,
    TXT_GALLERY_PLAYER,
    TXT_GALLERY_SLOW,
    TXT_GALLERY_CHEQUE,
    TXT_GALLERY_SNIPER,
    TXT_GALLERY_FOOTER,

    /* balls */
    TXT_BALL,
    TXT_BALLS,                     /* + BALL_* (6) */
    TXT_BALLS_HOW = TXT_BALLS + 6, /* + BALL_* - 1 (5): how to win it */

    /* trophies */
    TXT_TROPHIES = TXT_BALLS_HOW + 5,
    TXT_TROPHY_FOOTER,
    TXT_TROPHY_NEW,
    TXT_TROPHY,                         /* + TR_* (32) */
    TXT_TROPHY_ABOUT = TXT_TROPHY + 32, /* + TR_* (32): how to win it */

    /* tactics and substitutions */
    TXT_TACTIC = TXT_TROPHY_ABOUT + 32, /* + TACTIC_* (3) */
    TXT_BENCH  = TXT_TACTIC + 3,
    TXT_C_TACTIC,
    TXT_C_FORMATION,
    TXT_SUBS,
    TXT_SUB,
    TXT_INJURY,
    TXT_SUB_NOTE,
    TXT_SUB_WHO,
    TXT_ALREADY_OFF,
    TXT_ON_PITCH,
    TXT_CANCEL,

    /* powers */
    TXT_POWERS,
    TXT_MODE_FREAK,
    TXT_MODE_CLASSIC,
    TXT_POWER, /* + POWER_* - 1 (4) */
    TXT_POWER_GHOST,
    TXT_POWER_TELEPORT,
    TXT_POWER_ICE,
    TXT_POWER_ABOUT, /* + POWER_* - 1 (4): what it does */
    TXT_POWER_ABOUT_GHOST,
    TXT_POWER_ABOUT_TELEPORT,
    TXT_POWER_ABOUT_ICE,
    TXT_POWER_FULL,
    TXT_POWER_COUNTER,
    TXT_COUNTER,
    TXT_NOW,

    /* teams that have to be won */
    TXT_LOCKED,
    TXT_TEAM_HOW,
    TXT_TEAM_HOW2,
    TXT_TEAM_SECRET,

    /* powers during the match */
    TXT_POWER_READY, /* + PWR_* - 1 (4) */
    TXT_POWER_NEEDS_BALL,
    TXT_POWER_NEEDS_NO_BALL,
    TXT_POWER_TOO_FAR,
    TXT_POWER_PICK,
    TXT_POWER_LAUNCH,

    /* various */
    TXT_SMOOTHNESS,
    TXT_STRONG_FOOT, /* + RIGHT_FOOTED.. (3) */

    /* intro */
    TXT_INTRO   = TXT_STRONG_FOOT + 3, /* + line (5) */
    TEXTS_COUNT = TXT_INTRO + 5        /* how many there are */
};
#endif
