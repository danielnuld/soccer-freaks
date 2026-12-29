/* The ball in play must not change its velocity by itself: every jolt needs something close enough to have touched it.
   Usage: test_rebounds [matches] */
#include "check.h"
#include "sim/internal.h"
#include <stdlib.h>

static const float STEP       = 1 / 60.f;
static const float JOLT_SPEED = 2.5f; /* m/s in one step */

/* Jolts by the distance from the ball to the nearest body. From 25 cm on nobody touched it. */
enum { GAPS = 6, FIRST_SUSPICIOUS = 3, FIRST_WRONG = 4 };
static const float GAP_LIMITS[GAPS - 1] = {.05f, .12f, .25f, .5f, .9f};

typedef struct {
    Vec3 velocity;
    float gap;
    int isStriking, holder, phase;
} Previous;

static float seconds;
static int jolts[GAPS], penalty, boardBounces;

/* Metres from the ball to the nearest body, now or a step ago. */
static float gap_to_bodies(void)
{
    float nearest = 9, along;
    for (int i = 0; i < PLAYERS; i++) {
        if (!people[i].active) continue;
        for (int k = 0; k < CAPSULE_COUNT * 2; k++) {
            const Actor *actor  = &people[i].a;
            const Vec3 *capsule = k & 1 ? actor->capsulesPrev[k / 2] : actor->capsules[k / 2];
            Vec3 closest        = closest_on_segment(ball.p, capsule[0], capsule[1], &along);
            nearest             = minf(nearest, length(sub(ball.p, closest)) - CAPSULES[k / 2].radius - BALL_RADIUS);
        }
    }
    return nearest;
}

/* The boards, the goal and the grass may move the ball too. */
static int is_explained(Vec3 change, Vec3 before)
{
    int boards = ball.p.z < -4.8f || ball.p.z > PITCH_LENGTH + 4.8f || absf(ball.p.x) > PITCH_HALF_WIDTH + 3;
    int goal   = (ball.p.z < 1 || ball.p.z > PITCH_LENGTH - 1) && absf(ball.p.x) < 4.6f;
    int grass  = ball.p.y < BALL_RADIUS + .15f && absf(change.y) > 1 &&
                (length(flatten(change)) < 3 || (before.y < -1 && ball.v.y > 0));
    return boards || goal || grass;
}

static void check_jolt(const Previous *before, float gap)
{
    Vec3 change = sub(ball.v, before->velocity);
    change.y += 9.81f / 60;
    if (length(change) <= JOLT_SPEED || is_explained(change, before->velocity)) return;
    float nearest = minf(gap, before->gap);
    int k         = 0;
    while (k < GAPS - 1 && nearest >= GAP_LIMITS[k])
        k++;
    jolts[k]++;
    if (k >= FIRST_SUSPICIOUS) penalty += k >= FIRST_WRONG ? 5 : 1;
}

/* Above the boards there is only air: the ball flies over and does not come back. */
static int bounced_over_boards(Vec3 before)
{
    int outside = ball.p.z < -5 || ball.p.z > PITCH_LENGTH + 5 || absf(ball.p.x) > PITCH_HALF_WIDTH + 3.2f;
    int turned  = before.z * ball.v.z < 0 || before.x * ball.v.x < 0;
    return outside && ball.p.y > 1.3f && turned && length(sub(ball.v, before)) > 2;
}

static void watch_match(int index)
{
    MatchConfig setup = {{index % 16, (index * 3 + 1) % 16}, {index & 1 ? 0 : -1, -1}, 2, 2, 0, 900 + index};
    if (setup.team[0] == setup.team[1]) setup.team[1] = (index + 5) % 16;
    match_start(&setup);
    PadInput input[2] = {0};
    Previous before   = {ball.v, 9, 0, -1, 0};
    for (int frame = 0; frame < 40000 && game.phase != PH_FULL_TIME; frame++) {
        input[0].buttons = game.phase != PH_PLAY && frame % 40 < 12 ? BTN_PASS : 0;
        match_step(input, STEP);
        float gap     = gap_to_bodies();
        int isHandled = windup.on || before.isStriking || inHands >= 0 || before.holder >= 0;
        if (game.phase == PH_PLAY && before.phase == PH_PLAY && !isHandled) {
            seconds += STEP;
            check_jolt(&before, gap);
        }
        boardBounces += bounced_over_boards(before.velocity);
        before = (Previous){ball.v, gap, windup.on, inHands, game.phase};
    }
}

int main(int argc, char **argv)
{
    int matches = argc > 1 ? atoi(argv[1]) : 12;
    for (int i = 0; i < matches; i++)
        watch_match(i);
    printf("%.0f s of play; jolts by distance to the nearest body: <5 cm %d, 5-12 %d, 12-25 %d, 25-50 %d, 50-90 %d, "
           "more %d | bounces in the air over the boards %d\n",
           seconds, jolts[0], jolts[1], jolts[2], jolts[3], jolts[4], jolts[5], boardBounces);
    CHECK(penalty <= 5 * matches, "too many jolts with nobody near the ball (%d points, %d allowed)", penalty,
          5 * matches);
    CHECK(!boardBounces, "the ball bounced on the air over the boards");
    return finish_checks("rebounds");
}
