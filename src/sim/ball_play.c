/* The ball during play: hands, bodies, dribbling, goals and boards. Runs in sub-steps of DT; u is how far the sub-step
 * is between the previous pose of the players (0) and the current one (1). */
#include "internal.h"

int regretBy = -1;
float footGapProbe;

int own_side(int team)
{
    if (game.phase == PH_SHOOTOUT) return 0;
    return attack_sign(team) > 0 ? 0 : 1;
}

Vec3 rolling_spin(Vec3 velocity)
{
    return vec3(velocity.z / BALL_RADIUS, 0, -velocity.x / BALL_RADIUS);
}

/* ---- end of the play ---- */

static void ball_dead(int phase, int team, Vec3 p, float delay)
{
    static const float REGRET_TIME = 1.7f; /* seconds */
    if (pending.on) return;
    int isMiss = (phase == PH_GOAL_KICK || phase == PH_CORNER) && shotLive;
    regretBy   = -1;
    if (isMiss && lastKicker >= 0 && lastKicker < PLAYERS && lastKicker % TEAM_SIZE) regretBy = lastKicker;
    if (regretBy >= 0) delay = maxf(delay, REGRET_TIME);
    pending.on    = 1;
    pending.phase = phase;
    pending.team  = team;
    pending.p     = p;
    pending.t     = delay;
    passInFlight  = 0;
    receiverIndex = -1;
    emit(EV_WHISTLE);
}

/* The last of the team to touch or kick the ball; after an own goal, whoever is closest. */
static int find_scorer(int team)
{
    if (lastTouch >= 0 && people[lastTouch].team == team) return lastTouch;
    if (lastKicker >= 0 && people[lastKicker].team == team) return lastKicker;
    int scorer    = team * TEAM_SIZE;
    float closest = 99;
    for (int k = team * TEAM_SIZE + 1; k < team * TEAM_SIZE + TEAM_SIZE; k++) {
        float d = distance_flat(people[k].center, ball.p);
        if (!people[k].active || d >= closest) continue;
        closest = d;
        scorer  = k;
    }
    return scorer;
}

static void goal_scored(int team)
{
    int isFromKick = lastKicker >= 0 && people[lastKicker].team == team;
    int scorer     = find_scorer(team);
    game.score[team]++;
    meter_add(!team, .25f);
    incidentClock     = framesRecorded;
    incidentKind      = 1; /* a goal, for the replay */
    game.lastGoal     = team;
    game.goalKind     = isFromKick ? shotKind : 0;
    game.goalDistance = shotDistance;
    game.lead         = scorer;
    game.rival        = team ? 0 : TEAM_SIZE;
    game.celebration  = info_of(scorer)->celebration;
    ball_dead(PH_GOAL, !team, vec3(0, BALL_RADIUS, PITCH_LENGTH * .5f), .25f);
}

/* ---- distances to the body ---- */

static Vec3 capsule_end(const Actor *a, int capsule, int end, float u)
{
    return lerp3(a->capsulesPrev[capsule][end], a->capsules[capsule][end], u);
}

static float capsule_gap(const Player *j, int capsule, float u)
{
    float t;
    Vec3 q = closest_on_segment(ball.p, capsule_end(&j->a, capsule, 0, u), capsule_end(&j->a, capsule, 1, u), &t);
    return length(sub(ball.p, q)) - CAPSULES[capsule].radius - BALL_RADIUS;
}

float body_gap(const Player *j, float u)
{
    float gap = 9;
    for (int k = 0; k < CAPSULE_COUNT; k++)
        gap = minf(gap, capsule_gap(j, k, u));
    return gap;
}

float chest_gap(const Player *j, float u)
{
    float gap = 9;
    for (int k = 0; k < CAP_THIGH_L; k++)
        gap = minf(gap, capsule_gap(j, k, u));
    return gap;
}

static float foot_gap(const Player *j, float u)
{
    return minf(minf(9, capsule_gap(j, CAP_FOOT_L, u)), capsule_gap(j, CAP_FOOT_R, u));
}

static Vec3 between_hands(const Actor *a)
{
    return scale(add(a->capsules[CAP_HAND_L][1], a->capsules[CAP_HAND_R][1]), .5f);
}

static Vec3 between_hands_at(const Actor *a, float u)
{
    return scale(add(capsule_end(a, CAP_HAND_L, 1, u), capsule_end(a, CAP_HAND_R, 1, u)), .5f);
}

/* ---- goals and boards ---- */

/* Only one net is simulated at a time: the other one is left as it was. */
static void switch_net(int side)
{
    if (netAlive) {
        net_init();
        for (int k = 0; k < NET_POINTS; k++)
            pitchNet[netSide][k] = to_goal_space(net[k], netSide);
    }
    netSide    = side;
    ballInGoal = 0;
}

/* Metres from the ball to the goal line of that side; negative behind it. */
static float line_distance(int side)
{
    return side ? PITCH_LENGTH - ball.p.z : ball.p.z;
}

/* Posts, and whether the ball goes in. */
static void ball_meets_goal(void)
{
    int side   = ball.p.z > PITCH_LENGTH * .5f;
    int isNear = line_distance(side) < 1.6f && absf(ball.p.x) < 4.6f && ball.p.y < 3.2f;
    int isLive = !goalDone && !pending.on;
    if (isNear && netSide != side) switch_net(side);
    if (!isNear && !netAlive) return;
    if (netSide) ball_flip(&ball);
    if (isNear) {
        ball_hit_posts(&ball);
        int isInside = ball.p.z < 0 && ball.p.z > -.6f && absf(ball.p.x) < GOAL_HALF_WIDTH && ball.p.y < GOAL_HEIGHT;
        if (isInside && isLive) ballInGoal = 1;
    }
    if (netSide) ball_flip(&ball);
    if (ballInGoal && isLive && line_distance(netSide) < -BALL_RADIUS) {
        goalDone = 1;
        coreEvents |= EV_GOAL;
        if (game.phase == PH_PLAY) goal_scored(own_side(0) == netSide);
    }
}

/* After a goal the net does not throw the ball back onto the pitch. */
static void keep_ball_in_goal(void)
{
    if (!goalDone || !ballInGoal) return;
    int side         = ball.p.z > PITCH_LENGTH * .5f;
    float speedOut   = side ? -ball.v.z : ball.v.z;
    int isComingBack = line_distance(side) > -.55f && speedOut > 0;
    if (isComingBack) ball.v.z *= .93f;
}

/* Boards along one axis. Below their top the ball bounces; above, or already past them, it falls among the crowd and
 * does not come back. p, v: position and speed across the boards; along: speed along them. */
static void boards_hit(float *p, float *v, float *along, float low, float high)
{
    static const float BOARD_HEIGHT = 1.1f;
    float beyond                    = *p < low ? low - *p : *p > high ? *p - high : 0;
    if (beyond <= 0) return;
    int isLeaving = *p < low ? *v < 0 : *v > 0;
    if (beyond < .3f && ball.p.y < BOARD_HEIGHT) {
        if (isLeaving) {
            *v *= -.38f;
            *along *= .8f;
        }
        *p = *p < low ? low : high;
        return;
    }
    float drag = 1 - 5 * DT;
    ball.v.x *= drag;
    ball.v.z *= drag;
    if (beyond > 5) *v = 0;
}

static void out_by_end_line(int lastTeam)
{
    int side     = ball.p.z > 0;
    int defender = own_side(0) == side ? 0 : 1;
    int isRight  = ball.p.x > 0;
    if (lastTeam == defender && lastTouch >= 0) {
        Vec3 corner = vec3(isRight ? PITCH_HALF_WIDTH - .3f : -PITCH_HALF_WIDTH + .3f, BALL_RADIUS,
                           side ? PITCH_LENGTH - .3f : .3f);
        ball_dead(PH_CORNER, !defender, corner, 1.1f);
    } else {
        ball_dead(PH_GOAL_KICK, defender, vec3(isRight ? 3 : -3, BALL_RADIUS, side ? PITCH_LENGTH - 5 : 5), 1.2f);
    }
}

static void check_out(void)
{
    if (game.phase != PH_PLAY || pending.on) return;
    Vec3 p         = ball.p;
    int lastTeam   = lastTouch >= 0 ? people[lastTouch].team : 0;
    int isEndLine  = p.z < -BALL_RADIUS || p.z > PITCH_LENGTH + BALL_RADIUS;
    int isSideLine = absf(p.x) > PITCH_HALF_WIDTH + BALL_RADIUS && (game.phaseTime > 1 || ball.v.x * p.x > 0);
    if (isEndLine && ballInGoal && absf(p.x) < GOAL_HALF_WIDTH + .2f && p.y < GOAL_HEIGHT + .3f) return;
    if (!isEndLine && !isSideLine) return;
    coreEvents |= EV_OUT;
    owner = -1;
    windup_cancel();
    if (isEndLine) {
        out_by_end_line(lastTeam);
        return;
    }
    Vec3 spot = vec3(p.x > 0 ? PITCH_HALF_WIDTH : -PITCH_HALF_WIDTH, BALL_RADIUS, clampf(p.z, 1, PITCH_LENGTH - 1));
    ball_dead(PH_THROW_IN, !lastTeam, spot, .7f);
}

/* ---- loose ball against the players ---- */

static int is_owned_by_mate(const Player *j)
{
    return owner >= 0 && people[owner].team == j->team;
}

static int can_play_ball(int i)
{
    const Player *j = people + i;
    return j->state == ST_FREE && j->noTouch <= 0 && j->penalised <= 0 && owner != i && game.phase == PH_PLAY &&
           !pending.on;
}

/* square: squared flat distance to the ball; speed: of the ball as the player sees it. */
static int keeper_can_catch(int i, float square, float speed)
{
    const Player *j = people + i;
    int isAssisted  = is_assisted(i);
    if (i % TEAM_SIZE || !keeper_may_handle(i) || !in_own_area(ball.p, j->team) || is_owned_by_mate(j)) return 0;
    if (ball.p.y >= (isAssisted ? 2.45f : 2.2f) || square >= .92f) return 0;
    if (speed >= 13 + 6 * j->handsWeight + 4 * isAssisted) return 0;
    if (owner >= 0 && distance_flat(ball.p, people[owner].center) <= (isAssisted ? .42f : .55f)) return 0;
    return square < .27f || length(sub(ball.p, between_hands(&j->a))) < .30f;
}

/* Metres around the centre of the body within which a foot controls the ball. */
static float control_reach(int i, float speed)
{
    const Player *j = people + i;
    float reach     = .60f + .10f * j->skill[STAT_DRIBBLE];
    if (passInFlight && lastKicker >= 0 && people[lastKicker].team != j->team)
        reach -= .022f * speed; /* cutting out a fast pass is harder */
    else if (receiverIndex == i)
        reach += .25f;
    if (is_assisted(i)) reach += .15f;
    return reach;
}

static int can_control(int i, float u, float square, float speed)
{
    const Player *j = people + i;
    int isKeeper    = i % TEAM_SIZE == 0;
    float reach     = control_reach(i, speed);
    if (is_owned_by_mate(j) || square >= reach * reach || ball.p.y >= 1.0f || speed >= 20.f) return 0;
    if (isKeeper && keeper_may_handle(i) && (owner < 0 || speed > 3)) return 0; /* waits to use the hands */
    if (ball.p.y >= .45f && body_gap(j, u) >= .10f) return 0;
    if (owner >= 0) {
        float control = distance_flat(ball.p, people[owner].center);
        if (control <= (is_assisted(owner) ? 1.05f : .72f) || people[owner].state == ST_SKILL) return 0;
    }
    int isForMate = receiverIndex >= 0 && receiverIndex != i && people[receiverIndex].team == j->team;
    return !isForMate || square <= .16f;
}

/* d: from the player to the ball. Returns 1 if the player ends up with it. */
static int try_to_take(int i, float u, Vec3 d, float square)
{
    Player *j   = people + i;
    float speed = length(sub(ball.v, j->v));
    if (keeper_can_catch(i, square, speed)) {
        if (shotLive) emit(EV_SAVE);
        coreEvents |= EV_CATCH;
        hitPoint = ball.p;
        keeper_catch(i);
        return 1;
    }
    if (!can_control(i, u, square, speed)) return 0;
    int isComing = d.x * (ball.v.x - j->v.x) + d.z * (ball.v.z - j->v.z) < 0;
    if (isComing && body_gap(j, u) > (i % TEAM_SIZE ? .06f : .25f)) {
        /* no foot gets there yet: stretches the leg, and controls it on contact or when it passes closest */
        j->footTarget = add(ball.p, scale(sub(ball.v, j->v), .03f));
        j->footWeight = 1;
        return 0;
    }
    first_touch(i);
    return owner == i;
}

/* A goalkeeper about to pick the ball up does not push it with the legs. */
static int is_picking_up(int i, float square)
{
    const Player *j = people + i;
    return i % TEAM_SIZE == 0 && owner < 0 && inHands < 0 && j->state == ST_FREE && j->penalised <= 0 &&
           square < 1.2f && ball.p.y < 1.3f && game.phase == PH_PLAY && keeper_may_handle(i) &&
           length(sub(ball.v, j->v)) < 13;
}

/* A leg that is only running does not kick: it adds the speed of the body and a little of its own. */
static Vec3 limit_limb_speed(Vec3 v, Vec3 bodySpeed)
{
    static const float MAX_OWN = 2.2f; /* m/s */
    Vec3 own                   = sub(v, bodySpeed);
    float speed                = length(own);
    return speed > MAX_OWN ? add(bodySpeed, scale(own, MAX_OWN / speed)) : v;
}

static void after_bounce(int i, int isHand, float force)
{
    coreEvents |= isHand ? EV_HAND : EV_BODY;
    hitPoint = ball.p;
    hitForce = force;
    if (i % TEAM_SIZE == 0 && shotLive) {
        emit(EV_SAVE);
        shotLive = 0;
    }
    if (owner >= 0 && is_assisted(owner) && !isHand && distance_flat(people[owner].center, ball.p) < 1.6f) {
        /* a brush does not take the ball from a person: that is up to tackles and slides */
        ball.v   = lerp3(ball.v, people[owner].v, .6f);
        ball.v.y = minf(ball.v.y, .6f);
        return;
    }
    owner     = -1;
    lastTouch = i;
    if (people[i].team != (lastKicker >= 0 ? people[lastKicker].team : -1)) passInFlight = 0;
}

static void bounce_off_capsule(int i, int k, float u, float inverseDt)
{
    const Player *j = people + i;
    const Actor *a  = &j->a;
    int isHand      = i % TEAM_SIZE == 0 && (k == CAP_HAND_L || k == CAP_HAND_R);
    int isSaving    = isHand || j->state == ST_DIVE;
    Vec3 v0         = scale(sub(a->capsules[k][0], a->capsulesPrev[k][0]), inverseDt);
    Vec3 v1         = scale(sub(a->capsules[k][1], a->capsulesPrev[k][1]), inverseDt);
    if (!isSaving) {
        v0 = limit_limb_speed(v0, j->v);
        v1 = limit_limb_speed(v1, j->v);
    }
    /* a bounce always loses energy */
    float maxSpeed = isSaving ? maxf(length(ball.v), 6.5f) : maxf(.62f * length(ball.v), length(j->v) + 1.4f);
    float force =
        ball_hit_capsule(&ball, capsule_end(a, k, 0, u), capsule_end(a, k, 1, u),
                         CAPSULES[k].radius + (isHand ? .04f : 0), v0, v1, CAPSULES[k].bounce, isHand ? .75f : .45f);
    if (force > 0 && length(ball.v) > maxSpeed) ball.v = scale(ball.v, maxSpeed / length(ball.v));
    if (force > 1) after_bounce(i, isHand, force);
}

/* Returns 1 if the player has taken the ball. */
static int ball_meets_player(int i, float u, float inverseDt)
{
    const Player *j = people + i;
    if (!j->active || fire_burns(i)) return 0;
    Vec3 d       = sub(ball.p, lerp3(j->centerPrev, j->center, u));
    float square = d.x * d.x + d.z * d.z;
    if (square > 5.5f) return 0;
    if (can_play_ball(i) && try_to_take(i, u, d, square)) return 1;
    if (is_picking_up(i, square)) return 0;
    if (i == owner || j->noTouch > 0 || j->state == ST_STRIKE || is_owned_by_mate(j)) return 0;
    for (int k = 0; k < CAPSULE_COUNT; k++)
        bounce_off_capsule(i, k, u, inverseDt);
    return 0;
}

static void ball_step_free(float u, float inverseDt)
{
    ball_fly(&ball, DT);
    ball_ground(&ball, DT);
    ice_hit();
    ball_meets_goal();
    keep_ball_in_goal();
    for (int i = 0; i < PLAYERS; i++)
        if (ball_meets_player(i, u, inverseDt)) return;
}

/* ---- dribbling ---- */

static const float TOUCH_DRAG  = 3.0f; /* m/s2 on a ball just touched: it skids before the grass sets it rolling */
static const float REACH_LIMIT = .8f;  /* m, farther than this the owner has to go and get it */
static const float SLOW_RUN    = 1.7f; /* m/s, below this the ball is kept at the feet instead of pushed ahead */

/* Everything about the owner that one sub-step of dribbling needs. */
typedef struct {
    int i;
    Player *j;
    Vec3 offset, aim; /* aim: where to take the ball, limited by how sharp the turn can be */
    float distance, footGap;
    float turn;       /* 0..1, how sharp it is */
    int isNewHeading; /* wants a heading the ball has not been sent to yet, or has missed the touch */
} Dribble;

/* Seconds to the next step in which a foot can touch the ball, not before "earliest". foot: 0 left, 1 right. */
static float next_step_time(const Player *j, float earliest, int *foot)
{
    static const float FOOT_PASSING[2] = {.205f, .725f}; /* of the stride: when each foot passes the hip */
    float speed                        = maxf(j->a.speed, 1.2f);
    float strideTime = clampf(speed / 2.6f, .2f, 1) * (1 + .30f * smoothstep(3.6f, 7, speed)) * STRIDE_LENGTH / speed;
    float phase      = j->a.stride / STRIDE_LENGTH;
    float soonest    = 9;
    for (int k = 0; k < 2; k++) {
        float wait = FOOT_PASSING[k] - phase;
        wait -= (int)wait;
        if (wait < 0) wait += 1;
        float t = wait * strideTime;
        while (t < earliest)
            t += strideTime;
        if (t < soonest) {
            soonest = t;
            *foot   = k;
        }
    }
    return soonest;
}

/* The ball got away from an owner who is almost standing: goes for it. */
void owner_chase(void)
{
    if (owner < 0 || inHands >= 0 || windup.on || game.phase != PH_PLAY || people[owner].state != ST_FREE) return;
    Player *j = people + owner;
    Vec3 d    = flatten(sub(add(ball.p, scale(ball.v, .2f)), j->center));
    float l   = length(d);
    if (distance_flat(ball.p, j->center) <= REACH_LIMIT || j->a.speed >= 1.9f || l <= .1f) return;
    j->wantX       = d.x / l;
    j->wantZ       = d.z / l;
    j->wantedSpeed = minf(j->topSpeed, is_assisted(owner) ? 3 + 4 * l : 2.2f + 2 * l);
    j->strafe      = 0;
}

/* Where the owner will be in "time" seconds, and facing where: the same rules as player_move. */
static Vec3 dribble_ahead(const Player *j, float time, float *yaw)
{
    enum { STEPS = 10 };
    float h       = time / STEPS;
    float y       = j->a.yaw;
    float v       = j->a.speed;
    float agility = .5f * (j->skill[STAT_DRIBBLE] + j->skill[STAT_PACE]);
    float target  = j->wantedSpeed > .3f ? arctan2(j->wantX, j->wantZ) : y;
    Vec3 p        = j->center;
    for (int k = 0; k < STEPS; k++) {
        float turn     = wrap_angle(target - y);
        float turnRate = minf(7 + 2.5f * agility, (7.5f + 2.5f * agility) / maxf(v, .7f));
        float want     = minf(j->wantedSpeed, j->topSpeed);
        if (absf(turn) > .6f) want = minf(want, absf(turn) > 1.05f ? 2.4f : 5.2f);
        y += clampf(clampf(turn * 10, -turnRate, turnRate) * h, -absf(turn), absf(turn));
        v += clampf(want - v, -11 * h, (7.6f + 1.6f * j->skill[STAT_PACE] - .78f * v) * h);
        p = add(p, scale(direction(y), v * h));
    }
    *yaw = y;
    return p;
}

static Dribble dribble_read(int i, float u)
{
    Player *j     = people + i;
    Dribble s     = {.i = i, .j = j};
    s.offset      = flatten(sub(ball.p, j->center));
    s.distance    = length(s.offset);
    s.aim         = direction(j->a.yaw);
    float wantYaw = arctan2(j->wantX, j->wantZ);
    if (j->wantedSpeed > .3f) {
        float limit = lerp(2.5f, 1.2f, smoothstep(3, 5.5f, j->a.speed));
        float q     = clampf(wrap_angle(wantYaw - j->a.yaw), -limit, limit);
        s.aim       = direction(j->a.yaw + q);
        s.turn      = smoothstep(.45f, 1.2f, absf(q));
    }
    s.isNewHeading = !is_assisted(i) || j->touchIn < -.04f || absf(wrap_angle(wantYaw - j->heading)) > .30f;
    s.footGap      = s.distance < 1.3f ? foot_gap(j, u) : 9;
    return s;
}

static void slow_ball(float drag, float minSpeed)
{
    float speed = length(ball.v);
    if (speed > minSpeed) ball.v = scale(ball.v, 1 - minf(1, drag * DT / speed));
}

/* The grass slows a touch down; when turning it is the foot that stops the ball, if it gets there. */
static void drag_ball(const Dribble *s)
{
    int isFootOnBall = s->footGap < (is_assisted(s->i) ? .45f : .22f);
    float drag       = TOUCH_DRAG;
    if (s->isNewHeading && s->turn > 0 && s->j->touchCooldown <= 0 && isFootOnBall)
        drag = lerp(TOUCH_DRAG, 26, s->turn);
    slow_ball(drag, .6f);
}

/* Standing or sidestepping: the ball stays at the feet, on the side away from the closest rivals. */
static void shield_ball(const Dribble *s)
{
    static const float MAX_SPEED = 5; /* m/s */
    Player *j                    = s->j;
    float alertDistance          = j->shielding ? 3.f : 1.7f;
    int firstRival               = j->team ? 0 : TEAM_SIZE;
    Vec3 spot                    = add(j->center, scale(s->aim, .40f));
    for (int k = firstRival; k < firstRival + TEAM_SIZE; k++) {
        if (!people[k].active || distance_flat(people[k].center, j->center) >= alertDistance) continue;
        Vec3 away = normalize(flatten(sub(j->center, people[k].center)));
        spot      = add(j->center, scale(normalize(add(s->aim, scale(away, j->shielding ? 2.5f : 1.1f))), .40f));
    }
    Vec3 v      = add(j->v, scale(sub(spot, flatten(ball.p)), 7));
    float speed = length(v);
    if (speed > MAX_SPEED) v = scale(v, MAX_SPEED / speed);
    ball.v.x += (v.x - ball.v.x) * .12f;
    ball.v.z += (v.z - ball.v.z) * .12f;
    ball.w     = rolling_spin(ball.v);
    j->touchIn = .15f;
}

/* Whether the foot meets the ball now. The later the touch, the farther the foot may be. */
static int is_touch_due(const Dribble *s)
{
    const Player *j = s->j;
    float gap       = s->footGap;
    if (s->distance >= 1.1f || ball.p.y >= .55f || j->touchCooldown > .02f) return 0;
    if (j->touchIn <= .012f)
        return gap < .045f || (j->touchIn < -.07f && gap < .075f) || (j->touchIn < -.18f && gap < .13f) ||
               (s->distance < .22f && j->touchIn < -.05f) ||
               (is_assisted(s->i) && s->distance < .95f && j->touchIn < -.10f && gap < .20f);
    if (s->isNewHeading && s->turn > .35f) return gap < .06f;
    return s->distance < .24f && dot(s->offset, direction(j->a.yaw)) < .20f;
}

/* Pushes the ball to where the next foot will find it. */
static void touch_ball(const Dribble *s)
{
    Player *j      = s->j;
    float speed    = j->a.speed;
    float earliest = lerp(.20f, .52f, smoothstep(2.6f, 7, speed)) * (1.12f - .35f * j->skill[STAT_DRIBBLE]) *
                     (is_assisted(s->i) ? .80f : 1) * (1 - .20f * s->turn);
    float time = next_step_time(j, earliest, &j->foot);
    float yaw;
    Vec3 p           = dribble_ahead(j, time, &yaw);
    Vec3 ahead       = direction(yaw);
    Vec3 left        = vec3(ahead.z, 0, -ahead.x);
    p                = add(p, add(scale(ahead, .50f + .016f * speed), scale(left, j->foot ? -.09f : .09f)));
    Vec3 way         = flatten(sub(p, ball.p));
    float l          = length(way);
    float push       = minf(l / time + TOUCH_DRAG * time * .5f, speed * 1.7f + 2.6f);
    ball.v           = scale(way, push / maxf(l, .01f));
    ball.w           = rolling_spin(ball.v);
    j->touchIn       = time;
    j->touchCooldown = .24f;
    j->heading       = j->wantedSpeed > .3f ? arctan2(j->wantX, j->wantZ) : j->a.yaw;
    footGapProbe     = s->footGap;
    coreEvents |= EV_BOUNCE;
    hitPoint = ball.p;
}

static void dribble_step(float u)
{
    static const float TURN_TOUCH = .09f; /* seconds the foot needs to reach the ball */
    int i                         = owner;
    Player *j                     = people + i;
    if (j->state != ST_FREE) return;
    Dribble s = dribble_read(i, u);
    if (s.distance > (is_assisted(i) ? 3.4f : 2.6f) || ball.p.y > 1.3f) {
        owner = -1;
        return;
    }
    int isOnGround = ball.p.y < .3f;
    int isSlow     = j->a.speed < SLOW_RUN;
    j->touchIn -= DT;
    if (isSlow && s.distance > REACH_LIMIT) { /* too far ahead: the grass stops it and owner_chase gets it */
        if (isOnGround) slow_ball(TOUCH_DRAG, .1f);
        return;
    }
    if (isSlow || j->strafe) {
        shield_ball(&s);
        return;
    }
    if (isOnGround) drag_ball(&s);
    int isTurning = s.isNewHeading && s.turn > .25f && j->touchCooldown <= .10f && s.distance < 1.25f;
    if (isTurning) j->touchIn = minf(j->touchIn, TURN_TOUCH); /* the next touch is now, the foot goes for it */
    if (is_touch_due(&s)) touch_ball(&s);
}

/* The owner's own legs push the ball instead of going through it. */
static void push_off_legs(float u)
{
    const Player *j = people + owner;
    if (j->state == ST_STRIKE || j->state == ST_SKILL || distance_flat(j->center, ball.p) >= .8f) return;
    for (int k = CAP_THIGH_L; k < CAPSULE_COUNT; k++) {
        float t;
        Vec3 q     = closest_on_segment(ball.p, capsule_end(&j->a, k, 0, u), capsule_end(&j->a, k, 1, u), &t);
        Vec3 d     = flatten(sub(ball.p, q));
        float flat = length(d);
        float sunk = CAPSULES[k].radius + BALL_RADIUS - length(sub(ball.p, q));
        if (sunk <= .01f || flat <= .01f) continue;
        d              = scale(d, 1 / flat);
        ball.p         = add(ball.p, scale(d, minf(sunk, .03f)));
        float approach = dot(sub(ball.v, j->v), d);
        if (approach < 0) ball.v = sub(ball.v, scale(d, approach));
    }
}

/* ---- hands ---- */

static void save_and_hold(int keeper)
{
    coreEvents |= EV_CATCH;
    emit(EV_SAVE);
    hitPoint = ball.p;
    keeper_catch(keeper);
}

static void carry_in_hands(float u)
{
    const Player *j = people + inHands;
    Vec3 target     = add(between_hands_at(&j->a, u), scale(direction(j->a.yaw), .05f));
    Vec3 d          = sub(target, ball.p);
    if (length(d) > 1)
        ball.p = target;
    else
        ball.p = add(ball.p, scale(scale(d, lerp(15, 60, smoothstep(.05f, .30f, holdTime))), DT));
    ball.v = j->v;
    ball.w = scale(ball.w, .97f);
    ball_roll(&ball, DT);
}

/* A person's goalkeeper gets to a cross before the rival who is about to strike it. */
static int keeper_beats_striker(void)
{
    if (!windup.on || windup.isDeadBall || game.phase != PH_PLAY || ball.p.y <= .9f || ball.p.y >= 2.5f) return 0;
    int keeper      = people[windup.kicker].team ? 0 : TEAM_SIZE;
    const Player *j = people + keeper;
    if (!is_assisted(keeper) || !j->active || j->state != ST_FREE || j->penalised > 0) return 0;
    if (!in_own_area(ball.p, j->team)) return 0;
    if (distance_flat(ball.p, j->center) >= .75f && length(sub(ball.p, between_hands(&j->a))) >= .5f) return 0;
    save_and_hold(keeper);
    return 1;
}

/* The diving goalkeeper wraps arms and chest around the ball; after a parry, picks it up from the ground if it is
 * still close. */
static int diver_holds_ball(float u)
{
    if (!keeperDive.on || divingKeeper < 0 || ballInGoal) return 0;
    int isInTime =
        canCatch ? keeperDive.elapsed > keeperDive.arrival - .16f && keeperDive.elapsed < keeperDive.arrival + .22f
                 : keeperDive.elapsed > keeperDive.arrival + .22f && length(ball.v) < 8 && ball.p.y < .8f;
    if (!isInTime || length(ball.v) >= 32) return 0;
    const Player *j = people + divingKeeper;
    float handGap   = length(sub(ball.p, between_hands_at(&j->a, u)));
    if (handGap >= (canCatch ? .32f : .62f) && chest_gap(j, u) >= (canCatch ? .05f : .30f)) return 0;
    save_and_hold(divingKeeper);
    return 1;
}

/* ---- sub-step ---- */

/* Runs the kick being wound up. Returns 1 while the ball is still on its way to the foot. */
static int windup_step(void)
{
    if (!windup.on) return 0;
    if (windup.released) { /* the ball is loose: it may never get there */
        if (owner >= 0 || pending.on || goalDone) {
            windup.on = 0;
            return 0;
        }
        windup.timeLeft -= DT;
        if (windup.timeLeft > 0) return 0;
        if (strike_connects())
            windup_release();
        else
            windup.on = 0;
        return 0;
    }
    windup.timeLeft -= DT;
    if (windup.timeLeft <= 0) {
        ball.v = vec3(0, 0, 0);
        windup_release();
        return 0;
    }
    if (!windup.isDeadBall) {
        ball.v   = scale(sub(windup.contactPoint, ball.p), 1 / maxf(windup.timeLeft, DT));
        ball.p   = add(ball.p, scale(ball.v, DT));
        ball.p.y = maxf(ball.p.y, BALL_RADIUS);
        ball.w   = rolling_spin(ball.v);
    }
    ball_roll(&ball, DT);
    if (netAlive) net_step();
    return 1;
}

static void move_net(void)
{
    if (game.phase == PH_GOAL && game.phaseTime > 3 && length(ball.v) < 1.5f) {
        netAlive = 0;
        return;
    }
    if (netSide) ball_flip(&ball);
    net_step();
    if (netSide) ball_flip(&ball);
}

void ball_step(float u, float inverseDt)
{
    if (inHands >= 0) {
        carry_in_hands(u);
        return;
    }
    if (keeper_beats_striker() || windup_step()) return;
    if (owner >= 0 && !pending.on) {
        dribble_step(u);
        if (owner >= 0) push_off_legs(u);
    }
    if (diver_holds_ball(u)) return;
    ball_step_free(u, inverseDt);
    move_net();
    ball_roll(&ball, DT);
    boards_hit(&ball.p.z, &ball.v.z, &ball.v.x, -5.2f, PITCH_LENGTH + 5.2f);
    boards_hit(&ball.p.x, &ball.v.x, &ball.v.z, -PITCH_HALF_WIDTH - 3.4f, PITCH_HALF_WIDTH + 3.4f);
    check_out();
}
