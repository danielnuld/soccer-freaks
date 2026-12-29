/* What the keeper does with every loose ball that is going in. It only measures: check.sh compares the output with
   tests/expected.
   Usage: test_keeper [matches] [first] [any third argument: a person plays for team 0] */
#include "check.h"
#include "sim/internal.h"
#include <stdlib.h>

static const float STEP = 1 / 60.f;
enum { MAX_FRAMES = 60000, REBOUND_FRAMES = 25 };

enum { OUT_GOAL, OUT_CAUGHT, OUT_PARRIED, OUT_BODY, OUT_OTHER, OUTCOMES };
enum { SLOW, MEDIUM, FAST, SPEEDS }; /* under 14 m/s, under 22, the rest */
static const char *const SPEED_NAMES[SPEEDS] = {"0-14", "14-22", "22+"};

/* Why a keeper that never reached for the ball was beaten. */
enum { BUSY, THINKING, POINT_BLANK, UNEXPLAINED, REASONS };
enum { WAS_BUSY = 1, WAS_THINKING = 2, WAS_FREE = 4 };

/* Where the ball that went in passed. */
enum { PAST_BODY, HARDLY_MOVED, WITHIN_REACH, FAR_AWAY, GOAL_KINDS };

enum { IDLE_DIVING, IDLE_CLIP, IDLE_PENALISED, IDLE_GIVES_UP, IDLE_OTHER, IDLE_KINDS };

/* One ball on its way in. */
typedef struct {
    int on, keeper, speed;
    int hasReached, blockers; /* blockers: WAS_* bits of the frames in which the keeper did not reach */
    int isStraight;           /* at the body, less than 0.7 m to one side */
    int goalsBefore;
    float clock, arrival, reaction; /* seconds; reaction -1 = has not dived */
    float offset, moved;            /* metres */
    Vec3 handsFrom;
} Attempt;

static int outcomes[SPEEDS][OUTCOMES], straightOutcomes[OUTCOMES];
static int still[SPEEDS], stillGoals[SPEEDS], reasons[REASONS], goalKinds[GOAL_KINDS];
static int attempts, dives, bodyRebounds, score;
static float reactionSum, arrivalSum;
static int idleTimes, idleKinds[IDLE_KINDS];

static int speed_band(float speed)
{
    if (speed < 14) return SLOW;
    return speed < 22 ? MEDIUM : FAST;
}

/* Starts an attempt when the loose ball is going to enter the goal of that team within 0.12 to 1.2 seconds. */
static int attempt_start(Attempt *attempt, int team)
{
    int side    = own_side(team);
    Ball coming = ball;
    if (side) {
        coming.p.x = -coming.p.x;
        coming.p.z = PITCH_LENGTH - coming.p.z;
        coming.v.x = -coming.v.x;
        coming.v.z = -coming.v.z;
    }
    if (coming.v.z > -4 || coming.p.z < .8f) return 0;
    float arrival;
    Vec3 target = ball_predict_at(coming, 0, &arrival);
    if (arrival > 1.2f || arrival < .12f) return 0;
    if (absf(target.x) > GOAL_HALF_WIDTH - .05f || target.y > GOAL_HEIGHT - .05f) return 0;
    if (lastKicker < 0 || people[lastKicker].team == team) return 0;

    const Player *keeper = &people[team * TEAM_SIZE];
    float offset         = target.x - to_goal_space(keeper->center, side).x;
    *attempt             = (Attempt){.on          = 1,
                                     .keeper      = team * TEAM_SIZE,
                                     .speed       = speed_band(length(ball.v)),
                                     .isStraight  = absf(offset) <= .7f,
                                     .goalsBefore = game.score[!team],
                                     .arrival     = arrival,
                                     .reaction    = -1,
                                     .offset      = offset,
                                     .handsFrom   = keeper->a.capsules[0][1]};
    return 1;
}

static void attempt_watch(Attempt *attempt)
{
    const Player *keeper = &people[attempt->keeper];
    Vec3 hands           = scale(add(keeper->a.capsules[4][1], keeper->a.capsules[7][1]), .5f);
    attempt->clock += STEP;
    attempt->moved = maxf(attempt->moved, distance_flat(hands, attempt->handsFrom));
    if (keeper->state == ST_DIVE && attempt->reaction < 0) attempt->reaction = attempt->clock;
    if (keeper->state == ST_DIVE || keeper->handsWeight > .3f)
        attempt->hasReached = 1;
    else if (keeper->state != ST_FREE)
        attempt->blockers |= WAS_BUSY;
    else
        attempt->blockers |= keeper->thinkTime > 0 ? WAS_THINKING : WAS_FREE;
}

/* The outcome so far, or -1 while the ball is still on its way. */
static int attempt_outcome(const Attempt *attempt, int frameEvents)
{
    const Player *keeper = &people[attempt->keeper];
    if (game.score[!keeper->team] > attempt->goalsBefore || game.phase == PH_GOAL) return OUT_GOAL;
    if (inHands == attempt->keeper) return OUT_CAUGHT;
    if (frameEvents & EV_HAND && attempt->hasReached) return OUT_PARRIED;
    if (frameEvents & EV_BODY) {
        bodyRebounds += chest_gap(keeper, 1) > .35f && body_gap(keeper, 1) > .35f;
        return OUT_BODY;
    }
    return attempt->clock > 1.6f || game.phase != PH_PLAY || owner >= 0 ? OUT_OTHER : -1;
}

/* A ball that bounced off somebody may still be caught, or go in. */
static int follow_rebound(int keeper, int outcome, const PadInput *input)
{
    for (int k = 0; k < REBOUND_FRAMES && game.phase == PH_PLAY; k++) {
        match_step(input, STEP);
        if (inHands == keeper) return OUT_CAUGHT;
    }
    return game.phase == PH_GOAL ? OUT_GOAL : outcome;
}

static int goal_kind(const Attempt *attempt)
{
    if (absf(attempt->offset) < .7f) return PAST_BODY;
    if (attempt->moved < .8f) return HARDLY_MOVED;
    return absf(attempt->offset) < 2 ? WITHIN_REACH : FAR_AWAY;
}

static int beaten_reason(const Attempt *attempt)
{
    if (attempt->blockers & WAS_BUSY) return BUSY;
    if (attempt->blockers & WAS_THINKING) return THINKING;
    return attempt->arrival < .3f ? POINT_BLANK : UNEXPLAINED;
}

static void attempt_count(const Attempt *attempt, int outcome)
{
    attempts++;
    outcomes[attempt->speed][outcome]++;
    if (attempt->reaction >= 0) {
        dives++;
        reactionSum += attempt->reaction;
        arrivalSum += attempt->arrival;
    }
    if (outcome == OUT_GOAL) goalKinds[goal_kind(attempt)]++;
    if (attempt->isStraight) straightOutcomes[outcome]++;
    if (attempt->hasReached || outcome == OUT_OTHER) return;
    still[attempt->speed]++;
    if (outcome != OUT_GOAL) return;
    stillGoals[attempt->speed]++;
    reasons[beaten_reason(attempt)]++;
}

static int idle_kind(const Player *keeper)
{
    if (keeper->state != ST_FREE) return keeper->state == ST_DIVE ? IDLE_DIVING : IDLE_CLIP;
    if (keeper->penalised > 0) return IDLE_PENALISED;
    return keeper->interceptTime > 1 ? IDLE_GIVES_UP : IDLE_OTHER;
}

/* Counts the times a slow loose ball lies next to a keeper who stands there for more than 0.4 s. */
static void watch_idle_keeper(int team, float *idle, int *isCounted)
{
    int i                = team * TEAM_SIZE;
    const Player *keeper = &people[i];
    int isLoose          = game.phase == PH_PLAY && owner < 0 && !windup.on && inHands < 0 && !pending.on;
    if (!isLoose || !in_own_area(ball.p, team) || !keeper_may_handle(i) ||
        distance_flat(ball.p, keeper->center) >= 3.2f || ball.p.y >= 2 || length(ball.v) >= 5 ||
        length(flatten(keeper->v)) >= .6f) {
        *idle      = 0;
        *isCounted = 0;
        return;
    }
    *idle += STEP;
    if (*idle <= .4f || *isCounted) return;
    *isCounted = 1;
    idleTimes++;
    idleKinds[idle_kind(keeper)]++;
}

static void watch_match(int index, int hasPerson)
{
    MatchConfig setup = {{index % 16, (index * 3 + 1) % 16}, {hasPerson ? 0 : -1, -1}, 1, 2, 0, 900 + index};
    if (setup.team[0] == setup.team[1]) setup.team[1] = (index + 5) % 16;
    match_start(&setup);
    static float idle[2];
    static int isCounted[2];
    Attempt attempt = {0};
    for (int frame = 1; game.phase != PH_FULL_TIME && frame <= MAX_FRAMES; frame++) {
        PadInput input[2] = {0};
        if (hasPerson && game.phase != PH_PLAY) input[0].buttons = frame % 40 < 12 ? BTN_PASS : 0;
        if (!attempt.on && game.phase == PH_PLAY && owner < 0 && !windup.on && inHands < 0 && !pending.on) {
            for (int team = 0; team < 2 && !attempt_start(&attempt, team); team++)
                ;
        }
        match_step(input, STEP);
        int frameEvents = match_events();
        for (int team = 0; team < 2; team++)
            watch_idle_keeper(team, &idle[team], &isCounted[team]);
        if (!attempt.on) continue;
        attempt_watch(&attempt);
        int outcome = attempt_outcome(&attempt, frameEvents);
        if (outcome < 0) continue;
        if (outcome == OUT_PARRIED || outcome == OUT_BODY) outcome = follow_rebound(attempt.keeper, outcome, input);
        attempt_count(&attempt, outcome);
        attempt.on = 0;
    }
    score += game.score[0] + game.score[1];
}

static void print_totals(int matches)
{
    for (int v = 0; v < SPEEDS; v++) {
        const int *count = outcomes[v];
        printf("%s m/s: goal %d, caught %d, parried %d, hits somebody %d, other %d | no reaction %d (goal %d)\n",
               SPEED_NAMES[v], count[OUT_GOAL], count[OUT_CAUGHT], count[OUT_PARRIED], count[OUT_BODY],
               count[OUT_OTHER], still[v], stillGoals[v]);
    }
    printf("at the keeper's body (<0.7 m): goal %d, caught %d, parried %d, body %d\n", straightOutcomes[OUT_GOAL],
           straightOutcomes[OUT_CAUGHT], straightOutcomes[OUT_PARRIED], straightOutcomes[OUT_BODY]);
    printf("goals without a reaction: busy %d, thinking %d, point-blank %d, other %d\n", reasons[BUSY],
           reasons[THINKING], reasons[POINT_BLANK], reasons[UNEXPLAINED]);
    printf("%d balls on target, %.2f goals per match\n", attempts, score / (float)matches);
    printf("goals: at the body %d, hardly moved %d, dived less than 2 m away %d, far away %d | rebounds off another "
           "player %d\n",
           goalKinds[PAST_BODY], goalKinds[HARDLY_MOVED], goalKinds[WITHIN_REACH], goalKinds[FAR_AWAY], bodyRebounds);
    printf("dives after %.2f s, for shots that take %.2f s\n", reactionSum / maxf(1, dives),
           arrivalSum / maxf(1, dives));
    printf("loose ball beside a keeper standing still > 0.4 s: %d (diving %d, in another clip %d, penalised %d, gives "
           "it up %d, other %d)\n",
           idleTimes, idleKinds[IDLE_DIVING], idleKinds[IDLE_CLIP], idleKinds[IDLE_PENALISED], idleKinds[IDLE_GIVES_UP],
           idleKinds[IDLE_OTHER]);
}

int main(int argc, char **argv)
{
    int matches = argc > 1 ? atoi(argv[1]) : 16;
    int first   = argc > 2 ? atoi(argv[2]) : 0;
    for (int i = first; i < first + matches; i++)
        watch_match(i, argc > 3);
    print_totals(matches);
    CHECK(attempts > 0, "no ball ever went towards a goal");
    return finish_checks("keeper");
}
