/* Rules that broke once: fouls need contact, the keeper stays home at set pieces and comes out when asked to,
   shoot-outs end, no loose ball is left alone, skills are worth using, and a penalty nobody takes is taken anyway.
   Usage: test_rules [part], to run the parts at the same time; without it, all of them. */
#include "check.h"
#include "sim/internal.h"

static const PadInput NO_INPUT[2];
static const float STEP = 1 / 60.f;

static void play_until(int phase)
{
    while (game.phase != phase)
        match_step(NO_INPUT, STEP);
}

/* ---- whole matches between CPU teams ---- */

typedef struct {
    int fouls, foulsWithoutContact;
    int freeKicksInOwnArea, keepersOut;
    int goals, goalsWithoutDive;
} MatchCounts;

static int taking_team(void)
{
    return people[setPiece.taker].team;
}

static void watch_match(int index, MatchCounts *counts)
{
    MatchConfig setup = {{index % 16, (index * TEAM_SIZE + 4) % 16}, {-1, -1}, 2, 2, 1, (unsigned)index + 50};
    if (setup.team[0] == setup.team[1]) setup.team[1] = (setup.team[1] + 1) % 16;
    match_start(&setup);
    int phase = -1, hasDived = 0, isInOwnArea = 0;
    float keeperAdvance = 0; /* metres from the goal line, the most during this free kick */
    while (game.phase != PH_FULL_TIME) {
        int fouls = game.fouls[0] + game.fouls[1], shots = game.shots[0] + game.shots[1];
        match_step(NO_INPUT, STEP);
        if (game.shots[0] + game.shots[1] != shots) hasDived = 0;
        hasDived |= people[0].state == ST_DIVE || people[TEAM_SIZE].state == ST_DIVE;
        if (game.fouls[0] + game.fouls[1] > fouls) {
            counts->fouls++;
            counts->foulsWithoutContact += foul.gap > .045f;
        }
        if (game.phase != phase) {
            if (phase == PH_FREE_KICK && isInOwnArea) counts->keepersOut += keeperAdvance > 7;
            phase         = game.phase;
            keeperAdvance = 0;
            if (phase == PH_FREE_KICK) {
                isInOwnArea = in_own_area(ball.p, !taking_team());
                counts->freeKicksInOwnArea += isInOwnArea;
            }
            if (phase == PH_GOAL) {
                counts->goals++;
                counts->goalsWithoutDive += !hasDived;
            }
        }
        if (phase == PH_FREE_KICK) {
            int team      = taking_team();
            keeperAdvance = maxf(keeperAdvance, upfield(team, people[team * TEAM_SIZE].center));
        }
    }
}

static void test_matches(void)
{
    MatchCounts counts = {0};
    for (int i = 0; i < 24; i++)
        watch_match(i, &counts);
    printf("fouls %d, without contact %d | free kicks in the own area %d, keeper out %d | goals %d, without a dive "
           "%d\n",
           counts.fouls, counts.foulsWithoutContact, counts.freeKicksInOwnArea, counts.keepersOut, counts.goals,
           counts.goalsWithoutDive);
    CHECK(!counts.foulsWithoutContact, "a foul was given without contact");
    CHECK(!counts.keepersOut, "a keeper left the goal at a free kick");
    CHECK(counts.goalsWithoutDive * 25 <= counts.goals, "keepers watch the ball go in");
}

/* ---- the keeper comes out on request ---- */

/* With the rival on the ball and the through button held for 40 steps, the keeper advances at least half a metre. */
static void test_keeper_rush(void)
{
    enum { HELD_STEPS = 40, WARM_UP = 1500, LONGEST_WAIT = 7200 };
    int cases = 0, ignored = 0;
    for (int s = 0; s < 40; s++) {
        MatchConfig setup = {{0, 1}, {0, -1}, 3, 3, 0, (unsigned)s + 9};
        match_start(&setup);
        PadInput input[2] = {0};
        for (int frame = 0; frame < LONGEST_WAIT; frame++) {
            int rivalHasBall = game.phase == PH_PLAY && owner >= TEAM_SIZE && inHands < 0 && !pending.on;
            if (frame > WARM_UP && rivalHasBall) break;
            match_step(input, STEP);
        }
        Vec3 from        = people[0].center;
        int steps        = 0;
        input[0].buttons = BTN_THROUGH;
        for (; steps < HELD_STEPS && owner >= TEAM_SIZE && inHands < 0 && game.phase == PH_PLAY; steps++)
            match_step(input, STEP);
        if (steps < HELD_STEPS || people[0].state != ST_FREE) continue;
        cases++;
        ignored += distance_flat(from, people[0].center) < .5f;
    }
    printf("keeper comes out: %d cases, no effect in %d\n", cases, ignored);
    CHECK(cases && !ignored, "the keeper ignored the button");
}

/* ---- shoot-outs ---- */

static int count_scored(int side)
{
    int scored = 0;
    for (int k = 0; k < game.penaltiesTaken[side]; k++)
        scored += game.shootout[side][k];
    return scored;
}

/* Turns alternate and there is a winner, also with a person who only presses buttons. */
static void test_shootouts(void)
{
    int taken = 0, goals = 0;
    for (int s = 0; s < 40; s++) {
        MatchConfig setup = {{s % 16, (s + 5) % 16}, {s & 1 ? 0 : -1, -1}, 3, 2, 2, (unsigned)s};
        match_start(&setup);
        CHECK(game.phase == PH_SHOOTOUT, "shoot-out %d starts in phase %d", s, game.phase);
        for (int frame = 0; frame < 60 * 400 && game.phase != PH_FULL_TIME; frame++) {
            PadInput input[2] = {{.x = sine(frame * .05f), .buttons = frame % 90 < 30 ? BTN_SHOOT : 0}};
            match_step(input, STEP);
            int lead = game.penaltiesTaken[0] - game.penaltiesTaken[1];
            CHECK(lead >= -1 && lead <= 1, "shoot-out %d: turns do not alternate", s);
        }
        int scored[2] = {count_scored(0), count_scored(1)};
        taken += game.penaltiesTaken[0] + game.penaltiesTaken[1];
        goals += scored[0] + scored[1];
        CHECK(game.phase == PH_FULL_TIME, "shoot-out %d does not end", s);
        CHECK(scored[0] != scored[1] && game.possession == (scored[1] > scored[0]), "shoot-out %d: %d-%d won by %d", s,
              scored[0], scored[1], game.possession);
    }
    printf("shoot-outs: %d penalties, %d goals\n", taken, goals);
}

/* ---- two people ---- */

/* What two people do who see everything a quarter of a second late and aim badly. */
static void clumsy_people(PadInput input[2], int frame, unsigned *random)
{
    enum { DELAY = 15 };
    static Vec3 wanted[2][DELAY];
    if (!frame) memset(wanted, 0, sizeof wanted);
    for (int k = 0; k < 2; k++) {
        int i        = controlled[k] < 0 ? k * TEAM_SIZE + 4 : controlled[k];
        Vec3 *late   = &wanted[k][frame % DELAY];
        Vec3 stick   = *late;
        Vec3 towards = flatten(sub(owner == i ? target_goal(k) : ball.p, people[i].center));
        if (frame % 9 == 0) *random = *random * 1664525u + 1013904223u;
        float yaw        = heading_of(towards) + ((*random >> (8 + k * 8) & 255) / 255.f - .5f) * .9f;
        *late            = length(towards) > .4f ? direction(yaw) : vec3(0, 0, 0);
        input[k].x       = stick.z;
        input[k].y       = stick.x;
        input[k].buttons = BTN_R2 | (frame % 100 < 14 ? BTN_PASS : frame % 230 > 205 ? BTN_SHOOT : 0);
    }
}

static void test_two_people(void)
{
    float longest = 0; /* seconds a ball in play lay still */
    for (int s = 0; s < 10; s++) {
        MatchConfig setup = {{s, s + 5}, {0, 1}, 2, 2, 0, (unsigned)s + 77};
        match_start(&setup);
        PadInput input[2] = {0};
        Vec3 lastBall     = ball.p;
        float still       = 0;
        unsigned random   = s * 31 + 5;
        for (int frame = 0; frame < 60 * 420 && game.phase != PH_FULL_TIME; frame++) {
            clumsy_people(input, frame, &random);
            match_step(input, STEP);
            if (game.phase != PH_PLAY || pending.on || inHands >= 0 || distance_flat(lastBall, ball.p) > .6f) {
                lastBall = ball.p;
                still    = 0;
            } else {
                still += STEP;
            }
            longest = maxf(longest, still);
        }
    }
    printf("two people: the ball lies still for %.1f s at most\n", longest);
    CHECK(longest <= 4.5f, "nobody goes for the ball");
}

/* ---- skills ---- */

enum { MOVE_STRAIGHT, MOVE_FIRST_SKILL, MOVE_SHIELD = MOVE_FIRST_SKILL + 5, MOVES };

static void duel_input(PadInput *input, int move, int elapsed, const Player *attacker, const Player *defender)
{
    static const float STICK_ANGLES[] = {
        [SKILL_STEPOVER] = 0, [SKILL_CUT] = 1.5f, [SKILL_ROULETTE] = 3.1f, [SKILL_ELASTICO] = .8f, [SKILL_NUTMEG] = 0};
    input->buttons = input->rx = input->ry = 0;
    if (elapsed < 0) return;
    if (move == MOVE_SHIELD) {
        input->buttons = BTN_L2;
        input->x       = elapsed < 90 ? 0 : -1;
        return;
    }
    if (elapsed > 8) {
        input->buttons = BTN_R2;
        return;
    }
    if (move == MOVE_STRAIGHT) return;
    int skill  = move - MOVE_FIRST_SKILL;
    int side   = defender->center.x > attacker->center.x ? 1 : -1;
    Vec3 stick = direction(PI + side * STICK_ANGLES[skill]);
    input->rx  = stick.z;
    input->ry  = stick.x;
    if (skill == SKILL_NUTMEG) input->buttons = BTN_L2;
}

/* One attacker against one defender. Returns 1 if the attacker still has the ball at the end. */
static int duel(int index, int move)
{
    enum { ATTACKER = 2, DEFENDER = TEAM_SIZE + 2, DUEL_FRAMES = 108 };
    MatchConfig setup = {{index % 16, (index + 5) % 16}, {0, -1}, 3, 2, 0, (unsigned)index};
    match_start(&setup);
    play_until(PH_PLAY);
    for (int i = 0; i < PLAYERS; i++)
        people[i].active = i == ATTACKER || i % TEAM_SIZE == 0 || i == DEFENDER;
    Player *attacker = &people[ATTACKER], *defender = &people[DEFENDER];
    player_teleport(attacker, vec3(-3, 0, 34), PI);
    player_teleport(defender, vec3(-3 + (index % 5 - 2) * .4f, 0, 26), 0);
    place_ball(vec3(-3, BALL_RADIUS, 33.5f));
    take_ball(ATTACKER);
    controlled[0]     = ATTACKER;
    PadInput input[2] = {{.x = -1}};
    int met           = -1; /* frame in which they meet */
    for (int frame = 0; frame < 400 && (met < 0 || frame < met + DUEL_FRAMES) && game.phase == PH_PLAY; frame++) {
        float gap = distance_flat(attacker->center, defender->center);
        if (met < 0 && (owner != ATTACKER || gap < 1.6f + .1f * (index % 8))) met = frame;
        duel_input(&input[0], move, met < 0 ? -1 : frame - met, attacker, defender);
        match_step(input, STEP);
    }
    return owner == ATTACKER;
}

static void test_skills(void)
{
    static const char *const NAMES[MOVES] = {"straight on", "stepover", "cut", "roulette", "elastico", "nutmeg", "L2"};
    enum { DUELS = 40 };
    int kept[MOVES] = {0};
    printf("one against one, ball kept in %d:", DUELS);
    for (int move = 0; move < MOVES; move++) {
        for (int s = 0; s < DUELS; s++)
            kept[move] += duel(s, move);
        printf(" %s %d", NAMES[move], kept[move]);
    }
    putchar('\n');
    for (int move = MOVE_FIRST_SKILL; move < MOVES; move++)
        CHECK(kept[move] > kept[MOVE_STRAIGHT], "%s is no better than running straight on", NAMES[move]);
}

/* ---- a penalty that nobody takes ---- */

static void test_idle_penalty(void)
{
    MatchConfig setup = {{0, 1}, {0, -1}, 3, 2, 0, 3};
    match_start(&setup);
    play_until(PH_PLAY);
    windup_cancel();
    owner        = -1;
    pending.team = 0;
    pending.p    = pitch_point(0, 0, PITCH_LENGTH - PENALTY_DISTANCE);
    pending.on   = 0;
    phase_enter(PH_PENALTY);
    float elapsed = 0, warned = 0;
    while (!windup.on && elapsed < 20) {
        match_step(NO_INPUT, STEP);
        elapsed += STEP;
        warned += match_hurry(0) > 0 ? STEP : 0;
    }
    printf("penalty without touching anything: taken after %.1f s, with a warning of %.1f s\n", elapsed, warned);
    CHECK(elapsed >= HURRY_LIMIT - .1f, "the penalty is taken too soon");
    CHECK(warned >= 3, "the warning is too short");
}

int main(int argc, char **argv)
{
    static void (*const PARTS[])(void) = {test_matches,    test_keeper_rush, test_shootouts,
                                          test_two_people, test_skills,      test_idle_penalty};
    enum { PART_COUNT = sizeof PARTS / sizeof *PARTS };
    int only = argc > 1 ? argv[1][0] - '0' : -1;
    if (only >= PART_COUNT) return 2;
    for (int i = 0; i < PART_COUNT; i++) {
        if (only < 0 || only == i) PARTS[i]();
    }
    return finish_checks("rules");
}
