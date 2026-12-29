/* Plays matches with invented input and prints a digest of the whole state every second: if two builds print the same,
   they play the same.
   Usage: digest <first match> <end> */
#include "match.h"
#include "teams.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { STEPS_PER_SECOND = 60, LONGEST_MATCH = 9 * 60 * STEPS_PER_SECOND, CEREMONY = 25 * STEPS_PER_SECOND };
enum { DIGESTED_NET_POINTS = 40 }; /* the first ones are enough to notice a change */

static unsigned randomState;

static unsigned random_int(void)
{
    randomState = randomState * 1664525u + 1013904223u;
    return randomState >> 8;
}

static float random_stick(void)
{
    return (random_int() % 2001) / 1000.f - 1;
}

/* True once every n times, on average. */
static int one_in(int n)
{
    return random_int() % n == 0;
}

static unsigned digest; /* of everything shown since the program started */

static void mix(const void *data, int size)
{
    const unsigned char *byte = data;
    while (size--)
        digest = (digest ^ *byte++) * 16777619u;
}

/* Every combination of people, level, formation and mode comes up. */
static MatchConfig invent_match(int index)
{
    MatchConfig setup;
    memset(&setup, 0, sizeof setup);
    setup.team[0] = random_int() % TEAMS_COUNT;
    do {
        setup.team[1] = random_int() % TEAMS_COUNT;
    } while (setup.team[1] == setup.team[0]);
    setup.human[0]     = index % 3 ? 0 : -1;
    setup.human[1]     = index % 3 == 2 ? 1 : -1;
    setup.minutes      = 1;
    setup.difficulty   = index % 5;
    setup.knockout     = index % 4 == 3 ? 2 : index % 2;
    setup.seed         = index * 31 + 5;
    setup.formation[0] = index % 3;
    setup.formation[1] = index / 3 % 3;
    setup.tactic[0]    = index % 3;
    setup.classic      = index % 5 == 4;
    return setup;
}

static void invent_input(PadInput *input)
{
    enum { ALL_BUTTONS = 0x7fff };
    if (one_in(20)) {
        input->x = random_stick();
        input->y = random_stick();
    }
    if (one_in(90)) {
        input->rx = random_stick();
        input->ry = random_stick();
    } else if (one_in(12)) {
        input->rx = input->ry = 0;
    }
    if (one_in(14)) {
        input->buttons = random_int();
        input->buttons &= random_int();
        input->buttons &= random_int() & ALL_BUTTONS;
    }
    if (one_in(9)) input->buttons = 0;
}

static void mix_replay(int lead)
{
    float begin, strike, incident, end;
    if (!replay_window(&begin, &strike, &incident, &end)) return;
    replay_seek((begin + end) / 2);
    const Mat4 *bones = replay_bones(lead);
    if (bones) mix(bones, sizeof(Mat4) * BONES);
    mix(replay_ball(), sizeof(Ball));
}

static void mix_match(int step)
{
    Vec3 at;
    int receiver;
    float charge = match_charge(0);
    mix(&charge, sizeof charge);
    if (match_aim(0, &at, &receiver)) mix(&at, sizeof at);
    if (match_penalty_aim(0, &at)) mix(&at, sizeof at);
    const PlayerView *player = match_player(step % PEOPLE);
    mix(&player->pos, sizeof player->pos);
    mix(player->bones, sizeof(Mat4) * BONES);
    mix(match_net(step & 1), sizeof(Vec3) * DIGESTED_NET_POINTS);
}

static void play(int index)
{
    randomState             = index * 7919 + 13;
    const MatchState *state = match_state();
    MatchConfig setup       = invent_match(index);
    PadInput input[2]       = {0};
    int step = 0, events = 0, stepsAfterEnd = 0;
    match_start(&setup);
    for (; step < LONGEST_MATCH && stepsAfterEnd < CEREMONY; step++) {
        invent_input(&input[0]);
        invent_input(&input[1]);
        if (step % 700 == 650) {
            int enters = TEAM_SIZE + random_int() % (SQUAD_SIZE - TEAM_SIZE);
            int leaves = 1 + random_int() % (TEAM_SIZE - 1);
            match_request_sub(index & 1, leaves, enters);
        }
        if (one_in(400)) match_skip_scene();
        match_set_camera_yaw(1.5f + random_stick());
        match_step(input, 1 / 60.f);
        replay_record(1 / 60.f);
        events = events * 31 + match_events();
        if (state->phase == PH_FULL_TIME) {
            if (!stepsAfterEnd) match_champion_start(index & 1, index % 3 != 0);
            stepsAfterEnd++;
        }
        if (state->phase == PH_GOAL && state->phaseTime > 5 && step % 30 == 0) mix_replay(state->lead);
        mix_match(step);
        if (step % STEPS_PER_SECOND == 0)
            printf("%d %d %08x %08x %x f%d %d-%d\n", index, step / STEPS_PER_SECOND, match_digest(), digest, events,
                   state->phase, state->score[0], state->score[1]);
    }
    printf("== %d: %d-%d tanda %d-%d, %d s\n", index, state->score[0], state->score[1], state->penaltiesTaken[0],
           state->penaltiesTaken[1], step / STEPS_PER_SECOND);
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: digest <first match> <end>\n");
        return 2;
    }
    for (int i = atoi(argv[1]); i < atoi(argv[2]); i++)
        play(i);
    return 0;
}
