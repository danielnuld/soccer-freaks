/* Player movement and pose. */
#include "internal.h"

int mirrorNextClip;

static int index_of(const Player *j)
{
    return j - people;
}

static int is_owner(const Player *j)
{
    return owner == index_of(j);
}

/* Which way the person or the CPU wants to go. */
static float wanted_heading(const Player *j)
{
    return arctan2(j->wantX, j->wantZ);
}

static float forward_speed(const Player *j)
{
    return j->v.x * sine(j->a.yaw) + j->v.z * cosine(j->a.yaw);
}

/* ---- changes of clip ---- */

void player_clip(Player *j, int clip, float blendTime)
{
    memcpy(j->a.from, j->a.pose, POSE_FIELDS * sizeof(float));
    j->a.clip   = clip;
    j->a.t      = 0;
    j->a.blend  = blendTime;
    j->mirrored = 0;
}

void player_teleport(Player *j, Vec3 p, float yaw)
{
    Actor *a       = &j->a;
    a->pos         = flatten(p);
    a->yaw         = yaw;
    a->clip        = RUNNING;
    a->t           = 1;
    a->blend       = 0;
    a->speed       = 0;
    a->tilt        = 0;
    a->ikWeight    = 0;
    j->state       = ST_FREE;
    j->clipTime    = 0;
    j->v           = vec3(0, 0, 0);
    j->center      = flatten(p);
    j->centerPrev  = flatten(p);
    j->goalPos     = flatten(p);
    j->target      = yaw;
    j->wantedSpeed = 0;
    j->penalised   = 0;
    j->noTouch     = 0;
    j->arms        = ARMS_NONE;
    j->armsWeight  = 0;
    j->footWeight  = 0;
    j->teleported  = 1;
    j->plantOn[0]  = 0;
    j->plantOn[1]  = 0;
    j->queued.t    = 0;
    j->routeTime   = 0;
    clip_pose(CLIP_IDLE, j->idleTime, a->pose);
    cameraCut = 1;
}

void player_play(Player *j, int clip, float t0, float yaw, float blendTime)
{
    Actor *a = &j->a;
    float first[POSE_FIELDS];
    clip_pose(clip, t0, first);
    if (mirrorNextClip) pose_mirror(first);
    Vec3 hips = yaw_to_world(vec3(first[P_HX], 0, first[P_HZ]), yaw);
    actor_rebase(a, vec3(j->center.x - hips.x, 0, j->center.z - hips.z), yaw);
    a->pose[P_ROLL] = 0;
    a->tilt         = 0;
    player_clip(j, clip, blendTime);
    a->t = t0;
}

void player_release_clip(Player *j)
{
    Actor *a = &j->a;
    j->state = ST_FREE;
    if (a->clip < 0) return;
    actor_reanchor(a);
    a->speed    = clampf(forward_speed(j), 0, 6.5f);
    j->v        = scale(direction(a->yaw), a->speed);
    j->clipTime = 0;
    player_clip(j, RUNNING, .25f);
    j->target = a->yaw;
}

/* ---- movement ---- */

/* What a player tries to do in a frame, before the grip of the feet has its say. */
typedef struct {
    Vec3 heading;
    float speed;
    float braking; /* m/s2 */
} Intent;

/* Tired players lose up to a fifth of their speed, and injured ones much more. */
static float speed_limit(const Player *j)
{
    float freshness = stamina_max(index_of(j));
    return j->topSpeed * (.80f + .20f * minf(1, j->stamina * 2)) * (.90f + .10f * minf(1, freshness * 2)) *
           (is_injured(index_of(j)) ? .60f : 1);
}

/* The ball was left to one side: first they go for it, and the next touch takes it where they want. */
static void chase_own_ball(const Player *j, Intent *intent)
{
    Vec3 toBall         = flatten(sub(add(ball.p, scale(ball.v, .10f)), j->center));
    float distance      = length(toBall);
    float turn          = absf(wrap_angle(heading_of(intent->heading) - j->a.yaw));
    float sharpestSpeed = distance > 1 ? 4.6f : distance > .75f ? 2.6f : 1;
    if (turn > .6f) {
        int isEscaping =
            is_assisted(owner) && distance > .45f && absf(wrap_angle(heading_of(intent->heading) - j->heading)) > .30f;
        float keepUp    = isEscaping ? length(ball.v) + 1.2f : 0;
        intent->speed   = minf(intent->speed, maxf(lerp(5.6f, sharpestSpeed, smoothstep(.6f, 1.6f, turn)), keepUp));
        intent->braking = 9.5f + 4 * smoothstep(.6f, 1.5f, turn);
    }
    if (dot(toBall, intent->heading) >= .8f * distance) return;
    float weight = smoothstep(.50f, 1.0f, distance);
    if (weight <= 0) return;
    Vec3 mixed      = add(scale(intent->heading, 1 - weight), scale(toBall, weight * 1.05f / distance));
    intent->heading = normalize(mixed);
}

static void step_sideways(Player *j, const Intent *intent, float dt)
{
    Actor *a    = &j->a;
    Vec3 change = sub(scale(intent->heading, intent->speed), j->v);
    float size  = length(change);
    float limit = 8 * dt;
    if (size > limit) change = scale(change, limit / size);
    j->v = add(j->v, change);
    a->yaw += clampf(wrap_angle(j->target - a->yaw) * 9, -5.5f, 5.5f) * dt;
    a->speed = length(j->v);
    a->tilt -= a->tilt * minf(1, 8 * dt);
    if (a->clip != SIDE_STEPS) player_clip(j, SIDE_STEPS, .15f);
}

/* Someone helped with the dribble turns the body once the foot has taken the ball that way. */
static int waits_for_touch(const Player *j)
{
    return is_owner(j) && is_assisted(owner) && j->touchIn > -.12f && j->touchCooldown <= 0 && !windup.on &&
           absf(wrap_angle(wanted_heading(j) - j->heading)) > .30f && distance_flat(ball.p, j->center) < 1.25f;
}

/* Radians per second. Sharp turns also slow the player down. */
static float turn_rate(const Player *j, Intent *intent)
{
    const Actor *a = &j->a;
    float rate     = 0;
    if (intent->speed > .15f) {
        float agility = .5f * (j->skill[STAT_DRIBBLE] + j->skill[STAT_PACE]);
        float turn    = wrap_angle(heading_of(intent->heading) - a->yaw);
        float limit   = minf(7 + 2.5f * agility, (7.5f + 2.5f * agility) / maxf(a->speed, .7f));
        if (absf(turn) > 1.05f) intent->speed = minf(intent->speed, 2.4f);
        rate = clampf(turn * 10, -limit, limit);
    } else {
        float turn = wrap_angle(j->target - a->yaw);
        if (absf(turn) > .4f || (a->speed < .3f && absf(turn) > .15f)) rate = clampf(turn * 5, -3.8f, 3.8f);
    }
    if (absf(rate) > 2.5f && waits_for_touch(j)) rate *= .30f;
    return rate;
}

static void run(Player *j, Intent *intent, float dt)
{
    Actor *a = &j->a;
    if (a->clip != RUNNING) {
        a->speed = maxf(0, forward_speed(j));
        player_clip(j, RUNNING, .15f);
    }
    float rate = turn_rate(j, intent);
    a->yaw += rate * dt;
    float before = a->speed;
    float push   = 7.6f + 1.6f * j->skill[STAT_PACE] - .78f * a->speed;
    a->speed += clampf(intent->speed - a->speed, -intent->braking * dt, push * dt);
    if (a->speed < 0) a->speed = 0;
    j->accelBoost += ((a->speed - before) / dt - j->accelBoost) * minf(1, 7 * dt);
    a->tilt += (clampf(-rate * a->speed / GRAVITY, -.42f, .42f) - a->tilt) * minf(1, 8 * dt);
    j->v = scale(direction(a->yaw), a->speed);
}

static void spend_stamina(Player *j, float dt)
{
    const float speed = j->a.speed, physical = j->skill[STAT_PHYSICAL];
    if (speed > 6.2f)
        j->stamina = maxf(0, j->stamina - dt * (.030f - .012f * physical));
    else
        j->stamina = minf(stamina_cap(index_of(j)), j->stamina + dt * (.018f + .012f * physical));
    if (index_of(j) >= PLAYERS || game.phase != PH_PLAY) return;
    /* Over the length of the match, so that short and long ones tire the same. */
    SquadSlot *squad = &squadSlot[j->team];
    float *left      = &squad->stamina[(int)squad->onPitch[j->slot]];
    float effort     = speed / 7;
    *left = maxf(0, *left - dt / (config.minutes * 120) * (.33f + 1.35f * effort * effort) * (1.3f - .6f * physical));
}

/* Inertia: players speed up, brake and turn as far as the grip of the foot allows. */
void player_move(Player *j, float dt)
{
    const float margin = 2.6f, marginBehindGoal = 3;
    Actor *a      = &j->a;
    Intent intent = {vec3(j->wantX, 0, j->wantZ), j->wantedSpeed * (j->penalised > 0 ? .3f : 1), 9.5f};
    intent.speed  = minf(intent.speed, speed_limit(j));
    if (is_owner(j) && inHands < 0 && !windup.on && !j->strafe && intent.speed > .15f) chase_own_ball(j, &intent);
    if (j->strafe && length(j->v) < 3.6f && intent.speed < 3.5f)
        step_sideways(j, &intent, dt);
    else
        run(j, &intent, dt);
    a->pos   = add(a->pos, scale(j->v, dt));
    a->pos.x = clampf(a->pos.x, -PITCH_HALF_WIDTH - margin, PITCH_HALF_WIDTH + margin);
    a->pos.z = clampf(a->pos.z, -marginBehindGoal, PITCH_LENGTH + marginBehindGoal);
    spend_stamina(j, dt);
}

/* ---- legs: running, side steps and planted feet ---- */

#define SIDE_STEP_RATE    2.7f /* cycles per second */
#define SIDE_STEP_CONTACT .56f /* share of the cycle a foot spends on the ground */
#define ANKLE_AHEAD       .06f /* from the ankle to the middle of the sole */

static void standing_pose(const Player *j, float *pose)
{
    int i = index_of(j);
    if (game.phase == PH_WALKOUT)
        clip_pose(CLIP_PROUD1 + (i == PLAYERS ? 0 : i % 3), j->idleTime + i * .7f, pose);
    else
        clip_pose(CLIP_IDLE, j->idleTime, pose);
}

/* Between standing and running the poses are mixed; above that, the stride gets longer. */
static void running_pose(Player *j, float dt, float *pose)
{
    Actor *a      = &j->a;
    float running = clampf(a->speed / 2.6f, 0, 1);
    float longer  = 1 + .30f * smoothstep(3.6f, 7, a->speed);
    a->stride += a->speed * dt / maxf(running, .2f) / longer;
    if (a->stride > STRIDE_LENGTH) a->stride -= STRIDE_LENGTH;
    if (running <= 0) {
        standing_pose(j, pose);
        return;
    }
    clip_pose(CLIP_RUN, a->stride / STRIDE_LENGTH * clip_length(CLIP_RUN), pose);
    pose[P_LFZ] *= longer;
    pose[P_RFZ] *= longer;
    pose[P_BEND] += clampf(j->accelBoost * .035f, -.22f, .22f);
    if (running >= 1) return;
    float standing[POSE_FIELDS];
    standing_pose(j, standing);
    for (int k = 0; k < POSE_FIELDS; k++)
        pose[k] = lerp(standing[k], pose[k], running);
}

static void side_step_pose(Player *j, float dt, float *pose)
{
    const float contact = SIDE_STEP_CONTACT, reach = contact / SIDE_STEP_RATE;
    Vec3 v     = yaw_to_local(j->v, j->a.yaw);
    float lift = .10f * minf(1, j->a.speed);
    clip_pose(j->slot ? CLIP_IDLE : CLIP_KEEPER, j->idleTime, pose);
    if (j->a.speed > .12f) {
        j->shuffle += dt * SIDE_STEP_RATE;
        j->shuffle -= (int)j->shuffle;
    }
    if (j->slot) {
        pose[P_HY] -= .07f;
        pose[P_BEND] += .16f;
        pose[P_LHY] += .06f;
        pose[P_RHY] += .06f;
    }
    for (int side = 0; side < 2; side++) {
        float cycle = j->shuffle + side * .5f;
        cycle -= (int)cycle;
        float along = cycle < contact ? .5f - cycle / contact : smoothstep(contact, 1, cycle) - .5f;
        float *foot = pose + (side ? P_RFX : P_LFX);
        foot[0] += v.x * reach * along;
        foot[2] += v.z * reach * along;
        if (cycle > contact) foot[1] += lift * sine(PI * (cycle - contact) / (1 - contact));
    }
}

/* Moves the foot to where it stepped. weight: 0..1. */
static void plant_foot(Player *j, int side, float weight)
{
    const Actor *a = &j->a;
    float *foot    = j->a.pose + (side ? P_RFX : P_LFX);
    /* The sole on the ground, with the lean of the body included. */
    float c = cosine(a->tilt), s = sine(a->tilt);
    float x = c * foot[0] - s * (foot[1] - PIVOT_HEIGHT);
    float y = PIVOT_HEIGHT + s * foot[0] + c * (foot[1] - PIVOT_HEIGHT);
    float z = foot[2] + ANKLE_AHEAD;
    if (!j->plantOn[side]) {
        j->plantOn[side] = 1;
        j->plant[side]   = actor_ground_point(a, x, z);
    }
    Vec3 away = vec3(j->plant[side].x - a->pos.x, 0, j->plant[side].z - a->pos.z);
    if (away.x * away.x + away.z * away.z > 1) {
        j->plantOn[side] = 0;
        return;
    }
    Vec3 planted = yaw_to_local(away, a->yaw);
    x            = lerp(x, planted.x, weight);
    z            = lerp(z, planted.z, weight);
    y            = lerp(y, clampf(y, .06f, .095f), weight * .75f);
    foot[0]      = c * x + s * (y - PIVOT_HEIGHT);
    foot[1]      = PIVOT_HEIGHT - s * x + c * (y - PIVOT_HEIGHT);
    foot[2]      = z - ANKLE_AHEAD;
}

/* A foot stays where it stepped while it bears weight, and clears the grass while it flies. */
static void plant_feet(Player *j)
{
    static const struct {
        float start, length; /* of the contact, as shares of the cycle */
    } RUN_CONTACT[2]  = {{.29f, .27f}, {.80f, .33f}},
      STEP_CONTACT[2] = {{0, SIDE_STEP_CONTACT}, {.5f, SIDE_STEP_CONTACT}};
    const Actor *a    = &j->a;
    if (a->clip >= 0) {
        j->plantOn[0] = j->plantOn[1] = 0;
        return;
    }
    int isRunning = a->clip == RUNNING;
    float cycle   = isRunning ? a->stride / STRIDE_LENGTH : j->shuffle;
    float moving  = smoothstep(.25f, .9f, a->speed);
    for (int side = 0; side < 2; side++) {
        float start = isRunning ? RUN_CONTACT[side].start : STEP_CONTACT[side].start;
        float end   = isRunning ? RUN_CONTACT[side].length : STEP_CONTACT[side].length;
        float since = cycle - start;
        if (since < 0) since += 1;
        if (since < end && moving > 0) {
            plant_foot(j, side, moving * minf(1, (end - since) / .035f));
            continue;
        }
        j->plantOn[side] = 0;
        if (isRunning) j->a.pose[side ? P_RFY : P_LFY] += .045f * moving * sine(PI * (since - end) / (1 - end));
    }
}

/* ---- the rest of the body ---- */

static void look_at(Player *j, Vec3 target)
{
    float *pose = j->a.pose;
    float turn  = wrap_angle(heading_of(sub(target, j->a.pos)) - j->a.yaw);
    float neck  = clampf(turn, -1.05f, 1.05f) * (absf(turn) > 2.4f ? 0 : 1);
    pose[P_NY] += neck * .75f;
    pose[P_TW] += neck * .22f;
}

/* Tired players run bent over; injured ones limp with a hand on the thigh. */
static void show_condition(Player *j)
{
    float *pose     = j->a.pose;
    float tiredness = clampf(1 - stamina_max(index_of(j)) * 2.2f, 0, 1);
    pose[P_BEND] += .16f * tiredness;
    pose[P_NP] += .10f * tiredness;
    if (!is_injured(index_of(j))) return;
    float limp = maxf(0, sine(2 * PI * j->a.stride / STRIDE_LENGTH));
    pose[P_HY] -= .11f * limp;
    pose[P_ROLL] += .24f * limp;
    pose[P_BEND] += .24f;
    pose[P_NP] += .12f;
    pose[P_RHX] = -.17f;
    pose[P_RHY] = .86f;
    pose[P_RHZ] = .20f;
}

static void raise_arms(Player *j, float dt)
{
    /* Left hand; the right one is its reflection. */
    static const float HANDS[][3] = {
        [ARMS_HOLD] = {.12f, 1.17f, .30f},  [ARMS_UP] = {.12f, 1.90f, -.06f},     [ARMS_THROW] = {.13f, 1.72f, .42f},
        [ARMS_PARTY] = {.46f, 1.86f, .08f}, [ARMS_CONSOLE] = {.20f, 1.44f, .46f}, [ARMS_ROLL] = {.32f, 1.02f, .16f},
    };
    j->armsWeight += ((j->arms ? 1 : 0) - j->armsWeight) * minf(1, 9 * dt);
    if (j->armsWeight <= .02f || !j->arms) return;
    const float *to = HANDS[j->arms];
    for (int side = 0; side < 2; side++) {
        float *hand = j->a.pose + (side ? P_RHX : P_LHX);
        hand[0]     = lerp(hand[0], side ? -to[0] : to[0], j->armsWeight);
        hand[1]     = lerp(hand[1], to[1], j->armsWeight);
        hand[2]     = lerp(hand[2], to[2], j->armsWeight);
    }
}

/* ---- the foot that touches the ball ---- */

static int is_dribbling(const Player *j)
{
    return is_owner(j) && j->state == ST_FREE && j->a.clip == RUNNING && j->a.speed >= 1.7f && inHands < 0 &&
           !windup.on && ball.p.y < .3f;
}

/* The leg goes out to meet the ball, and follows it for a moment after the touch. */
static void time_touch(Player *j, float dt, int isDribbling)
{
    if (isDribbling && j->touchIn < .15f && j->touchCooldown < .15f && distance_flat(ball.p, j->a.pos) < 1.25f) {
        j->footTarget = add(ball.p, scale(sub(ball.v, j->v), clampf(j->touchIn, dt, .15f)));
        if (!j->reaching) {
            j->footWeight = 0;
            if (j->touchIn < -.05f) j->foot = j->plantOn[1] ? 0 : 1;
        }
        j->reaching   = 1;
        j->footWeight = minf(1, j->footWeight + 10 * dt);
        return;
    }
    if (j->reaching) j->footWeight = minf(j->footWeight, .85f);
    j->reaching = 0;
    if (isDribbling) j->footTarget = add(j->footTarget, scale(j->v, 1.18f * dt));
}

static void stretch_leg(Player *j, float dt, int isDribbling)
{
    if (j->footWeight <= .02f) return;
    const Actor *a = &j->a;
    Vec3 to        = yaw_to_local(sub(j->footTarget, a->pos), a->yaw);
    if (j->reaching && j->wantedSpeed > .3f) {
        /* It arrives from behind the ball, seen from where it is going to be sent. */
        float turn = clampf(wrap_angle(wanted_heading(j) - a->yaw), -1.9f, 1.9f);
        Vec3 aim   = direction(turn);
        float back = .17f + .07f * absf(aim.z);
        to.x -= aim.x * back;
        to.z += .24f - aim.z * back;
    }
    if (to.x * to.x + to.z * to.z < 1.1f) {
        int isRight  = isDribbling ? j->foot > 0 : to.x < a->pose[P_HX];
        float *foot  = j->a.pose + (isRight ? P_RFX : P_LFX);
        float weight = j->footWeight;
        foot[0]      = lerp(foot[0], to.x, weight);
        foot[1]      = lerp(foot[1], maxf(.09f, to.y - .03f), weight);
        foot[2]      = lerp(foot[2], to.z - (j->reaching ? .24f : .16f), weight);
    }
    if (!j->reaching) j->footWeight -= dt * 7;
}

/* ---- the whole pose ---- */

static void clip_or_steps_pose(Player *j, float dt, float *pose)
{
    Actor *a = &j->a;
    if (a->clip == RUNNING) {
        running_pose(j, dt, pose);
    } else if (a->clip == SIDE_STEPS) {
        side_step_pose(j, dt, pose);
    } else {
        clip_pose(a->clip, a->t, pose);
        if (j->mirrored) pose_mirror(pose);
    }
}

void player_pose(Player *j, float dt, Vec3 lookAt)
{
    Actor *a = &j->a;
    float next[POSE_FIELDS];
    a->t += dt;
    j->idleTime += dt;
    clip_or_steps_pose(j, dt, next);
    float weight = a->blend > 0 ? smoothstep(0, a->blend, a->t) : 1;
    for (int k = 0; k < POSE_FIELDS; k++)
        a->pose[k] = weight < 1 ? lerp(a->from[k], next[k], weight) : next[k];
    if (a->clip < 0) {
        a->pose[P_ROLL] = a->tilt;
        look_at(j, lookAt);
    }
    if (a->clip == RUNNING && a->speed > .4f) show_condition(j);
    plant_feet(j);
    raise_arms(j, dt);
    int isDribbling = is_dribbling(j);
    time_touch(j, dt, isDribbling);
    stretch_leg(j, dt, isDribbling);
}

void player_finish_pose(Player *j)
{
    Actor *a = &j->a;
    skeleton_build(a);
    j->center = actor_ground_point(a, a->pose[P_HX], a->pose[P_HZ]);
    if (!j->teleported) return;
    memcpy(a->capsulesPrev, a->capsules, sizeof a->capsulesPrev);
    j->centerPrev = j->center;
    j->teleported = 0;
}

/* ---- hands of the keeper ---- */

/* Inside their area, unless a teammate has just passed it to them. */
int keeper_may_handle(int i)
{
    int team         = people[i].team;
    int isPassedBack = passInFlight && lastKicker >= 0 && lastKicker != i && people[lastKicker].team == team;
    return in_own_area(ball.p, team) && !isPassedBack;
}

/* These choose where the hands go, and return 0 when there is nothing to go for. */

/* Takes a caught ball to the chest. */
static int hands_to_chest(Player *j, float dt)
{
    static Vec3 caughtAt;
    if (holdTime < dt * 1.5f) caughtAt = j->handsTarget;
    if (j->arms != ARMS_HOLD || holdTime >= 1.f) return 0;
    j->handsTarget = lerp3(caughtAt, vec3(0, 1.17f, .31f), smoothstep(.14f, .85f, holdTime));
    return 1;
}

/* Rolling it out, the hand takes the ball down to the grass and follows through. */
static int hands_to_roll(Player *j, float dt)
{
    if (windup.on && windup.kicker == index_of(j)) {
        Vec3 to        = yaw_to_local(sub(ball.p, j->a.pos), j->a.yaw);
        j->handsTarget = vec3(clampf(to.x, -.5f, .5f), clampf(to.y, .14f, 1.3f), clampf(to.z, .1f, .85f));
    } else {
        j->handsTarget = lerp3(j->handsTarget, vec3(-.12f, .85f, .62f), minf(1, 7 * dt));
    }
    return 1;
}

/* They go to the first point where the ball is going to be within reach. */
static int hands_to_ball(Player *j, float dt)
{
    enum { LOOK_AHEAD = 12 }; /* points of path */
    for (int k = 0; k < LOOK_AHEAD; k++) {
        Vec3 there = add(j->center, scale(j->v, k * PATH_STEP));
        if (path[k].y >= 2.4f || distance_flat(there, path[k]) >= .85f) continue;
        Vec3 to = sub(add(ball.p, scale(ball.v, k ? .02f : 0)), j->a.pos);
        if (k > 1) {
            to   = sub(path[k], add(j->a.pos, scale(j->v, k * PATH_STEP)));
            to.y = path[k].y;
        }
        to             = yaw_to_local(to, j->a.yaw);
        to             = vec3(clampf(to.x, -.62f, .62f), clampf(to.y, .14f, 2.3f), clampf(to.z, .20f, .72f));
        j->handsTarget = j->handsWeight < .05f ? to : lerp3(j->handsTarget, to, minf(1, 14 * dt));
        return 1;
    }
    return 0;
}

static int hands_step(Player *j, float dt)
{
    if (inHands == index_of(j)) return hands_to_chest(j, dt);
    if (j->arms == ARMS_ROLL) return hands_to_roll(j, dt);
    if (owner >= 0 || inHands >= 0 || game.phase != PH_PLAY || windup.on || pending.on) return 0;
    return keeper_may_handle(index_of(j)) && hands_to_ball(j, dt);
}

static void crouch(float *pose, float weight)
{
    pose[P_HY] -= .40f * weight;
    pose[P_HZ] -= .10f * weight;
    pose[P_BEND] += .74f * weight;
    pose[P_NP] += .15f * weight;
    pose[P_LFZ] += .20f * weight;
    pose[P_RFZ] -= .20f * weight;
}

/* The hands go to the ball before touching it, and the keeper crouches when it comes low. */
void keeper_pose_hands(Player *j, float dt)
{
    if (j->slot || j->a.clip >= 0 || j->state != ST_FREE) {
        j->handsWeight = 0;
        return;
    }
    int hasTarget = hands_step(j, dt);
    j->handsWeight += clampf(hasTarget - j->handsWeight, -3.5f * dt, 5 * dt);
    if (j->handsWeight < .01f) return;
    const Vec3 to = j->handsTarget;
    float weight  = smoothstep(0, 1, j->handsWeight);
    crouch(j->a.pose, smoothstep(1.05f, .22f, to.y) * weight);
    int isRightOnly = j->arms == ARMS_ROLL && inHands != index_of(j);
    for (int side = isRightOnly; side < 2; side++) {
        float *hand = j->a.pose + (side ? P_RHX : P_LHX);
        hand[0]     = lerp(hand[0], to.x + (side ? -.125f : .125f), weight);
        hand[1]     = lerp(hand[1], to.y, weight);
        hand[2]     = lerp(hand[2], to.z - .02f, weight);
    }
}
