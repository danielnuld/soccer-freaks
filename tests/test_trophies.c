/* Every trophy comes with its own feat and with no other, and the platinum one comes last. */
#include "check.h"
#include "match.h" /* before trophies.h, which only declares the match functions after it */
#include "teams.h"
#include "trophies.h"
#include <string.h>

static const float STEP = .02f;
enum { MIDFIELD = 32, OWN_GOAL_Z = 63, RIVAL_GOAL_Z = 1, A_WHILE = 99 };

static MatchState match;
static TrophyContext context = {.user = 0, .cpu = 1, .level = 2};

static int has(int trophy)
{
    return trophies.done >> trophy & 1;
}

static void step(int events, float ballZ)
{
    trophies_match_step(&match, events, ballZ, STEP, &context);
}

static void end_match(void)
{
    trophies_match_end(&match, &context);
}

static void new_match(void)
{
    memset(&match, 0, sizeof match);
    match.lastGoal        = -1;
    match.lead            = -1;
    match.celebrationTime = -1;
    match.half            = 1;
    match.phase           = PH_WALKOUT;
    step(0, MIDFIELD);
    match.phase = PH_PLAY;
}

static void score_goal(int side, int scorer, int kind, float distance)
{
    match.score[side]++;
    match.lastGoal     = side;
    match.lead         = scorer;
    match.goalKind     = kind;
    match.goalDistance = distance;
    step(EV_GOAL, 0);
}

static void test_what_does_not_count(void)
{
    new_match();
    score_goal(1, 8, GOAL_BICYCLE_KICK, 30);
    CHECK(!trophies.done && !trophies.goals, "a goal of the CPU counts");
    context.cpu = 0;
    score_goal(0, 1, GOAL_BICYCLE_KICK, 30);
    CHECK(!trophies.done, "a goal against a person counts");
    context.cpu  = 1;
    context.user = -1;
    score_goal(0, 1, GOAL_PLACED, 30);
    end_match();
    CHECK(!trophies.done, "a match without people counts");
    context.user = 0;
}

static void test_goals(void)
{
    new_match();
    score_goal(0, 1, 0, 0);
    CHECK(trophies.done == 1u << TR_GOAL, "the first goal gives %x", trophies.done);
    score_goal(0, 1, GOAL_PLACED, 10);
    CHECK(has(TR_PLACED) && !has(TR_HAT_TRICK) && !has(TR_LONG_SHOT), "placed goal");
    score_goal(0, 1, GOAL_POWER | GOAL_FREE_KICK, 26);
    CHECK(has(TR_HAT_TRICK) && has(TR_ROCKET) && has(TR_FREE_KICK) && has(TR_LONG_SHOT), "free kick from 26 m");
    score_goal(0, 2, GOAL_CHIP, 9);
    score_goal(0, 3, GOAL_OUTSIDE, 9);
    CHECK(!has(TR_BICYCLE_KICK), "a bicycle kick that was not");
    score_goal(0, 4, GOAL_BICYCLE_KICK, 9);
    score_goal(0, 4, GOAL_HEADER, 9);
    CHECK(has(TR_CHIP) && has(TR_OUTSIDE) && has(TR_BICYCLE_KICK) && has(TR_HEADER), "kinds of goal");
    CHECK(!has(TR_LAST_GASP), "a last-minute goal that was not");
}

/* Goes on with the match of test_goals, 7-0. */
static void test_play(void)
{
    match.possession = 0;
    step(EV_SKILL, MIDFIELD);
    match.possession = 1;
    for (int i = 0; i < A_WHILE; i++)
        step(0, MIDFIELD);
    CHECK(!has(TR_DRIBBLE), "a skill that lost the ball counts");
    match.possession = 0;
    step(EV_SKILL, MIDFIELD);
    for (int i = 0; i < A_WHILE; i++)
        step(0, MIDFIELD);
    CHECK(has(TR_DRIBBLE), "a skill that kept the ball does not count");

    for (int i = 0; i < 3; i++)
        step(EV_SAVE | EV_POST, RIVAL_GOAL_Z);
    CHECK(!has(TR_SAVE) && has(TR_POST), "saves of the rival count, or the post does not");
    for (int i = 0; i < 3; i++)
        step(EV_SAVE, OWN_GOAL_Z);
    CHECK(has(TR_SAVE), "three saves");
}

static void test_results(void)
{
    match.fouls[0] = 1;
    end_match();
    CHECK(has(TR_WIN) && has(TR_THRASHING) && has(TR_CLEAN_SHEET), "7-0");
    CHECK(!has(TR_FAIR_PLAY) && !has(TR_COMEBACK) && !has(TR_POSSESSION) && !has(TR_LEGEND) && !has(TR_CUP) &&
              !has(TR_SHOOTOUT),
          "7-0 gives too much");

    new_match();
    score_goal(1, 6, 0, 0);
    score_goal(1, 6, 0, 0);
    score_goal(0, 1, 0, 0);
    score_goal(0, 1, 0, 0);
    match.half   = 2;
    match.minute = 91;
    score_goal(0, 2, 0, 0);
    CHECK(has(TR_LAST_GASP), "goal in minute 91");
    match.reds[0]       = 1;
    match.passes[0]     = 20;
    match.goodPasses[0] = 16;
    context.level       = 4;
    context.isCupFinal  = 1;
    end_match();
    context.isCupFinal = 0;
    CHECK(has(TR_COMEBACK) && has(TR_TEN_MEN) && has(TR_POSSESSION) && has(TR_FAIR_PLAY) && has(TR_LEGEND) &&
              has(TR_CUP),
          "comeback in the final");
}

static void test_shootout(void)
{
    new_match();
    match.penaltiesTaken[0] = match.penaltiesTaken[1] = 5;
    match.shootout[1][0]                              = 1;
    end_match();
    CHECK(!has(TR_SHOOTOUT), "a lost shoot-out counts");
    match.shootout[0][0] = match.shootout[0][1] = 1;
    context.shootout                            = 1;
    unsigned teams                              = trophies.teams;
    end_match();
    context.shootout = 0;
    CHECK(has(TR_SHOOTOUT) && trophies.teams == teams, "a won shoot-out");
}

static void test_collections(void)
{
    new_match();
    match.score[0] = 1;
    for (int i = 0; i < COUNTRIES; i++) {
        CHECK(!has(TR_ALL_FLAGS), "all the flags with %d countries", i);
        context.team    = i;
        context.stadium = i & 3;
        end_match();
    }
    CHECK(has(TR_ALL_FLAGS) && has(TR_TOUR), "every country and every stadium");

    new_match();
    match.phase           = PH_GOAL;
    match.lastGoal        = 0;
    match.celebrationTime = 1;
    for (int i = 0; i < CELEBRATIONS; i++) {
        match.celebration = i;
        step(0, MIDFIELD);
        CHECK(has(TR_PARTY) == (i >= 4), "%d celebrations", i + 1);
    }
    CHECK(has(TR_ALL_PARTIES), "all the celebrations");
    for (int i = 0; i < CELEBRATIONS; i++)
        trophies_celebration_seen(i);
    CHECK(has(TR_GALLERY), "the whole gallery");

    context.cpu = 0;
    end_match();
    context.cpu = 1;
    CHECK(has(TR_VERSUS), "a match between two people");
}

static void test_platinum(void)
{
    new_match();
    while (trophies.goals < 99)
        score_goal(0, 1, 0, 0);
    CHECK(!has(TR_HUNDRED_GOALS) && !has(TR_PLATINUM), "99 goals");
    score_goal(0, 1, 0, 0);
    CHECK(trophies.done == ~0u, "all the trophies: %x", trophies.done);

    int announced = 0, last = -1, trophy;
    float progress;
    while ((trophy = trophies_notice(.05f, &progress)) >= 0) {
        announced += trophy != last;
        last = trophy;
    }
    CHECK(announced == TROPHIES_COUNT && last == TR_PLATINUM, "%d notices, the last one %d", announced, last);
}

static void test_merge(void)
{
    Trophies all = trophies;
    all.goals--;
    memset(&trophies, 0, sizeof trophies);
    trophies.goals = 5;
    trophies_merge(&all);
    float progress;
    CHECK(trophies.done == all.done && trophies.goals == all.goals, "merging loses something");
    CHECK(trophies_notice(.1f, &progress) < 0, "what was on the card is announced again");
}

static void test_special_teams(void)
{
    memset(&trophies, 0, sizeof trophies);
    new_match();
    match.score[0] = 1;
    CHECK(!trophies_team_unlocked(TEAM_STARS) && !trophies_team_unlocked(TEAM_LEGENDS) && trophies_team_unlocked(15),
          "teams at the beginning");
    for (int i = COUNTRIES; i < TEAMS_COUNT; i++) {
        context.team = i;
        end_match();
    }
    CHECK(!trophies.teams, "winning with a special team counts as a country");
    for (int i = 0; i < STARS_NEED_COUNTRIES; i++) {
        CHECK(!trophies_team_unlocked(TEAM_STARS), "the stars come with %d countries", i);
        context.team = i;
        end_match();
    }
    CHECK(trophies_team_unlocked(TEAM_STARS) && !trophies_team_unlocked(TEAM_LEGENDS), "the stars");
    trophies_award(TR_CUP);
    CHECK(trophies_team_unlocked(TEAM_LEGENDS), "the legends come with the cup");
}

/* In order: each test goes on with the trophies of the ones before. */
int main(void)
{
    CHECK(TROPHIES_COUNT == 32, "the save has one bit per trophy");
    test_what_does_not_count();
    test_goals();
    test_play();
    test_results();
    test_shootout();
    test_collections();
    test_platinum();
    test_merge();
    test_special_teams();
    return finish_checks("trophies");
}
