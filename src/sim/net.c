/* Goal net: a mesh with mass that stretches and comes back. Always the goal at z = 0; the net hangs towards -z. */
#include "internal.h"

enum { ROOF_ROWS = 3 };        /* rows from the crossbar to the top of the back */
enum { SETTLING_STEPS = 700 }; /* physics steps it keeps moving after the last touch */
#define BACK_HEIGHT 2.40f

/* How the push is shared between the ball and the net. */
#define BALL_WEIGHT 2.33f
#define NET_WEIGHT  14.f

Vec3 net[NET_POINTS], netRest[NET_POINTS];
int netAlive;
static Vec3 netPrev[NET_POINTS];
static float netInvMass[NET_POINTS]; /* 0 where it is tied to the frame or to the ground */

static int back_point(int column, int row)
{
    return row * NET_COLUMNS + column;
}

static int side_point(int side, int column, int row)
{
    return NET_COLUMNS * NET_ROWS + side * NET_SIDE_COLUMNS * NET_SIDE_ROWS + row * NET_SIDE_COLUMNS + column;
}

static float post_x(int side)
{
    return side ? GOAL_HALF_WIDTH : -GOAL_HALF_WIDTH;
}

static int is_edge(int column, int row, int columns, int rows)
{
    return column == 0 || row == 0 || column == columns - 1 || row == rows - 1;
}

/* ---- rest shape ---- */

static float net_depth_at(float y)
{
    return lerp(-2.05f, -.95f, y / BACK_HEIGHT);
}

static Vec3 back_rest(int column, int row)
{
    float x = -GOAL_HALF_WIDTH + 2 * GOAL_HALF_WIDTH * column / (NET_COLUMNS - 1);
    if (row <= ROOF_ROWS) return vec3(x, 2.47f - .07f * row / 3 + .01f, -.95f * row / 3);
    float y = BACK_HEIGHT * (1 - (row - ROOF_ROWS) / 11.f);
    return vec3(x, y + .01f, net_depth_at(y));
}

static Vec3 side_rest(int side, int column, int row)
{
    float y = BACK_HEIGHT * row / (NET_SIDE_ROWS - 1);
    return vec3(post_x(side), y + .01f, net_depth_at(y) * column / (NET_SIDE_COLUMNS - 1));
}

void net_init(void)
{
    for (int row = 0; row < NET_ROWS; row++)
        for (int column = 0; column < NET_COLUMNS; column++) {
            int k         = back_point(column, row);
            netRest[k]    = back_rest(column, row);
            netInvMass[k] = !is_edge(column, row, NET_COLUMNS, NET_ROWS);
        }
    for (int side = 0; side < 2; side++)
        for (int row = 0; row < NET_SIDE_ROWS; row++)
            for (int column = 0; column < NET_SIDE_COLUMNS; column++) {
                int k         = side_point(side, column, row);
                netRest[k]    = side_rest(side, column, row);
                netInvMass[k] = !is_edge(column, row, NET_SIDE_COLUMNS, NET_SIDE_ROWS);
            }
    for (int k = 0; k < NET_POINTS; k++)
        net[k] = netPrev[k] = netRest[k];
    netAlive = 0;
}

/* ---- movement ---- */

/* A cord only pulls, and only once it is 6% longer than at rest. */
static void net_link(int a, int b)
{
    float mass = netInvMass[a] + netInvMass[b];
    if (mass == 0) return;
    Vec3 d = sub(net[b], net[a]), rest = sub(netRest[b], netRest[a]);
    float squared = dot(d, d), limit = dot(rest, rest) * 1.1236f;
    if (squared <= limit) return;
    float l = root(squared), pull = (l - root(limit)) / (l * mass);
    net[a] = add(net[a], scale(d, pull * netInvMass[a]));
    net[b] = sub(net[b], scale(d, pull * netInvMass[b]));
}

static void net_fall(void)
{
    for (int k = 0; k < NET_POINTS; k++) {
        if (netInvMass[k] == 0) continue;
        Vec3 p     = net[k];
        Vec3 moved = scale(sub(p, netPrev[k]), .991f);
        netPrev[k] = p;
        p          = add(p, moved);
        p.y -= GRAVITY * DT * DT * .5f;
        p = add(p, scale(sub(netRest[k], p), .0016f));
        if (p.y < .01f) p.y = .01f;
        net[k] = p;
    }
}

static void net_tighten(void)
{
    for (int row = 0; row < NET_ROWS; row++)
        for (int column = 0; column < NET_COLUMNS; column++) {
            int k = back_point(column, row);
            if (column < NET_COLUMNS - 1) net_link(k, back_point(column + 1, row));
            if (row < NET_ROWS - 1) net_link(k, back_point(column, row + 1));
        }
    for (int side = 0; side < 2; side++)
        for (int row = 0; row < NET_SIDE_ROWS; row++)
            for (int column = 0; column < NET_SIDE_COLUMNS; column++) {
                int k = side_point(side, column, row);
                if (column < NET_SIDE_COLUMNS - 1) net_link(k, side_point(side, column + 1, row));
                if (row < NET_SIDE_ROWS - 1) net_link(k, side_point(side, column, row + 1));
            }
}

/* ---- the ball against it ---- */

/* push: metres along the normal for a body of weight 1. */
static void net_brake_ball(Vec3 normal, float push)
{
    float approach = dot(ball.v, normal);
    ball.p         = add(ball.p, scale(scale(normal, push), BALL_WEIGHT));
    if (approach < 0) {
        if (approach < -2.5f && !netAlive) {
            coreEvents |= EV_NET;
            hitPoint = ball.p;
            hitForce = -approach;
        }
        ball.v = add(ball.v, scale(normal, minf(push * BALL_WEIGHT / DT, -approach * 1.02f)));
    }
    ball.v = scale(ball.v, 1 - 5 * DT);
    ball.w = scale(ball.w, 1 - 9 * DT);
}

static void net_hit_triangle(int a, int b, int c)
{
    Vec3 origin = net[a], e = sub(net[b], origin), f = sub(net[c], origin);
    Vec3 normal = normalize(cross(e, f)), q = sub(ball.p, origin);
    /* The normal points to the side the ball is on: inside the goal once it has gone in, outside before. */
    const Vec3 inside = vec3(0, 1.f, -.6f);
    if (dot(normal, sub(inside, netRest[a])) < 0) normal = scale(normal, -1);
    if (!ballInGoal) normal = scale(normal, -1);
    float distance = dot(q, normal);
    if (distance > BALL_RADIUS || distance < -.22f) return;

    /* u and v: the ball in the coordinates of the triangle. */
    float ee = dot(e, e), ef = dot(e, f), ff = dot(f, f), qe = dot(q, e), qf = dot(q, f);
    float area = ee * ff - ef * ef;
    if (area < 1e-9f) return;
    float u = (ff * qe - ef * qf) / area, v = (ee * qf - ef * qe) / area;
    if (u < -.02f || v < -.02f || u + v > 1.02f) return;

    float w      = 1 - u - v;
    float weight = BALL_WEIGHT + NET_WEIGHT * (w * w * netInvMass[a] + u * u * netInvMass[b] + v * v * netInvMass[c]);
    float push   = (BALL_RADIUS - distance) / weight;
    Vec3 shift   = scale(normal, push);
    net_brake_ball(normal, push);
    net[a]   = sub(net[a], scale(shift, NET_WEIGHT * w * netInvMass[a]));
    net[b]   = sub(net[b], scale(shift, NET_WEIGHT * u * netInvMass[b]));
    net[c]   = sub(net[c], scale(shift, NET_WEIGHT * v * netInvMass[c]));
    netAlive = SETTLING_STEPS;
}

/* Two triangles per cell, given its four corners. */
static void net_hit_cell(int corner, int right, int below, int opposite)
{
    net_hit_triangle(corner, right, below);
    net_hit_triangle(right, opposite, below);
}

static void net_hit_back(void)
{
    for (int row = 0; row < NET_ROWS - 1; row++) {
        if (row > ROOF_ROWS && absf(net[back_point(NET_COLUMNS / 2, row)].y - ball.p.y) > .9f) continue;
        /* Each hit moves the ball, so its column is looked up again in every row. */
        int middle = (int)((ball.p.x + GOAL_HALF_WIDTH) / (2 * GOAL_HALF_WIDTH) * (NET_COLUMNS - 1));
        int last   = minf(NET_COLUMNS - 2, middle + 2);
        for (int column = maxf(0, middle - 2); column <= last; column++)
            net_hit_cell(back_point(column, row), back_point(column + 1, row), back_point(column, row + 1),
                         back_point(column + 1, row + 1));
    }
}

static void net_hit_side(int side)
{
    if (absf(ball.p.x - post_x(side)) >= .6f) return;
    for (int row = 0; row < NET_SIDE_ROWS - 1; row++)
        for (int column = 0; column < NET_SIDE_COLUMNS - 1; column++)
            net_hit_cell(side_point(side, column, row), side_point(side, column + 1, row),
                         side_point(side, column, row + 1), side_point(side, column + 1, row + 1));
}

static int ball_is_near(void)
{
    return ball.p.z < .1f && ball.p.z > -2.9f && absf(ball.p.x) < 4.3f && ball.p.y < 3.f && !ballCaught;
}

void net_step(void)
{
    if (netAlive) {
        netAlive--;
        net_fall();
        net_tighten();
    }
    if (!ball_is_near()) return;
    net_hit_back();
    net_hit_side(0);
    net_hit_side(1);
}
