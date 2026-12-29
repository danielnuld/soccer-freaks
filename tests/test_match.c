/* Whole matches between CPU teams, played on all the cores.
   Usage: test_match season [matches] [minutes per half] [frames per second]: they look like football and nothing breaks
          test_match levels [matches] [step]: every difficulty beats the one below; step 0..3 tries only that one
          test_match replay: replays do not touch the match and start where they should; the cup final ends well */
#include "check.h"
#include "sim/internal.h"
#include <math.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static const PadInput NO_INPUT[2];
enum { MAX_FRAMES = 60 * 60 * 40, SLIP_BINS = 100, SLIP_BINS_PER_UNIT = 50 };

typedef struct {
    int team[2], goals[2], shots[2], onTarget[2], passes[2], goodPasses[2], fouls[2];
    int yellows, reds, penalties, penaltiesScored, saves, skills;
    int phases[PH_CHAMPION + 1];
    int isUnfinished, notFinite, outside, jumps; /* what must never happen: steps in which it did */
    float possession, seconds;
    float longestStill;    /* seconds the ball in play lay in one place */
    float spacing;         /* mean metres to the nearest team-mate */
    float crowdedSeconds;  /* two team-mates less than 2 m apart */
    float playersNearBall; /* mean of outfield players less than 4 m from the ball */
    float footSlip;        /* speed of the standing foot over the speed of the body, median */
} Result;

/* ---- playing on all the cores ---- */

typedef Result (*PlayFunction)(int index);

static void wait_for_one(void)
{
    int status;
    if (wait(&status) > 0) CHECK(status == 0, "a match crashed (status %x)", status);
}

/* A match depends a little on the ones played before by the same process, so the matches are always dealt among the
   same number of processes, whatever the PC, and only as many as it has processors run at a time. */
static Result *play_all(int count, PlayFunction play)
{
    enum { PROCESSES = 8 };
    int processors  = sysconf(_SC_NPROCESSORS_ONLN);
    Result *results = mmap(NULL, count * sizeof *results, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (results == MAP_FAILED) exit(2);
    fflush(stdout);
    for (int p = 0; p < PROCESSES; p++) {
        if (p >= processors) wait_for_one();
        pid_t child = fork();
        if (child < 0) exit(2);
        if (child) continue;
        for (int i = p; i < count; i += PROCESSES)
            results[i] = play(i);
        _exit(0);
    }
    for (int p = 0; p < PROCESSES; p++)
        wait_for_one();
    return results;
}

/* ---- one match, watched ---- */

typedef struct {
    Vec3 feet[PEOPLE][2], at[PEOPLE], restingBall;
    int hadCut, phase;
    float still;
    int slips[SLIP_BINS], slipCount;
    double spacingSum;
    long spacingCount, nearSum, nearCount;
} Watch;

/* Under the ball of the foot, from the bone. */
static Vec3 sole(const PlayerView *player, int isRight)
{
    return mat_point(&player->bones[isRight ? BONE_FOOT_R : BONE_FOOT_L], vec3(isRight ? -.10f : .10f, .05f, .05f));
}

static int count_wild_bones(const PlayerView *player)
{
    int wild = 0;
    for (int b = 0; b < BONES; b++) {
        for (int k = 0; k < 16; k++)
            wild += !(fabsf(player->bones[b].m[k]) < 200); /* also true for NaN */
    }
    return wild;
}

/* While running, the lower foot is the standing one and should not move. */
static void watch_feet(Watch *watch, const PlayerView *player, int i, const Vec3 feet[2], float dt)
{
    int standing = feet[0].y < feet[1].y ? 0 : 1;
    if (feet[standing].y >= .075f || watch->feet[i][standing].y >= .075f) return;
    float speed = distance_flat(feet[standing], watch->feet[i][standing]) / dt;
    int bin     = speed / player->speed * SLIP_BINS_PER_UNIT;
    watch->slips[bin < SLIP_BINS ? bin : SLIP_BINS - 1]++;
    watch->slipCount++;
}

static void watch_players(Watch *watch, Result *result, float dt)
{
    int isPlaying = match_state()->phase == PH_PLAY;
    int hasCut    = match_has_cut();
    int isSmooth  = isPlaying && !hasCut && !watch->hadCut;
    for (int i = 0; i < PEOPLE; i++) {
        const PlayerView *player = match_player(i);
        if (!player->active) continue;
        result->notFinite += count_wild_bones(player);
        result->outside += isPlaying && (fabsf(player->pos.x) > PITCH_HALF_WIDTH + 3.3f || player->pos.z < -4 ||
                                         player->pos.z > PITCH_LENGTH + 4);
        Vec3 feet[2] = {sole(player, 0), sole(player, 1)};
        if (isSmooth && player->clip == RUNNING && player->speed > 2.5f) watch_feet(watch, player, i, feet, dt);
        float topSpeed = player->clip == CLIP_DIVE ? 14 : 11;
        result->jumps +=
            isSmooth && match_powers()->teleportTime > .04f && distance_flat(player->pos, watch->at[i]) / dt > topSpeed;
        watch->at[i]      = player->pos;
        watch->feet[i][0] = feet[0];
        watch->feet[i][1] = feet[1];
    }
    watch->hadCut = hasCut;
}

static float nearest_mate(int i)
{
    float nearest = 99;
    int first     = i / TEAM_SIZE * TEAM_SIZE;
    for (int k = first + 1; k < first + TEAM_SIZE; k++) {
        if (k == i || !match_player(k)->active) continue;
        nearest = minf(nearest, distance_flat(match_player(i)->pos, match_player(k)->pos));
    }
    return nearest;
}

static void watch_spacing(Watch *watch, Result *result, float dt)
{
    Vec3 at = match_ball()->p;
    for (int team = 0; team < 2; team++) {
        float closest = 99;
        for (int i = team * TEAM_SIZE + 1; i < (team + 1) * TEAM_SIZE; i++) {
            if (!match_player(i)->active) continue;
            float nearest = nearest_mate(i);
            closest       = minf(closest, nearest);
            watch->spacingSum += nearest;
            watch->spacingCount++;
            watch->nearSum += distance_flat(match_player(i)->pos, at) < 4;
        }
        if (closest < 2) result->crowdedSeconds += dt;
    }
    watch->nearCount++;
}

static void watch_ball(Watch *watch, Result *result, float dt)
{
    Vec3 at = match_ball()->p;
    if (distance_flat(at, watch->restingBall) > .6f) {
        watch->restingBall = at;
        watch->still       = 0;
        return;
    }
    watch->still += dt;
    result->longestStill = maxf(result->longestStill, watch->still);
}

static float median_slip(const Watch *watch)
{
    int bin = 0, count = watch->slips[0];
    while (bin < SLIP_BINS - 1 && count < watch->slipCount / 2)
        count += watch->slips[++bin];
    return (bin + .5f) / SLIP_BINS_PER_UNIT;
}

static void copy_score(Result *result, const MatchState *state)
{
    for (int side = 0; side < 2; side++) {
        result->goals[side]      = state->score[side];
        result->shots[side]      = state->shots[side];
        result->onTarget[side]   = state->onTarget[side];
        result->passes[side]     = state->passes[side];
        result->goodPasses[side] = state->goodPasses[side];
        result->fouls[side]      = state->fouls[side];
        result->yellows += state->yellows[side];
        result->reds += state->reds[side];
        result->penalties += state->penaltiesTaken[side];
        for (int k = 0; k < state->penaltiesTaken[side]; k++)
            result->penaltiesScored += state->shootout[side][k];
    }
    result->possession   = state->possessionShare[0];
    result->isUnfinished = state->phase != PH_FULL_TIME;
}

static Result play_match(const MatchConfig *setup, float dt)
{
    const MatchState *state = match_state();
    Watch watch             = {.hadCut = 1, .phase = -1};
    Result result           = {.team = {setup->team[0], setup->team[1]}};
    match_start(setup);
    for (int frame = 0; frame < MAX_FRAMES && state->phase != PH_FULL_TIME; frame++) {
        match_step(NO_INPUT, dt);
        int frameEvents = match_events();
        result.seconds += dt;
        result.saves += (frameEvents & EV_SAVE) != 0;
        result.skills += (frameEvents & EV_SKILL) != 0;
        if (state->phase != watch.phase) {
            watch.phase = state->phase;
            result.phases[watch.phase]++;
        }
        Vec3 at = match_ball()->p;
        if (!(fabsf(at.x) < 60 && fabsf(at.z - 32) < 60 && at.y < 80 && at.y > -1)) {
            result.notFinite++;
            break;
        }
        watch_players(&watch, &result, dt);
        if (state->phase != PH_PLAY) {
            watch.still = 0;
            continue;
        }
        watch_ball(&watch, &result, dt);
        watch_spacing(&watch, &result, dt);
    }
    copy_score(&result, state);
    result.spacing         = watch.spacingSum / (watch.spacingCount + 1);
    result.playersNearBall = (float)watch.nearSum / (watch.nearCount + 1);
    result.footSlip        = median_slip(&watch);
    return result;
}

/* ---- season ---- */

static int seasonMinutes = 3, seasonFrameRate = 30;

static Result play_season_match(int index)
{
    int a = index % 16, b = (a + 1 + index / 16 * 3 % 15) % 16;
    if (a == b) b = (b + 1) % 16;
    MatchConfig setup = {{a, b}, {-1, -1}, seasonMinutes, 2, 1, 100 + index};
    return play_match(&setup, 1.f / seasonFrameRate);
}

/* Adds up the matches; the fields that are extremes keep the worst. */
static Result add_up(const Result *results, int count)
{
    Result sum = {0};
    for (int i = 0; i < count; i++) {
        const Result *r = &results[i];
        for (int side = 0; side < 2; side++) {
            sum.goals[0] += r->goals[side];
            sum.shots[0] += r->shots[side];
            sum.onTarget[0] += r->onTarget[side];
            sum.passes[0] += r->passes[side];
            sum.goodPasses[0] += r->goodPasses[side];
            sum.fouls[0] += r->fouls[side];
        }
        sum.yellows += r->yellows;
        sum.reds += r->reds;
        sum.penalties += r->penalties;
        sum.penaltiesScored += r->penaltiesScored;
        sum.saves += r->saves;
        sum.skills += r->skills;
        for (int p = 0; p <= PH_CHAMPION; p++)
            sum.phases[p] += r->phases[p];
        sum.isUnfinished += r->isUnfinished;
        sum.notFinite += r->notFinite;
        sum.outside += r->outside;
        sum.jumps += r->jumps;
        sum.seconds += r->seconds;
        sum.longestStill = maxf(sum.longestStill, r->longestStill);
        sum.spacing += r->spacing;
        sum.crowdedSeconds += r->crowdedSeconds;
        sum.playersNearBall += r->playersNearBall;
        sum.footSlip += r->footSlip;
    }
    return sum;
}

static void print_season(const Result *results, const Result *sum, int count)
{
    enum { MOST_GOALS = 11 };
    float n                       = count;
    int histogram[MOST_GOALS + 1] = {0};
    float tightest                = 99;
    for (int i = 0; i < count; i++) {
        int goals = results[i].goals[0] + results[i].goals[1];
        histogram[goals < MOST_GOALS ? goals : MOST_GOALS]++;
        tightest = minf(tightest, results[i].spacing);
    }
    printf("%d matches of 2x%d min at %d frames/s, per match:\n goals %.2f (", count, seasonMinutes, seasonFrameRate,
           sum->goals[0] / n);
    for (int i = 0; i <= MOST_GOALS; i++)
        printf("%d ", histogram[i]);
    printf(") shots %.1f, on target %.1f, of which go in %.0f%%\n", sum->shots[0] / n, sum->onTarget[0] / n,
           100.f * sum->goals[0] / (sum->onTarget[0] + 1));
    printf(" passes %.1f, good %.0f%%; fouls %.1f, yellow cards %.2f, red %.2f; skills %.1f, saves %.1f\n",
           sum->passes[0] / n, 100.f * sum->goodPasses[0] / (sum->passes[0] + 1), sum->fouls[0] / n, sum->yellows / n,
           sum->reds / n, sum->skills / n, sum->saves / n);
    printf(" throw-ins %.1f, goal kicks %.1f, corners %.1f, free kicks %.1f, penalties %.2f, cards %.1f | shoot-outs: "
           "%d penalties, %.0f%% scored\n",
           sum->phases[PH_THROW_IN] / n, sum->phases[PH_GOAL_KICK] / n, sum->phases[PH_CORNER] / n,
           sum->phases[PH_FREE_KICK] / n, sum->phases[PH_PENALTY] / n, sum->phases[PH_CARD] / n, sum->penalties,
           100.f * sum->penaltiesScored / (sum->penalties + .01f));
    printf(" nearest team-mate at %.1f m (tightest match %.1f), crowded for %.1f s, %.2f of 12 players less than 4 m "
           "from the ball, ball still for %.1f s at most\n",
           sum->spacing / n, tightest, sum->crowdedSeconds / n, sum->playersNearBall / n, sum->longestStill);
    printf(" the standing foot slips at %.0f%% of the speed; jumps %d, outside %d, not finite %d; %.0f s\n",
           100 * sum->footSlip / n, sum->jumps, sum->outside, sum->notFinite, sum->seconds / n);
}

/* The better team, by 3 points of rating or more, has to win more often. */
static void check_strength(const Result *results, int count)
{
    int better = 0, worse = 0;
    float products = 0, squares = 0;
    for (int i = 0; i < count; i++) {
        int rating = team_rating(results[i].team[0]) - team_rating(results[i].team[1]);
        int goals  = results[i].goals[0] - results[i].goals[1];
        products += rating * goals;
        squares += rating * rating;
        if (abs(rating) < 3 || !goals) continue;
        if ((rating > 0) == (goals > 0))
            better++;
        else
            worse++;
    }
    printf(" the better team wins %d, the worse %d; %.2f goals per point of rating\n", better, worse,
           squares > 0 ? products / squares : 0);
    CHECK(better > worse, "ratings do not matter");
}

static void test_season(int matches)
{
    Result *results = play_all(matches, play_season_match);
    Result sum      = add_up(results, matches);
    print_season(results, &sum, matches);
    CHECK(!sum.isUnfinished, "%d matches do not end", sum.isUnfinished);
    CHECK(!sum.notFinite, "a bone or the ball went to infinity");
    CHECK(!sum.outside, "players leave the pitch");
    CHECK(!sum.jumps, "players jump from one place to another");
    CHECK(sum.longestStill < 9, "nobody goes for the ball");

    float goals = sum.goals[0], n = matches;
    CHECK(goals / n > 2 && goals / n < 6, "goals per match");
    CHECK(goals > .15f * sum.onTarget[0] && goals < .5f * sum.onTarget[0], "goals per shot on target");
    CHECK(sum.goodPasses[0] > .6f * sum.passes[0], "too many bad passes");
    CHECK(sum.spacing / n > 6, "team-mates stand too close");
    CHECK(sum.playersNearBall / n < 3.2f, "everybody chases the ball");
    float least = 1, most = 0;
    for (int i = 0; i < matches; i++) {
        least = minf(least, results[i].possession);
        most  = maxf(most, results[i].possession);
    }
    printf(" possession %.2f..%.2f\n", least, most);
    CHECK(least > .2f && most < .8f, "one team had the ball all the time");
    check_strength(results, matches);
}

/* ---- difficulty levels ---- */

enum { LEVEL_STEPS = 4 };
static int lowerLevel; /* of the step being played */

/* The same team on both sides; the higher level alternates sides. */
static Result play_level_match(int match)
{
    int higher = match & 1, team = match / 2 % 16;
    match_side_level[higher]  = lowerLevel + 1;
    match_side_level[!higher] = lowerLevel;
    MatchConfig setup         = {{team, team}, {-1, -1}, 3, 2, 0, 900 + match / 2 + lowerLevel * 1000};
    return play_match(&setup, 1 / 30.f);
}

static void test_level_step(int matches)
{
    int goals[2] = {0}, wins[2] = {0}; /* of the lower level and the higher */
    Result *results = play_all(matches, play_level_match);
    for (int match = 0; match < matches; match++) {
        const Result *r = &results[match];
        int low = r->goals[!(match & 1)], high = r->goals[match & 1];
        goals[0] += low;
        goals[1] += high;
        wins[0] += low > high;
        wins[1] += high > low;
    }
    printf("level %d against %d: goals %d - %d, wins of the higher %d, of the lower %d\n", lowerLevel, lowerLevel + 1,
           goals[0], goals[1], wins[1], wins[0]);
    CHECK(goals[1] > goals[0], "level %d is not harder than %d", lowerLevel + 1, lowerLevel);
}

static void test_levels(int matches, int only)
{
    for (int step = 0; step < LEVEL_STEPS; step++) {
        if (only >= 0 && step != only) continue;
        lowerLevel = step;
        test_level_step(matches);
    }
}

/* ---- replays and the final ---- */

typedef struct {
    int goals, fouls;
    float fastestHip; /* m/s, moving through the replay in steps of 10 ms */
} ReplayTotals;

static int is_replay_time(const MatchState *state)
{
    if (state->phase == PH_GOAL) return state->phaseTime > 5;
    return state->phase == PH_FOUL && state->card && state->phaseTime > 1.6f;
}

static void check_replay_frames(int kind, float begin, float incident, float end, ReplayTotals *totals)
{
    static const float STEP = .01f;
    Vec3 hips[PEOPLE];
    for (float t = begin; t < end; t += STEP) {
        replay_seek(t);
        for (int i = 0; i < PEOPLE; i++) {
            const Mat4 *bones = replay_bones(i);
            if (!bones) continue;
            Vec3 hip = mat_point(&bones[BONE_PELVIS], vec3(0, .95f, 0));
            CHECK(fabsf(hip.x) < 60, "replay: player %d is at x %.1f", i, hip.x);
            if (t > begin) totals->fastestHip = maxf(totals->fastestHip, distance_flat(hip, hips[i]) / STEP);
            hips[i] = hip;
        }
        if (kind != REPLAY_GOAL || t <= incident + .1f || t >= incident + .5f) continue;
        float z      = replay_ball()->p.z;
        int isInGoal = z <= -.05f || z >= PITCH_LENGTH + .05f;
        CHECK(isInGoal, "replay: the ball is not in the net, z %.2f", z);
        if (!isInGoal) return;
    }
}

static void check_replay(int phase, ReplayTotals *totals)
{
    float begin, strike, incident, end;
    int kind        = replay_window(&begin, &strike, &incident, &end);
    unsigned before = match_digest();
    CHECK(kind == (phase == PH_GOAL ? REPLAY_GOAL : REPLAY_FOUL) && end - begin >= .8f && incident >= begin &&
              incident <= end,
          "replay of kind %d in phase %d: %.2f %.2f %.2f %.2f", kind, phase, begin, strike, incident, end);
    if (kind == REPLAY_GOAL)
        totals->goals++;
    else
        totals->fouls++;
    check_replay_frames(kind, begin, incident, end, totals);
    CHECK(match_digest() == before, "the replay changed the match");
}

/* 32 seconds of celebration, won or lost. */
static void check_final(int side, int won)
{
    match_champion_start(side, won);
    for (int frame = 0; frame < 60 * 32; frame++) {
        match_step(NO_INPUT, 1 / 60.f);
        for (int i = 0; i < PEOPLE; i++) {
            const PlayerView *player = match_player(i);
            if (!player->active) continue;
            CHECK(fabsf(player->pos.x) < 40 && fabsf(player->bones[BONE_HEAD].m[13]) < 4, "final: player %d is lost",
                  i);
        }
    }
    int medals = 0;
    for (int i = 0; i < PLAYERS; i++)
        medals += match_has_medal(i);
    if (won) CHECK(medals >= 3, "only %d medals were given", medals);
}

static void test_replays(void)
{
    ReplayTotals totals     = {0};
    const MatchState *state = match_state();
    for (int i = 0; i < 12; i++) {
        MatchConfig setup = {{i, i + 3}, {-1, -1}, 2, 2, 1, i};
        match_start(&setup);
        replay_clear();
        int phase = -1, isDone = 0;
        while (state->phase != PH_FULL_TIME) {
            match_step(NO_INPUT, 1 / 60.f);
            replay_record(1 / 60.f);
            if (state->phase != phase) {
                phase  = state->phase;
                isDone = 0;
            }
            if (isDone || !is_replay_time(state)) continue;
            isDone = 1;
            check_replay(phase, &totals);
        }
        check_final(i & 1, i % 3 != 0);
    }
    printf("replays: %d goals, %d fouls with a card, fastest hip %.1f m/s, %d KB\n", totals.goals, totals.fouls,
           totals.fastestHip, replay_kilobytes());
}

static int argument(int argc, char **argv, int index, int fallback)
{
    return argc > index ? atoi(argv[index]) : fallback;
}

int main(int argc, char **argv)
{
    const char *part = argc > 1 ? argv[1] : "season";
    if (!strcmp(part, "season")) {
        seasonMinutes   = argument(argc, argv, 3, seasonMinutes);
        seasonFrameRate = argument(argc, argv, 4, seasonFrameRate);
        test_season(argument(argc, argv, 2, 48));
    } else if (!strcmp(part, "levels")) {
        test_levels(argument(argc, argv, 2, 80), argument(argc, argv, 3, -1));
    } else if (!strcmp(part, "replay")) {
        test_replays();
    } else {
        printf("unknown part: %s\n", part);
        return 2;
    }
    return finish_checks(part);
}
