/* Freak powers. The meter fills by playing well and pays for one power. Every cast is announced: the game slows down
   and a ring closes on the caster. A rival who presses R3 just as the ring closes counters it. */
#include "internal.h"

#define SECONDS_TO_FILL    260 /* of play, for a meter that earns nothing else */
#define SHOT_RANGE         27  /* metres from the goal */
#define TELEPORT_REACH     6.5f
#define TELEPORT_WARNING   .42f /* seconds of play before it happens */
#define ICE_SECONDS        2.4f
#define ICE_DISTANCE       1.1f /* metres from the wall to the goal line */
#define REFUND_INTERRUPTED .6f  /* meter given back when play stops during the cast */
#define REFUND_FAILED      .4f  /* or when the caster loses the ball */

const unsigned char POWER_OF_TRAIT[TRAITS] = {POWER_FIRE, POWER_GHOST, POWER_FIRE,  POWER_TELEPORT, POWER_TELEPORT,
                                              POWER_FIRE, POWER_FIRE,  POWER_GHOST, POWER_ICE};
PowerCast cast;
int chosenPower[2] = {POWER_FIRE, POWER_FIRE}; /* picked with SELECT, kept from one match to the next */

int power_of(int i)
{
    return i % TEAM_SIZE ? POWER_OF_TRAIT[people[i].trait] : POWER_ICE;
}

void meter_add(int team, float amount)
{
    if (!config.classic && game.half < 3) powers.meter[team] = clampf(powers.meter[team] + amount, 0, 1);
}

void power_fail(float refund)
{
    powers.meter[people[cast.i].team] = refund;
    powers.kind                       = 0;
}

/* Chance that the CPU counters a power. */
static float cpu_reflex(int team)
{
    return clampf(.10f + .42f * (awareness_of(team) - .3f), .08f, .55f);
}

static void knock_over(int i, float yaw)
{
    Player *victim = people + i;
    player_play(victim, CLIP_STUMBLE, 0, yaw, .12f);
    victim->state     = ST_FALL;
    victim->clipTime  = 0;
    victim->stateTime = clip_length(CLIP_STUMBLE) - .05f;
}

/* ---- casting ---- */

static int can_cast(int i, int power)
{
    const Player *caster = people + i;
    if (config.classic || power == POWER_ICE || powers.meter[caster->team] < 1) return 0;
    if (powers.kind || powers.ballPower) return 0;
    if (game.phase != PH_PLAY || pending.on || windup.on || inHands >= 0 || owner != i) return 0;
    if (i % TEAM_SIZE == 0 || caster->state != ST_FREE || caster->penalised > 0) return 0;
    return distance_flat(caster->center, ball.p) <= 1.25f && ball.p.y <= .5f;
}

static int prepare_teleport(int i, Vec3 stick)
{
    const Player *caster = people + i;
    Vec3 heading =
        length(stick) > .2f ? normalize(stick) : normalize(flatten(sub(target_goal(caster->team), caster->center)));
    powers.begin = caster->center;
    powers.end   = inside_pitch(add(caster->center, scale(heading, TELEPORT_REACH)), 1.5f);
    if (distance_flat(powers.end, caster->center) < 3) return 0;
    powers.timeLeft = TELEPORT_WARNING;
    return 1;
}

static int prepare_shot(int i, int power, Vec3 stick)
{
    int team       = people[i].team;
    int keeper     = team ? 0 : TEAM_SIZE;
    Vec3 goal      = target_goal(team);
    float distance = distance_flat(goal, ball.p);
    float x        = length(stick) > .2f ? clampf(stick.x * 1.35f, -1, 1) * 2.9f
                                         : (people[keeper].center.x > 0 ? -1 : 1) * (1.6f + 1.2f * random01());
    if (distance > SHOT_RANGE) return 0;
    hurry = 0;
    shoot_at(i, SHOT_POWER, x, 1, .8f, 0, 0);
    windup.target   = vec3(x + bell_noise() * .35f, .4f + 1.3f * random01(), goal.z);
    windup.side     = 0;
    windup.lift     = 0;
    windup.arrival  = distance / (power == POWER_FIRE ? 33 : 22);
    powers.timeLeft = windup.timeLeft;
    return 1;
}

int power_cast(int i, Vec3 stick)
{
    int team  = people[i].team;
    int power = is_cpu(team) ? power_of(i) : chosenPower[team];
    if (!can_cast(i, power)) return 0;
    int ready = power == POWER_TELEPORT ? prepare_teleport(i, stick) : prepare_shot(i, power, stick);
    if (!ready) return 0;
    powers.meter[team] = 0;
    powers.kind        = power;
    powers.caster      = i;
    powers.countered   = 0;
    cast.i             = i;
    cast.spent         = 0;
    cast.countered     = is_cpu(!team) && random01() < cpu_reflex(!team);
    return 1;
}

void power_defend(int team)
{
    if (powers.kind && people[cast.i].team != team) {
        if (cast.spent) return;
        cast.spent = 1;
        if (powers.timeLeft < COUNTER_WINDOW) cast.countered = 1;
        return;
    }
    if (config.classic || powers.meter[team] < 1 || powers.iceTime > 0) return;
    if (game.phase != PH_PLAY || pending.on) return;
    if (!is_cpu(team) && chosenPower[team] != POWER_ICE) return;
    powers.meter[team] = 0;
    powers.iceTime     = ICE_SECONDS;
    powers.iceTeam     = team;
    powers.iceZ        = own_side(team) ? PITCH_LENGTH - ICE_DISTANCE : ICE_DISTANCE;
}

/* ---- the cast, frame by frame ---- */

/* The rival who takes the ball from a countered teleport, or -1. */
static int nearest_free_rival(const Player *caster)
{
    int first = caster->team ? 0 : TEAM_SIZE;
    int found = -1;
    float gap = 7;
    for (int i = first; i < first + TEAM_SIZE; i++) {
        if (i % TEAM_SIZE == 0 || !people[i].active || people[i].state != ST_FREE) continue;
        float distance = distance_flat(people[i].center, caster->center);
        if (distance >= gap) continue;
        gap   = distance;
        found = i;
    }
    return found;
}

static void teleport_countered(Player *caster)
{
    int rival       = nearest_free_rival(caster);
    owner           = -1;
    caster->noTouch = .8f;
    Vec3 away =
        rival >= 0 ? normalize(flatten(sub(people[rival].center, ball.p))) : vec3(0, 0, -attack_sign(caster->team));
    ball.v = scale(away, 5);
    if (rival >= 0) people[rival].noTouch = 0;
    knock_over(cast.i, caster->a.yaw);
    powers.countered   = 1;
    powers.counterTime = 0;
    coreEvents |= EV_BODY;
}

static void teleport_arrive(Player *caster)
{
    const float speed = 5.5f;
    powers.begin      = caster->center;
    Vec3 heading      = normalize(flatten(sub(powers.end, powers.begin)));
    actor_rebase(&caster->a, powers.end, heading_of(heading));
    caster->center      = powers.end;
    caster->centerPrev  = powers.end;
    caster->v           = scale(heading, speed);
    caster->a.speed     = speed;
    caster->plantOn[0]  = 0;
    caster->plantOn[1]  = 0;
    caster->teleported  = 1;
    caster->wantX       = heading.x;
    caster->wantZ       = heading.z;
    caster->wantedSpeed = caster->topSpeed;
    ball.p              = add(powers.end, scale(heading, .55f));
    ball.p.y            = BALL_RADIUS;
    ball.v              = caster->v;
    powers.teleportTime = 0;
    int first           = caster->team ? 0 : TEAM_SIZE;
    for (int i = first; i < first + TEAM_SIZE; i++) {
        if (i % TEAM_SIZE && distance_flat(people[i].center, powers.begin) < 4)
            people[i].penalised = maxf(people[i].penalised, .55f);
    }
}

static void teleport_step(float dt)
{
    Player *caster = people + cast.i;
    if (owner != cast.i || caster->state != ST_FREE) {
        power_fail(REFUND_FAILED);
        return;
    }
    caster->wantedSpeed = minf(caster->wantedSpeed, 1.5f);
    caster->thinkTime   = .1f;
    powers.timeLeft -= dt;
    if (powers.timeLeft > 0) return;
    if (cast.countered)
        teleport_countered(caster);
    else
        teleport_arrive(caster);
    powers.kind = 0;
}

/* A countered shot is steered to where the keeper can reach it. */
static void aim_at_keeper(int team)
{
    const Player *keeper = people + (team ? 0 : TEAM_SIZE);
    windup.target.x      = clampf(windup.target.x, keeper->center.x - 1.1f, keeper->center.x + 1.1f);
    windup.arrival       = maxf(windup.arrival, distance_flat(windup.target, ball.p) / 20);
}

static void shot_cast_step(void)
{
    if (windup.on && windup.kicker == cast.i) {
        powers.timeLeft = windup.timeLeft;
        if (cast.countered && windup.timeLeft < COUNTER_WINDOW) aim_at_keeper(people[cast.i].team);
        return;
    }
    if (lastKicker != cast.i || flightTime >= .1f) {
        power_fail(REFUND_FAILED);
        return;
    }
    powers.ballPower     = powers.kind;
    powers.ballPowerTime = 0;
    powers.side          = (int)(random01() * 2.99f);
    powers.kind          = 0;
    if (cast.countered) {
        powers.countered   = 1;
        powers.counterTime = 0;
    }
}

static void cast_step(float dt)
{
    if (game.phase != PH_PLAY || pending.on)
        power_fail(REFUND_INTERRUPTED);
    else if (powers.kind == POWER_TELEPORT)
        teleport_step(dt);
    else
        shot_cast_step();
}

/* ---- every frame ---- */

/* carrier: who has the ball in this team, or -1. */
static int power_readiness(int team, int carrier)
{
    int power = powers.power[team];
    if (powers.meter[team] < 1) return PWR_CHARGING;
    if (power == POWER_ICE) return carrier < 0 ? PWR_READY : PWR_NEEDS_NO_BALL;
    if (carrier < 0) return PWR_NEEDS_BALL;
    if (power != POWER_TELEPORT && distance_flat(target_goal(team), ball.p) > SHOT_RANGE) return PWR_TOO_FAR;
    return PWR_READY;
}

static void meter_step(int team, float dt)
{
    if (game.phase == PH_PLAY) meter_add(team, dt / SECONDS_TO_FILL);
    int carrier = owner >= 0 && people[owner].team == team ? owner : -1;
    if (!is_cpu(team))
        powers.power[team] = chosenPower[team];
    else
        powers.power[team] = carrier < 0 ? POWER_ICE : power_of(carrier);
    powers.refusedTime[team] += dt;
    powers.ready[team] = power_readiness(team, carrier);
}

static void ball_power_step(float dt)
{
    if (!powers.ballPower) return;
    powers.ballPowerTime += dt;
    if (owner >= 0 || inHands >= 0 || goalDone || pending.on || powers.ballPowerTime > 1.6f || length(ball.v) < 9)
        powers.ballPower = 0;
}

/* The CPU raises the wall when it sees the shot coming. */
static void cpu_wall_step(float dt)
{
    if (!windup.on || !windup.isShot || windup.timeLeft >= .06f) return;
    int team = !people[windup.kicker].team;
    if (is_cpu(team) && powers.meter[team] >= 1 && powers.iceTime <= 0 &&
        random01() < .35f * awareness_of(team) * dt * 30)
        power_defend(team);
}

void powers_step(float dt)
{
    powers.teleportTime += dt;
    powers.counterTime += dt;
    powers.iceBrokenTime += dt;
    wallAge += dt;
    if (powers.iceTime > 0) powers.iceTime -= dt;
    if (config.classic) return;
    for (int team = 0; team < 2; team++)
        meter_step(team, dt);
    if (powers.kind) {
        cast_step(dt);
        return;
    }
    ball_power_step(dt);
    cpu_wall_step(dt);
}

/* ---- what powers do to the ball and to the others ---- */

void ice_hit(void)
{
    if (powers.iceTime <= 0 || goalDone) return;
    int side     = own_side(powers.iceTeam);
    Vec3 p       = to_goal_space(ball.p, side);
    float speedZ = side ? -ball.v.z : ball.v.z; /* negative towards the goal */
    if (speedZ > -.5f || p.z > ICE_DISTANCE + BALL_RADIUS || p.z < .5f) return;
    if (absf(p.x) > GOAL_HALF_WIDTH + .3f || p.y > GOAL_HEIGHT + .25f) return;
    coreEvents |= EV_POST;
    hitPoint             = ball.p;
    hitForce             = length(ball.v);
    shotLive             = 0;
    powers.iceBrokenTime = 0;
    powers.iceBroken     = powers.ballPower == POWER_FIRE;
    if (powers.iceBroken) powers.iceTime = 0;
    float bounce = powers.iceBroken ? .16f : .38f;
    ball.v.z     = (side ? -1 : 1) * maxf(4, -speedZ * bounce);
    ball.v.x *= .5f;
    ball.v.y *= .6f;
    powers.ballPower = 0;
}

int fire_burns(int i)
{
    /* Coming off the wall, the ball must not hit the back of the keeper. */
    if (i == powers.iceTeam * TEAM_SIZE && powers.iceBrokenTime < .6f) return 1;
    if (powers.ballPower != POWER_FIRE || lastKicker < 0 || i == lastKicker) return 0;
    if (people[i].team == people[lastKicker].team) return 1;
    if (powers.countered) return 0;
    if (i % TEAM_SIZE && people[i].state == ST_FREE && distance_flat(people[i].center, ball.p) < .75f &&
        ball.p.y < 1.9f)
        knock_over(i, people[i].a.yaw);
    return 1;
}

int dive_versus_power(int i)
{
    if (!powers.ballPower || lastKicker < 0 || people[lastKicker].team == people[i].team) return 0;
    if (powers.countered) {
        dive_at_shot(i, 0);
        canCatch = 1;
        return 1;
    }
    float beaten = powers.ballPower == POWER_FIRE ? .85f : .67f;
    if (random01() > beaten) return 0;
    dive_wrong(i, people[i].center.x + (ball.v.x > 0 ? -1 : 1) * (.9f + .6f * random01()));
    canCatch = 0;
    return 1;
}
