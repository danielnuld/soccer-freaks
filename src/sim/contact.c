/* Taking the ball, tackles, slides and falls. */
#include "internal.h"

/* Values of Player.missed during a tackle or a slide. */
enum { TACKLE_PENDING, TACKLE_DONE, TACKLE_LATE };

static void report_body_hit(float force)
{
    coreEvents |= EV_BODY;
    hitForce = force;
    hitPoint = ball.p;
}

/* ---- possession ---- */

void take_ball(int i)
{
    static const float ONE_TWO_WINDOW = 4; /* seconds */
    Player *j                         = people + i;
    int team                          = j->team;
    if (owner == i) return;
    int isFromOther = lastKicker >= 0 && lastKicker != i;
    int isFromMate  = isFromOther && people[lastKicker].team == team;
    /* the power meter rewards stealing the ball, and a one-two more than a plain pass */
    if (game.possession != team) {
        meter_add(team, .05f);
    } else if (isFromMate) {
        meter_add(team, i == wallBy && wallAge < ONE_TWO_WINDOW ? .10f : .015f);
        wallBy  = lastKicker;
        wallAge = 0;
    }
    if (passInFlight && isFromOther) {
        if (isFromMate) game.goodPasses[team]++;
        passInFlight = 0;
    }
    owner            = i;
    lastTouch        = i;
    receiverIndex    = -1;
    shotLive         = 0;
    game.possession  = team;
    j->thinkTime     = minf(j->thinkTime, .12f + .2f * random01());
    j->touchCooldown = 0;
    goalTime         = 0;
    emit(EV_TRAP);
}

/* 0..1: fast or high balls, little technique and a rival close by make it bounce off. */
static float bad_touch_chance(int i, float ballSpeed)
{
    const Player *j = people + i;
    int isKeeper    = i % TEAM_SIZE == 0;
    float skill =
        .5f * (j->skill[isKeeper ? KEEPER_HANDLING : STAT_DRIBBLE] + j->skill[isKeeper ? KEEPER_KICKING : STAT_PASS]);
    int isPressed = pressure_on(i) < 1.1f;
    float chance  = (ballSpeed - 14.f) / 20 * (1.35f - skill) + (ball.p.y > .6f ? .12f : 0) + .1f * isPressed;
    return clampf(chance, 0, .55f) * (is_assisted(i) ? .35f : 1);
}

static void touch_badly(int i, float ballSpeed)
{
    Player *j    = people + i;
    Vec3 scatter = vec3(random01() - .5f, 0, random01() - .5f);
    ball.v       = add(add(scale(ball.v, .30f), scale(j->v, .55f)), scale(scatter, 2.2f));
    ball.v.y     = random01() * minf(1.2f, .08f * ballSpeed);
    lastTouch    = i;
    j->noTouch   = .28f;
    if (owner == i) owner = -1;
    passInFlight = 0;
    report_body_hit(ballSpeed);
}

/* A loose ball within reach of the foot. */
void first_touch(int i)
{
    Player *j       = people + i;
    float ballSpeed = length(sub(ball.v, j->v)); /* as the player sees it */
    float badTouch  = bad_touch_chance(i, ballSpeed);
    j->footTarget   = ball.p;
    j->footWeight   = 1;
    if (random01() < badTouch) {
        touch_badly(i, ballSpeed);
        return;
    }
    take_ball(i);
    int hasTime = i % TEAM_SIZE && j->queued.t <= 0 && length(j->v) < 1.3f && pressure_on(i) > 3.2f;
    if (hasTime && ballSpeed > 5 && ball.p.y < .5f) { /* stops it dead under the sole */
        player_play(j, CLIP_TRAP, CLIP_CONTACT_TIME[CLIP_TRAP], j->a.yaw, .10f);
        j->state     = ST_STRIKE;
        j->clipTime  = 0;
        j->stateTime = .24f;
        ball.v       = vec3(0, 0, 0);
        ball.w       = vec3(0, 0, 0);
        coreEvents |= EV_BOUNCE;
        hitPoint = ball.p;
        return;
    }
    Vec3 ahead = j->wantedSpeed > .5f ? vec3(j->wantX, 0, j->wantZ) : direction(j->a.yaw);
    ball.v     = add(scale(j->v, .9f), scale(ahead, 1.2f));
    ball.v.y   = minf(ball.v.y, 0);
    if (ballSpeed > 4) {
        coreEvents |= EV_BOUNCE;
        hitPoint = ball.p;
    }
}

void keeper_catch(int i)
{
    if (shotLive) meter_add(people[i].team, .16f);
    inHands = i;
    if (divingKeeper < 0) people[i].arms = ARMS_HOLD;
    take_ball(i);
    holdTime = 0;
    windup_cancel();
}

/* ---- fouls ---- */

/* Metres between the legs of two players: it is only a foul if they touch. */
static float leg_gap(const Player *a, const Player *b)
{
    enum { SAMPLES = 5 }; /* points along each segment of a's legs */
    float gap = 9;
    float t;
    for (int i = CAP_THIGH_L; i < CAPSULE_COUNT; i++) {
        for (int k = CAP_THIGH_L; k < CAPSULE_COUNT; k++) {
            for (int n = 0; n < SAMPLES; n++) {
                Vec3 p = lerp3(a->a.capsules[i][0], a->a.capsules[i][1], n * .25f);
                Vec3 q = closest_on_segment(p, b->a.capsules[k][0], b->a.capsules[k][1], &t);
                gap    = minf(gap, length(sub(p, q)) - CAPSULES[i].radius - CAPSULES[k].radius);
            }
        }
    }
    return gap;
}

/* Closest that the body falling with "clip" towards "yaw" gets to the player who knocked it down. */
static float fall_clearance(const Player *falling, const Player *by, int clip, float yaw)
{
    static const int PARTS[] = {CAP_CHEST, CAP_HEAD, CAP_SHIN_L, CAP_SHIN_R};
    float s                  = sine(yaw);
    float c                  = cosine(yaw);
    float clearance          = 9;
    Vec3 origin              = clip_part(clip, 0, 0, CAP_CHEST, 0);
    for (int n = 1; n < 7; n++) {
        float t     = n * .2f;
        Vec3 byThen = add(by->center, scale(flatten(by->v), .22f * minf(1, t * 2)));
        for (int k = 0; k < 4; k++) {
            Vec3 part = flatten(sub(clip_part(clip, t, 0, PARTS[k], .5f), origin));
            Vec3 p    = add(falling->center, vec3(part.x * c + part.z * s, 0, part.z * c - part.x * s));
            clearance = minf(clearance, distance_flat(p, byThen));
        }
    }
    return clearance;
}

/* Which way to fall: as close to the run as possible without going through the body of the other player. */
static float fall_heading(const Player *falling, const Player *by, int clip, float runYaw)
{
    float bestCost = 1e9f;
    float best     = runYaw;
    float base     = falling->a.yaw + clampf(wrap_angle(runYaw - falling->a.yaw), -.5f, .5f);
    for (int k = 0; k < 11; k++) { /* 0, then alternating sides in steps of .2 rad */
        float yaw       = base + (k + 1) / 2 * (k & 1 ? .2f : -.2f);
        float clearance = fall_clearance(falling, by, clip, yaw);
        float cost      = maxf(0, .62f - clearance) * 4 + absf(wrap_angle(yaw - runYaw)) * .35f;
        if (cost < bestCost) {
            bestCost = cost;
            best     = yaw;
        }
    }
    return best;
}

static int choose_card(int offender, float severity)
{
    int isKeeper = offender % TEAM_SIZE == 0; /* never sent off */
    float r      = random01();
    if (r < severity * .045f && !isKeeper) return CARD_RED;
    if (r >= severity * .42f) return CARD_NONE;
    return people[offender].yellow && !isKeeper ? CARD_SECOND_YELLOW : CARD_YELLOW;
}

static void fall_down(Player *j, const Player *by, float severity)
{
    if (j->state == ST_FALL) return;
    int clip     = severity < .5f && !foul.card ? CLIP_STUMBLE : CLIP_FOULED;
    float runYaw = heading_of(length(j->v) > .5f ? j->v : sub(j->center, by->center));
    player_play(j, clip, 0, fall_heading(j, by, clip, runYaw), .16f);
    j->state     = ST_FALL;
    j->clipTime  = 0;
    j->stateTime = clip_length(clip) - .05f;
}

static void knock_down(int offender, int victim, float severity)
{
    Player *j = people + offender;
    Player *v = people + victim;
    if (game.phase != PH_PLAY || pending.on) return;
    game.fouls[j->team]++;
    incidentClock = framesRecorded;
    incidentKind  = 2; /* a foul, for the replay */
    emit(EV_FOUL | EV_WHISTLE);
    foul.offender = offender;
    foul.victim   = victim;
    foul.gap      = leg_gap(j, v);
    foul.spot     = inside_pitch(ball.p, .5f);
    if (distance_flat(foul.spot, v->center) > 3) foul.spot = inside_pitch(v->center, .5f);
    foul.isPenalty = in_own_area(v->center, j->team);
    foul.card      = choose_card(offender, severity);
    fall_down(v, j, severity);
    foul.contactTime = .16f;
    windup_cancel();
    owner         = -1;
    passInFlight  = 0;
    pending.on    = 1;
    pending.phase = PH_FOUL;
    pending.team  = !j->team;
    pending.p     = foul.spot;
    pending.t     = .35f;
    ball.v        = scale(ball.v, .4f);
    game.lead     = offender;
    game.rival    = victim;
    int canInjure = victim % TEAM_SIZE && severity > .7f && config.knockout != 2;
    if (canInjure && random01() < INJURY_CHANCE * severity) {
        SquadSlot *squad                             = &squadSlot[v->team];
        squad->injured[(int)squad->onPitch[v->slot]] = 1;
    }
}

/* ---- standing tackle ---- */

/* Towards where the ball will be in "ahead" seconds. */
static Vec3 towards_ball(const Player *j, float ahead)
{
    return normalize(flatten(sub(add(ball.p, scale(ball.v, ahead)), j->center)));
}

void tackle_start(int i)
{
    Player *j = people + i;
    if (j->state != ST_FREE || j->penalised > 0) return;
    Vec3 d         = towards_ball(j, .15f);
    j->state       = ST_TACKLE;
    j->clipTime    = 0;
    j->outcome     = TACKLE_PENDING;
    j->wantX       = d.x;
    j->wantZ       = d.z;
    j->wantedSpeed = 5;
    j->strafe      = 0;
    j->footTarget  = ball.p;
    float start    = maxf(0, CLIP_CONTACT_TIME[CLIP_STANDING_TACKLE] - .17f); /* match_step resolves it .17 s in */
    player_play(j, CLIP_STANDING_TACKLE, start, heading_of(d), .12f);
    j->stateTime = minf(.75f, clip_length(CLIP_STANDING_TACKLE) - start - .03f);
}

static int is_behind(const Player *j, const Player *rival)
{
    Vec3 f = direction(rival->a.yaw);
    return (rival->center.x - j->center.x) * f.x + (rival->center.z - j->center.z) * f.z > .35f;
}

static float tackle_chance(int i, int isFromBehind)
{
    const Player *j     = people + i;
    const Player *rival = people + owner;
    float reach         = distance_flat(j->center, ball.p);
    float control       = distance_flat(ball.p, rival->center); /* how far the rival has let the ball go */
    if (rival->state == ST_SKILL) return .10f;
    float p = .46f + .5f * (j->skill[STAT_DEFENCE] - rival->skill[STAT_DRIBBLE]) + .3f * clampf(control - .45f, 0, 1) -
              .22f * isFromBehind + (j->trait == TRAIT_ROCK ? .08f : 0) - .15f * (reach > 1) + .2f * (reach < control);
    if (rival->shielding && distance_flat(j->center, rival->center) < reach + .1f) p -= .28f;
    if (is_assisted(i)) p += .26f;
    if (is_assisted(owner) && !is_assisted(i)) p -= .04f * (4 - difficulty_of(j->team));
    return clampf(p, .06f, .88f);
}

static void win_tackle(int i, Player *rival)
{
    Player *j = people + i;
    windup_cancel();
    Vec3 away    = normalize(flatten(sub(ball.p, rival->center)));
    Vec3 d       = normalize(add(away, scale(normalize(j->v), .7f)));
    owner        = -1;
    lastTouch    = i;
    passInFlight = 0;
    if (random01() < .55f) {
        take_ball(i);
        ball.v         = add(scale(j->v, .8f), scale(d, 1.5f));
        rival->noTouch = .5f;
    } else { /* the ball runs loose */
        ball.v         = scale(d, 2.6f + 2.2f * random01());
        rival->noTouch = .35f;
        j->noTouch     = .12f;
    }
    report_body_hit(5);
    rival->penalised = .22f;
}

static void lose_tackle(int i, int isFromBehind)
{
    Player *j           = people + i;
    const Player *rival = people + owner;
    int isFooled        = rival->state == ST_SKILL;
    float foulChance    = .08f + .30f * isFromBehind + .14f * (1 - j->skill[STAT_DEFENCE]) + .12f * isFooled;
    if (random01() < foulChance) {
        j->outcome      = TACKLE_LATE;
        j->tackleVictim = owner;
        j->severity     = .22f + .45f * isFromBehind + .3f * in_own_area(rival->center, j->team);
    } else {
        j->penalised = (is_assisted(i) ? .28f : .45f) + .3f * isFooled;
    }
}

void tackle_resolve(int i)
{
    Player *j  = people + i;
    j->outcome = TACKLE_DONE;
    if (owner < 0 || people[owner].team == j->team) {
        if (owner < 0 && !windup.on && inHands < 0 && distance_flat(j->center, ball.p) < 1.0f && ball.p.y < .8f)
            first_touch(i);
        return;
    }
    if (inHands >= 0) return;
    if (distance_flat(j->center, ball.p) > (is_assisted(i) ? 1.6f : 1.35f)) {
        j->penalised = .3f;
        return;
    }
    Player *rival    = people + owner;
    int isFromBehind = is_behind(j, rival);
    if (random01() < tackle_chance(i, isFromBehind))
        win_tackle(i, rival);
    else
        lose_tackle(i, isFromBehind);
}

Vec3 ankle_of(const Player *victim, Vec3 from)
{
    const Actor *a = &victim->a;
    Vec3 left      = lerp3(a->capsules[CAP_SHIN_L][1], a->capsules[CAP_SHIN_L][0], .2f);
    Vec3 right     = lerp3(a->capsules[CAP_SHIN_R][1], a->capsules[CAP_SHIN_R][0], .2f);
    return distance_flat(left, from) < distance_flat(right, from) ? left : right;
}

/* The foot arrives late and goes on to the rival's ankle. If it does not get there it is no foul. */
void late_tackle(int i, float dt)
{
    Player *j           = people + i;
    const Player *rival = people + j->tackleVictim;
    if (game.phase != PH_PLAY || pending.on || rival->state == ST_FALL || j->clipTime > .52f) {
        j->outcome   = TACKLE_DONE;
        j->penalised = .3f;
        return;
    }
    if (leg_gap(j, rival) < .03f) {
        j->outcome = TACKLE_DONE;
        knock_down(i, j->tackleVictim, j->severity);
        return;
    }
    Vec3 ankle    = ankle_of(rival, j->center);
    Vec3 d        = flatten(sub(ankle, j->center));
    float l       = length(d);
    j->footTarget = ankle;
    j->footWeight = minf(1, j->footWeight + 17 * dt);
    if (l > .5f) j->a.pos = add(j->a.pos, scale(d, minf(3.5f * dt, l - .5f) / l));
}

/* ---- slide ---- */

/* The captured clip takes the foot to where the ball will be. */
void slide_start(int i)
{
    static const float LEAD = .40f; /* seconds until the foot is fully stretched */
    Player *j               = people + i;
    if (j->state != ST_FREE || j->penalised > 0) return;
    Vec3 d = towards_ball(j, .3f);
    player_play(j, CLIP_SLIDE, CLIP_CONTACT_TIME[CLIP_SLIDE] - LEAD, heading_of(d), .14f);
    j->state     = ST_SLIDE;
    j->clipTime  = 0;
    j->outcome   = TACKLE_PENDING;
    j->stateTime = clip_length(CLIP_SLIDE) - CLIP_CONTACT_TIME[CLIP_SLIDE] + LEAD - .05f;
    emit(EV_SLIDE);
}

static int slide_reaches_ball(const Player *j)
{
    if (inHands >= 0 || ball.p.y >= .7f) return 0;
    Vec3 foot = j->a.capsules[CAP_FOOT_R][1];
    Vec3 knee = add(foot, scale(sub(j->center, foot), .5f));
    return distance_flat(foot, ball.p) < .48f || distance_flat(knee, ball.p) < .42f;
}

static void slide_win_ball(int i)
{
    Player *j     = people + i;
    int lastOwner = owner;
    windup_cancel();
    Vec3 d       = normalize(j->v);
    owner        = -1;
    lastTouch    = i;
    passInFlight = 0;
    shotLive     = 0;
    ball.v = add(scale(d, 6 + 3 * random01()), vec3((random01() - .5f) * 3, 1.2f * random01(), (random01() - .5f) * 3));
    j->outcome = TACKLE_DONE;
    j->noTouch = .3f;
    report_body_hit(7);
    if (lastOwner < 0 || people[lastOwner].team == j->team) return;
    Player *rival  = people + lastOwner;
    rival->noTouch = .4f;
    if (leg_gap(j, rival) < .04f && random01() < .30f + .2f * (1 - j->skill[STAT_DEFENCE])) {
        j->outcome = TACKLE_LATE;
        knock_down(i, lastOwner, .5f);
    } else {
        rival->penalised = .5f;
    }
}

void slide_step(int i)
{
    Player *j = people + i;
    if (j->clipTime < .12f || j->clipTime > .85f || j->outcome) return;
    if (slide_reaches_ball(j)) {
        slide_win_ball(i);
        return;
    }
    int firstRival = j->team ? 0 : TEAM_SIZE;
    for (int k = firstRival; k < firstRival + TEAM_SIZE; k++) {
        const Player *rival = people + k;
        if (!rival->active || rival->state == ST_FALL || rival->state == ST_DIVE) continue;
        if (distance_flat(j->center, rival->center) >= 1.6f || leg_gap(j, rival) >= .02f) continue;
        Vec3 facing      = direction(rival->a.yaw);
        Vec3 d           = normalize(j->v);
        int isFromBehind = facing.x * d.x + facing.z * d.z > .3f;
        j->outcome       = TACKLE_LATE;
        if (k == owner || k == lastKicker || random01() < .5f) knock_down(i, k, isFromBehind ? 1.25f : .75f);
        return;
    }
}
