/* Special powers: when they can be used, what they do, and how the rival answers them.
   Usage: test_powers [matches] [seed], or test_powers wall [seed] for shots against the ice wall. */
#include "check.h"
#include "sim/internal.h"
#include <stdlib.h>

static const PadInput NO_INPUT[2];

enum { CASTER = 3 };
/* What the defending side does about a shot. */
enum { NO_ANSWER, ANSWER_IN_TIME, ANSWER_TOO_SOON, ANSWER_WITH_WALL, ANSWERS };

/* The rival's button counts from COUNTER_WINDOW seconds before the end of the cast. */
static const float SAFELY_IN_WINDOW = COUNTER_WINDOW - .02f;

static void play(float seconds)
{
    for (int k = 0; k < seconds * 30; k++)
        match_step(NO_INPUT, 1 / 30.f);
}

static void stand_at(Player *player, Vec3 at, Vec3 facing)
{
    actor_rebase(&player->a, at, heading_of(sub(facing, at)));
    player->center = player->centerPrev = player->a.pos;
}

/* CASTER of team 0 has the ball `distance` metres from goal and a full meter; only the keeper is in the way. */
static void set_up(int index, int trait, float distance)
{
    MatchConfig setup = {{0, 1}, {0, 1}, 2, 2, 0, index};
    match_start(&setup);
    phase_enter(PH_KICK_OFF);
    place_ball(vec3(0, BALL_RADIUS, PITCH_LENGTH / 2));
    game.phase     = PH_PLAY;
    game.phaseTime = 0;

    Player *caster = &people[CASTER];
    Vec3 goal      = target_goal(0);
    Vec3 from      = pitch_point(0, (index % 9 - 4) * 1.2f, PITCH_LENGTH - distance);
    caster->trait  = trait;
    caster->v      = vec3(0, 0, 0);
    caster->state  = ST_FREE;
    stand_at(caster, from, goal);
    ball.p   = add(from, scale(normalize(flatten(sub(goal, from))), .5f));
    ball.p.y = BALL_RADIUS;
    ball.v   = vec3(0, 0, 0);
    owner = lastTouch = CASTER;
    game.possession   = 0;
    powers.meter[0]   = 1;
    chosenPower[0]    = POWER_OF_TRAIT[trait];
    chosenPower[1]    = POWER_ICE;

    stand_at(&people[TEAM_SIZE], pitch_point(0, 0, PITCH_LENGTH - 1.5f), from);
    for (int i = TEAM_SIZE + 1; i < PLAYERS; i++)
        people[i].center.x = people[i].a.pos.x = PITCH_HALF_WIDTH - 1;
    path_predict();
}

static int cast_now(void)
{
    return power_cast(CASTER, vec3(0, 0, 0));
}

/* 1 goal, 0 no goal, -1 the power could not be used. */
static int power_shot(int index, int trait, float distance, int answer)
{
    set_up(index, trait, distance);
    if (!cast_now()) return -1;
    int goalsBefore = game.score[0], hasAnswered = 0;
    if (answer == ANSWER_TOO_SOON) {
        for (int k = 0; k < 2; k++) {
            power_defend(1);
            CHECK(!cast.countered, "a counter that came too soon was accepted");
        }
    }
    for (int k = 0; k < 150; k++) {
        if (answer == ANSWER_IN_TIME && !hasAnswered && powers.kind && powers.timeLeft < SAFELY_IN_WINDOW) {
            power_defend(1);
            CHECK(cast.countered, "a counter in time was not accepted");
            hasAnswered = 1;
        }
        if (answer == ANSWER_WITH_WALL && !hasAnswered && powers.ballPower) {
            powers.meter[1] = 1;
            power_defend(1);
            hasAnswered = 1;
        }
        match_step(NO_INPUT, 1 / 60.f);
        if (game.score[0] > goalsBefore) return 1;
        if (game.phase != PH_PLAY) break;
    }
    return 0;
}

/* The caster appears ahead with the ball; countered, loses it and falls. */
static void test_teleport(void)
{
    set_up(1, TRAIT_SPEEDSTER, 30);
    Vec3 from = people[CASTER].center;
    CHECK(cast_now(), "the teleport cannot be used");
    CHECK(!cast_now() && powers.meter[0] == 0, "a power was used twice");
    play(1.6f);
    CHECK(distance_flat(from, people[CASTER].center) > 5 && owner == CASTER, "the teleport did not move the player");

    set_up(1, TRAIT_SPEEDSTER, 30);
    cast_now();
    while (powers.timeLeft > SAFELY_IN_WINDOW)
        match_step(NO_INPUT, 1 / 60.f);
    power_defend(1);
    play(.5f);
    CHECK(owner != CASTER && people[CASTER].state == ST_FALL, "a countered teleport must fall");
}

static void test_choosing(void)
{
    set_up(1, TRAIT_CANNON, 15);
    int seen = 0;
    for (int k = 0; k < 4; k++) {
        seen |= 1 << chosenPower[0];
        PadInput input[2] = {{.buttons = BTN_PICK_POWER}};
        match_step(input, 1 / 60.f);
        match_step(NO_INPUT, 1 / 60.f);
    }
    int all = 1 << POWER_FIRE | 1 << POWER_GHOST | 1 << POWER_TELEPORT | 1 << POWER_ICE;
    CHECK(seen == all && chosenPower[0] == POWER_FIRE, "the button does not go through the four powers");
}

static int readiness(void)
{
    match_step(NO_INPUT, 1 / 60.f);
    return powers.ready[0];
}

/* Attacks need the ball and the wall needs to be without it; a power that cannot be used costs nothing. */
static void test_conditions(void)
{
    set_up(1, TRAIT_CANNON, 40);
    CHECK(!cast_now() && powers.meter[0] == 1, "a shot from too far spent the meter");
    set_up(1, TRAIT_CANNON, 40);
    CHECK(readiness() == PWR_TOO_FAR, "too far");

    set_up(1, TRAIT_CANNON, 15);
    chosenPower[0] = POWER_ICE;
    CHECK(!cast_now(), "the wall was used with the ball");
    CHECK(readiness() == PWR_NEEDS_NO_BALL, "the wall needs no ball");
    chosenPower[0] = POWER_TELEPORT;
    CHECK(readiness() == PWR_READY, "the teleport is ready");
    powers.meter[0] = .5f;
    CHECK(readiness() == PWR_CHARGING, "half a meter is not enough");

    set_up(1, TRAIT_CANNON, 40);
    owner = -1;
    power_defend(0);
    CHECK(powers.iceTime <= 0 && powers.meter[0] == 1, "an attack was used without the ball");
    chosenPower[0] = POWER_ICE;
    power_defend(0);
    CHECK(powers.iceTime > 0 && powers.meter[0] == 0, "the wall was not used");
}

static void test_shots(const char *name, int trait)
{
    int goals[ANSWERS] = {0}, shots = 0;
    for (int s = 1; s <= 40; s++) {
        int scored = power_shot(s, trait, 17, NO_ANSWER);
        if (scored < 0) continue;
        shots++;
        goals[NO_ANSWER] += scored;
        for (int answer = ANSWER_IN_TIME; answer < ANSWERS; answer++)
            goals[answer] += power_shot(s, trait, 17, answer);
    }
    printf("%s, %d shots: goals %d, countered %d, countered too soon %d, against the wall %d\n", name, shots,
           goals[NO_ANSWER], goals[ANSWER_IN_TIME], goals[ANSWER_TOO_SOON], goals[ANSWER_WITH_WALL]);
    CHECK(goals[NO_ANSWER] > 1.7f * goals[ANSWER_IN_TIME], "%s: the counter is useless", name);
    CHECK(goals[NO_ANSWER] > goals[ANSWER_WITH_WALL], "%s: the wall is useless", name);
}

typedef struct {
    int used[POWER_ICE + 1], countered, goals, powerGoals, classicGoals;
} Usage;

static void watch_match(const MatchConfig *setup, Usage *usage)
{
    match_start(setup);
    int kind = 0, hadWall = 0, ballPower = 0, goals = 0;
    float sincePower = 9; /* seconds since the ball last carried a power */
    while (game.phase != PH_FULL_TIME) {
        match_step(NO_INPUT, 1 / 30.f);
        sincePower += 1 / 30.f;
        if (powers.kind && !kind) usage->used[powers.kind]++;
        if (powers.iceTime > 0 && !hadWall) usage->used[POWER_ICE]++;
        if (powers.ballPower && !ballPower) usage->countered += powers.countered;
        if (powers.ballPower) sincePower = 0;
        kind      = powers.kind;
        hadWall   = powers.iceTime > 0;
        ballPower = powers.ballPower;
        int now   = game.score[0] + game.score[1];
        usage->powerGoals += now > goals && sincePower < .4f;
        goals = now;
        if (setup->classic) CHECK(!kind && !ballPower && !hadWall, "a power in a classic match");
    }
    if (setup->classic)
        usage->classicGoals += goals;
    else
        usage->goals += goals;
}

static void test_matches(int matches, int seed)
{
    Usage usage = {0};
    for (int s = 0; s < matches; s++) {
        for (int classic = 0; classic < 2; classic++) {
            MatchConfig setup = {
                {(s + seed) % 16, (s * 7 + seed + 3) % 16}, {-1, -1}, 3, 2, 0, (unsigned)(s + seed * 100 + 1)};
            setup.classic = classic;
            if (setup.team[0] == setup.team[1]) setup.team[1] ^= 1;
            watch_match(&setup, &usage);
        }
    }
    float n = matches;
    printf("%d matches, per match: fire %.2f, ghost %.2f, teleport %.2f, wall %.2f | shots countered %d | goals %.2f "
           "(%.2f with a power), classic %.2f\n",
           matches, usage.used[POWER_FIRE] / n, usage.used[POWER_GHOST] / n, usage.used[POWER_TELEPORT] / n,
           usage.used[POWER_ICE] / n, usage.countered, usage.goals / n, usage.powerGoals / n, usage.classicGoals / n);
}

/* From 11 to 23 metres, hardly any shot gets past the wall. */
static void test_wall(int seed)
{
    int shots = 0, fire = 0, ghost = 0;
    for (int s = 1; s <= 150; s++) {
        float distance = 11 + s % 5 * 3;
        int withFire   = power_shot(s + 1000 * seed, TRAIT_CANNON, distance, ANSWER_WITH_WALL);
        int withGhost  = power_shot(s + 1000 * seed, TRAIT_CURLER, distance, ANSWER_WITH_WALL);
        shots += (withFire >= 0) + (withGhost >= 0);
        fire += withFire > 0;
        ghost += withGhost > 0;
    }
    printf("wall, %d shots from 11 to 23 m: goals with fire %d, with ghost %d\n", shots, fire, ghost);
    CHECK(fire + ghost <= shots / 30, "the wall lets shots through");
}

int main(int argc, char **argv)
{
    int seed = argc > 2 ? atoi(argv[2]) : 0;
    if (argc > 1 && !strcmp(argv[1], "wall")) {
        test_wall(seed);
        return finish_checks("powers: wall");
    }
    test_teleport();
    test_choosing();
    test_conditions();
    test_shots("fire", TRAIT_CANNON);
    test_shots("ghost", TRAIT_CURLER);
    test_matches(argc > 1 ? atoi(argv[1]) : 12, seed);
    return finish_checks("powers");
}
