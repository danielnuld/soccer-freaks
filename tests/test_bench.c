/* The bench: requested substitutions, tiredness and injuries.
   Usage: test_bench [matches] [seed] */
#include "check.h"
#include "sim/internal.h"
#include <stdlib.h>

static const PadInput NO_INPUT[2];

typedef struct {
    int injuries, substitutions;
    int atHalfTime, atFullTime; /* players measured */
    float halfTimeStamina, fullTimeStamina, worst, best;
} Totals;

/* A request is used once, refuses the keeper and whoever already left, and is carried out when the ball next stops. */
static void test_requests(void)
{
    MatchConfig setup = {{0, 1}, {0, -1}, 2, 2, 0, 9};
    match_start(&setup);
    CHECK(match_squad_index(3) == 3, "the line-up starts in order");
    CHECK(!match_request_sub(0, 0, 8), "the keeper cannot be replaced");
    CHECK(!match_request_sub(0, 2, 3), "somebody already playing cannot come on");
    CHECK(match_request_sub(0, 2, 8) && match_request_sub(0, 3, 8), "a substitute can be requested, twice");
    CHECK(match_requested_sub(0, 2) == -1 && match_requested_sub(0, 3) == 8, "the last request for a substitute wins");

    phase_enter(PH_KICK_OFF);
    CHECK(match_squad_index(3) == 8 && match_requested_sub(0, 3) == -1, "the request is carried out and forgotten");
    CHECK(!match_request_sub(0, 3, 3) && !match_can_enter(0, 8) && !match_can_enter(0, 3), "who left cannot return");
    CHECK(match_player(3)->number == TEAMS[0].players[8].number, "the shirt number is the substitute's");

    CHECK(match_request_sub(0, 3, 9) && match_request_sub(0, 3, -1), "a request can be cancelled");
    phase_enter(PH_GOAL_KICK);
    CHECK(match_squad_index(3) == 8, "a cancelled request does nothing");
}

static void measure_squad(int side, Totals *totals)
{
    const SquadSlot *squad = &squadSlot[side];
    for (int s = 0; s < SQUAD_SIZE; s++) {
        totals->injuries += squad->injured[s];
        totals->substitutions += squad->left[s];
    }
    for (int k = 1; k < TEAM_SIZE; k++) {
        if (squad->onPitch[k] != k) continue; /* only who played the whole match */
        float stamina = squad->stamina[k];
        totals->fullTimeStamina += stamina;
        totals->atFullTime++;
        totals->worst = minf(totals->worst, stamina);
        totals->best  = maxf(totals->best, stamina);
    }
    for (int a = 0; a < TEAM_SIZE; a++) {
        for (int b = 0; b < a; b++)
            CHECK(squad->onPitch[a] != squad->onPitch[b], "one player in two places");
    }
}

static void play_match(int index, int seed, Totals *totals)
{
    MatchConfig setup = {
        {(index + seed) % 16, (index * 7 + seed + 3) % 16}, {-1, -1}, 2, 2, 0, (unsigned)(index + seed * 100 + 1)};
    if (setup.team[0] == setup.team[1]) setup.team[1] ^= 1;
    match_start(&setup);
    int halfTimeSeen = 0;
    while (game.phase != PH_FULL_TIME) {
        match_step(NO_INPUT, 1 / 30.f);
        if (halfTimeSeen || game.phase != PH_HALF_TIME) continue;
        halfTimeSeen = 1;
        for (int i = 0; i < PLAYERS; i++) {
            if (i % TEAM_SIZE == 0) continue;
            totals->halfTimeStamina += stamina_max(i);
            totals->atHalfTime++;
        }
    }
    for (int side = 0; side < 2; side++)
        measure_squad(side, totals);
}

int main(int argc, char **argv)
{
    int matches   = argc > 1 ? atoi(argv[1]) : 12;
    int seed      = argc > 2 ? atoi(argv[2]) : 0;
    Totals totals = {.worst = 1};
    test_requests();
    for (int i = 0; i < matches; i++)
        play_match(i, seed, &totals);
    printf("%d matches: %.2f injuries and %.2f substitutions per match | stamina at 45' %.2f, 90' %.2f (from %.2f to "
           "%.2f)\n",
           matches, totals.injuries / (float)matches, totals.substitutions / (float)matches,
           totals.halfTimeStamina / totals.atHalfTime, totals.fullTimeStamina / totals.atFullTime, totals.worst,
           totals.best);
    return finish_checks("bench");
}
