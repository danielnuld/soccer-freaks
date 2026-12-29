/* Everybody shoots with their own foot, unless there is no time to change. */
#include "check.h"
#include "sim/internal.h"

static const PadInput NO_INPUT[2];

typedef struct {
    int isLeft;
    float gap; /* metres from that foot to the point of the strike */
} Strike;

/* Player 4 shoots at goal with the ball half a metre ahead and `side` metres to one side; nobody else is near. */
static Strike strike_with(int strongFoot, int kind, int isDeadBall, float side)
{
    enum { KICKER = 4 };
    MatchConfig setup = {{0, 1}, {-1, -1}, 2, 2, 0, 7};
    setup.classic     = 1;
    match_start(&setup);
    game.phase         = PH_PLAY;
    Player *kicker     = &people[KICKER];
    kicker->strongFoot = strongFoot;
    Vec3 from          = vec3(0, 0, PITCH_LENGTH - 16);
    float yaw          = heading_of(sub(target_goal(0), from));
    actor_rebase(&kicker->a, from, yaw);
    kicker->center = kicker->centerPrev = from;
    kicker->v                           = vec3(0, 0, 0);
    kicker->state                       = ST_FREE;
    ball.p = add(from, vec3(cosine(yaw) * side + sine(yaw) * .5f, BALL_RADIUS, -sine(yaw) * side + cosine(yaw) * .5f));
    ball.v = vec3(0, 0, 0);
    owner = lastTouch = KICKER;
    for (int i = 0; i < PLAYERS; i++) {
        if (i != KICKER) people[i].center.x = people[i].a.pos.x = PITCH_HALF_WIDTH - 1;
    }
    hurry = 0;
    shoot_at(KICKER, kind, 1, 1, .7f, 1, isDeadBall);
    for (int k = 0; k < 200 && windup.on; k++)
        match_step(NO_INPUT, 1 / 60.f);
    float left  = length(sub(hitPoint, kicker->a.capsules[10][1]));
    float right = length(sub(hitPoint, kicker->a.capsules[13][1]));
    return (Strike){left < right, minf(left, right)};
}

static void test_strong_foot(void)
{
    static const int KINDS[] = {SHOT_POWER, SHOT_PLACED, SHOT_DIPPING, SHOT_LOW};
    float worst              = 0;
    for (int isDeadBall = 0; isDeadBall < 2; isDeadBall++) {
        for (int k = 0; k < 4; k++) {
            for (int isLeft = 0; isLeft < 2; isLeft++) {
                Strike strike = strike_with(isLeft ? LEFT_FOOTED : RIGHT_FOOTED, KINDS[k], isDeadBall, 0);
                worst         = maxf(worst, strike.gap);
                CHECK(strike.isLeft == isLeft && strike.gap <= .45f,
                      "shot %d, dead ball %d, left-footed %d: left foot %d at %.2f m", k, isDeadBall, isLeft,
                      strike.isLeft, strike.gap);
            }
        }
    }
    printf("the strong foot strikes, %.2f m away at worst\n", worst);
}

static void test_ball_on_one_side(void)
{
    CHECK(strike_with(RIGHT_FOOTED, SHOT_POWER, 0, .35f).isLeft, "ball on the left of a right-footed player");
    CHECK(!strike_with(LEFT_FOOTED, SHOT_POWER, 0, -.35f).isLeft, "ball on the right of a left-footed player");
    CHECK(strike_with(TWO_FOOTED, SHOT_POWER, 0, .1f).isLeft, "ball on the left of a two-footed player");
    CHECK(!strike_with(TWO_FOOTED, SHOT_POWER, 0, -.1f).isLeft, "ball on the right of a two-footed player");
}

/* In real matches the weak foot is used sometimes, never often. */
static void test_matches(void)
{
    int weak = 0, total = 0;
    for (int s = 1; s <= 10; s++) {
        MatchConfig setup = {{s, s + 5}, {-1, -1}, 2, 2, 0, s};
        match_start(&setup);
        int wasOn = 0;
        while (game.phase != PH_FULL_TIME) {
            match_step(NO_INPUT, 1 / 30.f);
            const Player *kicker = &people[windup.kicker];
            if (windup.on && !wasOn && !windup.released && kicker->strongFoot != TWO_FOOTED && !windup.isDeadBall) {
                total++;
                weak += kicker->mirrored != (kicker->strongFoot == LEFT_FOOTED);
            }
            wasOn = windup.on;
        }
    }
    printf("weak foot: %d of %d strikes\n", weak, total);
    CHECK(weak > 0 && weak * 100 < total * 35, "the weak foot is used %d times of %d", weak, total);
}

static void print_census(void)
{
    int count[3] = {0};
    for (int e = 0; e < TEAMS_COUNT; e++) {
        for (int k = 0; k < SQUAD_SIZE; k++)
            count[player_strong_foot(&TEAMS[e].players[k])]++;
    }
    printf("players: %d right-footed, %d left-footed, %d two-footed\n", count[RIGHT_FOOTED], count[LEFT_FOOTED],
           count[TWO_FOOTED]);
}

int main(void)
{
    test_strong_foot();
    test_ball_on_one_side();
    test_matches();
    print_census();
    return finish_checks("feet");
}
