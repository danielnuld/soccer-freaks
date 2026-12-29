/* Goal celebrations, the referee and idle people. */
#include "internal.h"

#define SHORTEST_CELEBRATION 7.5f /* seconds from the goal to the end of the scene */
#define CHOICE_SECONDS       2.4f /* to pick a celebration with the buttons */
#define RUN_SECONDS          2.6f /* the scorer runs to the corner at most this long */

const signed char CELEBRATION_CLIPS[CELEBRATIONS] = {
    CLIP_CEL_SIU,   CLIP_CEL_CHOUCHA, CLIP_CEL_ENZO,  CLIP_CEL_PLANE,      CLIP_CEL_KNEES, CLIP_CEL_DANCE,
    CLIP_CEL_LOTUS, CLIP_CEL_HUSH,    CLIP_CEL_SKY,   CLIP_CEL_SHIRT,      CLIP_CEL_PEACE, CLIP_CEL_CHINA,
    CLIP_CEL_BREAD, CLIP_CEL_RING,    CLIP_CEL_KICKS, CLIP_CEL_BINOCULARS, CLIP_CEL_SNIPER};
static const signed char HAPPY_CLIPS[4] = {CLIP_REACT_FIST, CLIP_HOP, CLIP_REACT_APPLAUSE, CLIP_REACT_FIST};
static const signed char SAD_CLIPS[4]   = {CLIP_REACT_REGRET, CLIP_REACT_HANDS_ON_HIPS, CLIP_REACT_EXHAUSTED,
                                           CLIP_REACT_COMPLAIN};

static int hasStarted; /* the scorer is past the run and into the celebration */
static float cornerX;  /* the corner flag the scorer runs to */

/* What the others need to know to gather around the scorer. */
typedef struct {
    Vec3 center;    /* where the celebration ends */
    float front;    /* heading of the scorer there: the camera looks from that side */
    float joinTime; /* second of the celebration when the team mates come close */
    int variety;    /* changes with every goal, so that they do not always react alike */
} Party;

void play_gesture(Player *person, int clip, float start, float blend)
{
    player_clip(person, clip, blend);
    person->a.t   = start;
    person->state = ST_GESTURE;
}

/* ---- the scorer ---- */

static int celebration_clip(void)
{
    return CELEBRATION_CLIPS[game.celebration % CELEBRATIONS];
}

static void choose_celebration(const PadInput *in)
{
    /* rows: buttons alone, with R1, with L1, with both. Columns: cross, square, triangle, circle */
    static const signed char CHOICES[4][4] = {{CEL_SIU, CEL_ENZO, CEL_CHOUCHA, CEL_PLANE},
                                              {CEL_LOTUS, CEL_HUSH, CEL_SKY, CEL_SHIRT},
                                              {CEL_PEACE, CEL_CHINA, CEL_DANCE, CEL_KNEES},
                                              {CEL_BREAD, CEL_RING, CEL_KICKS, CEL_KICKS}};
    int pad = config.human[game.lastGoal], held = in[pad].buttons, pressed = held & ~prevButtons[pad];
    const signed char *row = CHOICES[(held & BTN_R1 ? 1 : 0) + (held & BTN_L1 ? 2 : 0)];
    if (pressed & BTN_PASS) game.celebration = row[0];
    if (pressed & BTN_CROSS) game.celebration = row[1];
    if (pressed & BTN_THROUGH) game.celebration = row[2];
    if (pressed & BTN_SHOOT) game.celebration = row[3];
}

static void start_celebration(Player *scorer)
{
    hasStarted = 1;
    if (game.celebration == CEL_CHOUCHA) { /* this one has three versions and takes turns */
        static const signed char VERSIONS[3] = {CEL_CHOUCHA, CEL_BINOCULARS, CEL_SNIPER};
        static unsigned turn;
        game.celebration = VERSIONS[turn++ % 3];
    }
    int clip     = celebration_clip();
    game.goalEnd = maxf(SHORTEST_CELEBRATION, game.phaseTime + clip_length(clip) - .1f);
    player_play(scorer, clip, 0, cameraYaw + PI, .3f);
    scorer->state = ST_GESTURE;
}

/* Where to run so as not to bump into anybody on the way to the corner. */
static Vec3 way_around(int scorer, Vec3 corner)
{
    static const signed char PARTS[3] = {1, 9, 12}; /* head and shins, in CAPSULES: people may be lying down */
    Vec3 from                         = people[scorer].center;
    Vec3 ahead                        = normalize(flatten(sub(corner, from)));
    Vec3 target                       = corner;
    float nearest                     = 2.2f;
    for (int i = 0; i < PEOPLE; i++) {
        if (i == scorer || !people[i].active) continue;
        float distance = 9, left = 9, right = -9;
        for (int k = 0; k < 4; k++) {
            Vec3 part      = k ? people[i].a.capsules[PARTS[k - 1]][k > 1] : people[i].center;
            Vec3 r         = sub(part, from);
            float sideways = r.x * ahead.z - r.z * ahead.x, forward = dot(flatten(r), ahead);
            if (forward < -.3f) continue;
            distance = minf(distance, forward);
            left     = minf(left, sideways);
            right    = maxf(right, sideways);
        }
        if (distance >= nearest || left >= .8f || right <= -.8f) continue;
        nearest     = distance;
        float dodge = absf(left - 1.1f) < absf(right + 1.1f) ? left - 1.1f : right + 1.1f;
        distance    = maxf(distance, .3f);
        Vec3 aside  = vec3(ahead.x * distance + ahead.z * dodge, 0, ahead.z * distance - ahead.x * dodge);
        target      = add(from, aside);
    }
    return target;
}

/* From inside the net, or close to a post, the way out is straight ahead. */
static int is_in_goal(const Player *scorer)
{
    return upfield(scorer->team, scorer->center) > PITCH_LENGTH - 1.1f && absf(scorer->center.x) < 5.3f;
}

static Vec3 way_out_of_goal(const Player *scorer)
{
    float x = scorer->center.x;
    if (absf(x) < 3.8f) x = maxf(-3, minf(3, x)) * .8f;
    return pitch_point(scorer->team, x, PITCH_LENGTH - 2.2f);
}

/* Keeps the scorer from stepping over the beaten keeper. */
static void slide_off_keeper(Player *scorer, float dt)
{
    const Actor *keeper = &people[!scorer->team * TEAM_SIZE].a;
    float along;
    Vec3 feet      = flatten(scale(add(keeper->capsules[9][1], keeper->capsules[12][1]), .5f));
    Vec3 closest   = closest_on_segment(flatten(scorer->center), flatten(keeper->capsules[1][0]), feet, &along);
    Vec3 push      = sub(flatten(scorer->center), closest);
    float distance = length(push);
    if (distance >= .55f || distance <= .01f) return;
    push           = scale(push, minf(.55f - distance, 3 * dt) / distance);
    scorer->a.pos  = add(scorer->a.pos, push);
    scorer->center = add(scorer->center, push);
}

static void scorer_step(Player *scorer, Vec3 corner, float dt)
{
    if (scorer->state != ST_FREE || hasStarted) return;
    if (game.phaseTime > RUN_SECONDS || distance_flat(scorer->center, corner) < 1.2f) {
        start_celebration(scorer);
        return;
    }
    Vec3 target = is_in_goal(scorer) ? way_out_of_goal(scorer) : way_around(scorer - people, corner);
    slide_off_keeper(scorer, dt);
    go_to(scorer, inside_pitch(target, -1.5f), 6.2f, 0);
}

/* ---- everybody else ---- */

static Party plan_party(const Player *scorer, Vec3 corner)
{
    Party party = {corner, cameraYaw + PI, 2.2f, game.score[0] + game.score[1] + game.celebration};
    if (game.celebration >= CEL_LOTUS && game.celebration != CEL_SHIRT)
        party.joinTime = maxf(2.2f, clip_length(celebration_clip()) - 1.f); /* the long ones are left to finish */
    if (!hasStarted) return party;
    float last[POSE_FIELDS], yaw = scorer->a.yaw;
    clip_pose(celebration_clip(), 99, last);
    Vec3 moved   = add(scale(direction(yaw), last[P_HZ]), scale(direction(yaw + PI * .5f), last[P_HX]));
    party.center = add(scorer->a.pos, moved);
    party.front  = yaw + last[P_PTW];
    return party;
}

/* Everybody reacts at their own time. */
static float reaction_delay(int i, const Party *party)
{
    return .37f * ((i * 3 + party->variety) % TEAM_SIZE);
}

/* Team mates arrive from behind and from the sides, and leave the front free for the camera.
   order: 0, 1, 2... among those who come. */
static void mate_step(int i, int order, const Player *scorer, const Party *party)
{
    static const float SIDES[TEAM_SIZE - 1] = {1.75f,  -1.95f, 2.75f,
                                               -2.75f, 2.25f,  -2.35f}; /* radians from the front */
    Player *mate                            = people + i;
    if (mate->state != ST_FREE) return;
    int cheer   = HAPPY_CLIPS[(order + party->variety) & 3];
    float delay = reaction_delay(i, party), seconds = scorer->a.t;
    float radius    = hasStarted && seconds > party->joinTime ? 1.55f + .2f * order : 3.4f;
    Vec3 spot       = add(party->center, scale(direction(party->front + SIDES[order % (TEAM_SIZE - 1)]), radius));
    Vec3 fromCenter = sub(mate->center, party->center);
    float distance  = length(flatten(fromCenter));
    float angle     = wrap_angle(heading_of(fromCenter) - party->front);
    mate->target    = heading_of(sub(scorer->center, mate->center));
    if (party->joinTime > 2.3f && hasStarted && seconds < party->joinTime && distance > 2.6f) {
        mate->wantedSpeed = 0; /* a long one is cheered from afar, out of the shot */
        if (seconds > .5f + delay) play_gesture(mate, cheer, .23f * order, .3f);
        return;
    }
    if (distance < 14 && absf(angle) < 1.45f) { /* never crosses in front of the camera: waits, then goes around */
        if (hasStarted && seconds < party->joinTime - .1f) {
            mate->wantedSpeed = 0;
            return;
        }
        spot = add(party->center, scale(direction(party->front + (angle < 0 ? -1.75f : 1.75f)), hasStarted ? 6 : 3.4f));
    }
    if (game.phaseTime > .25f + delay * .3f) go_to(mate, spot, 5.8f, distance_flat(spot, mate->center) < 1.5f);
    if (hasStarted && seconds > 2.4f && distance_flat(mate->center, spot) < .5f)
        play_gesture(mate, cheer, .23f * order, .3f);
}

static void keeper_reacts(Player *keeper, int hasScored)
{
    keeper->wantedSpeed = 0;
    if (hasScored) {
        if (game.phaseTime > .5f) play_gesture(keeper, CLIP_REACT_FIST, 0, .3f);
        return;
    }
    if (game.phaseTime <= .7f) return;
    keeper->target = heading_of(vec3(0, 0, attack_sign(keeper->team)));
    keeper->a.yaw  = keeper->target;
    play_gesture(keeper, CLIP_KEEPER_BEATEN, 0, .35f);
}

static void rival_step(int i, const Player *scorer, const Party *party)
{
    Player *rival = people + i;
    int isClose   = distance_flat(rival->center, scorer->center) < 1.6f;
    Vec3 spot     = pitch_point(rival->team, rival->center.x * .8f, minf(upfield(rival->team, rival->center) + 3, 28));
    if (isClose && !hasStarted) /* out of the way of the scorer */
        spot = add(rival->center, scale(normalize(flatten(sub(rival->center, scorer->center))), 3));
    go_to(rival, spot, isClose ? 3.f : 1.3f, 0);
    if (game.phaseTime > .5f + reaction_delay(i, party) && (!isClose || game.phaseTime > 2))
        play_gesture(rival, SAD_CLIPS[(i + party->variety) & 3], 0, .45f);
}

void celebrate_step(const PadInput *in, float dt)
{
    Player *scorer = people + game.lead, *referee = people + PLAYERS;
    if (game.phaseTime <= dt) {
        hasStarted   = 0;
        game.goalEnd = SHORTEST_CELEBRATION;
        cornerX      = scorer->center.x > 0 ? 15.5f : -15.5f;
    }
    referee->wantedSpeed = 0;
    referee->target      = heading_of(sub(scorer->center, referee->center));
    if (!is_cpu(game.lastGoal) && game.phaseTime < CHOICE_SECONDS) choose_celebration(in);
    Vec3 corner = pitch_point(game.lastGoal, cornerX, 53);
    scorer_step(scorer, corner, dt);
    game.celebrationTime = hasStarted && scorer->state == ST_GESTURE ? scorer->a.t : -1;
    Party party          = plan_party(scorer, corner);
    int mates            = 0;
    for (int i = 0; i < PLAYERS; i++) {
        Player *person = people + i;
        int isKeeper = i % TEAM_SIZE == 0, isMate = person->team == scorer->team;
        if (person == scorer || !person->active) continue;
        if (isMate && !isKeeper) {
            mate_step(i, mates++, scorer, &party);
            continue;
        }
        if (person->state != ST_FREE) continue;
        person->target = heading_of(sub(scorer->center, person->center));
        if (isKeeper)
            keeper_reacts(person, isMate);
        else
            rival_step(i, scorer, &party);
    }
}

/* ---- the referee and those with nothing to do ---- */

/* Follows play from 8 m to the side, and gets out of the way of the ball. */
void referee_step(void)
{
    Player *referee = people + PLAYERS;
    if (referee->state != ST_FREE) return;
    float side = referee->center.x > ball.p.x ? 1 : -1;
    if (absf(ball.p.x) > 3) side = ball.p.x > 0 ? -1 : 1; /* towards the middle */
    Vec3 spot       = inside_pitch(vec3(ball.p.x + side * 8, 0, ball.p.z * .86f + PITCH_LENGTH * .07f), 2);
    float distance  = distance_flat(spot, referee->center);
    referee->target = heading_of(sub(ball.p, referee->center));
    if (distance > 2.5f || referee->wantedSpeed > 1)
        go_to(referee, spot, distance > 7 ? 6 : 3.4f, 0);
    else
        referee->wantedSpeed = 0;
    if (distance_flat(ball.p, referee->center) >= 2.5f) return;
    Vec3 away = normalize(flatten(sub(referee->center, ball.p)));
    go_to(referee, add(referee->center, scale(away, 3)), 5, 0);
}

void idle_gestures(void)
{
    for (int i = 0; i < PLAYERS; i++) {
        if (people[i].state != ST_GESTURE) continue;
        player_release_clip(people + i);
        people[i].state = ST_FREE;
    }
}

void idle_walk(void)
{
    for (int i = 0; i < PLAYERS; i++) {
        if (people[i].state != ST_FREE) continue;
        people[i].wantedSpeed = 0;
        people[i].strafe      = 0;
    }
}
