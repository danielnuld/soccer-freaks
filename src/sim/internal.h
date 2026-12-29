/* What the files of the match simulation share. Nothing outside src/sim includes this. */
#ifndef SIM_INTERNAL_H
#define SIM_INTERNAL_H
#include "../data/clips.h"
#include "../match.h"
#include "../teams.h"
#include "vec.h"
#include <string.h>

/* ---- ball.c ---- */
extern Ball ball;
extern Vec3 hitPoint; /* where the last sound or spark comes from */
extern float hitForce;
extern int coreEvents;                       /* EV_* of this frame */
extern int ballInGoal, ballCaught, goalDone; /* goalDone: this goal has already been counted */
extern unsigned seed;
float random01(void);
void ball_fly(Ball *b, float dt);
void ball_ground(Ball *b, float dt);
void ball_roll(Ball *b, float dt);
/* t: where along the segment, 0..1. */
Vec3 closest_on_segment(Vec3 p, Vec3 a, Vec3 b, float *t);
/* Bounces off a capsule whose ends move at startV and endV. Returns the speed of the hit, 0 if there was none. */
float ball_hit_capsule(Ball *b, Vec3 start, Vec3 end, float radius, Vec3 startV, Vec3 endV, float bounce,
                       float friction);
void ball_hit_posts(Ball *b);
/* Velocity that takes the ball to target in arrival seconds, with its spin and the air. */
Vec3 ball_solve_launch(Ball b, Vec3 target, float arrival);
/* Where and when the ball crosses the plane at z. */
Vec3 ball_predict_at(Ball b, float z, float *arrival);

/* ---- net.c ---- */
extern Vec3 net[NET_POINTS], netRest[NET_POINTS];
extern int netAlive; /* physics steps until the net is considered still */
void net_init(void);
void net_step(void);

/* ---- pose.c ---- */
/* A pose is POSE_FIELDS numbers, indexed by the P_* of data/clips.h. */
typedef struct {
    Vec3 a, b;
    float radius, bounce; /* radius and bounce */
    int bone;             /* the bone it follows */
} Capsule;
#define CAPSULE_COUNT 14
#define RUNNING       -1   /* clip: the running cycle */
#define PIVOT_HEIGHT  .95f /* the body leans around the hips, at this height */
extern const Capsule CAPSULES[];
void clip_pose(int clip, float t, float *pose);
float clip_length(int clip);
void run_pose(float distance, float speed, float *pose);
void pose_mirror(float *pose);
void skeleton_build(Actor *actor);
/* From the ground plane of the body to the world. */
Vec3 actor_ground_point(const Actor *actor, float x, float z);
/* Changes the origin of the actor without moving the body, to join clips captured in different places. */
void actor_rebase(Actor *actor, Vec3 pos, float yaw);
/* The same, with the origin under the hips. */
void actor_reanchor(Actor *actor);
/* Where a capsule is at one moment of a clip, relative to the origin. blend: 0..1 along the capsule. */
Vec3 clip_part(int clip, float t, float yaw, int capsule, float blend);

/* ---- dive.c ---- */
typedef struct {
    int on, mode;
    Vec3 crossing, start;             /* where the ball crosses the line of the keeper, and where the keeper started */
    float arrival, elapsed, vx, aimY; /* arrival: when the ball gets there */
    Vec3 handTarget, clipHands;       /* where the hands go, and where they are in the captured dive */
    float lean, side;                 /* lean of the body, and side: 1 towards +x, -1 towards -x */
    float reach, prepared;            /* reach: 0 the ball comes to the body, 1 full stretch */
} DiveState;
extern DiveState keeperDive;
/* Aims at the ball in flight. error: metres the keeper misreads it by, only with mode 0. */
void dive_start(int mode, float error);
void dive_step(float dt);

/* ---- state.c ---- */
enum { ST_FREE, ST_STRIKE, ST_TACKLE, ST_SLIDE, ST_FALL, ST_SKILL, ST_GESTURE, ST_DIVE }; /* what a player is doing */
enum { SIDE_STEPS = -2 }; /* clip: short steps without turning the body */
/* Arms laid over the clip. */
enum { ARMS_NONE, ARMS_HOLD, ARMS_UP, ARMS_THROW, ARMS_PARTY, ARMS_CONSOLE, ARMS_ROLL };
enum { SKILL_STEPOVER, SKILL_CUT, SKILL_ROULETTE, SKILL_ELASTICO, SKILL_NUTMEG };
enum { LAUNCH_GROUND, LAUNCH_AIR };
enum { PATH_POINTS = 44 };

/* match_digest() reads Player, Windup and Pending byte by byte: a new layout changes every recorded digest.
   Times are in seconds. Those marked "countdown" go down to 0. */
typedef struct {
    Actor a;
    int team, slot; /* slot 0 is the keeper */
    int active, state, trait;
    int yellow, sentOff;
    int strafe;     /* moves without turning: the body faces target */
    int arms;       /* ARMS_* */
    int teleported; /* placed by a camera cut: contacts must not see it as speed */
    float skill[6]; /* STAT_*, 0..1 */
    float topSpeed, mass;
    float clipTime, stateTime; /* in the current state, and how long it lasts */
    float penalised;           /* countdown: slowed down after a mistake */
    float noTouch;             /* countdown: cannot touch the ball */
    float touchCooldown;       /* countdown: has just touched it */
    float thinkTime;           /* countdown: until the CPU decides again */
    float stamina;             /* 0..1 */
    float target;              /* yaw to face */
    float wantedSpeed, wantX, wantZ;
    float armsWeight, shuffle, idleTime; /* shuffle: 0..1 of the side step cycle */
    float accelBoost;                    /* smoothed acceleration, leans the body */
    Vec3 v, center, centerPrev;          /* center: the hips on the ground */
    Vec3 goalPos;                        /* where they are going */
    Vec3 footTarget, plant[2];           /* plant: where each planted foot stepped */
    int plantOn[2];
    float footWeight, interceptTime;
    float routeTime, skillExitTime; /* countdowns: on the way to routePoint, sprinting after a skill */
    Vec3 interceptPoint, routePoint;
    float touchIn; /* until the next touch while dribbling */
    float handsWeight;
    Vec3 handsTarget; /* keeper: relative to the body */
    int strongFoot;   /* RIGHT_FOOTED... */
    int skillKind, side;
    int outcome;                /* of a tackle or skill: 1 missed, 2 going to hit the opponent */
    int mirrored;               /* the clip plays mirrored */
    int tackleVictim;           /* the opponent a late tackle is going to hit */
    int reaching, foot;         /* a foot is going for the ball; 0 left, 1 right */
    int shielding;              /* shielding the ball */
    float skillYaw, skillSpeed; /* when the skill started */
    float severity;             /* of the late tackle, 0..1 */
    float heading;              /* where the last touch sent the ball */
    struct {
        int b; /* button */
        float t, charge;
        Vec3 d;
    } queued; /* action kept for when the ball arrives */
} Player;

/* A kick on its way: the ball goes to the foot and leaves when it is touched. */
typedef struct {
    int on, kicker; /* i: who kicks */
    int launch;     /* LAUNCH_* */
    int isDeadBall, isShot, isPass;
    int released;                     /* the button is no longer held */
    Vec3 contactPoint, target;        /* where foot and ball meet, and where the ball is sent */
    float timeLeft;                   /* seconds until the contact */
    float arrival, speed, side, lift; /* flight time, speed along the ground, and spin */
} Windup;

/* The ball is dead: what comes next, for whom, where, and in how long. */
typedef struct {
    int on, phase, team;
    Vec3 p;
    float t;
} Pending;

typedef struct {
    int taker;    /* taker */
    int stage;    /* 0 preparing, 2 taken, 3 about to pass to m */
    int receiver; /* receiver */
    float t;
} SetPiece;

typedef struct {
    int turn;  /* the team that shoots */
    int stage; /* 0 preparing, 1 the ball is on its way, 2 decided */
    float t;
} ShootoutTurn;

typedef struct {
    int offender, victim; /* who fouled, and who was fouled */
    int card;             /* 0 none, 1 yellow, 2 second yellow, 3 red */
    int isPenalty;
    Vec3 spot;
    float contactTime, gap; /* time left with the leg on the opponent; distance between the legs */
} Foul;

typedef struct {
    float t;
    int kind, side;
} SkillInput;

/* side and lift are spins around the vertical and the horizontal axis. */
typedef struct {
    int clip;
    float speed, side, lift, deflection;
} StrikeKind;

extern const StrikeKind STRIKES[SHOT_KINDS];
extern const float PATH_STEP;    /* seconds between points of path */
extern Actor player[MAX_ACTORS]; /* showcase; player[1] is also where the dive is worked out */
extern Player people[PEOPLE];    /* team 0, team 1 and the referee */
extern PlayerView views[PEOPLE];
extern MatchState game;
extern MatchConfig config;
extern PowerState powers;
extern int events; /* EV_* not yet read by match_events() */
extern int cameraCut;
extern float matchClock, bonusTime; /* bonusTime: seconds of stoppages */
extern float cameraYaw;

/* Players by index into people, -1 for nobody. */
extern int owner, lastTouch, inHands, receiverIndex, lastKicker, divingKeeper;
extern int controlled[2], presser[2], secondPresser[2];
extern int wallBy; /* who gave the last pass, for the one-two */
extern float wallAge;

extern Vec3 path[PATH_POINTS]; /* where the ball is going to be */
extern Vec3 pitchNet[2][NET_POINTS];
extern int netSide;       /* which goal the simulated net is */
extern int passInFlight;  /* the ball is travelling from a pass */
extern int shotLive;      /* a shot is travelling: 1 wide, 2 on target */
extern int canCatch;      /* the keeper holds the shot: 1 yes, 0 parries it, -1 not decided */
extern int keeperRush[2]; /* a person asks their keeper to come out */
extern int helper[2];     /* a teammate presses too */
extern float flightTime, holdTime, goalTime, looseTime; /* since: the kick, the catch, the control, nobody has it */
extern float possessionTime[2];                         /* seconds of possession */

extern Windup windup;
extern int windupKind, shotKind; /* GOAL_* */
extern float shotDistance;
extern float hurry; /* seconds taken off the windup of a quick kick */
extern Pending pending;
extern SetPiece setPiece;
extern ShootoutTurn shootoutTurn;
extern Foul foul;

/* By pad or by team, what people are asking for. */
extern int prevButtons[2], chargeButton[2];
extern float chargeTime[2], aimStickX[2];
extern int possessionMemory[2]; /* 2 has it, 1 lost it and nobody has it, 0 the others do */
extern SkillInput skillInput[2];
extern Vec3 spacePoint; /* where the stick asks for a pass into space */
extern int hasSpace;

/* For replays: frames recorded, and in which of them each thing happened. incidentKind: 1 goal, 2 foul. */
extern int framesRecorded, incidentStrike, incidentClock, incidentKind;
/* Ball, net and showcase actors as before kick-off. */
void core_reset(void);

/* ---- pitch.c ---- */
#define INJURY_CHANCE .16f /* of a hard tackle */

/* Who is in each place, who is about to enter, and what is left of each member of the squad. */
typedef struct {
    signed char onPitch[TEAM_SIZE], queued[TEAM_SIZE]; /* queued: -1 for no change */
    unsigned char left[SQUAD_SIZE], injured[SQUAD_SIZE];
    float stamina[SQUAD_SIZE];
} SquadSlot;
extern SquadSlot squadSlot[2];

float wrap_angle(float angle);
float distance_flat(Vec3 a, Vec3 b);
Vec3 flatten(Vec3 v);
Vec3 direction(float yaw);
float heading_of(Vec3 v);
float bell_noise(void); /* close to a normal distribution, deviation about .57 */

/* 1 when the team attacks towards +z, -1 towards -z. */
float attack_sign(int team);
/* Metres from their own goal line. */
float upfield(int team, Vec3 p);
Vec3 pitch_point(int team, float x, float distance);
/* The goal they shoot at. */
Vec3 target_goal(int team);
int in_own_area(Vec3 p, int team);
Vec3 inside_pitch(Vec3 p, float margin);
/* Half a turn around the center spot: takes the far goal to z = 0. */
void ball_flip(Ball *b);
Vec3 to_goal_space(Vec3 p, int isFarGoal);

const PlayerInfo *info_of(int i);
float stamina_max(int i); /* what is left of the player for the whole match, 0..1 */
float stamina_cap(int i); /* how far the stamina recovers after a sprint */
int is_injured(int i);
int is_cpu(int team);
/* People get help to dribble, control and tackle. */
int is_assisted(int i);
/* 0..4 for a CPU team against a person, -1 when both are even. */
int difficulty_of(int team);
/* Added to shooting, passing, dribbling, defence and handling; never to pace or strength. */
float technique_of(int team);
/* Reactions, reading of the game and pressing, 0..1. */
float awareness_of(int team);
void emit(int event);

/* ---- body.c ---- */
extern int mirrorNextClip; /* player_play() enters its clip mirrored */
void player_clip(Player *j, int clip, float blendTime);
/* Only for camera cuts. */
void player_teleport(Player *j, Vec3 p, float yaw);
/* Enters a clip that travels by itself without moving the hips. */
void player_play(Player *j, int clip, float t0, float yaw, float blendTime);
/* Back to running at the speed of the hips. */
void player_release_clip(Player *j);
void player_move(Player *j, float dt);
/* lookAt: what the head follows. */
void player_pose(Player *j, float dt, Vec3 lookAt);
void player_finish_pose(Player *j);
int keeper_may_handle(int i);
void keeper_pose_hands(Player *j, float dt);

/* ---- strike.c ---- */
/* index into Actor.caps and CAPSULES */
enum {
    CAP_CHEST,
    CAP_HEAD,
    CAP_UPPER_ARM_L,
    CAP_FOREARM_L,
    CAP_HAND_L,
    CAP_UPPER_ARM_R,
    CAP_FOREARM_R,
    CAP_HAND_R,
    CAP_THIGH_L, /* from here on, legs only */
    CAP_SHIN_L,
    CAP_FOOT_L,
    CAP_THIGH_R,
    CAP_SHIN_R,
    CAP_FOOT_R
};
enum { VOLLEY_SHOT, VOLLEY_CLEARANCE, VOLLEY_PASS };
/* lead: seconds before contact at which the clip starts; capsule: body part that meets the ball, a CAP_ value */
void windup_start(int i, int clip, float lead, Vec3 destination, Vec3 from, int capsule, int isDeadBall);
void windup_release(void);
void windup_adjust(Player *j, float dt);
int strike_connects(void);
void windup_cancel(void);
float pressure_on(int i); /* metres to the closest rival */
Vec3 through_point(int team, const Player *receiver, float passLength);
void pass_to(int i, int receiver, int button); /* BTN_PASS, BTN_THROUGH or BTN_CROSS */
/* x, y: target on the goal plane; force 0..1; curl -1..1 */
void shoot_at(int i, int kind, float x, float y, float force, float curl, int isDeadBall);
int strike_volley(int i, int mode, Vec3 dir); /* 1 if the ball could be met in the air */

/* ---- contact.c ---- */
enum { CARD_NONE, CARD_YELLOW, CARD_SECOND_YELLOW, CARD_RED };
void take_ball(int i);
void first_touch(int i);
void keeper_catch(int i);
void tackle_start(int i);
void tackle_resolve(int i);
Vec3 ankle_of(const Player *victim, Vec3 from); /* the one closest to "from" */
void late_tackle(int i, float dt);
void slide_start(int i);
void slide_step(int i);

/* ---- skills.c ---- */
void skill_start(int i, int kind, int side); /* SKILL_*; side 1 is the player's left, -1 the right */
void skill_step(int i, float dt);

/* ---- ball_play.c ---- */
int own_side(int team);           /* goal the team defends: 0 at z = 0, 1 at the far end */
extern int regretBy;              /* who has just missed a shot, -1 nobody: regrets it while the ball goes out */
extern float footGapProbe;        /* for the tests: metres from foot to ball at the last dribbling touch */
Vec3 rolling_spin(Vec3 velocity); /* spin of a ball that rolls without slipping */
/* metres from the ball to the skin; u: 0..1 between the previous and the current pose */
float body_gap(const Player *j, float u);
float chest_gap(const Player *j, float u); /* trunk, head and arms only */
void owner_chase(void);
void ball_step(float u, float inverseDt); /* one sub-step of DT; inverseDt: 1 / seconds between the two poses */

/* ---- keeper.c ---- */
/* what Player.skill holds for a goalkeeper, instead of STAT_* */
enum { KEEPER_DIVING, KEEPER_HANDLING, KEEPER_KICKING, KEEPER_REFLEXES, KEEPER_POSITIONING };
void dive_at_shot(int i, float error); /* error: metres short of the ball */
void dive_wrong(int i, float x);       /* x, y: goal space, where its own goal is at z = 0 */
void dive_late(int i, float x, float y);
void dive_pose(Player *j, float dt);
void keeper_ai(int i);

/* ---- ai.c ---- */
/* Place of an outfield player in the formation, in metres. `x` is to the side and `kx` how much of the ball's x is
 * added to it; `du` is ahead of the ball, or behind it when negative; `lo`..`hi` limit the distance to the own goal
 * line. Slot 1 is always a back and slot 4 always a forward. */
typedef struct {
    signed char x;
    float kx;
    signed char du, lo, hi;
} Slot;
enum { LINE_BACK, LINE_MIDDLE, LINE_FRONT };
extern int formation[2], tactic[2];
int ball_is_loose(void);
void go_to(Player *self, Vec3 goal, float speed, int strafe);
float time_to_ball(int i);
void path_predict(void);
int best_pass(int i, float *value, int *button);
void cpu_shoot(int i, int isDeadBall);
void cpu_on_ball(int i);
const Slot *slot_of(int i);
int line_of(int i);
void support_attack(int i);
void assign_marks(int team);
void press_ball(int i, int carrier);
void defend_zone(int i);
void outfield_ai(int i);

/* ---- human.c ---- */
extern Vec3 lastStick[2]; /* last direction of each pad, to show where a charged kick is aimed */
int choose_receiver(int i, Vec3 aim, float charge);
int shot_kind_for(int buttons);
void perform_action(int i, int buttons, float charge, Vec3 aim, int isDeadBall);
Vec3 stick_direction(const PadInput *pad);
int charge_update(int padIndex, const PadInput *pad, float dt, float *charge);
void human_control(int team, const PadInput *pad, float dt);

/* ---- bumps.c ---- */
#define HURRY_LIMIT 12.f /* seconds a person gets to take a set piece */
void resolve_bumps(float dt);

/* ---- squad.c ---- */
void place_ball(Vec3 spot);
int active_player_from(int team, int slot);
int best_at(int team, int stat);
void dive_clear(void);
void place_player(int i, float x, float u);
void load_player(int i);
int can_enter(int team, int s);
void apply_subs(void);

/* ---- rules.c ---- */
void phase_enter(int phase);
void phase_step(const PadInput *in, float dt);

/* ---- set_piece.c ---- */
enum { SET_PIECE_WAITING, SET_PIECE_TAKEN = 2, SET_PIECE_THROWING }; /* SetPiece.ready */
enum { SHOOTOUT_AIMING, SHOOTOUT_IN_FLIGHT, SHOOTOUT_REACTION };     /* ShootoutTurn.inFlight */
#define HURRY_WARNING 4.f         /* seconds before HURRY_LIMIT when the whistle and the countdown begin */
void keeper_guess_penalty(int i); /* on the kick, the keeper chooses a side */
void go_to_shootout(void);
void end_half(void);
int is_time_up(void); /* the half has run out of time, added time included */
void set_piece_step(const PadInput *in, float dt);
void shootout_step(const PadInput *in, float dt);

/* ---- gestures.c ---- */
void play_gesture(Player *person, int clip, float start, float blend); /* start: second of the clip */
void celebrate_step(const PadInput *in, float dt);
void referee_step(void);
void idle_gestures(void); /* ends every gesture */
void idle_walk(void);     /* everybody stops */

/* ---- ceremony.c ---- */
typedef struct {
    int team, won, act; /* team, whether it won, CHAMPION_* */
    int medal[TEAM_SIZE];
    float medalTime; /* seconds since the medals began */
} Ceremony;
extern Ceremony ceremony;
void ceremony_place(int act); /* starts an act */
void ceremony_step(float t, float dt);

/* ---- powers.c ---- */
typedef struct {
    int i;         /* who casts */
    int countered; /* the rival pressed in time */
    int spent;     /* the rival already pressed, in time or not */
} PowerCast;
extern PowerCast cast;
extern const unsigned char POWER_OF_TRAIT[TRAITS];
extern int chosenPower[2];
int power_of(int i); /* the one the CPU uses with this player */
void meter_add(int team, float amount);
void power_fail(float refund);     /* cancels the cast and leaves the meter at refund */
int power_cast(int i, Vec3 stick); /* by who has the ball; without stick it aims by itself. 0 if not possible */
void power_defend(int team);       /* R3 without the ball: counters a cast, or else raises the ice wall */
void powers_step(float dt);
void ice_hit(void);    /* the wall is a plane in front of the goal; fire breaks it, but dies there */
int fire_burns(int i); /* fire goes through people and knocks rivals over. 1: this body does not touch the ball */
int dive_versus_power(int i); /* the keeper reads a countered power and falls for the rest. 1: already diving */
#endif
