/* Bodies pushing each other, and what nobody can walk through. */
#include "internal.h"

static const float KEEPER_SPACE = 2.4f; /* m kept clear around a goalkeeper holding the ball */
static const float BODY_SPACE   = .58f; /* m between the centres of two bodies */
static const float FRAME_SPACE  = .36f; /* m between the centre of a body and a post or a side net */

static void shift_body(Player *j, Vec3 d)
{
    j->a.pos  = add(j->a.pos, d);
    j->center = add(j->center, d);
}

/* The run goes on with whatever speed is left in the direction faced. Clips keep their own pace. */
static void update_run_speed(Player *j)
{
    if (j->a.clip < 0) j->a.speed = maxf(0, dot(j->v, direction(j->a.yaw)));
}

/* Nobody gets in the way of a goalkeeper with the ball in the hands: the others open up and do not push. */
static void clear_keeper_space(float dt)
{
    const Player *keeper = people + inHands;
    float forward        = attack_sign(keeper->team);
    for (int k = 0; k < PEOPLE; k++) {
        Player *j = people + k;
        if (j == keeper || !j->active) continue;
        Vec3 d  = flatten(sub(j->center, keeper->center));
        float l = length(d);
        if (l >= KEEPER_SPACE) continue;
        d = l > .05f ? scale(d, 1 / l) : vec3(0, 0, forward);
        if (d.z * forward < 0 && upfield(keeper->team, j->center) < 1)
            d = normalize(vec3(d.x, 0, .6f * forward)); /* never into the goal */
        float approach = dot(j->v, d);
        shift_body(j, scale(d, minf(KEEPER_SPACE - l, 3.2f * dt)));
        if (approach >= 0) continue;
        j->v = sub(j->v, scale(d, approach));
        update_run_speed(j);
    }
}

static int is_out_of_bumps(int i)
{
    int state = people[i].state;
    return !people[i].active || i == inHands || state == ST_FALL || state == ST_SLIDE || state == ST_DIVE;
}

/* A hard bump can take the ball from its owner. */
static void jostle_owner(int carrier, int rival)
{
    Player *j        = people + carrier;
    const Player *by = people + rival;
    if (j->state != ST_FREE || inHands >= 0) return;
    float chance = (.18f + .5f * (by->skill[STAT_PHYSICAL] - j->skill[STAT_PHYSICAL])) * (j->shielding ? .25f : 1) *
                   (is_assisted(carrier) ? .35f : 1);
    if (random01() >= chance) return;
    owner      = -1;
    j->noTouch = .3f;
    ball.v     = add(scale(ball.v, .6f), scale(normalize(by->v), 1.8f));
}

/* How much of the push a takes, 0..1; b takes the rest. */
static float push_share(const Player *a, const Player *b, int isRefereeB)
{
    int isClipA = a->a.clip >= 0;
    int isClipB = b->a.clip >= 0;
    if (isClipA && !isClipB) return .15f;
    if (isClipB && !isClipA) return .85f;
    return isRefereeB ? 0 : b->mass / (a->mass + b->mass);
}

static void bump_pair(int i, int k, float dt)
{
    Player *a     = people + i;
    Player *b     = people + k;
    int isReferee = k == PLAYERS;
    Vec3 d        = flatten(sub(b->center, a->center));
    float square  = d.x * d.x + d.z * d.z;
    if (square > BODY_SPACE * BODY_SPACE || square < 1e-6f) return;
    float l     = root(square);
    float share = push_share(a, b, isReferee);
    float push  = (BODY_SPACE - l) * minf(1, (isReferee ? 6 : 14) * dt);
    d           = scale(d, 1 / l);
    shift_body(a, scale(d, -(push * share)));
    shift_body(b, scale(d, push * (1 - share)));
    if (isReferee) return;

    float approach = (b->v.x - a->v.x) * d.x + (b->v.z - a->v.z) * d.z;
    if (approach >= 0) return;
    float impulse = -approach * 1.1f;
    a->v          = sub(a->v, scale(d, impulse * share));
    b->v          = add(b->v, scale(d, impulse * (1 - share)));
    update_run_speed(a);
    update_run_speed(b);
    if (approach >= -2.2f || a->team == b->team) return;
    if (i == owner)
        jostle_owner(i, k);
    else if (k == owner)
        jostle_owner(k, i);
}

/* Nobody walks through the posts or the side nets. */
static void bump_goal_frame(Player *j, float dt)
{
    static const float NET_DEPTH = 1.9f;
    float x                      = j->center.x > 0 ? 3.72f : -3.72f;
    float z                      = j->center.z > PITCH_LENGTH * .5f ? PITCH_LENGTH : 0;
    if (!j->active || j->state == ST_DIVE || absf(j->center.z - z) > 2.4f) return;
    Vec3 center = flatten(j->center);
    Vec3 back   = vec3(x, 0, z ? z + NET_DEPTH : -NET_DEPTH);
    float t;
    Vec3 d  = sub(center, closest_on_segment(center, vec3(x, 0, z), back, &t));
    float l = length(d);
    if (l < FRAME_SPACE && l > .001f) shift_body(j, scale(d, minf(FRAME_SPACE - l, 5 * dt) / l));
}

void resolve_bumps(float dt)
{
    if (inHands >= 0 && game.phase == PH_PLAY) clear_keeper_space(dt);
    for (int i = 0; i < PEOPLE; i++) {
        for (int k = i + 1; k < PEOPLE; k++) {
            int areGesturing = people[i].state == ST_GESTURE && people[k].state == ST_GESTURE;
            if (!areGesturing && !is_out_of_bumps(i) && !is_out_of_bumps(k)) bump_pair(i, k, dt);
        }
    }
    for (int i = 0; i < PEOPLE; i++)
        bump_goal_frame(people + i, dt);
}
