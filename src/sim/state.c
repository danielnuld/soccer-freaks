/* What the whole simulation shares. internal.h says what each one is. */
#include "internal.h"

const StrikeKind STRIKES[SHOT_KINDS] = {
    [SHOT_POWER] = {CLIP_LACES, 31, 6, -10, .42f},     [SHOT_PLACED] = {CLIP_PLACED, 23.5f, 62, -6, .62f},
    [SHOT_DIPPING] = {CLIP_LACES, 25.5f, 8, 62, .40f}, [SHOT_KNUCKLE] = {CLIP_LACES, 28, 0, 0, .34f},
    [SHOT_CHIP] = {CLIP_CHIP, 13.2f, 0, -45, .30f},    [SHOT_OUTSIDE] = {CLIP_OUTSIDE, 25, -62, 0, .30f},
    [SHOT_LOW] = {CLIP_PLACED, 21, 10, 40, .5f},
};
const float PATH_STEP = .05f;

Actor player[MAX_ACTORS];
Player people[PEOPLE];
PlayerView views[PEOPLE];
MatchState game;
MatchConfig config;
PowerState powers;
int events;
int cameraCut;
float matchClock, bonusTime;
float cameraYaw = PI * .5f;

int owner, lastTouch, inHands, receiverIndex, lastKicker;
int divingKeeper = -1;
int controlled[2], presser[2], secondPresser[2];
int wallBy    = -1;
float wallAge = 9;

Vec3 path[PATH_POINTS];
Vec3 pitchNet[2][NET_POINTS];
int netSide;
int passInFlight, shotLive, canCatch;
int keeperRush[2], helper[2];
float flightTime, holdTime, goalTime, looseTime;
float possessionTime[2];

Windup windup;
int windupKind, shotKind;
float shotDistance, hurry;
Pending pending;
SetPiece setPiece;
ShootoutTurn shootoutTurn;
Foul foul;

int prevButtons[2], chargeButton[2];
float chargeTime[2], aimStickX[2];
int possessionMemory[2];
SkillInput skillInput[2];
Vec3 spacePoint;
int hasSpace;

int framesRecorded, incidentStrike, incidentClock, incidentKind;

void core_reset(void)
{
    ball        = (Ball){0};
    ball.rot[0] = ball.rot[4] = ball.rot[8] = 1;
    ball.p.y                                = BALL_RADIUS;
    for (int i = 0; i < MAX_ACTORS; i++)
        player[i].active = 0;
    coreEvents = ballInGoal = ballCaught = goalDone = 0;
    keeperDive.on                                   = 0;
    net_init();
}
