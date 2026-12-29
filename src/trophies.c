/* What earns each trophy, and the queue of those still to be announced. */
#include "trophies.h"
#include "stadium.h"
#include "teams.h"
#include <string.h>

#define ALL_BUT_PLATINUM  ((1u << TR_PLATINUM) - 1)
#define ALL_CELEBRATIONS  ((1u << CELEBRATIONS) - 1)
#define NOTICE_TIME       3.6f /* seconds */
#define DRIBBLE_KEEP_TIME 1.2f /* seconds with the ball after a skill move */
enum { TROPHIES_PER_BALL = 5, MAX_GOALS = 65000 };

Trophies trophies;

static int queue[TROPHIES_COUNT];
static int queued;
static float noticeTime;

/* What this match has seen so far. */
static struct {
    int goals[2];
    int saves;
    int wasTwoDown;
    int goalsBy[PLAYERS];
    float dribbleLeft; /* seconds to keep the ball for, 0 when there is no dribble */
} match;

static int is_done(int trophy)
{
    return trophies.done >> trophy & 1;
}

static int count_bits(unsigned bits)
{
    int count = 0;
    for (; bits; bits &= bits - 1)
        count++;
    return count;
}

int trophy_grade(int trophy)
{
    if (trophy == TR_PLATINUM) return 3;
    if (trophy >= TR_BICYCLE_KICK) return 2;
    return trophy >= TR_CHIP;
}

void trophies_award(int trophy)
{
    if (is_done(trophy)) return;
    trophies.done |= 1u << trophy;
    queue[queued++] = trophy;
    if (trophy != TR_PLATINUM && trophies.done == ALL_BUT_PLATINUM) trophies_award(TR_PLATINUM);
}

static int raw_progress(int trophy, int *target)
{
    switch (trophy) {
    case TR_PARTY:
        *target = 5;
        return count_bits(trophies.celebrations);
    case TR_ALL_PARTIES:
        *target = CELEBRATIONS;
        return count_bits(trophies.celebrations);
    case TR_GALLERY:
        *target = CELEBRATIONS;
        return count_bits(trophies.seen);
    case TR_TOUR:
        *target = STADIUMS;
        return count_bits(trophies.stadiums);
    case TR_ALL_FLAGS:
        *target = COUNTRIES;
        return count_bits(trophies.teams);
    case TR_HUNDRED_GOALS:
        *target = 100;
        return trophies.goals;
    case TR_PLATINUM:
        *target = TROPHIES_COUNT - 1;
        return count_bits(trophies.done & ALL_BUT_PLATINUM);
    default:
        *target = 1;
        return is_done(trophy);
    }
}

int trophy_progress(int trophy, int *target)
{
    int progress = raw_progress(trophy, target);
    return progress > *target ? *target : progress;
}

int trophies_ball_unlocked(int ball)
{
    if (ball == BALL_GOLD) return is_done(TR_CUP);
    if (ball == BALL_FREAK) return is_done(TR_PLATINUM);
    return count_bits(trophies.done) >= ball * TROPHIES_PER_BALL;
}

int trophies_team_unlocked(int team)
{
    if (team < COUNTRIES) return 1;
    if (team == TEAM_LEGENDS) return is_done(TR_CUP);
    return count_bits(trophies.teams) >= STARS_NEED_COUNTRIES;
}

/* The trophies for collecting things. */
static void award_collections(void)
{
    static const signed char COLLECTIONS[] = {TR_PARTY, TR_ALL_PARTIES, TR_GALLERY,
                                              TR_TOUR,  TR_ALL_FLAGS,   TR_HUNDRED_GOALS};
    for (unsigned i = 0; i < sizeof COLLECTIONS; i++) {
        int target;
        if (trophy_progress(COLLECTIONS[i], &target) >= target) trophies_award(COLLECTIONS[i]);
    }
}

void trophies_celebration_seen(int celebration)
{
    trophies.seen |= 1u << celebration;
    award_collections();
}

void trophies_merge(const Trophies *other)
{
    trophies.done |= other->done;
    trophies.celebrations |= other->celebrations & ALL_CELEBRATIONS;
    trophies.seen |= other->seen & ALL_CELEBRATIONS;
    trophies.teams |= other->teams;
    trophies.stadiums |= other->stadiums & ((1u << STADIUMS) - 1);
    if (other->goals > trophies.goals) trophies.goals = other->goals;
}

int trophies_notice(float dt, float *progress)
{
    if (!queued) return -1;
    int trophy = queue[0];
    noticeTime += dt;
    *progress = noticeTime / NOTICE_TIME;
    if (noticeTime >= NOTICE_TIME) {
        noticeTime = 0;
        queued--;
        memmove(queue, queue + 1, sizeof *queue * queued);
    }
    return trophy;
}

/* ---- during the match ---- */

static int is_new_match(const MatchState *s)
{
    if (s->phase == PH_WALKOUT) return 1;
    return s->phase == PH_KICK_OFF && s->half < 2 && s->minute == 0 && !s->score[0] && !s->score[1];
}

/* A skill move only counts when the ball is kept afterwards. */
static void check_dribble(const MatchState *s, int events, int user, float dt)
{
    int hasBall = s->possession == user;
    if (events & EV_SKILL && hasBall) match.dribbleLeft = DRIBBLE_KEEP_TIME;
    if (match.dribbleLeft <= 0) return;
    if (!hasBall || s->phase != PH_PLAY) {
        match.dribbleLeft = 0;
        return;
    }
    match.dribbleLeft -= dt;
    if (match.dribbleLeft <= 0) trophies_award(TR_DRIBBLE);
}

/* Saves and posts belong to whoever defends the goal that the ball is near to. */
static void check_goalmouth(const MatchState *s, int events, int user, float ballZ)
{
    if (s->half == 3) return;                /* shootout */
    int defendsZero = user ^ (s->half == 2); /* side 0 attacks towards z = 0 in the first half */
    int isAtMyGoal  = (ballZ < PITCH_LENGTH / 2) == defendsZero;
    if (events & EV_SAVE && isAtMyGoal) {
        match.saves++;
        if (match.saves >= 3) trophies_award(TR_SAVE);
    }
    if (events & EV_POST && !isAtMyGoal) trophies_award(TR_POST);
}

static void count_goal(const MatchState *s, int user)
{
    static const signed char KINDS[][2] = {{GOAL_PLACED, TR_PLACED},
                                           {GOAL_POWER, TR_ROCKET},
                                           {GOAL_CHIP, TR_CHIP},
                                           {GOAL_OUTSIDE, TR_OUTSIDE},
                                           {GOAL_BICYCLE_KICK, TR_BICYCLE_KICK},
                                           {GOAL_HEADER, TR_HEADER},
                                           {GOAL_FREE_KICK, TR_FREE_KICK}};
    int scorer                          = s->lead;
    if (trophies.goals < MAX_GOALS) trophies.goals++;
    trophies_award(TR_GOAL);
    award_collections();
    if (scorer >= 0 && scorer < PLAYERS && scorer / TEAM_SIZE == user) {
        match.goalsBy[scorer]++;
        if (match.goalsBy[scorer] == 3) trophies_award(TR_HAT_TRICK);
    }
    for (unsigned i = 0; i < sizeof KINDS / sizeof *KINDS; i++) {
        if (s->goalKind & KINDS[i][0]) trophies_award(KINDS[i][1]);
    }
    if (s->goalKind && s->goalDistance >= 25) trophies_award(TR_LONG_SHOT);
    if (s->minute >= 85 && s->score[user] == s->score[!user] + 1) trophies_award(TR_LAST_GASP);
}

static void check_celebration(const MatchState *s, int user)
{
    if (s->phase != PH_GOAL || s->lastGoal != user || s->celebrationTime <= .4f) return;
    unsigned bit = 1u << s->celebration;
    if (trophies.celebrations & bit) return;
    trophies.celebrations |= bit;
    award_collections();
}

void trophies_match_step(const MatchState *s, int events, float ballZ, float dt, const TrophyContext *context)
{
    int user = context->user;
    if (is_new_match(s)) memset(&match, 0, sizeof match);
    if (user < 0 || !context->cpu) return;
    check_dribble(s, events, user, dt);
    check_goalmouth(s, events, user, ballZ);
    if (s->score[user] > match.goals[user]) {
        match.goals[user] = s->score[user];
        count_goal(s, user);
    }
    match.goals[!user] = s->score[!user];
    if (s->score[!user] - s->score[user] >= 2) match.wasTwoDown = 1;
    check_celebration(s, user);
}

/* ---- at the end ---- */

static int shootout_goals(const MatchState *s, int side)
{
    enum { KICKS_KEPT = sizeof s->shootout[0] / sizeof s->shootout[0][0] };
    int goals = 0;
    for (int i = 0; i < s->penaltiesTaken[side] && i < KICKS_KEPT; i++)
        goals += s->shootout[side][i];
    return goals;
}

static void award_victory(const MatchState *s, const TrophyContext *context)
{
    enum { LEGEND_LEVEL = 4 };
    int user     = context->user;
    int goals    = s->score[user];
    int conceded = s->score[!user];
    trophies_award(TR_WIN);
    if (goals - conceded >= 5) trophies_award(TR_THRASHING);
    if (!conceded) trophies_award(TR_CLEAN_SHEET);
    if (match.wasTwoDown) trophies_award(TR_COMEBACK);
    if (s->passes[user] >= 15 && s->goodPasses[user] * 5 >= s->passes[user] * 4) trophies_award(TR_POSSESSION);
    if (!s->fouls[user]) trophies_award(TR_FAIR_PLAY);
    if (s->reds[user]) trophies_award(TR_TEN_MEN);
    trophies.stadiums |= 1u << context->stadium;
    if (context->team < COUNTRIES) trophies.teams |= 1u << context->team;
    if (context->level >= LEGEND_LEVEL) trophies_award(TR_LEGEND);
    if (context->isCupFinal) trophies_award(TR_CUP);
    award_collections();
}

void trophies_match_end(const MatchState *s, const TrophyContext *context)
{
    int user = context->user;
    if (user < 0) return;
    if (!context->cpu) {
        trophies_award(TR_VERSUS);
        return;
    }
    int lead        = s->score[user] - s->score[!user];
    int hadShootout = !lead && s->penaltiesTaken[0] > 0;
    if (hadShootout) lead = shootout_goals(s, user) - shootout_goals(s, !user);
    if (lead <= 0) return;
    if (hadShootout) trophies_award(TR_SHOOTOUT);
    if (!context->shootout) award_victory(s, context);
}
