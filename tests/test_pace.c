/* Pace, dribbling and the keeper's hands, in matches between CPU teams. It only measures: check.sh compares the output
   with tests/expected.
   Usage: test_pace [matches] */
#include "check.h"
#include "sim/internal.h"
#include <stdlib.h>

static const PadInput NO_INPUT[2];
static const float STEP = 1 / 60.f;

enum { MAX_SAMPLES = 1 << 20 };
typedef struct {
    float *values;
    int count;
} Series;

enum {
    PASS_SPEED,
    SHOT_SPEED,
    LOOSE_BALL_SPEED,
    PLAYER_SPEED,
    DRIBBLE_SPEED,
    DRIBBLE_GAP,
    TOUCH_GAP,
    TOUCH_INTERVAL,
    CATCH_GAP,
    HELD_BALL_SPEED,
    SERIES
};
static const char *const SERIES_NAMES[SERIES] = {
    [PASS_SPEED] = "ground pass, m/s at the start", [SHOT_SPEED] = "shot, m/s at the start",
    [LOOSE_BALL_SPEED] = "loose ball, m/s",         [PLAYER_SPEED] = "player, m/s",
    [DRIBBLE_SPEED] = "player with the ball, m/s",  [DRIBBLE_GAP] = "ball to body while dribbling, m",
    [TOUCH_GAP] = "foot to ball at the touch, m",   [TOUCH_INTERVAL] = "seconds between touches",
    [CATCH_GAP] = "hands to ball at the catch, m",  [HELD_BALL_SPEED] = "ball in the hands, m/s",
};
static Series series[SERIES];

/* How things were a step ago. */
typedef struct {
    int owner, holder;
    Vec3 ball;
    float touchAge[PLAYERS];
} Previous;

static int crowd[PEOPLE]; /* steps with that many outfield players near the ball */
static int keeperHands, keeperFeet, lost, stolen;
static float playSeconds, ownedSeconds;

static void sample(int which, float value)
{
    Series *s = &series[which];
    if (!s->values) s->values = malloc(MAX_SAMPLES * sizeof *s->values);
    if (s->count < MAX_SAMPLES) s->values[s->count++] = value;
}

static int compare_floats(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}

static void print_series(int which)
{
    Series *s = &series[which];
    if (!s->count) {
        printf("%-34s nothing\n", SERIES_NAMES[which]);
        return;
    }
    qsort(s->values, s->count, sizeof *s->values, compare_floats);
    float sum = 0;
    for (int i = 0; i < s->count; i++)
        sum += s->values[i];
    printf("%-34s mean %5.2f  p10 %5.2f  p50 %5.2f  p90 %5.2f  max %5.2f  (%d)\n", SERIES_NAMES[which], sum / s->count,
           s->values[s->count / 10], s->values[s->count / 2], s->values[s->count * 9 / 10], s->values[s->count - 1],
           s->count);
}

static void measure_players(void)
{
    int near = 0;
    for (int i = 0; i < PLAYERS; i++) {
        if (i % TEAM_SIZE == 0 || !people[i].active) continue;
        near += distance_flat(people[i].center, ball.p) < 3.5f;
        if (people[i].state == ST_FREE) sample(PLAYER_SPEED, people[i].a.speed);
    }
    crowd[near]++;
}

static void measure_dribble(const Previous *before, float *sinceTouch)
{
    if (owner < 0 || owner % TEAM_SIZE == 0 || inHands >= 0 || people[owner].state != ST_FREE || windup.on) return;
    const Player *player = &people[owner];
    ownedSeconds += STEP;
    if (player->a.speed > 2.1f) {
        sample(DRIBBLE_SPEED, player->a.speed);
        sample(DRIBBLE_GAP, distance_flat(ball.p, player->center));
    }
    if (player->touchCooldown > before->touchAge[owner] + .01f && before->owner == owner) {
        sample(TOUCH_GAP, maxf(0, footGapProbe));
        sample(TOUCH_INTERVAL, *sinceTouch);
        *sinceTouch = 0;
    }
}

static void measure_possession(const Previous *before)
{
    int last = before->owner;
    if (last >= 0 && owner < 0 && !windup.on && inHands < 0 && people[last].state == ST_FREE) lost++;
    if (last >= 0 && owner >= 0 && people[last].team != people[owner].team) stolen++;
    int isKeeper = owner >= 0 && owner % TEAM_SIZE == 0;
    if (!isKeeper || owner == last || !in_own_area(ball.p, people[owner].team)) return;
    if (inHands >= 0)
        keeperHands++;
    else
        keeperFeet++;
}

static void measure_hands(const Previous *before)
{
    if (inHands < 0) return;
    if (before->holder == inHands) {
        sample(HELD_BALL_SPEED, length(sub(ball.p, before->ball)) * 60);
        return;
    }
    const Actor *keeper = &people[inHands].a;
    Vec3 hands          = scale(add(keeper->capsules[4][1], keeper->capsules[7][1]), .5f);
    sample(CATCH_GAP, length(sub(before->ball, hands)));
}

static void watch_match(int index)
{
    MatchConfig setup = {{index % 16, (index * 3 + 1) % 16}, {-1, -1}, 2, 2, 0, 50 + index};
    if (setup.team[0] == setup.team[1]) setup.team[1] = (index + 5) % 16;
    match_start(&setup);
    Previous before  = {.owner = -1, .holder = -1, .ball = ball.p};
    float sinceTouch = 0;
    while (game.phase != PH_FULL_TIME) {
        int passes = game.passes[0] + game.passes[1];
        int shots  = game.shots[0] + game.shots[1];
        match_step(NO_INPUT, STEP);
        if (game.phase == PH_PLAY) {
            playSeconds += STEP;
            sinceTouch += STEP;
            if (game.passes[0] + game.passes[1] > passes && ball.p.y < .3f) sample(PASS_SPEED, length(ball.v));
            if (game.shots[0] + game.shots[1] > shots) sample(SHOT_SPEED, length(ball.v));
            if (owner < 0 && inHands < 0) sample(LOOSE_BALL_SPEED, length(ball.v));
            measure_players();
            measure_dribble(&before, &sinceTouch);
            measure_possession(&before);
            measure_hands(&before);
            for (int i = 0; i < PLAYERS; i++)
                before.touchAge[i] = people[i].touchCooldown;
        }
        before.owner  = owner;
        before.holder = inHands;
        before.ball   = ball.p;
    }
}

static void print_crowd(void)
{
    int total = 0;
    for (int i = 0; i < PEOPLE; i++)
        total += crowd[i];
    printf("outfield players less than 3.5 m from the ball: 3 %.1f%%, 4 or more %.1f%%\n", 100.f * crowd[3] / total,
           100.f * (total - crowd[0] - crowd[1] - crowd[2] - crowd[3]) / total);
}

int main(int argc, char **argv)
{
    int matches = argc > 1 ? atoi(argv[1]) : 24;
    for (int i = 0; i < matches; i++)
        watch_match(i);
    for (int i = 0; i < SERIES; i++)
        print_series(i);
    print_crowd();
    printf("keeper in the area: uses the hands %d, the feet %d | control lost alone %d, stolen %d in %.0f s (%.0f with "
           "the ball)\n",
           keeperHands, keeperFeet, lost, stolen, playSeconds, ownedSeconds);
    CHECK(playSeconds > 0, "nothing was played");
    return finish_checks("pace");
}
