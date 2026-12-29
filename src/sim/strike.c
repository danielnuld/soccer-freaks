/* Kicks: passes, shots, headers and bicycle kicks. A kick is wound up first (the clip plays while ball and foot get
 * together) and released at the moment of contact. */
#include "internal.h"

static const float MAX_ROLL_SPEED   = 22;   /* m/s, along the ground */
static const float MAX_FLIGHT_SPEED = 37;   /* m/s */
static const float KICK_NO_TOUCH    = .45f; /* seconds before the kicker can touch the ball again */

/* Speed the ball needs to roll "distance" metres and still have "arrivalSpeed": the drag of the grass, backwards. */
static float ground_speed(float distance, float arrivalSpeed)
{
    enum { STEPS = 12 };
    float h = distance / STEPS;
    float v = arrivalSpeed;
    for (int i = 0; i < STEPS; i++) {
        float drag = .58f + .045f * v + .02f * v * v;
        v          = root(v * v + 2 * h * drag);
    }
    return v;
}

/* 1 = left. The strong foot, unless the ball is clearly on the other side; dead balls always with the strong one. */
static int choose_foot(const Player *j, int isDeadBall)
{
    Vec3 d         = sub(ball.p, j->a.pos);
    float x        = cosine(j->a.yaw) * d.x - sine(j->a.yaw) * d.z;
    int isOnLeft   = x > 0;
    int strongFoot = j->strongFoot == LEFT_FOOTED;
    if (isDeadBall) return strongFoot;
    if (j->strongFoot == TWO_FOOTED) return isOnLeft;
    return absf(x) > .20f && absf(x) < 1.2f ? isOnLeft : strongFoot;
}

/* Factor on the error of the kick. */
static float weak_foot_penalty(const Player *j, int isDeadBall)
{
    if (j->strongFoot == TWO_FOOTED) return 1;
    return choose_foot(j, isDeadBall) != (j->strongFoot == LEFT_FOOTED) ? 1.4f : 1;
}

/* ---- wind-up ---- */

static void windup_arm(int i, float timeLeft, Vec3 destination, int isDeadBall)
{
    windup.on         = 1;
    windup.kicker     = i;
    windup.isDeadBall = isDeadBall;
    windup.timeLeft   = timeLeft;
    windup.target     = destination;
    windup.released   = 0;
}

static void windup_flight(float side, float lift, float arrival)
{
    windup.launch  = LAUNCH_AIR;
    windup.side    = side;
    windup.lift    = lift;
    windup.arrival = arrival;
}

static void enter_strike(Player *j, float duration)
{
    j->state     = ST_STRIKE;
    j->clipTime  = 0;
    j->stateTime = duration;
    j->arms      = ARMS_NONE;
}

/* Reflects an offset across the direction of the kick, for clips played with the left foot. */
static Vec3 mirror_offset(Vec3 offset, Vec3 d)
{
    float twice = 2 * (offset.x * d.x + offset.z * d.z);
    return vec3(twice * d.x - offset.x, offset.y, twice * d.z - offset.z);
}

static float half_foot_length(int clip, float t, float yaw, Vec3 d)
{
    Vec3 foot = sub(clip_part(clip, t, yaw, CAP_FOOT_R, 1), clip_part(clip, t, yaw, CAP_FOOT_R, 0));
    return .5f * absf(dot(foot, d));
}

void windup_start(int i, int clip, float lead, Vec3 destination, Vec3 from, int capsule, int isDeadBall)
{
    Player *j         = people + i;
    float contactTime = CLIP_CONTACT_TIME[clip];
    int isFoot        = capsule == CAP_FOOT_R;
    int isLeft        = isFoot && choose_foot(j, isDeadBall);
    Vec3 d            = normalize(flatten(sub(destination, from)));
    float yaw         = heading_of(d);
    Vec3 offset       = clip_part(clip, contactTime, yaw, capsule, .5f);
    if (isLeft) offset = mirror_offset(offset, d);
    float gap = BALL_RADIUS + .052f; /* from the middle of the foot, or of the head, to the centre of the ball */
    if (isFoot) gap += half_foot_length(clip, contactTime, yaw, d);

    lead = minf(lead, contactTime);
    windup_arm(i, lead, destination, isDeadBall);
    if (isDeadBall) { /* the ball stays, the kicker is placed for it */
        Vec3 stance = sub(sub(from, scale(d, gap)), flatten(offset));
        actor_rebase(&j->a, flatten(stance), yaw);
        player_clip(j, clip, .3f);
        j->a.t              = contactTime - lead;
        windup.contactPoint = from;
    } else { /* the kicker stays, the ball is taken to the foot */
        mirrorNextClip = isLeft;
        player_play(j, clip, contactTime - lead, yaw, minf(.2f, lead * .8f));
        mirrorNextClip      = 0;
        Vec3 meet           = add(add(j->a.pos, offset), scale(d, gap));
        windup.contactPoint = vec3(meet.x, isFoot ? maxf(BALL_RADIUS, from.y) : meet.y + .05f, meet.z);
        if (isFoot && from.y > .3f) j->footTarget = windup.contactPoint;
    }
    j->mirrored = isLeft;
    enter_strike(j, lead + (windup.isShot ? .45f : .28f));
}

void windup_cancel(void)
{
    if (!windup.on) return;
    windup.on = 0;
    Player *j = people + windup.kicker;
    if (j->state == ST_STRIKE) player_release_clip(j);
}

static void launch_ball(void)
{
    Vec3 way    = sub(windup.target, ball.p);
    Vec3 ahead  = normalize(flatten(way));
    float range = length(flatten(way));
    if (windup.launch == LAUNCH_GROUND) {
        windup.speed = minf(ground_speed(range, windup.speed), MAX_ROLL_SPEED);
        ball.v       = scale(ahead, windup.speed);
        ball.w       = rolling_spin(ball.v);
        return;
    }
    ball.w      = add(vec3(0, windup.side, 0), scale(cross(vec3(0, 1, 0), ahead), windup.lift));
    ball.phase  = random01() * 9;
    ball.v      = ball_solve_launch(ball, windup.target, windup.arrival);
    float speed = length(ball.v);
    if (speed > MAX_FLIGHT_SPEED) ball.v = scale(ball.v, MAX_FLIGHT_SPEED / speed);
}

static void record_shot(int team, float distance)
{
    shotKind     = windupKind | (game.phase == PH_FREE_KICK ? GOAL_FREE_KICK : 0);
    shotDistance = distance;
    shotLive     = 1;
    game.shots[team]++;
    if (absf(windup.target.x) < GOAL_HALF_WIDTH && windup.target.y < GOAL_HEIGHT) {
        game.onTarget[team]++;
        shotLive = 2;
    }
}

/* The free kick is taken: the wall jumps at a shot and breaks up otherwise. */
static void release_wall(void)
{
    if (game.phase != PH_FREE_KICK) return;
    for (int i = 0; i < PLAYERS; i++) {
        Player *j = people + i;
        if (j->state != ST_GESTURE) continue;
        if (!windup.isShot) {
            player_release_clip(j);
            continue;
        }
        player_play(j, CLIP_WALL_JUMP, 0, j->a.yaw, .08f);
        j->state     = ST_FALL;
        j->clipTime  = 0;
        j->stateTime = .95f;
    }
}

void windup_release(void)
{
    enum { REPLAY_GAP = 45 }; /* recorded frames after which a pass is again the start of the action */
    Player *j      = people + windup.kicker;
    int team       = j->team;
    float distance = length(flatten(sub(windup.target, ball.p)));
    windup.on      = 0;
    launch_ball();

    int isFirstTime = passInFlight && lastKicker >= 0 && lastKicker != windup.kicker && people[lastKicker].team == team;
    if (isFirstTime) game.goodPasses[team]++; /* the previous pass arrived, though nobody controlled it */
    if (windup.isShot || framesRecorded - incidentStrike > REPLAY_GAP) incidentStrike = framesRecorded;
    coreEvents |= EV_KICK;
    hitPoint     = ball.p;
    hitForce     = length(ball.v);
    owner        = -1;
    lastTouch    = windup.kicker;
    lastKicker   = windup.kicker;
    j->noTouch   = KICK_NO_TOUCH;
    flightTime   = 0;
    canCatch     = -1;
    passInFlight = 0;
    shotKind     = 0;
    shotLive     = 0;
    if (windup.isPass) {
        game.passes[team]++;
        passInFlight = 1;
        emit(EV_PASS);
    }
    if (windup.isShot) record_shot(team, distance);
    release_wall();
    if (game.phase != PH_PLAY && game.phase != PH_SHOOTOUT) {
        game.phase     = PH_PLAY;
        game.phaseTime = 0;
    }
}

/* Striking a loose ball: the ball keeps its path, and it is the kicker who corrects position and jump towards where it
 * will pass. If the correction is not enough the strike misses. */
void windup_adjust(Player *j, float dt)
{
    int isStrikingLoose = windup.on && windup.released && windup.kicker == (int)(j - people);
    if (!isStrikingLoose) {
        j->a.pos.y -= clampf(j->a.pos.y, -2.2f * dt, 2.2f * dt);
        return;
    }
    float k    = clampf(windup.timeLeft / PATH_STEP, 0, PATH_POINTS - 2);
    int n      = (int)k;
    Vec3 p     = lerp3(path[n], path[n + 1], k - n);
    Vec3 d     = flatten(sub(p, windup.contactPoint));
    float l    = length(d);
    float step = minf(l, 4.2f * dt);
    if (windup.timeLeft > dt) step = minf(step, 1.6f * l * dt / windup.timeLeft);
    if (l > .001f) {
        d                   = scale(d, step / l);
        j->a.pos            = add(j->a.pos, d);
        windup.contactPoint = add(windup.contactPoint, d);
    }
    int isBicycleKick = j->a.clip == CLIP_BICYCLE_KICK;
    if (j->a.clip == CLIP_HEADER || isBicycleKick) {
        float jump = clampf(p.y - windup.contactPoint.y, isBicycleKick ? -.3f : 0, isBicycleKick ? .55f : .35f);
        j->a.pos.y += clampf(jump - j->a.pos.y, -3 * dt, 3 * dt);
    } else if (windup.timeLeft < .16f) {
        j->footTarget = p;
        j->footWeight = 1;
    }
}

/* Whether the head, or a shin or foot, is close enough to the loose ball at the moment of contact. */
int strike_connects(void)
{
    const Player *j = people + windup.kicker;
    int isHeader    = j->a.clip == CLIP_HEADER;
    float gap       = 9;
    float t;
    for (int k = CAP_HEAD; k < CAPSULE_COUNT; k++) {
        int isStriking = isHeader ? k == CAP_HEAD : k > CAP_THIGH_L && k != CAP_THIGH_R;
        if (!isStriking) continue;
        Vec3 q = closest_on_segment(ball.p, j->a.capsules[k][0], j->a.capsules[k][1], &t);
        gap    = minf(gap, length(sub(ball.p, q)) - CAPSULES[k].radius - BALL_RADIUS);
    }
    return gap < .24f;
}

/* ---- passes ---- */

float pressure_on(int i)
{
    float closest  = 9;
    int firstRival = i < TEAM_SIZE ? TEAM_SIZE : 0;
    for (int k = firstRival; k < firstRival + TEAM_SIZE; k++)
        if (people[k].active) closest = minf(closest, distance_flat(people[k].center, people[i].center));
    return closest;
}

/* Space in front of the receiver, between the way to the goal and the way of the run. */
Vec3 through_point(int team, const Player *receiver, float passLength)
{
    Vec3 d = normalize(flatten(sub(target_goal(team), receiver->center)));
    d      = normalize(add(scale(d, 1.2f), scale(receiver->v, .16f)));
    return inside_pitch(add(receiver->center, scale(d, 3.2f + .13f * passLength + length(receiver->v) * .45f)), 3);
}

/* Where the pass should go before any error. Uses up spacePoint if somebody chose one. */
static Vec3 pass_destination(int team, const Player *receiver, int button, float passLength, float arrival)
{
    Vec3 p = add(receiver->center, scale(receiver->v, minf(arrival, .9f)));
    if (button == BTN_THROUGH) p = through_point(team, receiver, passLength);
    if (button == BTN_CROSS && upfield(team, receiver->center) > 44)
        p = add(p, scale(normalize(flatten(sub(target_goal(team), p))), 1.2f));
    if (hasSpace) {
        p        = spacePoint;
        hasSpace = 0;
    }
    return inside_pitch(p, button == BTN_PASS ? 2.f : 3.f);
}

/* Metres of error per metre of pass. */
static float pass_error(int i)
{
    const Player *j = people + i;
    float skill     = j->skill[i % TEAM_SIZE ? STAT_PASS : KEEPER_KICKING] + (j->trait == TRAIT_PASSER ? .12f : 0);
    float pressure  = 1 + .8f * clampf(1.6f - pressure_on(i), 0, 1);
    return (.022f + .075f * (1 - skill)) * pressure * (2 - .8f * awareness_of(j->team)) * weak_foot_penalty(j, 0);
}

/* The goalkeeper rolls the ball out by hand. */
static void roll_out(int i, Vec3 destination, Vec3 d)
{
    Player *j = people + i;
    ball.v    = vec3(0, 0, 0);
    windup_arm(i, .32f, destination, 0);
    windup.contactPoint = add(j->center, add(scale(d, .75f), vec3(0, .16f, 0)));
    j->arms             = ARMS_ROLL;
    j->state            = ST_FREE;
    j->wantedSpeed      = 0;
    j->target           = heading_of(d);
}

/* The goalkeeper kicks the ball out of the hands. */
static void punt(int i, Vec3 destination, float distance)
{
    windup.launch  = LAUNCH_AIR;
    windup.arrival = .7f + distance / 19;
    destination.y  = BALL_RADIUS;
    windup_start(i, CLIP_LACES, .5f, destination, ball.p, CAP_FOOT_R, 0);
    windup.contactPoint.y = .35f;
}

void pass_to(int i, int receiver, int button)
{
    Player *j     = people + i;
    Player *r     = people + receiver;
    int team      = j->team;
    int isCross   = button == BTN_CROSS;
    float d       = distance_flat(r->center, ball.p);
    float arrival = d / 13 + .28f;
    Vec3 p        = pass_destination(team, r, button, d, arrival);
    d             = distance_flat(p, ball.p);
    r->routePoint = p;
    r->routeTime  = arrival + .8f;

    Vec3 ahead  = normalize(flatten(sub(p, ball.p)));
    Vec3 across = vec3(-ahead.z, 0, ahead.x);
    float error = pass_error(i);
    p           = add(p, add(scale(across, d * error * bell_noise() * 1.15f), scale(ahead, d * error * bell_noise())));
    p.y         = BALL_RADIUS;
    if (isCross) p.y = upfield(team, p) > 46 ? 1.85f : .5f; /* to the head near the goal, else to the feet */

    windup.isShot = 0;
    windup.isPass = 1;
    windup_flight(0, -28, .45f + d / 21);
    if (!isCross) windup.launch = LAUNCH_GROUND;
    windup.speed  = minf((button == BTN_THROUGH ? 6.2f : 9.5f) + .12f * d, 5.4f + .66f * d);
    receiverIndex = receiver;
    if (inHands == i) {
        j->arms = ARMS_NONE;
        inHands = -1;
        if (!isCross && d < 17)
            roll_out(i, p, ahead);
        else
            punt(i, p, d);
        return;
    }
    float turn = absf(wrap_angle(heading_of(ahead) - j->a.yaw));
    float lead = .20f - (isCross ? 0 : hurry) + .15f * turn / PI + (isCross ? .1f : 0);
    windup_start(i, isCross ? CLIP_PLACED : CLIP_PASS, lead, p, ball.p, CAP_FOOT_R, 0);
}

/* ---- shots ---- */

static const int GOAL_KIND_OF_SHOT[SHOT_KINDS] = {
    [SHOT_POWER] = GOAL_OTHER, [SHOT_PLACED] = GOAL_PLACED,   [SHOT_DIPPING] = GOAL_OTHER, [SHOT_KNUCKLE] = GOAL_POWER,
    [SHOT_CHIP] = GOAL_CHIP,   [SHOT_OUTSIDE] = GOAL_OUTSIDE, [SHOT_LOW] = GOAL_OTHER,
};

/* Factor on the error of the shot: rivals close by, or running fast. */
static float shot_pressure(int i, int isDeadBall)
{
    if (game.phase == PH_SHOOTOUT || game.phase == PH_PENALTY) return .46f;
    if (isDeadBall) return .8f;
    return 1 + .7f * clampf(1.7f - pressure_on(i), 0, 1) + .25f * (people[i].a.speed > 6);
}

static float shot_spread(int kind)
{
    if (kind == SHOT_PLACED) return .85f;
    return kind == SHOT_KNUCKLE || kind == SHOT_OUTSIDE ? 1.3f : 1;
}

void shoot_at(int i, int kind, float x, float y, float force, float curl, int isDeadBall)
{
    Player *j   = people + i;
    Vec3 goal   = target_goal(j->team);
    float d     = distance_flat(goal, ball.p);
    float skill = j->skill[STAT_SHOT];
    if (i % TEAM_SIZE == 0) skill *= .6f;
    if (kind == SHOT_PLACED && j->trait == TRAIT_CURLER) skill = minf(1.1f, skill + .15f);
    float error = d * (.12f + .27f * (1 - skill)) * shot_pressure(i, isDeadBall) * weak_foot_penalty(j, isDeadBall) *
                  shot_spread(kind);
    float overhit = maxf(0, force - .86f); /* too much force sends it high */
    Vec3 p        = vec3(x + bell_noise() * error,
                         maxf(.12f, y + bell_noise() * error * .55f + overhit * (3 + random01() * 4)), goal.z);
    float speed   = STRIKES[kind].speed * lerp(.72f, 1.06f, force) * .93f *
                  (.89f + .2f * skill + (j->trait == TRAIT_CANNON ? .08f : 0));

    windupKind    = GOAL_KIND_OF_SHOT[kind];
    windup.isShot = 1;
    windup.isPass = 0;
    windup_flight(STRIKES[kind].side * curl * (choose_foot(j, isDeadBall) ? -1 : 1), STRIKES[kind].lift,
                  kind == SHOT_CHIP ? d / 12 + .28f : d / speed);
    receiverIndex = -1;
    float lead    = CLIP_CONTACT_TIME[STRIKES[kind].clip]; /* dead balls: the whole run-up of the clip */
    if (!isDeadBall) lead = .36f - hurry + .08f * absf(wrap_angle(heading_of(sub(p, ball.p)) - j->a.yaw));
    windup_start(i, STRIKES[kind].clip, lead, p, ball.p, CAP_FOOT_R, isDeadBall);
}

/* ---- in the air ---- */

/* Where across the goal to aim: "wide" metres to the side the stick asks for, else at random between near and near +
 * range. */
static float aim_across(float stickX, float wide, float near, float range)
{
    return stickX != 0 ? clampf(stickX, -1, 1) * wide : (random01() < .5f ? -1 : 1) * (near + random01() * range);
}

/* Tries to meet the ball with a bicycle kick at p, where it will be in t seconds. */
static int bicycle_kick_at(int i, Vec3 dir, Vec3 p, float t)
{
    static const float FOOT_BLEND = .7f; /* along the foot, towards the toes */
    Player *j                     = people + i;
    int isCpu                     = is_cpu(j->team);
    float contactTime             = CLIP_CONTACT_TIME[CLIP_BICYCLE_KICK];
    Vec3 goal                     = target_goal(j->team);
    float x                       = aim_across(dir.x, 2.5f, .8f, 1.9f);
    float d                       = distance_flat(goal, p);
    float error                   = d * (.11f + .14f * (1 - j->skill[STAT_SHOT]));
    Vec3 destination =
        vec3(x + bell_noise() * error, maxf(.15f, .5f + random01() * 1.2f + bell_noise() * error * .5f), goal.z);

    float yaw = heading_of(flatten(sub(destination, p))) + PI; /* with the back to the goal */
    if (absf(wrap_angle(yaw - j->a.yaw)) > (isCpu ? 1.25f : 1.75f)) return 0;
    Vec3 foot   = clip_part(CLIP_BICYCLE_KICK, contactTime, yaw, CAP_FOOT_R, FOOT_BLEND);
    Vec3 reach  = add(j->center, foot);
    reach.y     = foot.y;
    Vec3 missBy = sub(reach, p);
    if (length(flatten(missBy)) > (isCpu ? .75f : 1.f) || absf(missBy.y) > .55f) return 0;

    receiverIndex = -1;
    windupKind    = GOAL_BICYCLE_KICK;
    windup.isShot = 1;
    windup.isPass = 0;
    windup_flight(0, 6, d / 16.5f);
    windup_arm(i, t, destination, 0);
    windup.released = 1;
    player_play(j, CLIP_BICYCLE_KICK, contactTime - t, yaw, .18f);
    windup.contactPoint = vec3(j->a.pos.x + foot.x, foot.y + .10f, j->a.pos.z + foot.z);
    enter_strike(j, t + clip_length(CLIP_BICYCLE_KICK) - contactTime - .05f);
    return 1;
}

/* With the back to the goal and the ball dropping at the right height. The ball has to pass where the foot will be. */
static int try_bicycle_kick(int i, Vec3 dir)
{
    const Player *j = people + i;
    if (i % TEAM_SIZE == 0 || length(j->v) > 5.5f || distance_flat(target_goal(j->team), j->center) > 15) return 0;
    float contactTime = CLIP_CONTACT_TIME[CLIP_BICYCLE_KICK];
    for (int k = 0; k < PATH_POINTS; k++) {
        Vec3 p       = path[k];
        float t      = k * PATH_STEP;
        int isInTime = t >= contactTime - .12f && t <= contactTime;
        int isInside = p.z >= 1 && p.z <= PITCH_LENGTH - 1;
        if (!isInTime || !isInside || p.y < 1.5f || p.y > 2.8f) continue;
        if (bicycle_kick_at(i, dir, p, t)) return 1;
    }
    return 0;
}

static Vec3 volley_at_goal(const Player *j, Vec3 p, Vec3 dir, int isHeader)
{
    Vec3 goal   = target_goal(j->team);
    float skill = j->skill[STAT_SHOT];
    if (isHeader)
        skill = .55f * j->skill[STAT_PHYSICAL] + .35f * j->skill[STAT_SHOT] + (j->trait == TRAIT_AERIAL ? .15f : 0);
    float d        = distance_flat(goal, p);
    float error    = d * (.05f + .07f * (1 - skill));
    float x        = aim_across(dir.x, 2.7f, 1.2f, 1.8f);
    windup.arrival = d / (isHeader ? 14 : 21);
    return vec3(x + bell_noise() * error, maxf(.15f, .3f + random01() * 1.3f + bell_noise() * error * .5f), goal.z);
}

static Vec3 volley_away(const Player *j, Vec3 p, Vec3 dir, int mode)
{
    Vec3 d;
    float distance;
    if (mode == VOLLEY_CLEARANCE) { /* forwards and towards the closest touchline */
        d        = normalize(add(vec3(p.x * .06f, 0, attack_sign(j->team)), scale(dir, .5f)));
        distance = 14 + random01() * 6;
    } else {
        d        = normalize(flatten(dir));
        distance = clampf(length(flatten(dir)), 4, 14);
    }
    Vec3 destination = inside_pitch(add(p, scale(d, distance)), 1);
    destination.y    = BALL_RADIUS;
    windup.arrival   = .5f + distance / 17;
    return destination;
}

int strike_volley(int i, int mode, Vec3 dir)
{
    enum { FIRST_POINT = 5, LAST_POINT = 11 }; /* of the predicted path: .25 to .55 s from now */
    Player *j = people + i;
    if (j->state != ST_FREE || j->penalised > 0 || j->noTouch > 0) return 0;
    if (mode == VOLLEY_SHOT && try_bicycle_kick(i, dir)) return 1;
    for (int k = FIRST_POINT; k <= LAST_POINT; k++) {
        Vec3 p       = path[k];
        float t      = k * PATH_STEP;
        int isHeader = p.y > 1.45f && p.y < 2.45f;
        int isVolley = p.y > .22f && p.y < 1.05f && mode == VOLLEY_SHOT;
        if ((!isHeader && !isVolley) || p.z < .4f || p.z > PITCH_LENGTH - .4f) continue;
        Vec3 center = add(j->center, scale(j->v, t));
        if (distance_flat(center, p) > (isHeader ? .95f : 1.05f)) continue;

        windup_flight(0, 0, 0); /* the arrival comes with the destination */
        Vec3 destination = mode == VOLLEY_SHOT ? volley_at_goal(j, p, dir, isHeader) : volley_away(j, p, dir, mode);
        windupKind       = isHeader ? GOAL_HEADER : GOAL_OTHER;
        windup.isShot    = mode == VOLLEY_SHOT;
        windup.isPass    = mode == VOLLEY_PASS;
        if (mode != VOLLEY_PASS) receiverIndex = -1;
        windup_start(i, isHeader ? CLIP_HEADER : CLIP_LACES, t, destination, p, isHeader ? CAP_HEAD : CAP_FOOT_R, 0);
        windup.released = 1;
        return 1;
    }
    return 0;
}
