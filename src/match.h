/* The match as the rest of the game sees it: start it, step it every frame and look at the result to draw it.

   Units are metres, seconds and radians. The pitch goes from x = -22 to 22 and from z = 0 to 64, with a goal at each
   end (side 0 at z = 0, side 1 at z = 64). Team 0 attacks towards z = 0 in the first half. A yaw points to x =
   sin(yaw), z = cos(yaw).

   People are numbered 0..TEAM_SIZE-1 for team 0, TEAM_SIZE..PLAYERS-1 for team 1, and PLAYERS for the referee, whose
   place is taken by the coach after a cup final. The first of each team is the keeper. */
#ifndef MATCH_H
#define MATCH_H
#include "core.h"

/* ---- pitch ---- */

#define PITCH_HALF_WIDTH 22.f
#define PITCH_LENGTH     64.f
#define AREA_HALF_WIDTH  13.f
#define AREA_DEPTH       13.f
#define PENALTY_DISTANCE 11.f /* from the goal line. The centre circle has a radius of 6 */

/* ---- input ---- */

/* With the ball: pass, through ball, cross and shoot, on cross, triangle, square and circle.
   Without it: cross presses, square slides, circle tackles, triangle brings the keeper out, L1 changes player and R1
   sends a team mate to press. R2 sprints. L2 shields the ball. */
enum {
    BTN_PASS       = 1,
    BTN_THROUGH    = 2,
    BTN_CROSS      = 4,
    BTN_SHOOT      = 8,
    BTN_R1         = 16,
    BTN_L1         = 32,
    BTN_L2         = 64,
    BTN_R2         = 128,
    BTN_START      = 256,
    BTN_UP         = 512, /* up and down change the tactic; left and right, the formation */
    BTN_DOWN       = 1024,
    BTN_LEFT       = 2048,
    BTN_RIGHT      = 4096,
    BTN_POWER      = 8192, /* R3: cast the power, raise the ice wall or counter the rival */
    BTN_PICK_POWER = 16384 /* SELECT */
};

/* Sticks go from -1 to 1, y upwards, and turn with the camera. The right one dribbles, relative to where the player
   looks: forward stepover, side cut, diagonal elastico, back roulette, L2 + forward nutmeg. */
typedef struct {
    float x, y, rx, ry;
    int buttons; /* BTN_* held down */
} PadInput;

/* ---- setup ---- */

enum { FORMATION_321, FORMATION_231, FORMATION_222, FORMATIONS };
enum { TACTIC_BALANCED, TACTIC_ATTACK, TACTIC_HOLD, TACTICS };

typedef struct {
    int team[2];    /* index in TEAMS */
    int human[2];   /* pad that plays each team, 0 or 1; -1 for the CPU */
    int minutes;    /* real minutes per half */
    int difficulty; /* 0..4 */
    int knockout;   /* 1: a draw goes to a shoot-out; 2: only the shoot-out is played */
    unsigned seed;
    int formation[2], tactic[2];
    int classic; /* 1: no powers */
} MatchConfig;

/* ---- state ---- */

enum {
    PH_WALKOUT,
    PH_KICK_OFF,
    PH_PLAY,
    PH_GOAL,
    PH_FOUL,
    PH_CARD,
    PH_FREE_KICK,
    PH_PENALTY,
    PH_THROW_IN,
    PH_GOAL_KICK,
    PH_CORNER,
    PH_HALF_TIME,
    PH_FULL_TIME,
    PH_SHOOTOUT,
    PH_CHAMPION
};

/* How a goal was scored, one bit each. */
enum {
    GOAL_PLACED       = 1,
    GOAL_POWER        = 2, /* the special shot, L1 + R1 */
    GOAL_CHIP         = 4,
    GOAL_OUTSIDE      = 8, /* with the outside of the foot */
    GOAL_BICYCLE_KICK = 16,
    GOAL_HEADER       = 32,
    GOAL_FREE_KICK    = 64,
    GOAL_OTHER        = 128
};

/* Events for effects and sound, together with the EV_* of core.h. */
enum {
    EV_WHISTLE = 1024,
    EV_TRAP    = 2048,
    EV_SKILL   = 4096,
    EV_FOUL    = 8192,
    EV_PASS    = 16384,
    EV_SLIDE   = 32768,
    EV_SAVE    = 65536
};

typedef struct {
    int phase; /* PH_* */
    int score[2];
    int half;              /* 1, 2, or 3 for the shoot-out */
    int minute, second;    /* of the match clock; goes on past 45 and 90 */
    int addedTime;         /* minutes announced, 0 until 45 or 90 */
    int possession;        /* team that has or takes the ball; the winner at full time */
    int lastGoal;          /* team that scored it, -1 for none */
    int celebration;       /* CEL_* */
    int card;              /* 0 none, 1 yellow, 2 second yellow, 3 red. Already known in PH_FOUL */
    int lead;              /* the person to look at: scorer, offender or taker */
    int rival;             /* and the other one: beaten keeper or fouled player */
    int shootout[2][10];   /* 1 scored, 0 missed */
    int penaltiesTaken[2]; /* how many of those are valid */
    float goalEnd;         /* phaseTime when the celebration ends and the replay may start */
    float celebrationTime; /* seconds into the celebration, -1 while still running to it */
    float phaseTime;       /* seconds in this phase */
    int receiver;          /* who the pass on its way goes to, -1 for nobody */
    int shots[2], onTarget[2], fouls[2], passes[2], goodPasses[2], yellows[2], reds[2];
    float possessionShare[2]; /* 0..1 */
    int goalKind;             /* GOAL_* bits of the last goal, 0 if it did not come from a shot */
    float goalDistance;       /* metres */
} MatchState;

typedef struct {
    int team;   /* index in TEAMS, -1 for the referee */
    int number; /* on the shirt */
    int active; /* 0: not on the pitch */
    int clip;   /* CLIP_*, -1 running, -2 side steps */
    int keeper, yellows, sentOff;
    int controller; /* pad that controls the player, -1 for none */
    Vec3 pos;       /* the hips, on the ground */
    float yaw, speed, stamina;
    const Mat4 *bones; /* BONES matrices */
} PlayerView;

const MatchState *match_state(void);
const PlayerView *match_player(int i);
const Ball *match_ball(void);
const Vec3 *match_net(int side); /* NET_POINTS, in pitch coordinates */
int match_events(void);          /* EV_* bits since the last call */
int match_has_cut(void);         /* 1 if somebody was relocated since the last call: the camera must cut */
unsigned match_digest(void);     /* of the whole state, to check that pausing changes nothing */

/* ---- running it ---- */

void match_start(const MatchConfig *c);
void match_step(const PadInput in[2], float dt); /* split inside into shorter steps */
void match_skip_scene(void);                     /* the walk-out, a celebration, a card, half time... */
void match_set_camera_yaw(float yaw);            /* where the camera looks, to turn the sticks. PI / 2 at the start */

extern int match_side_level[2]; /* for tests: difficulty of each side when the CPU plays itself, -1 for even */

/* ---- what a person is aiming at ---- */

enum { AIM_NONE, AIM_PASS, AIM_SHOT };

/* While a button is being held. Pass: who gets it and where they are. Shot: p is a point of the goal. */
int match_aim(int pad, Vec3 *p, int *who);
int match_penalty_aim(int pad, Vec3 *p); /* 1 if this pad is taking a penalty; p as in a shot */
float match_charge(int pad);             /* 0..1 while a pass or shot is being charged, -1 if not */

/* Seconds this pad has left to take the set piece, 0 while there is no hurry. At the end it is taken anyway. */
float match_hurry(int pad);

/* ---- tactics and squad ---- */

/* team: 0 or 1. k: place on the pitch, 0..TEAM_SIZE-1. s: player of the squad, 0..SQUAD_SIZE-1. */
int match_formation(int team);
int match_tactic(int team);
int match_squad_index(int i);           /* s of the person i */
float match_condition(int team, int s); /* 0..1 */
int match_is_injured(int team, int s);
int match_can_enter(int team, int s); /* on the bench, and has not been taken off */

/* Substitutions wait for the next stoppage. s = -1 cancels the one of that place. Returns 0 if it is not possible. */
int match_request_sub(int team, int k, int s);
int match_requested_sub(int team, int k); /* s, or -1 for none */

/* ---- powers ---- */

/* Seconds before the end of a cast in which R3 counters it. Seconds of play: in slow motion they last about .4. */
#define COUNTER_WINDOW .15f

enum { POWER_NONE, POWER_FIRE, POWER_GHOST, POWER_TELEPORT, POWER_ICE };

/* Whether the chosen power can be used, or what is missing. */
enum { PWR_CHARGING, PWR_READY, PWR_NEEDS_BALL, PWR_NEEDS_NO_BALL, PWR_TOO_FAR };

typedef struct {
    float meter[2];       /* 0..1 */
    int power[2];         /* POWER_* chosen by each team */
    int ready[2];         /* PWR_* */
    float refusedTime[2]; /* seconds since R3 was pressed in vain */

    int kind;          /* POWER_* being cast, POWER_NONE if there is none */
    int caster;        /* who casts it */
    float timeLeft;    /* seconds of play until it goes off */
    int countered;     /* the last one was countered... */
    float counterTime; /* ...this many seconds ago */

    int ballPower;       /* POWER_* the ball carries in flight */
    int side;            /* 0..2: where the false balls of the ghost shot appear */
    float ballPowerTime; /* seconds it has carried it */

    Vec3 begin, end;    /* of the teleport */
    float teleportTime; /* seconds since the last one */

    float iceTime; /* seconds the wall has left */
    float iceZ;
    int iceTeam;
    int iceBroken;       /* 1: the last hit was fire and broke it */
    float iceBrokenTime; /* seconds since that hit */
} PowerState;

const PowerState *match_powers(void);

/* ---- the end of a cup final ---- */

/* Acts of the ceremony when it was won. The hug lasts 10 s; the medals, about 2 s each. */
enum { CHAMPION_HUG, CHAMPION_MEDALS, CHAMPION_TROPHY };

/* z of each medallist from the middle of the stage, shifted to leave room for the table of the trophy. The stage is
   centred on x = 9, z = 32 and is .45 high. */
#define PODIUM_X(k) ((TEAM_SIZE / 2 - (k)) * 1.1f + .25f)

void match_champion_start(int team, int won); /* after PH_FULL_TIME */
int match_champion_act(void);                 /* CHAMPION_*, -1 if the final was lost or is not over */
int match_has_medal(int i); /* on the chest; for the coach (PLAYERS), 1 while the medal is in the hands */

/* ---- staging people without a match, for the intro ---- */

enum { CLIP_MIRRORED = 256 }; /* added to a CLIP_*: left and right swapped */

void match_clear_stage(void);
void match_place_actor(int i, int clip, float t, Vec3 p, float yaw);
void match_place_ball(Vec3 p);

/* ---- replay ---- */

/* Call replay_record every frame: it decides by itself what is worth keeping. replay_window says what there is to show,
   replay_seek prepares one instant, and the rest return that instant to be drawn. */
enum { REPLAY_NONE, REPLAY_GOAL, REPLAY_FOUL };

void replay_clear(void);
void replay_record(float dt);
int replay_window(float *begin, float *strike, float *incident, float *end); /* REPLAY_*; times in seconds */
void replay_seek(float seconds);
const Mat4 *replay_bones(int i); /* 0 if this person was not on the pitch */
const Ball *replay_ball(void);
const Vec3 *replay_net(int side);
int replay_power(void); /* POWER_* the ball was carrying */
int replay_kilobytes(void);

extern const signed char CELEBRATION_CLIPS[]; /* CLIP_* of each CEL_* */
#endif
