/* Skill moves: while one lasts the ball follows a path tied to the body, and rivals close by may fall for it. */
#include "internal.h"

static const float CLIP_RATE = 1.25f; /* the captured moves play a little faster than life */

/* Everything that depends on how far the move has got. */
typedef struct {
    float now, before;      /* 0..1 of the move, in this step and in the previous one */
    Vec3 ahead, left, exit; /* exit: where the player leaves to */
} SkillMoment;

/* Captured clip of the move, or RUNNING if there is none. */
static int skill_clip(int kind)
{
    if (kind == SKILL_STEPOVER) return CLIP_SKILL_STEPOVER;
    if (kind == SKILL_ROULETTE) return CLIP_SKILL_ROULETTE;
    if (kind == SKILL_ELASTICO) return CLIP_SKILL_ELASTICO;
    return RUNNING;
}

/* 0..1. The window: with a rival too close or too far it goes wrong, and so does it when tired or at full speed. */
static float skill_failure_chance(int i, int kind)
{
    const Player *j = people + i;
    float pressure  = pressure_on(i);
    float skill     = j->skill[STAT_DRIBBLE] + (j->trait == TRAIT_MAGICIAN ? .12f : 0);
    float extra     = 0;
    if (kind == SKILL_NUTMEG) extra = pressure > 2.4f ? .25f : .10f;
    if (kind == SKILL_ELASTICO) extra = .05f;
    return .03f + .20f * (1 - skill) + (pressure < .95f ? .20f : 0) + (j->a.speed > 6 ? .08f : 0) +
           .1f * (1 - j->stamina) + extra;
}

void skill_start(int i, int kind, int side)
{
    Player *j = people + i;
    if (owner != i || inHands >= 0 || windup.on) return;
    if (j->state != ST_FREE || j->penalised > 0 || distance_flat(j->center, ball.p) > 1.1f) return;
    float failure = skill_failure_chance(i, kind);
    int clip      = skill_clip(kind);
    j->state      = ST_SKILL;
    j->clipTime   = 0;
    j->stateTime  = kind == SKILL_CUT ? .42f : .40f;
    j->skillKind  = kind;
    j->side       = side;
    j->outcome    = random01() < failure;
    j->skillYaw   = j->a.yaw;
    j->skillSpeed = j->a.speed;
    j->strafe     = 0;
    emit(EV_SKILL);
    if (clip != RUNNING) {
        player_play(j, clip, 0, j->a.yaw, .14f);
        j->stateTime = (clip_length(clip) - .03f) / CLIP_RATE;
    }
    j->mirrored = j->a.clip >= 0 && side < 0;
}

static Vec3 skill_exit(const Player *j, Vec3 ahead, Vec3 left)
{
    static const float TURN[] = {
        [SKILL_STEPOVER] = .55f, [SKILL_CUT] = 1.25f, [SKILL_ROULETTE] = .30f, [SKILL_ELASTICO] = .75f}; /* rad */
    if (j->skillKind == SKILL_NUTMEG) return add(ahead, scale(left, .5f * j->side));
    return direction(j->skillYaw + j->side * TURN[j->skillKind]);
}

/* The rivals close in front may bite, and are left standing for a while. */
static void fool_rivals(Player *j, Vec3 ahead)
{
    int isShowy    = j->skillKind == SKILL_ROULETTE || j->skillKind == SKILL_ELASTICO;
    int firstRival = j->team ? 0 : TEAM_SIZE;
    for (int k = firstRival; k < firstRival + TEAM_SIZE; k++) {
        Player *rival  = people + k;
        float distance = distance_flat(rival->center, j->center);
        if (!rival->active || rival->state == ST_DIVE || rival->state == ST_FALL || distance > 2.7f) continue;
        Vec3 d = sub(rival->center, j->center);
        if (d.x * ahead.x + d.z * ahead.z < -.3f) continue;
        int isCommitted = rival->state == ST_TACKLE || rival->state == ST_SLIDE;
        float chance    = .70f + .75f * (j->skill[STAT_DRIBBLE] - .8f * rival->skill[STAT_DEFENCE]) +
                       (isCommitted ? .3f : 0) + (j->trait == TRAIT_MAGICIAN ? .12f : 0) + (isShowy ? .06f : 0);
        if (j->outcome) chance *= .2f;
        if (random01() < chance) {
            meter_add(j->team, .15f);
            rival->penalised = .75f + .4f * random01();
            rival->a.speed *= .5f;
            rival->thinkTime = rival->penalised;
        } else if (distance < 1.5f && j->skillKind == SKILL_NUTMEG) {
            j->outcome = 1;
        }
    }
}

static void lose_ball(Player *j, Vec3 ahead, Vec3 left)
{
    owner      = -1;
    j->noTouch = .25f;
    ball.v     = add(scale(ahead, 3.2f + 2 * random01()), scale(left, (random01() - .5f) * 5));
    if (j->a.clip >= 0) player_release_clip(j);
    j->state     = ST_FREE;
    j->penalised = .2f;
    coreEvents |= EV_BOUNCE;
}

/* The nutmeg is a single push between the rival's legs. */
static void nutmeg_push(Player *j, const SkillMoment *m)
{
    if (m->before > .25f || m->now <= .25f) return;
    ball.v = scale(m->ahead, 8.2f);
    ball.w = rolling_spin(ball.v);
    coreEvents |= EV_BOUNCE;
    j->footTarget    = ball.p;
    j->footWeight    = 1;
    j->touchCooldown = .7f;
}

/* Where the ball should be, from the centre of the player. */
static Vec3 ball_offset(const Player *j, const SkillMoment *m, float reach)
{
    float u = m->now;
    int s   = j->side;
    if (j->skillKind == SKILL_STEPOVER) return add(scale(m->ahead, reach), scale(m->left, u > .75f ? s * .25f : 0));
    if (j->skillKind == SKILL_ELASTICO) { /* out and back in with the same touch */
        float x = u < .45f ? -.42f * smoothstep(0, .45f, u) : lerp(-.42f, .55f, smoothstep(.45f, .85f, u));
        return add(scale(m->ahead, reach), scale(m->left, s * x));
    }
    if (j->skillKind == SKILL_ROULETTE)
        return add(scale(m->ahead, .30f * cosine(PI * u) + .12f), scale(m->left, s * .30f * sine(PI * u)));
    return scale(normalize(lerp3(m->ahead, m->exit, smoothstep(.1f, .6f, u))), .48f);
}

/* Takes a foot to the ball in the moves that need it. */
static void move_foot(Player *j, const SkillMoment *m)
{
    float u = m->now;
    int s   = j->side;
    if (j->skillKind == SKILL_ELASTICO) {
        j->footTarget = add(ball.p, scale(m->left, u < .45f ? s * .1f : -s * .1f));
        j->footWeight = .8f;
    }
    if (j->skillKind == SKILL_CUT && u < .5f) {
        j->footTarget = ball.p;
        j->footWeight = .7f;
    }
}

static void pull_ball(const Player *j, Vec3 target)
{
    static const float MAX_SPEED = 9; /* m/s */
    Vec3 v                       = add(j->v, scale(sub(flatten(target), flatten(ball.p)), 11));
    float speed                  = length(v);
    if (speed > MAX_SPEED) v = scale(v, MAX_SPEED / speed);
    ball.v.x = v.x;
    ball.v.z = v.z;
    ball.w   = rolling_spin(ball.v);
}

/* Moves without a captured clip: the player runs, first ahead and then towards the exit. */
static void move_body(Player *j, const SkillMoment *m, float dt)
{
    Vec3 d      = normalize(m->now < .45f ? m->ahead : m->exit);
    float speed = minf(4.2f, maxf(3, j->a.speed));
    if (j->skillKind == SKILL_CUT) speed = 3.4f;
    if (j->skillKind == SKILL_NUTMEG) speed = 6;
    j->wantX       = d.x;
    j->wantZ       = d.z;
    j->wantedSpeed = speed;
    if (j->skillKind == SKILL_CUT && m->now > .2f)
        j->a.yaw += clampf(wrap_angle(heading_of(m->exit) - j->a.yaw) * 12, -9, 9) * dt;
    player_move(j, dt);
}

static void skill_finish(Player *j, Vec3 exit)
{
    if (j->a.clip >= 0) player_release_clip(j);
    j->state         = ST_FREE;
    j->a.speed       = maxf(j->a.speed, 4.2f);
    j->v             = scale(direction(j->a.yaw), j->a.speed);
    j->touchCooldown = j->skillKind == SKILL_NUTMEG ? .3f : 0;
    j->thinkTime     = .35f;
    exit             = normalize(exit);
    j->wantX         = exit.x;
    j->wantZ         = exit.z;
    j->wantedSpeed   = j->topSpeed;
    j->routePoint    = inside_pitch(add(j->center, scale(exit, 6)), 1.5f);
    j->routeTime     = .45f;
    j->skillExitTime = .45f;
}

void skill_step(int i, float dt)
{
    static const float BITE_TIME = .4f; /* of the move: when rivals decide */
    Player *j                    = people + i;
    int isClip                   = j->a.clip >= 0;
    float room                   = smoothstep(1.0f, 1.8f, pressure_on(i)); /* 0 with a rival on top */
    SkillMoment m;
    m.now    = j->clipTime / j->stateTime;
    m.before = (j->clipTime - dt) / j->stateTime;
    m.ahead  = direction(j->skillYaw);
    m.left   = vec3(m.ahead.z, 0, -m.ahead.x);
    m.exit   = skill_exit(j, m.ahead, m.left);
    if (isClip) { /* the clip was captured standing: keep part of the speed of the run for a moment */
        float carried = maxf(0, j->skillSpeed - 1.4f) * maxf(0, 1 - j->clipTime / .32f);
        j->a.t += dt * (CLIP_RATE - 1);
        j->a.pos = add(j->a.pos, scale(m.ahead, carried * room * dt));
    }
    if (m.before < BITE_TIME && m.now >= BITE_TIME) fool_rivals(j, m.ahead);
    if (j->outcome && m.now > .5f) {
        lose_ball(j, m.ahead, m.left);
        return;
    }
    if (j->skillKind == SKILL_NUTMEG) {
        nutmeg_push(j, &m);
    } else {
        move_foot(j, &m);
        pull_ball(j, add(j->center, ball_offset(j, &m, .32f + .18f * room)));
    }
    if (!isClip) move_body(j, &m, dt);
    if (j->clipTime >= j->stateTime) skill_finish(j, m.exit);
}
