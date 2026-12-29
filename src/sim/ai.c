/* Decisions of the CPU, on and off the ball. Players controlled by a person borrow some of them.
   `i` is an index into people[], `team` is 0 or 1. The rivals of a team start at people[!team * TEAM_SIZE]. */
#include "internal.h"

#define BRAKING           4.5f  /* m/s2, to arrive at a point without overshooting */
#define PERSONAL_SPACE    2.4f  /* m between team mates */
#define PLAYABLE_HEIGHT   1.1f  /* m, the highest ball that feet or chest can take */
#define SHOOTING_DISTANCE 26    /* m from the goal */
#define NEVER             9     /* s, an interception that does not happen */
#define NOT_AN_OPTION     -99.f /* worse than any real pass */

int ball_is_loose(void)
{
    return owner < 0 && inHands < 0 && !windup.on;
}

/* ---- movement ---- */

static int keeps_spacing(const Player *self)
{
    if (self->team >= 2) return 0; /* the referee */
    return game.phase != PH_WALKOUT && game.phase != PH_GOAL && game.phase != PH_CHAMPION;
}

static Vec3 spread_from_mates(const Player *self, Vec3 course)
{
    int mates = self->team * TEAM_SIZE;
    for (int k = mates; k < mates + TEAM_SIZE; k++) {
        const Player *mate = people + k;
        if (mate == self || !mate->active) continue;
        Vec3 away  = flatten(sub(self->center, mate->center));
        float near = length(away);
        if (near < PERSONAL_SPACE && near > .01f)
            course = add(course, scale(away, (PERSONAL_SPACE - near) * .45f / near));
    }
    return course;
}

/* Walks or runs to a point and stops there. */
void go_to(Player *self, Vec3 goal, float speed, int strafe)
{
    Vec3 course    = flatten(sub(goal, self->center));
    float distance = length(course);
    self->strafe   = strafe;
    self->goalPos  = goal;
    if (distance < .22f) {
        self->wantedSpeed = 0;
        return;
    }
    course = scale(course, 1 / distance);
    if (distance > .8f && keeps_spacing(self)) course = spread_from_mates(self, course);
    course            = normalize(course);
    self->wantX       = course.x;
    self->wantZ       = course.z;
    self->wantedSpeed = minf(speed, root(2 * BRAKING * distance));
}

/* ---- where the ball goes and who gets there ---- */

/* Seconds, with a penalty for whoever the ball carrier has already left behind. */
float time_to_ball(int i)
{
    const Player *self = people + i;
    int beaten         = owner >= 0 && people[owner].team != self->team &&
                 upfield(self->team, self->center) > upfield(self->team, ball.p) + .6f;
    return self->interceptTime + (beaten ? .55f : 0);
}

static void predict_ball(void)
{
    int savedEvents = coreEvents; /* the bounces of the prediction are not real */
    Ball b          = ball;
    path[0]         = b.p;
    for (int k = 1; k < PATH_POINTS; k++) {
        if (owner >= 0) {
            b.p = add(b.p, scale(people[owner].v, PATH_STEP * maxf(0, 1 - k * .04f)));
        } else if (!windup.on || windup.released) {
            for (int half = 0; half < 2; half++) {
                ball_fly(&b, PATH_STEP * .5f);
                ball_ground(&b, PATH_STEP * .5f);
            }
        }
        path[k] = b.p;
    }
    coreEvents = savedEvents;
}

/* Seconds before a player starts moving to the predicted ball. */
static float reaction_time(const Player *self)
{
    int rivalPass = passInFlight && lastKicker >= 0 && people[lastKicker].team != self->team;
    float reading = rivalPass ? maxf(0, .38f - .16f * self->skill[STAT_DEFENCE] - flightTime) : 0;
    return .12f + .16f * clampf(1 - length(self->v) / 5, 0, 1) + self->penalised + reading +
           (self->state != ST_FREE ? .5f : 0);
}

static void predict_interception(Player *self)
{
    self->interceptTime  = NEVER;
    self->interceptPoint = path[PATH_POINTS - 1];
    if (!self->active || self->state == ST_FALL || self->state == ST_DIVE) return;
    float delay = reaction_time(self), speed = self->topSpeed * .90f;
    Vec3 start = add(self->center, scale(self->v, .25f));
    for (int k = 0; k < PATH_POINTS; k++) {
        if (path[k].y > PLAYABLE_HEIGHT) continue;
        float x = path[k].x - start.x, z = path[k].z - start.z;
        float reach = .55f + speed * maxf(0, k * PATH_STEP - delay);
        if (x * x + z * z <= reach * reach) {
            self->interceptTime  = k * PATH_STEP;
            self->interceptPoint = flatten(path[k]);
            return;
        }
    }
    self->interceptTime = PATH_POINTS * PATH_STEP + distance_flat(start, path[PATH_POINTS - 1]) / speed;
}

/* A pass that its receiver will not reach belongs to nobody. */
static void forget_lost_pass(void)
{
    if (receiverIndex < 0 || !ball_is_loose() || flightTime <= .6f) return;
    float soonest = NEVER;
    for (int k = 0; k < PLAYERS; k++)
        soonest = minf(soonest, people[k].interceptTime);
    if (people[receiverIndex].interceptTime > soonest + 1.2f || length(ball.v) < 1) receiverIndex = -1;
}

static void choose_pressers(int team)
{
    int first = -1, second = -1;
    float firstTime = 99, secondTime = 99;
    for (int i = team * TEAM_SIZE + 1; i < team * TEAM_SIZE + TEAM_SIZE; i++) {
        if (!people[i].active) continue;
        float t = time_to_ball(i) - (i == presser[team] ? .22f : 0); /* so that two players do not alternate */
        if (t < firstTime) {
            secondTime = firstTime;
            second     = first;
            firstTime  = t;
            first      = i;
        } else if (t < secondTime) {
            secondTime = t;
            second     = i;
        }
    }
    int isReceiving = receiverIndex >= 0 && people[receiverIndex].team == team && owner < 0;
    if (isReceiving && receiverIndex % TEAM_SIZE) {
        if (first != receiverIndex) second = first;
        first = receiverIndex;
    }
    presser[team]       = first;
    secondPresser[team] = second;
}

void path_predict(void)
{
    predict_ball();
    for (int i = 0; i < PLAYERS; i++)
        predict_interception(people + i);
    forget_lost_pass();
    choose_pressers(0);
    choose_pressers(1);
}

/* ---- worth of a pass or a shot ---- */

/* 0..1: how clear of rivals is the line for a ball at that speed (m/s). */
static float lane_quality(Vec3 from, Vec3 to, int team, float ballSpeed)
{
    Vec3 course = flatten(sub(to, from));
    float reach = length(course), quality = 1;
    if (reach < .1f) return 1;
    course     = scale(course, 1 / reach);
    int rivals = !team * TEAM_SIZE;
    for (int k = rivals; k < rivals + TEAM_SIZE; k++) {
        if (!people[k].active) continue;
        Vec3 r      = flatten(sub(add(people[k].center, scale(people[k].v, .28f)), from));
        float along = dot(r, course);
        if (along < .2f || along > reach + 2.5f) continue;
        float aside = length(sub(r, scale(course, along))), t = minf(along, reach) / ballSpeed;
        float clear = .5f + (aside - .70f - maxf(0, t - .24f) * 5.2f) * .75f;
        quality     = minf(quality, clampf(clear, 0, 1));
    }
    return quality;
}

/* 0..1: from how wide the goal looks, the skill (0..1) and the defenders in between. */
static float shot_value(int team, Vec3 from, float skill)
{
    Vec3 goal = target_goal(team);
    if (distance_flat(goal, from) > SHOOTING_DISTANCE) return 0;
    float angle = absf(wrap_angle(heading_of(sub(vec3(GOAL_HALF_WIDTH, 0, goal.z), from)) -
                                  heading_of(sub(vec3(-GOAL_HALF_WIDTH, 0, goal.z), from))));
    float value = smoothstep(.13f, .82f, angle) * (.55f + .6f * skill);
    Vec3 course = normalize(flatten(sub(goal, from)));
    int rivals  = !team * TEAM_SIZE;
    for (int k = rivals + 1; k < rivals + TEAM_SIZE; k++) {
        if (!people[k].active) continue;
        Vec3 r      = flatten(sub(people[k].center, from));
        float along = dot(r, course);
        if (along > .2f && along < 8 && length(sub(r, scale(course, along))) < .75f) value *= .5f;
    }
    return value;
}

/* What the passer sees of a possible receiver. */
typedef struct {
    int team, isKeeper;
    const Player *receiver;
    float distance, space; /* m, to the ball and to the nearest rival */
    float lane;            /* lane_quality */
    float gain;            /* m closer to the rival goal */
    float ballUpfield;     /* m from the own goal */
} PassView;

static float value_to_feet(const PassView *view, Vec3 spot)
{
    float shot = shot_value(view->team, spot, view->receiver->skill[STAT_SHOT]);
    return view->lane * (.34f + .013f * view->gain + .045f * minf(view->space, 6) + .85f * shot) -
           .6f * clampf(.85f - view->lane, 0, .85f) - (view->distance < 5 ? .22f : 0) -
           (view->distance > 24 ? .2f : 0) - (view->isKeeper ? .22f + (view->space < 9 ? .4f : 0) : 0) +
           (random01() - .5f) * .34f * (1.15f - awareness_of(view->team));
}

static float value_into_space(const PassView *view)
{
    const Player *r = view->receiver;
    if (view->isKeeper) return NOT_AN_OPTION;
    Vec3 goal = target_goal(view->team), course = normalize(flatten(sub(goal, r->center)));
    Vec3 spot  = through_point(view->team, r, view->distance);
    float lane = lane_quality(ball.p, spot, view->team, 13), space = 9;
    int rivals = !view->team * TEAM_SIZE;
    for (int k = rivals; k < rivals + TEAM_SIZE; k++)
        if (people[k].active) space = minf(space, distance_flat(people[k].center, spot));
    float value = lane * (.30f + .016f * (upfield(view->team, spot) - view->ballUpfield) + .05f * minf(space, 6) +
                          .9f * shot_value(view->team, spot, r->skill[STAT_SHOT])) -
                  .6f * clampf(.9f - lane, 0, .9f) - (distance_flat(goal, spot) < 5 ? .3f : 0) -
                  (view->distance > 24 ? .2f : 0) - .20f + (r->routeTime > 0 ? .16f : 0);
    if (r->v.x * course.x + r->v.z * course.z > 1.5f) value += .08f; /* already running there */
    return value;
}

static float value_of_cross(const PassView *view, const Player *passer)
{
    const Player *r   = view->receiver;
    int isFromTheWing = view->ballUpfield > 43 && absf(ball.p.x) > 9;
    int isInTheBox    = !view->isKeeper && upfield(view->team, r->center) > 49 && absf(r->center.x) < 7;
    if (!isFromTheWing || !isInTheBox) return NOT_AN_OPTION;
    return .30f + .2f * passer->skill[STAT_PASS] + .15f * r->skill[STAT_PHYSICAL] + .02f * minf(view->space, 4);
}

/* A long ball over the rivals to someone alone. */
static float value_of_switch(const PassView *view)
{
    if (view->isKeeper || view->lane >= .35f || view->distance <= 15 || view->space <= 3.5f) return NOT_AN_OPTION;
    return .12f + .008f * view->gain + .03f * view->space;
}

static float value_of_receiver(const Player *passer, int m, int *button)
{
    const Player *r  = people + m;
    Vec3 spot        = add(r->center, scale(r->v, .45f));
    PassView view    = {.team = passer->team, .isKeeper = m % TEAM_SIZE == 0, .receiver = r};
    view.distance    = distance_flat(spot, ball.p);
    view.space       = pressure_on(m);
    view.lane        = lane_quality(ball.p, spot, view.team, 11);
    view.ballUpfield = upfield(view.team, ball.p);
    view.gain        = upfield(view.team, spot) - view.ballUpfield;

    float value = value_to_feet(&view, spot), through = value_into_space(&view);
    *button = BTN_PASS;
    if (through > value) {
        value   = through;
        *button = BTN_THROUGH;
    }
    float high = maxf(value_of_cross(&view, passer), value_of_switch(&view));
    if (high > value) {
        value   = high;
        *button = BTN_CROSS;
    }
    return value;
}

/* The best receiver or -1; `button` is the kind of pass, as the button a person would press. */
int best_pass(int i, float *value, int *button)
{
    const Player *self = people + i;
    int best           = -1;
    float bestValue    = -9;
    for (int m = self->team * TEAM_SIZE; m < self->team * TEAM_SIZE + TEAM_SIZE; m++) {
        if (m == i || !people[m].active || people[m].state == ST_FALL) continue;
        int kind;
        float v = value_of_receiver(self, m, &kind);
        if (v <= bestValue) continue;
        bestValue = v;
        best      = m;
        *button   = kind;
    }
    *value = bestValue;
    return best;
}

/* ---- on the ball ---- */

/* keeperOut: m between the keeper and the goal line. dice: 0..1. */
static int cpu_shot_kind(const Player *self, float distance, float keeperOut, float dice)
{
    if (keeperOut > 4 && distance > 8.5f && distance < 20 && dice < .7f) return SHOT_CHIP;
    if (distance < 19 && dice < .45f + .25f * (self->trait == TRAIT_CURLER)) return SHOT_PLACED;
    if (distance > 18 && dice > .8f) return SHOT_KNUCKLE;
    if (dice > .93f) return SHOT_OUTSIDE;
    return dice > .75f ? SHOT_DIPPING : SHOT_POWER;
}

void cpu_shoot(int i, int isDeadBall)
{
    const Player *self = people + i;
    Vec3 goal = target_goal(self->team), keeper = people[!self->team * TEAM_SIZE].center;
    float distance = distance_flat(goal, ball.p), keeperOut = absf(keeper.z - goal.z), dice = random01();
    /* away from where the keeper covers, but not always */
    float side = keeper.x - (ball.p.x * (keeperOut / maxf(1, absf(ball.p.z - goal.z)))) > 0 ? -1 : 1;
    if (random01() < .25f) side = -side;
    float x = side * (1.3f + 1.7f * random01()), y = .25f + 1.7f * random01() * random01();
    if (isDeadBall && game.phase != PH_FREE_KICK) {
        shoot_at(i, dice < .5f ? SHOT_PLACED : SHOT_POWER, side * (1.9f + 1.4f * random01()), y,
                 .35f + .4f * random01(), .5f, 1);
        return;
    }
    int kind = cpu_shot_kind(self, distance, keeperOut, dice);
    if (kind == SHOT_CHIP) y = 1.5f;
    shoot_at(i, kind, x, isDeadBall ? 1.4f + .8f * random01() : y, .45f + .35f * random01(),
             isDeadBall ? 1 : .4f + .5f * random01(), isDeadBall);
}

static int cpu_try_shot(int i, float pressure, float distance)
{
    const Player *self = people + i;
    float value        = i % TEAM_SIZE ? shot_value(self->team, ball.p, self->skill[STAT_SHOT]) : 0;
    float threshold    = .36f - .10f * (pressure < 1.4f) - .16f * (distance < 9) - .05f * (self->trait == TRAIT_CANNON);
    int isGoodChance   = value * (.86f + .3f * random01()) > threshold;
    if (!isGoodChance && !(value > .16f && distance < 23 && random01() < .06f)) return 0;
    cpu_shoot(i, 0);
    return 1;
}

static int cpu_try_power(int i, float pressure, float distance)
{
    const Player *self = people + i;
    if (powers.meter[self->team] < 1 || random01() >= .2f + .5f * awareness_of(self->team)) return 0;
    int isUseful = power_of(i) == POWER_TELEPORT ? pressure < 2.2f && upfield(self->team, self->center) < 30
                                                 : distance < 21 && absf(self->center.x) < 11;
    return isUseful && power_cast(i, vec3(0, 0, 0));
}

typedef struct {
    float heading, clear; /* radians; m without rivals, up to 8 */
} RunOption;

static float clear_distance(const Player *self, Vec3 course)
{
    float clear = 8;
    int rivals  = !self->team * TEAM_SIZE;
    for (int k = rivals; k < rivals + TEAM_SIZE; k++) {
        if (!people[k].active || people[k].penalised > .3f) continue;
        Vec3 r      = flatten(sub(add(people[k].center, scale(people[k].v, .25f)), self->center));
        float along = dot(r, course);
        if (along < -.5f || along > 8.5f) continue;
        if (length(sub(r, scale(course, along))) < .9f + along * .22f) clear = minf(clear, maxf(along, 0));
    }
    return clear;
}

static RunOption best_run(const Player *self, float goalHeading)
{
    static const float TURNS[9] = {0, .45f, -.45f, .95f, -.95f, 1.5f, -1.5f, 2.3f, -2.3f};
    RunOption best              = {goalHeading, 0};
    float bestValue             = -9;
    for (int k = 0; k < 9; k++) {
        float heading = goalHeading + TURNS[k];
        Vec3 course   = direction(heading);
        float clear   = clear_distance(self, course);
        Vec3 end      = add(self->center, scale(course, 4));
        float value =
            cosine(TURNS[k]) * .85f + .20f * clear - .25f * absf(wrap_angle(heading_of(course) - self->a.yaw));
        if (absf(end.x) > PITCH_HALF_WIDTH - 1 || end.z < 1 || end.z > PITCH_LENGTH - 1) value -= 2.5f;
        if (value > bestValue) {
            bestValue = value;
            best      = (RunOption){heading, clear};
        }
    }
    return best;
}

/* What a pass has to be worth to be better than keeping the ball. */
static float value_of_keeping(int i, float pressure, float clear, float dribble)
{
    const Player *self = people + i;
    if (i % TEAM_SIZE == 0) return pressure < 7 ? -1 : .3f;
    return .37f + .034f * clear - .24f * smoothstep(2.4f, 1.0f, pressure) + .14f * dribble -
           .06f * maxf(0, goalTime - 2.2f) + (upfield(self->team, self->center) > 40 ? .05f : -.03f);
}

static int cpu_try_pass(int i, float pressure, float clear, float dribble, int receiver, float value, int button)
{
    if (receiver < 0) return 0;
    if (value > value_of_keeping(i, pressure, clear, dribble)) {
        pass_to(i, receiver, button);
        return 1;
    }
    if (i % TEAM_SIZE || pressure >= 5.5f) return 0;
    pass_to(i, receiver, BTN_CROSS); /* the keeper clears it */
    return 1;
}

static int pick_skill(const Player *rival, float dice)
{
    if (rival->state == ST_TACKLE && dice < .5f) return SKILL_NUTMEG;
    if (dice < .32f) return SKILL_CUT;
    if (dice < .58f) return SKILL_STEPOVER;
    if (dice < .76f) return SKILL_ROULETTE;
    return dice < .94f ? SKILL_ELASTICO : SKILL_NUTMEG;
}

/* The nearest rival in front, or -1. */
static int rival_ahead(const Player *self, float *distance)
{
    int nearest = -1, rivals = !self->team * TEAM_SIZE;
    Vec3 ahead = direction(self->a.yaw);
    *distance  = 9;
    for (int k = rivals + 1; k < rivals + TEAM_SIZE; k++) {
        if (!people[k].active || people[k].penalised > 0) continue;
        Vec3 r  = flatten(sub(people[k].center, self->center));
        float l = length(r);
        if (l < *distance && dot(r, ahead) > .45f * l) {
            *distance = l;
            nearest   = k;
        }
    }
    return nearest;
}

static void cpu_take_on(int i, float dribble)
{
    const Player *self = people + i;
    float distance;
    int k = rival_ahead(self, &distance);
    if (k < 0 || distance <= 1.0f || distance >= 2.4f || self->a.speed <= 1.5f) return;
    if (random01() >= (.05f + .45f * dribble * dribble) * (.4f + .6f * awareness_of(self->team)) *
                          (upfield(self->team, self->center) > 24 ? 1 : .35f))
        return;
    Vec3 ahead = direction(self->a.yaw), r = sub(people[k].center, self->center);
    int side = r.x * ahead.z - r.z * ahead.x > 0 ? -1 : 1;
    if (absf(self->center.x) > PITCH_HALF_WIDTH - 3.5f) side = (self->center.x > 0) == (ahead.z > 0) ? -1 : 1;
    skill_start(i, pick_skill(people + k, random01()), side);
}

void cpu_on_ball(int i)
{
    Player *self    = people + i;
    float awareness = awareness_of(self->team), pressure = pressure_on(i);
    float dribble = self->skill[i % TEAM_SIZE ? STAT_DRIBBLE : STAT_PHYSICAL];
    if (self->routeTime > 0)
        go_to(self, self->routePoint, self->wantedSpeed > 5 ? self->topSpeed : maxf(self->wantedSpeed, 5.2f), 0);
    else
        self->wantedSpeed = minf(self->wantedSpeed, 4.3f);
    if (self->thinkTime > 0 || distance_flat(ball.p, self->center) > 1.25f || ball.p.y > .5f) return;
    self->thinkTime = (.16f + .16f * random01()) * (1.7f - .7f * awareness + 2 * maxf(0, .8f - awareness));

    Vec3 goal      = target_goal(self->team);
    float distance = distance_flat(goal, self->center);
    if (cpu_try_shot(i, pressure, distance) || cpu_try_power(i, pressure, distance)) return;
    int button = 0;
    float passValue;
    int receiver  = best_pass(i, &passValue, &button);
    RunOption run = best_run(self, heading_of(normalize(flatten(sub(goal, self->center)))));
    if (cpu_try_pass(i, pressure, run.clear, dribble, receiver, passValue, button)) return;
    self->routePoint  = inside_pitch(add(self->center, scale(direction(run.heading), 5)), .8f);
    self->routeTime   = .7f;
    self->wantedSpeed = run.clear > 4.2f ? self->topSpeed : 5.4f;
    cpu_take_on(i, dribble);
}

/* ---- off the ball ---- */

/* Whoever is not going for the ball leaves room around it: no place inside the circle, and no path across it. */
static Vec3 keep_clear(const Player *self, Vec3 goal)
{
    Vec3 b = inside_pitch(add(flatten(ball.p), scale(flatten(ball.v), .3f)), 0), from = flatten(self->center);
    Vec3 toGoal = sub(flatten(goal), b), toSelf = sub(from, b);
    float goalDistance = length(toGoal), selfDistance = length(toSelf);
    float radius = upfield(self->team, b) < 10 ? 2.6f : 5.2f;
    if (goalDistance < radius) {
        Vec3 out = goalDistance > .1f ? normalize(toGoal) : vec3(0, 0, -attack_sign(self->team));
        goal     = inside_pitch(add(b, scale(out, radius)), 1);
        if (distance_flat(goal, b) < radius * .75f) { /* no room next to the touchline: sideways */
            Vec3 aside = vec3(-out.z, 0, out.x);
            if (dot(aside, sub(vec3(0, 0, PITCH_LENGTH * .5f), b)) < 0) aside = scale(aside, -1);
            goal = inside_pitch(add(b, scale(aside, radius)), 1);
        }
    }
    float along;
    Vec3 closest = closest_on_segment(b, from, flatten(goal), &along);
    if (selfDistance < .1f || selfDistance > radius + 5 || distance_flat(closest, b) > radius * .85f) return goal;
    if (selfDistance >= radius * .85f && along < .02f) return goal;
    Vec3 out = scale(toSelf, 1 / selfDistance), around = vec3(-out.z, 0, out.x);
    if (dot(around, sub(flatten(goal), b)) < 0) around = scale(around, -1);
    float inside = clampf(1 - selfDistance / radius, 0, 1);
    Vec3 course  = normalize(add(scale(out, .25f + 1.6f * inside), scale(around, 1 - .5f * inside)));
    return inside_pitch(add(from, scale(course, 3.2f)), .6f);
}

/* Someone in the way of the ball runs out of it, no walking. */
static float hurry_if_close(const Player *self, float speed)
{
    return distance_flat(self->center, ball.p) < 4.5f ? maxf(speed, 6.2f) : speed;
}

static const Slot SLOTS[FORMATIONS][TEAM_SIZE - 1] = {{{0, .25f, -11, 10, 34},
                                                       {-12, .12f, 4, 15, 55},
                                                       {12, .12f, 4, 15, 55},
                                                       {0, -.22f, 14, 30, 57},
                                                       {-10, .2f, -9, 11, 38},
                                                       {10, .2f, -9, 11, 38}},
                                                      {{-6, .2f, -11, 10, 35},
                                                       {-15, .08f, 7, 16, 56},
                                                       {15, .08f, 7, 16, 56},
                                                       {0, -.22f, 14, 30, 57},
                                                       {6, .2f, -11, 10, 35},
                                                       {0, .35f, -3, 14, 47}},
                                                      {{-6, .2f, -11, 10, 35},
                                                       {-10, .2f, 0, 15, 52},
                                                       {8, .1f, 12, 28, 57},
                                                       {-6, .1f, 14, 30, 57},
                                                       {6, .2f, -11, 10, 35},
                                                       {10, .2f, 0, 15, 52}}};
int formation[2], tactic[2];

const Slot *slot_of(int i)
{
    return SLOTS[formation[i / TEAM_SIZE]] + (i % TEAM_SIZE ? i % TEAM_SIZE - 1 : 0);
}

int line_of(int i)
{
    const Slot *slot = slot_of(i);
    return slot->hi < 40 ? LINE_BACK : slot->hi < 57 ? LINE_MIDDLE : LINE_FRONT;
}

static float tactic_bias(int team, float amount)
{
    if (tactic[team] == TACTIC_ATTACK) return amount;
    return tactic[team] == TACTIC_HOLD ? -amount : 0;
}

/* The place in the formation while the team attacks. */
static Vec3 attacking_place(int i)
{
    int team = people[i].team, line = line_of(i), carrier = owner >= 0 ? owner : receiverIndex;
    const Slot *slot  = slot_of(i);
    float ballUpfield = upfield(team, ball.p);
    float x           = slot->x + slot->kx * ball.p.x;
    float u = clampf(ballUpfield + slot->du + (line == LINE_MIDDLE && x * ball.p.x > 0 ? 2 : 0) + tactic_bias(team, 4),
                     slot->lo, slot->hi + (tactic[team] == TACTIC_ATTACK && line != LINE_BACK ? 1 : 0));
    if (ballUpfield > 44 && line != LINE_BACK) {
        x *= .55f;
        u = minf(u, 58);
    }
    if (carrier >= 0 && line_of(carrier) == LINE_BACK && line != LINE_FRONT) u = maxf(u - 3, 12);
    return pitch_point(team, x, u);
}

static float value_of_spot(int i, Vec3 spot, Vec3 place)
{
    const Player *self = people + i;
    int team = self->team, rivals = !team * TEAM_SIZE;
    float space = 9, distance = distance_flat(spot, ball.p);
    for (int k = rivals; k < rivals + TEAM_SIZE; k++)
        if (people[k].active) space = minf(space, distance_flat(add(people[k].center, scale(people[k].v, .4f)), spot));
    float value = minf(space, 6) * .8f + lane_quality(ball.p, spot, team, 11) * 3.2f + upfield(team, spot) * .05f -
                  distance_flat(spot, place) * .28f - distance_flat(spot, self->center) * .08f +
                  2.2f * shot_value(team, spot, self->skill[STAT_SHOT]);
    for (int k = team * TEAM_SIZE + 1; k < team * TEAM_SIZE + TEAM_SIZE; k++) {
        if (k == i || !people[k].active) continue;
        float near = minf(distance_flat(people[k].goalPos, spot), distance_flat(people[k].center, spot));
        if (near < 8) value -= (8 - near) * .7f;
    }
    if (distance < 6) value -= (6 - distance) * 1.2f;
    if (distance > 24) value -= (distance - 24) * .25f;
    return value;
}

/* The place itself and a few random points around it: the best one to receive the ball. */
static Vec3 best_spot_around(int i, Vec3 place)
{
    Vec3 best       = place;
    float bestValue = -99;
    for (int k = 0; k < 7; k++) {
        float angle = random01() * 2 * PI, radius = k ? 1.5f + 5.5f * random01() : 0;
        Vec3 spot   = inside_pitch(add(place, vec3(sine(angle) * radius, 0, cosine(angle) * radius)), 1.8f);
        float value = value_of_spot(i, spot, place);
        if (value > bestValue) {
            bestValue = value;
            best      = spot;
        }
    }
    return best;
}

static void maybe_break_forward(int i)
{
    Player *self = people + i;
    int team     = self->team;
    if (owner < 0 || people[owner].team != team || line_of(i) == LINE_BACK) return;
    if (upfield(team, ball.p) <= 14 || upfield(team, self->center) >= 52) return;
    if (random01() >= .16f + .22f * self->skill[STAT_PACE] + tactic_bias(team, .08f)) return;
    Vec3 goal = add(target_goal(team), vec3(self->center.x * .45f, 0, 0));
    Vec3 end  = inside_pitch(add(self->center, scale(normalize(flatten(sub(goal, self->center))), 11)), 3);
    if (distance_flat(end, ball.p) >= 27) return;
    self->routePoint = end;
    self->routeTime  = 1.5f;
}

/* Without the ball: offers a pass, holds the formation, breaks into space. */
void support_attack(int i)
{
    Player *self = people + i;
    int team     = self->team;
    if (self->routeTime > 0) {
        go_to(self, self->routePoint, self->topSpeed, 0);
        return;
    }
    if (self->thinkTime <= 0) {
        self->thinkTime = .45f + .4f * random01();
        self->goalPos   = best_spot_around(i, attacking_place(i));
        maybe_break_forward(i);
    }
    float distance = distance_flat(self->goalPos, self->center);
    int isLate     = upfield(team, self->goalPos) - upfield(team, self->center) > 5 && upfield(team, ball.p) > 20;
    float speed    = distance > 9 || isLate ? self->topSpeed * .95f : distance > 3 ? 5.6f : 3.5f;
    Vec3 goal      = keep_clear(self, self->goalPos);
    self->target   = heading_of(sub(ball.p, self->center));
    go_to(self, goal, hurry_if_close(self, speed),
          distance_flat(goal, self->center) < 2.5f && distance_flat(self->center, ball.p) > 4.5f);
}

/* ---- defending ---- */

static signed char marking[2][TEAM_SIZE]; /* index in people of the rival each player marks, or -1 */

/* The rival closest to our goal and to the ball among those not `done`, by slot, or -1. */
static int most_dangerous_rival(int team, const int *done)
{
    int rivals = !team * TEAM_SIZE, worst = -1;
    float lowest = 999;
    for (int k = 1; k < TEAM_SIZE; k++) {
        const Player *rival = people + rivals + k;
        if (done[k] || !rival->active || rivals + k == owner || rivals + k == receiverIndex) continue;
        float u =
            upfield(team, rival->center) + .3f * distance_flat(rival->center, ball.p) - .02f * rival->skill[STAT_SHOT];
        if (u < lowest) {
            lowest = u;
            worst  = k;
        }
    }
    return worst;
}

/* The slot of the closest player who is neither `busy` nor pressing, or -1. */
static int nearest_marker(int team, int rival, const int *busy)
{
    int nearest    = -1;
    float distance = 999;
    for (int k = 1; k < TEAM_SIZE; k++) {
        int i = team * TEAM_SIZE + k;
        if (busy[k] || !people[i].active || i == presser[team]) continue;
        float d = distance_flat(people[i].center, people[rival].center);
        if (d < distance) {
            distance = d;
            nearest  = k;
        }
    }
    return nearest;
}

/* Shares out the rivals: the most dangerous first, each to the nearest player. */
void assign_marks(int team)
{
    int rivals = !team * TEAM_SIZE, done[TEAM_SIZE] = {0}, busy[TEAM_SIZE] = {0};
    for (int k = 0; k < TEAM_SIZE; k++)
        marking[team][k] = -1;
    for (int n = 1; n < TEAM_SIZE; n++) {
        int rival = most_dangerous_rival(team, done);
        if (rival < 0) return;
        int marker = nearest_marker(team, rivals + rival, busy);
        if (marker < 0) return;
        done[rival]           = 1;
        busy[marker]          = 1;
        marking[team][marker] = rivals + rival;
    }
}

static void try_to_win_ball(int i, const Player *rival, int isGoalSide)
{
    const Player *self = people + i;
    float reach = distance_flat(self->center, ball.p), exposed = distance_flat(ball.p, rival->center);
    int isFirstToBall = reach < exposed + .15f && rival->state != ST_SKILL;
    if (reach < 1.15f &&
        random01() < (.10f + .16f * self->skill[STAT_DEFENCE] + .55f * maxf(0, exposed - .5f) + 1.1f * isFirstToBall) *
                         (.1f + .9f * awareness_of(self->team))) {
        tackle_start(i);
        return;
    }
    if (isGoalSide || reach <= 1.1f || reach >= 2.4f || length(rival->v) <= 4.5f || length(self->v) <= 3.5f) return;
    if (random01() < .08f + .08f * self->skill[STAT_DEFENCE] && !in_own_area(rival->center, self->team)) slide_start(i);
}

/* Stands between the carrier and our goal, and puts the foot in when the ball gets away from them. */
void press_ball(int i, int carrier)
{
    Player *self        = people + i;
    const Player *rival = people + carrier;
    int team            = self->team;
    float awareness = awareness_of(team), rivalSpeed = length(rival->v);
    float distance = distance_flat(self->center, rival->center);
    int isGoalSide = upfield(team, self->center) < upfield(team, rival->center) + .3f;
    Vec3 toOwnGoal = normalize(flatten(sub(pitch_point(team, 0, 0), rival->center)));
    float gap      = isGoalSide ? 1.15f + .5f * (rival->state == ST_SKILL) + 1.2f * maxf(0, .8f - awareness) : 1.9f;
    Vec3 goal      = add(add(rival->center, scale(rival->v, distance > 4 ? .45f : .28f)), scale(toOwnGoal, gap));
    self->target   = heading_of(sub(ball.p, self->center));
    /* a carrier who slows down is not waited for: round them and at the ball */
    float slow = rival->state == ST_SKILL ? 0 : clampf(1.6f - rivalSpeed, 0, 1) * (.55f + .45f * awareness);
    if (slow > 0 && distance < 4) {
        Vec3 beyond = scale(normalize(flatten(sub(ball.p, rival->center))), .45f);
        goal        = lerp3(goal, add(flatten(ball.p), beyond), slow);
    }
    float speed = distance > 5 ? self->topSpeed : maxf(3.2f, minf(self->topSpeed, rivalSpeed + 1.4f));
    go_to(self, goal, speed, distance < 2.6f && isGoalSide && rivalSpeed < 3);
    if (self->thinkTime > 0) return;
    self->thinkTime = .12f + .12f * random01();
    if (inHands < 0) try_to_win_ball(i, rival, isGoalSide);
}

static Vec3 marking_place(int team, const Player *rival)
{
    Vec3 spot      = add(rival->center, scale(rival->v, .35f));
    Vec3 toOwnGoal = normalize(flatten(sub(pitch_point(team, 0, 0), spot)));
    Vec3 toBall    = normalize(flatten(sub(ball.p, spot)));
    float distance = distance_flat(ball.p, spot), ballUpfield = upfield(team, ball.p);
    float slack = 1.7f + .13f * distance + 2.5f * maxf(0, .8f - awareness_of(team));
    Vec3 place  = add(spot, add(scale(toOwnGoal, slack), scale(toBall, .10f * distance)));
    if (upfield(team, place) > ballUpfield + 4) place = pitch_point(team, place.x * .7f, maxf(ballUpfield + 1, 12));
    return place;
}

/* Marks a rival or, with none assigned, covers the way from the ball to the goal. */
void defend_zone(int i)
{
    Player *self = people + i;
    int team = self->team, marked = marking[team][i % TEAM_SIZE];
    Vec3 ownGoal = pitch_point(team, 0, 0), place;
    self->target = heading_of(sub(ball.p, self->center));
    if (marked >= 0)
        place = marking_place(team, people + marked);
    else
        place = flatten(add(ownGoal, scale(flatten(sub(ball.p, ownGoal)), .55f)));
    if (tactic[team] == TACTIC_HOLD && upfield(team, place) > 34) place = pitch_point(team, place.x * .9f, 34);
    place = inside_pitch(place, 1);
    if (upfield(team, place) < 5) place = pitch_point(team, place.x, 5);
    place          = keep_clear(self, place);
    float distance = distance_flat(place, self->center);
    float behind   = upfield(team, self->center) - upfield(team, place);
    int isUrgent   = distance > 6 || (behind > 2.5f && upfield(team, ball.p) < 40);
    go_to(self, place, isUrgent ? self->topSpeed : hurry_if_close(self, distance > 2 ? 5.4f : 3.6f), distance < 2.5f);
}

/* Their keeper holds the ball: back to the marks, without chasing them into their half. */
static void drop_back(int i)
{
    Player *self = people + i;
    int team = self->team, marked = marking[team][i % TEAM_SIZE];
    if (self->thinkTime <= 0) self->thinkTime = .3f;
    Vec3 place = marked >= 0 ? people[marked].center : pitch_point(team, 0, 36);
    if (upfield(team, place) > 40) place = pitch_point(team, place.x, 40);
    place        = add(place, scale(flatten(sub(pitch_point(team, 0, 0), place)), .08f));
    self->target = heading_of(sub(ball.p, self->center));
    go_to(self, place, 4.6f, distance_flat(place, self->center) < 2);
}

/* ---- loose balls ---- */

static int try_high_ball(int i)
{
    const Player *self = people + i;
    Vec3 anywhere      = vec3(0, 0, 0);
    if (!ball_is_loose() || ball.p.y <= .9f || self->noTouch > 0) return 0;
    if (distance_flat(target_goal(self->team), self->center) < 12.5f) return strike_volley(i, VOLLEY_SHOT, anywhere);
    if (upfield(self->team, self->center) < 17) return strike_volley(i, VOLLEY_CLEARANCE, anywhere);
    if (receiverIndex == i || ball.p.y <= 1.5f || self->interceptTime <= .7f) return 0;
    int button;
    float value;
    int m = best_pass(i, &value, &button);
    if (m < 0 || !strike_volley(i, VOLLEY_PASS, sub(people[m].center, self->center))) return 0;
    receiverIndex = m;
    return 1;
}

/* Only the best placed of each team goes; a second one helps when the person in control is not getting there. */
static int goes_for_loose_ball(int i, int isOurs)
{
    int team = people[i].team, chosen = controlled[team];
    if (receiverIndex == i) return 1;
    if (presser[team] == i) return !isOurs || receiverIndex < 0;
    return secondPresser[team] == i && !is_cpu(team) && chosen == presser[team] && looseTime > .6f &&
           people[chosen].interceptTime > .5f;
}

static void chase_loose_ball(int i, int isTheirs)
{
    Player *self  = people + i;
    int receiving = receiverIndex == i, rivals = !self->team * TEAM_SIZE;
    float rivalTime = NEVER, ballDistance = distance_flat(ball.p, self->center);
    for (int k = rivals; k < rivals + TEAM_SIZE; k++)
        rivalTime = minf(rivalTime, people[k].interceptTime);
    Vec3 goal      = self->interceptPoint;
    float distance = distance_flat(goal, self->center);
    self->target   = heading_of(sub(ball.p, self->center));
    if (isTheirs && receiverIndex >= 0 && rivalTime + .25f < self->interceptTime) {
        press_ball(i, receiverIndex);
        return;
    }
    int hasTime = receiving && rivalTime > self->interceptTime + .8f && distance < 1.5f;
    if (receiving && rivalTime < self->interceptTime + .5f && ballDistance > 3) /* comes to meet the ball */
        goal = add(goal, scale(normalize(flatten(sub(ball.p, self->center))), .8f));
    float ballSpeed   = length(flatten(ball.v));
    int isRunningAway = 0;
    if (distance < 2.2f && ballSpeed > .8f && ballDistance < 2.2f && self->interceptTime < .5f) {
        goal          = add(flatten(ball.p), scale(flatten(ball.v), .35f)); /* ahead of the ball, not where it is */
        isRunningAway = dot(sub(flatten(ball.p), self->center), ball.v) > 0;
    }
    go_to(self, inside_pitch(goal, -.6f), hasTime ? 3.4f : self->topSpeed, hasTime || (receiving && distance < 1.4f));
    if (isRunningAway) self->wantedSpeed = maxf(self->wantedSpeed, minf(self->topSpeed, ballSpeed + 1.8f));
}

/* ---- decision ---- */

/* Who has the ball, is about to receive it or is striking it, or -1. */
static int ball_carrier(void)
{
    if (owner >= 0) return owner;
    if (receiverIndex >= 0) return receiverIndex;
    return windup.on ? windup.kicker : -1;
}

static int presses(int i)
{
    int team = people[i].team;
    if (presser[team] == i) return 1;
    return secondPresser[team] == i && (helper[team] || (tactic[team] == TACTIC_ATTACK && upfield(team, ball.p) > 36));
}

void outfield_ai(int i)
{
    Player *self = people + i;
    int team     = self->team;
    self->strafe = 0;
    if (owner == i) {
        if (self->queued.t <= 0) cpu_on_ball(i);
        return;
    }
    int carrier  = ball_carrier();
    int isOurs   = carrier >= 0 && people[carrier].team == team;
    int isTheirs = carrier >= 0 && !isOurs;
    if (try_high_ball(i)) return;
    if (ball_is_loose() && goes_for_loose_ball(i, isOurs)) {
        chase_loose_ball(i, isTheirs);
        return;
    }
    if (isOurs || (carrier < 0 && game.possession == team))
        support_attack(i);
    else if (inHands >= 0)
        drop_back(i);
    else if (carrier >= 0 && presses(i))
        press_ball(i, carrier);
    else
        defend_zone(i);
}
