/* Goalkeeper decisions. The dive itself (dive.c) works in goal space, where the goal is at z = 0, and always on the
 * actor DIVER; here it is taken from and to the player on the pitch. */
#include "internal.h"

enum { DIVER = 1 };
static const float CATCH_BASE = .72f; /* chance of holding a shot instead of parrying it, before stretch and speed */

/* ---- dive ---- */

/* Changes the point the hands go to, on the goal plane. */
static void dive_aim(float x, float y)
{
    float side = x >= keeperDive.start.x ? 1 : -1;
    float far  = absf(x - keeperDive.start.x);
    if (keeperDive.side != side) keeperDive.clipHands.x = -keeperDive.clipHands.x;
    keeperDive.side         = side;
    keeperDive.handTarget.x = x;
    keeperDive.handTarget.y = y;
    keeperDive.reach        = smoothstep(.3f, 1.15f, far);
    keeperDive.lean         = lerp(.08f * far, lerp(1.42f, .8f, smoothstep(.35f, 2.2f, y)), keeperDive.reach);
}

static void dive_plan(Player *j, float error)
{
    int side   = own_side(j->team);
    Ball saved = ball;
    if (side) ball_flip(&ball);
    actor_rebase(&j->a, j->center, side ? PI : 0);
    player[DIVER].pos = to_goal_space(j->center, side);
    player[DIVER].yaw = 0;
    dive_start(0, error);
    ball = saved;
}

static void player_to_dive(int i)
{
    Player *j    = people + i;
    j->state     = ST_DIVE;
    j->clipTime  = 0;
    j->arms      = ARMS_NONE;
    divingKeeper = i;
    player_clip(j, CLIP_DIVE, .15f);
    j->a.tilt = 0;
}

void dive_at_shot(int i, float error)
{
    static const float LEAST_STRETCH = .8f; /* m, for balls that pass farther than .9 */
    Player *j                        = people + i;
    dive_plan(j, error);
    if (keeperDive.crossing.y > GOAL_HEIGHT + .5f || absf(keeperDive.crossing.x) > GOAL_HALF_WIDTH + 1.1f ||
        keeperDive.arrival > 1.5f) {
        keeperDive.on = 0;
        j->thinkTime  = .1f;
        return;
    }
    /* what the legs cannot reach in time, a good diver stretches for */
    float ballOffset = keeperDive.crossing.x - keeperDive.start.x;
    float handOffset = keeperDive.handTarget.x - keeperDive.start.x;
    float stretch    = .08f + .30f * j->skill[KEEPER_DIVING];
    if (absf(ballOffset) > absf(handOffset) + error + .02f)
        dive_aim(keeperDive.start.x + handOffset +
                     keeperDive.side * minf(stretch, absf(ballOffset) - absf(handOffset) - error),
                 keeperDive.handTarget.y);
    /* right or wrong, always dive: never stand watching the ball go by */
    if (absf(keeperDive.crossing.x - keeperDive.start.x) > .9f &&
        absf(keeperDive.handTarget.x - keeperDive.start.x) < LEAST_STRETCH)
        dive_aim(keeperDive.start.x + (keeperDive.crossing.x > keeperDive.start.x ? LEAST_STRETCH : -LEAST_STRETCH),
                 keeperDive.handTarget.y);
    player_to_dive(i);
}

/* Dives to x wherever the shot goes. */
void dive_wrong(int i, float x)
{
    dive_at_shot(i, 0);
    if (!keeperDive.on) return;
    dive_aim(x, .5f + .9f * random01());
}

/* Too late to save it: dives all the same towards the ball, which crosses the line at (x, y). */
void dive_late(int i, float x, float y)
{
    dive_plan(people + i, 0);
    keeperDive.arrival = .36f;
    dive_aim(clampf(x, keeperDive.start.x - 1.7f, keeperDive.start.x + 1.7f), clampf(y, .2f, 2.1f));
    keeperDive.crossing = keeperDive.handTarget;
    canCatch            = 0;
    player_to_dive(i);
}

void dive_pose(Player *j, float dt)
{
    int side     = own_side(j->team);
    Actor *a     = &j->a;
    Actor *diver = &player[DIVER];
    Ball saved   = ball;
    if (side) ball_flip(&ball);
    a->t += dt;
    ballCaught = inHands == (int)(j - people);
    for (int k = 0; k < POSE_FIELDS; k++)
        diver->pose[k] = a->pose[k];
    diver->active = 1;
    dive_step(dt);
    ball        = saved;
    float blend = smoothstep(0, .15f, a->t);
    for (int k = 0; k < POSE_FIELDS; k++)
        a->pose[k] = blend < 1 ? lerp(a->from[k], diver->pose[k], blend) : diver->pose[k];
    a->pos      = to_goal_space(diver->pos, side);
    a->ikLeft   = to_goal_space(diver->ikLeft, side);
    a->ikRight  = to_goal_space(diver->ikRight, side);
    a->ikWeight = diver->ikWeight * blend;
}

/* ---- decisions ---- */

/* What the goalkeeper sees, in goal space. */
typedef struct {
    int side;
    Vec3 ball, velocity, center;
    float distance;  /* ball to the middle of the goal */
    float rivalTime; /* seconds the fastest rival needs to get to the ball */
} KeeperView;

static KeeperView keeper_view(const Player *j)
{
    KeeperView view;
    int firstRival = j->team ? 0 : TEAM_SIZE;
    view.side      = own_side(j->team);
    view.ball      = to_goal_space(ball.p, view.side);
    view.velocity  = view.side ? vec3(-ball.v.x, ball.v.y, -ball.v.z) : ball.v;
    view.center    = to_goal_space(j->center, view.side);
    view.distance  = root(view.ball.x * view.ball.x + view.ball.z * view.ball.z);
    view.rivalTime = 9;
    for (int k = firstRival; k < firstRival + TEAM_SIZE; k++)
        if (people[k].active) view.rivalTime = minf(view.rivalTime, people[k].interceptTime);
    return view;
}

static void get_up(int i)
{
    Player *j       = people + i;
    float lyingTime = keeperDive.reach > .5f ? 1.15f : .40f;
    if (keeperDive.elapsed <= keeperDive.arrival + lyingTime) return;
    keeperDive.on = 0;
    divingKeeper  = -1;
    ballCaught    = 0;
    j->a.ikWeight = 0;
    j->v          = vec3(0, 0, 0);
    player_release_clip(j);
    j->a.blend = .35f;
    if (inHands == i) j->arms = ARMS_HOLD;
}

/* With the ball in the hands: walks out and, unless a person decides, looks for a pass. */
static void distribute(int i, const KeeperView *view)
{
    static const float PERSON_LIMIT = 6; /* seconds a person may keep it */
    Player *j                       = people + i;
    if (holdTime < .75f)
        j->wantedSpeed = 0;
    else
        go_to(j, to_goal_space(vec3(view->center.x * .6f, 0, 8.5f), view->side), 2.6f, 0);
    j->target = view->side ? PI : 0;
    if (!is_cpu(j->team) && holdTime < PERSON_LIMIT) return;
    if (holdTime <= 1.5f || j->thinkTime > 0) return;
    float value;
    int button;
    int receiver   = best_pass(i, &value, &button);
    int isGoodPass = value > .30f;
    j->thinkTime   = .3f;
    if (receiver >= 0 && (isGoodPass || holdTime > 3.4f)) pass_to(i, receiver, isGoodPass ? button : BTN_CROSS);
}

/* A mate passed the ball back, and not as a shot at the own goal. */
static int receive_back_pass(int i, const KeeperView *view)
{
    Player *j = people + i;
    if (receiverIndex != i || owner >= 0 || windup.on || lastKicker < 0 || people[lastKicker].team != j->team) return 0;
    if (view->ball.z < 5 && view->velocity.z < -5) return 0;
    Vec3 p = to_goal_space(j->interceptPoint, view->side);
    p.z    = maxf(p.z, .6f);
    p      = to_goal_space(p, view->side);
    go_to(j, p, j->topSpeed, distance_flat(p, j->center) < 1.2f);
    return 1;
}

/* Dives at a ball that comes fast towards the goal, once the reflexes have had time to react. */
static int save_shot(int i, const KeeperView *view)
{
    Player *j = people + i;
    Vec3 b    = view->ball;
    Vec3 v    = view->velocity;
    if (owner >= 0 || windup.on || inHands >= 0 || keeperDive.on || j->thinkTime > 0) return 0;
    if (v.z >= -5 || b.z <= view->center.z + .25f) return 0;
    float arrival   = (b.z - view->center.z) / -v.z;
    float x         = b.x + v.x * arrival;
    float awareness = awareness_of(j->team);
    float reflexes  = j->skill[KEEPER_REFLEXES];
    if (arrival >= 1.1f || absf(x) >= GOAL_HALF_WIDTH + .7f || flightTime <= .11f - .09f * reflexes * awareness)
        return 0;
    float speed = length(v);
    float error = (.55f - .41f * reflexes) * (1.5f - .5f * awareness) * (j->trait == TRAIT_BRICK_WALL ? .82f : 1) *
                  (.5f + speed / 26);
    if (!dive_versus_power(i)) {
        float r = random01();
        dive_at_shot(i, error * r * r);
        canCatch = random01() < CATCH_BASE + .42f * j->skill[KEEPER_HANDLING] - .30f * keeperDive.reach -
                                    .028f * maxf(0, speed - 17);
    }
    return keeperDive.on;
}

/* The ball is about to cross the line, or somebody shoots from point-blank: dives though it is too late. */
static int react_late(int i, const KeeperView *view)
{
    int team = people[i].team;
    Vec3 b   = view->ball;
    Vec3 v   = view->velocity;
    if (game.phase != PH_PLAY || keeperDive.on) return 0;
    if (!windup.on && (owner < 0 || people[owner].team != team) && inHands < 0 && b.z > 0 && v.z < -.7f) {
        float t    = b.z / -v.z;
        float x    = b.x + v.x * t;
        int isGoal = t < .42f && t > .03f && absf(x) < GOAL_HALF_WIDTH + .2f;
        if (isGoal && absf(x - view->center.x) > .35f && (owner >= 0 || flightTime > .10f)) {
            dive_late(i, x, b.y + v.y * t - 4.9f * t * t);
            return 1;
        }
    }
    if (windup.on && windup.isShot && people[windup.kicker].team != team && windup.timeLeft < .08f && b.z < 3.5f) {
        Vec3 target = to_goal_space(windup.target, view->side);
        if (absf(target.x - view->center.x) > .35f) {
            dive_late(i, target.x, target.y);
            return 1;
        }
    }
    return 0;
}

/* The owner has let the ball run close to the goalkeeper, inside the area. */
static int is_ball_within_reach(int i)
{
    const Player *j = people + i;
    if (owner < 0 || !in_own_area(ball.p, j->team)) return 0;
    float reach = is_assisted(i) ? 3.f : 1.4f + 1.2f * awareness_of(j->team);
    return distance_flat(j->center, ball.p) < reach && distance_flat(ball.p, people[owner].center) > .4f;
}

/* Leaves the goal for a ball the rivals have, or nobody: a person asked for it, or it is there for the taking. */
static int rush_out(int i)
{
    Player *j = people + i;
    int team  = j->team;
    if (game.phase != PH_PLAY || inHands >= 0 || !(keeperRush[team] || is_ball_within_reach(i))) return 0;
    int isOurs = owner >= 0 ? people[owner].team == team : windup.on && people[windup.kicker].team == team;
    if (isOurs) return 0;
    float u = upfield(team, ball.p);
    if (u >= 26) { /* too far: waits outside the small area, in line with the ball */
        go_to(j, pitch_point(team, ball.p.x * 8 / u, 8), 5.5f, 0);
        return 1;
    }
    Vec3 v = owner >= 0 ? people[owner].v : flatten(ball.v);
    go_to(j, add(flatten(ball.p), scale(v, .22f)), j->topSpeed, 0);
    if (distance_flat(j->center, ball.p) < 1.15f && j->thinkTime <= 0) {
        j->thinkTime = .5f;
        tackle_start(i);
    }
    return 1;
}

/* Crosses and corners: comes out if the raised hands get in time to a point of the ball's path. What counts is where
 * the ball will be and not where it is: a corner comes from outside the area. */
static int claim_cross(int i)
{
    Player *j      = people + i;
    int team       = j->team;
    int isAssisted = is_assisted(i);
    if (game.phase != PH_PLAY || owner >= 0 || keeperDive.on) return 0;
    if (lastKicker >= 0 && people[lastKicker].team == team) return 0;
    if (isAssisted ? windup.on && windup.kicker / TEAM_SIZE == team : windup.on || !keeper_may_handle(i)) return 0;
    float maxHeight  = isAssisted ? 2.4f : 2.2f;
    float maxUpfield = isAssisted ? 9.f : 7.5f;
    float maxAcross  = isAssisted ? 8.f : 6.5f;
    float armReach   = isAssisted ? .8f : .4f;
    float reaction   = isAssisted ? .05f : .22f; /* seconds */
    for (int k = 1; k < 32; k++) {
        Vec3 p  = path[k];
        float u = upfield(team, p);
        if (p.y <= 1.1f || p.y >= maxHeight || !in_own_area(p, team)) continue;
        if (u <= .4f || u >= maxUpfield || absf(p.x) >= maxAcross) continue;
        float reach = armReach + j->topSpeed * .85f * maxf(0, k * PATH_STEP - reaction);
        if (distance_flat(j->center, p) >= reach) continue;
        go_to(j, flatten(p), j->topSpeed, 0);
        return 1;
    }
    return 0;
}

/* A loose ball in the area that no rival reaches first. */
static int collect_loose_ball(int i, const KeeperView *view)
{
    Player *j = people + i;
    if (game.phase != PH_PLAY || owner >= 0 || windup.on || !in_own_area(j->interceptPoint, j->team)) return 0;
    float margin = view->distance < 9 ? .14f : -.06f; /* seconds */
    if (j->interceptTime >= view->rivalTime + margin || upfield(j->team, j->interceptPoint) <= .3f) return 0;
    float distance = distance_flat(ball.p, j->center);
    float speed    = length(flatten(ball.v));
    Vec3 v         = flatten(ball.v);
    if (distance < 2.6f && speed < 3 && view->rivalTime > .45f) { /* no hurry: stops behind the ball and picks it up */
        Vec3 d      = normalize(flatten(sub(ball.p, j->center)));
        Vec3 behind = sub(add(flatten(ball.p), scale(v, .25f)), scale(d, .42f));
        go_to(j, behind, maxf(1.6f, minf(j->topSpeed, 2.1f * distance + speed)), distance < .9f);
        return 1;
    }
    go_to(j, add(j->interceptPoint, scale(v, .22f)), j->topSpeed, 0);
    return 1;
}

/* No defender between the owner of the ball and the goal. */
static int is_one_on_one(int team, int side)
{
    Vec3 rival = to_goal_space(people[owner].center, side);
    for (int k = team * TEAM_SIZE + 1; k < team * TEAM_SIZE + TEAM_SIZE; k++) {
        Vec3 p = to_goal_space(people[k].center, side);
        if (people[k].active && p.z < rival.z + .3f && distance_flat(p, rival) < 5 &&
            absf(p.x - rival.x * p.z / maxf(rival.z, 1)) < 2.2f)
            return 0;
    }
    return 1;
}

/* The rivals have the ball by the touchline or at the corner. */
static int is_cross_coming(int i, const KeeperView *view)
{
    if (absf(view->ball.x) <= 8 || view->ball.z >= 9 || owner == i) return 0;
    int from = owner >= 0 ? owner : lastKicker;
    return from >= 0 && people[from].team != people[i].team;
}

/* Between the ball and the goal, farther out the farther the ball is. */
static void hold_position(int i, const KeeperView *view)
{
    Player *j = people + i;
    if (is_assisted(i) && is_cross_coming(i, view)) {
        go_to(j, to_goal_space(vec3(0, 0, 2.4f), view->side), 4.5f, 1);
        return;
    }
    float d   = view->distance;
    float out = clampf(.8f + (d - 8) * .06f, .8f, 3.2f); /* metres off the line */
    if (owner >= 0 && people[owner].team != j->team && d < 14 && is_one_on_one(j->team, view->side))
        out = clampf(d * (.32f + .14f * j->skill[KEEPER_POSITIONING]), 1, 5.5f);
    Vec3 p = vec3(0, 0, .5f);
    if (d > .5f) p = vec3(view->ball.x / d * out, 0, maxf(.45f, view->ball.z / d * out));
    p.x = clampf(p.x, -2.9f, 2.9f);
    p   = to_goal_space(p, view->side);
    go_to(j, p, distance_flat(p, j->center) > 3.5f ? 5.5f : 3.3f, 1);
}

void keeper_ai(int i)
{
    Player *j = people + i;
    j->target = heading_of(sub(ball.p, j->center));
    if (j->state == ST_DIVE) {
        get_up(i);
        return;
    }
    if (j->state != ST_FREE) return;
    KeeperView view = keeper_view(j);
    if (inHands == i) {
        distribute(i, &view);
        return;
    }
    if (receive_back_pass(i, &view) || save_shot(i, &view) || react_late(i, &view)) return;
    if (rush_out(i) || claim_cross(i) || collect_loose_ball(i, &view)) return;
    hold_position(i, &view);
}
