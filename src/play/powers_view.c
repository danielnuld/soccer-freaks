/* powers_view.c: the special powers. The ring that closes while one is charged, fire, false balls, the teleport and the
   wall of ice. All of it is see-through and stays where the play is. */
#include "internal.h"
#include <math.h>

/* 0xBBGGRR */
const unsigned POWER_COLORS[] = {
    [POWER_FIRE] = 0x1f5aff, [POWER_GHOST] = 0xff8cb7, [POWER_TELEPORT] = 0xc04fff, [POWER_ICE] = 0xffe07f};

enum { MAX_VERTICES = 2400 };
static FkVertex vertices[MAX_VERTICES];

/* Across the view and level: what is spread along it faces the camera. */
static Vec3 across;

static unsigned with_alpha(unsigned color, float alpha)
{
    return (unsigned)alpha << 24 | color;
}

/* ---- trail of the ball ---- */

enum { TRAIL_POINTS = 14 };
#define TRAIL_LAST 13.f
#define TRAIL_STEP .10f /* metres between points */

static Vec3 trail[TRAIL_POINTS]; /* newest first */
static int trail_length;
static float power_start; /* view_time when the ball took its power */

static void update_trail(int power, Vec3 ball)
{
    if (!power) {
        trail_length = 0;
        power_start  = view_time;
        return;
    }
    if (trail_length && distance(trail[0], ball) <= TRAIL_STEP) return;
    for (int i = TRAIL_POINTS - 1; i > 0; i--)
        trail[i] = trail[i - 1];
    trail[0] = ball;
    if (trail_length < TRAIL_POINTS) trail_length++;
}

/* Two crossed strips from p to q, half_p and half_q wide to each side. */
static FkVertex *add_flame(FkVertex *o, Vec3 p, Vec3 q, float half_p, float half_q, unsigned color)
{
    o = shape_quad(o, along(p, across, -half_p), along(p, across, half_p), along(q, across, half_q),
                   along(q, across, -half_q), color, color);
    p.y -= half_p;
    q.y -= half_q;
    Vec3 p_top = p, q_top = q;
    p_top.y += 2 * half_p;
    q_top.y += 2 * half_q;
    return shape_quad(o, p, p_top, q_top, q, color, color);
}

static FkVertex *add_fire(FkVertex *o)
{
    static const struct {
        float width, alpha;
        unsigned color;
    } LAYERS[2] = {{.30f, 80, 0x1040ff}, {.17f, 110, 0x38c8ff}};
    for (int layer = 0; layer < 2; layer++) {
        float width = LAYERS[layer].width;
        for (int i = 0; i + 1 < trail_length; i++) {
            float u      = i / TRAIL_LAST;
            float half_p = width * (1 - u) * (1 + .25f * sinf(view_time * 40 + i * 2.1f));
            float half_q = maxf(width * (1 - u - .077f), 0);
            Vec3 p = trail[i], q = trail[i + 1];
            p.y += u * .10f;
            q.y += u * .13f;
            o = add_flame(o, p, q, half_p, half_q, with_alpha(LAYERS[layer].color, LAYERS[layer].alpha * (1 - u)));
        }
    }
    return o;
}

/* Three balls fly side by side. Which place the real one has depends on the side the shooter chose. */
static FkVertex *add_ghosts(FkVertex *o, const Ball *ball, int side)
{
    static const signed char PLACES[3][2] = {{-1, 1}, {1, 2}, {-1, -2}};
    float spread                          = minf(1, (view_time - power_start) * 2.2f);
    float speed                           = length(ball->v) + .01f;
    Vec3 aside                            = vec3(ball->v.z / speed, 0, -ball->v.x / speed);
    float offsets[3]                      = {0, PLACES[side][0] * 1.7f * spread, PLACES[side][1] * 1.7f * spread};
    for (int n = 1; n < 3; n++) {
        Ball ghost = *ball;
        ghost.p    = along(ball->p, aside, offsets[n]);
        render_ball(&ghost, 1);
        render_ball(&ghost, 0);
    }
    for (int n = 0; n < 3; n++) {
        Vec3 offset = scale(aside, offsets[n]);
        for (int i = 0; i + 1 < trail_length; i++) {
            float fade = 1 - i / TRAIL_LAST, next = 1 - (i + 1) / TRAIL_LAST;
            o = add_flame(o, add(trail[i], offset), along(trail[i + 1], offset, next), .20f * fade, .20f * next,
                          with_alpha(0xff70a0, 105 * fade));
        }
    }
    return o;
}

/* ---- on the grass ---- */

static FkVertex *add_charging(FkVertex *o, const PowerState *powers)
{
    Vec3 p         = match_player(powers->caster)->pos;
    int can_block  = powers->timeLeft < COUNTER_WINDOW;
    unsigned color = POWER_COLORS[powers->kind] | 0x70000000u;
    float radius   = .95f + clampf(powers->timeLeft, 0, .5f) * 4.5f;
    o              = shape_ring(o, p, .82f, .95f, 0x70ffffffu, 0, 0);
    o   = shape_ring(o, p, radius, radius + .16f + can_block * .12f, can_block ? 0x78ffffffu : color, view_time * 3, 0);
    p.y = 0;
    for (int i = 0; i < 8; i++) { /* sparks rising around the player */
        float a = i * .785f + view_time * 2, h = .5f + fmodf(view_time * 2.2f + i * .37f, 1) * 1.5f;
        Vec3 low = vec3(p.x + sinf(a) * .7f, h - .4f, p.z + cosf(a) * .7f), high = low;
        high.y += .45f;
        o = shape_quad(o, along(low, across, -.02f), along(low, across, .02f), along(high, across, .02f),
                       along(high, across, -.02f), color, color & 0xffffff);
    }
    if (powers->kind == POWER_TELEPORT) o = shape_ring(o, powers->end, .5f, .7f, color, -view_time * 4, 1);
    return o;
}

#define TELEPORT_LENGTH .45f /* seconds */

/* A beam at one end of the jump. */
static FkVertex *add_beam(FkVertex *o, Vec3 at, float time)
{
    float u = time / TELEPORT_LENGTH, half = .75f * (1 - u);
    Vec3 low = vec3(at.x, 0, at.z), high = vec3(at.x, 3, at.z);
    unsigned color = with_alpha(0xff6fd8, 100 * (1 - u));
    o              = shape_quad(o, along(low, across, -half), along(low, across, half), along(high, across, half * .6f),
                                along(high, across, -half * .6f), color, color & 0xffffff);
    return shape_ring(o, low, .3f + u, .45f + u * 1.3f, color, 0, 0);
}

/* ---- ice ---- */

enum { ICE_BLOCKS = 9, ICE_SHARDS = 14 };
#define ICE_LENGTH    2.4f /* seconds the wall stands */
#define SHARDS_LENGTH .6f

static FkVertex *add_ice_block(FkVertex *o, float x, float width, float z, float height)
{
    const unsigned EDGE_LIGHT = 0x78ffffffu, SIDE_LIGHT = 0x58ffffffu;
    Vec3 bottom_left = vec3(x + .03f, 0, z), bottom_right = vec3(x + width - .03f, 0, z);
    Vec3 top_left = bottom_left, top_right = bottom_right;
    top_left.y     = height;
    top_right.y    = height * .93f;
    o              = shape_quad(o, bottom_left, bottom_right, top_right, top_left, 0x38ffb060u, 0x60ffe8c8u);
    Vec3 edge_left = top_left, edge_right = top_right;
    edge_left.y -= .07f;
    edge_right.y -= .07f;
    o                = shape_quad(o, edge_left, edge_right, top_right, top_left, EDGE_LIGHT, EDGE_LIGHT);
    Vec3 side_bottom = bottom_left, side_top = top_left;
    side_bottom.x += .05f;
    side_top.x += .05f;
    return shape_quad(o, bottom_left, side_bottom, side_top, top_left, SIDE_LIGHT, SIDE_LIGHT);
}

static FkVertex *add_ice_wall(FkVertex *o, const PowerState *powers)
{
    static const float HEIGHTS[ICE_BLOCKS] = {2.2f, 2.6f, 2.35f, 2.8f, 2.5f, 2.75f, 2.3f, 2.65f, 2.25f};
    const float WIDTH                      = 2 * (GOAL_HALF_WIDTH + .3f) / ICE_BLOCKS;
    float grown                            = minf(1, (ICE_LENGTH - powers->iceTime) * 6) * minf(1, powers->iceTime * 5);
    float stagger                          = powers->iceZ > PITCH_LENGTH * .5f ? -.12f : .12f;
    for (int i = 0; i < ICE_BLOCKS; i++)
        o = add_ice_block(o, -GOAL_HALF_WIDTH - .3f + i * WIDTH, WIDTH, powers->iceZ + stagger * (i & 1),
                          HEIGHTS[i] * grown);
    return o;
}

/* The pieces fly towards the pitch from where the ball hit. */
static FkVertex *add_ice_shards(FkVertex *o, const PowerState *powers, float ball_x)
{
    float t        = powers->iceBrokenTime;
    int inwards    = powers->iceZ > PITCH_LENGTH * .5f ? -1 : 1;
    unsigned color = with_alpha(0xffe8c8, 110 * (1 - t / SHARDS_LENGTH));
    for (int i = 0; i < ICE_SHARDS; i++) {
        float a = i * 2.4f, speed = 1.5f + i % 4;
        Vec3 p   = vec3(clampf(ball_x, -GOAL_HALF_WIDTH, GOAL_HALF_WIDTH) + sinf(a) * speed * t,
                        maxf(.05f, 1 + cosf(a * 1.7f) * speed * t - 5 * t * t), powers->iceZ + inwards * speed * t * .8f);
        Vec3 top = p;
        top.y += .16f;
        o = shape_quad(o, p, along(p, across, .12f), top, top, color, color);
    }
    return o;
}

/* ---- all of them ---- */

static FkVertex *add_live_powers(FkVertex *o, const PowerState *powers, Vec3 ball)
{
    if (powers->kind) o = add_charging(o, powers);
    if (powers->teleportTime < TELEPORT_LENGTH) {
        o = add_beam(o, powers->begin, powers->teleportTime);
        o = add_beam(o, powers->end, powers->teleportTime);
    }
    if (powers->iceTime > 0) o = add_ice_wall(o, powers);
    if (powers->iceBrokenTime < SHARDS_LENGTH) o = add_ice_shards(o, powers, ball.x);
    return o;
}

void draw_powers(const Ball *ball)
{
    const PowerState *powers = match_powers();
    int power                = replay.on ? replay_power() : powers->ballPower;
    float dx = camera.eye.x - ball->p.x, dz = camera.eye.z - ball->p.z, l = sqrtf(dx * dx + dz * dz) + .01f;
    across = vec3(dz / l, 0, -dx / l);
    update_trail(power, ball->p);
    FkVertex *o = vertices;
    if (power == POWER_FIRE) o = add_fire(o);
    if (power == POWER_GHOST) o = add_ghosts(o, ball, replay.on ? 0 : powers->side);
    if (!replay.on) o = add_live_powers(o, powers, ball->p);
    if (o > vertices) fk_draw_triangles(vertices, (o - vertices) / 3, NO_TEXTURE, FK_BLEND);
}
