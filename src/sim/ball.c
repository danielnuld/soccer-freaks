/* Ball flight, bounces, roll, posts and launch solving. */
#include "internal.h"

/* Air density * cross section / (2 * mass) of a regulation ball. */
#define AIR_FACTOR .0530f

/* Turns the push of a tangential impulse into spin: 1 / (2/3 * radius^2), a hollow sphere. */
#define SPIN_PER_IMPULSE (1.f / (.6667f * BALL_RADIUS * BALL_RADIUS))

#define FLIGHT_STEP (2 * DT) /* predictions can afford a coarser step than the match */

Ball ball;
Vec3 hitPoint;
float hitForce;
int coreEvents, ballInGoal, ballCaught, goalDone;

unsigned seed = 1;

float random01(void)
{
    seed = seed * 1664525u + 1013904223u;
    return (seed >> 8) / 16777216.f;
}

/* ---- flight ---- */

/* Two waves that never line up, about -1..1. */
static float wobble_wave(float s)
{
    return sine(s * 1.0f) * .55f + sine(s * 2.17f + 1.3f) * .45f;
}

/* Drag drops around 12 m/s, when the air around the ball turns turbulent. */
static float drag_coefficient(float speed)
{
    float u = (speed - 12.f) * .65f;
    return .22f + .25f * (u < -4 ? 1 : u > 4 ? 0 : .5f - u * .125f);
}

static Vec3 air_acceleration(Ball *b, float speed, float dt)
{
    Vec3 v     = b->v;
    float spin = length(b->w);
    Vec3 a     = scale(v, -AIR_FACTOR * drag_coefficient(speed) * speed);
    if (spin > .5f) {
        float ratio = BALL_RADIUS * spin / speed;
        Vec3 side   = cross(scale(b->w, 1 / spin), scale(v, 1 / speed));
        a           = add(a, scale(side, AIR_FACTOR * speed * speed * ratio / (2 * ratio + 1) * 1.15f));
    }
    /* Without spin the air pushes a fast ball from side to side: the knuckle shot. */
    float wobble = clampf(1 - spin / 9.f, 0, 1) * smoothstep(17, 25, speed);
    if (wobble > 0 && b->p.y > .2f) {
        b->phase += speed * dt;
        Vec3 side = normalize(cross(v, vec3(0, 1, 0)));
        a         = add(a, scale(side, AIR_FACTOR * speed * speed * .30f * wobble * wobble_wave(b->phase * .62f)));
        a.y += AIR_FACTOR * speed * speed * .16f * wobble * wobble_wave(b->phase * .81f + 2.f);
    }
    return a;
}

void ball_fly(Ball *b, float dt)
{
    float speed = length(b->v);
    if (speed > .01f) {
        b->v = add(b->v, scale(air_acceleration(b, speed, dt), dt));
        b->w = scale(b->w, 1 - .22f * dt);
    }
    b->v.y -= GRAVITY * dt;
    b->p = add(b->p, scale(b->v, dt));
}

/* ---- contact ---- */

/* Impulse against the slip of the contact point, which is at `arm` from the center. */
static void ball_rub(Ball *b, Vec3 arm, Vec3 slip, float slipSpeed, float grip)
{
    float impulse = minf(grip, .4f * slipSpeed);
    Vec3 push     = scale(slip, -impulse / slipSpeed);
    b->v          = add(b->v, push);
    b->w          = add(b->w, scale(cross(arm, push), SPIN_PER_IMPULSE));
}

/* Bounces off a surface that moves at surfaceV. Returns the speed of the hit, 0 if they were already parting. */
static float ball_collide(Ball *b, Vec3 normal, Vec3 surfaceV, float bounce, float friction)
{
    Vec3 relative  = sub(b->v, surfaceV);
    float approach = dot(relative, normal);
    if (approach >= 0) return 0;
    float impulse   = -(1 + bounce) * approach;
    Vec3 arm        = scale(normal, -BALL_RADIUS);
    Vec3 slip       = add(sub(relative, scale(normal, approach)), cross(b->w, arm));
    float slipSpeed = length(slip);
    b->v            = add(b->v, scale(normal, impulse));
    if (slipSpeed > 1e-4f) ball_rub(b, arm, slip, slipSpeed, friction * impulse);
    return -approach;
}

static void ball_slide_on_grass(Ball *b, float dt)
{
    b->v.y          = 0;
    Vec3 arm        = vec3(0, -BALL_RADIUS, 0);
    Vec3 slip       = add(b->v, cross(b->w, arm));
    slip.y          = 0;
    float slipSpeed = length(slip);
    if (slipSpeed > 1e-3f) ball_rub(b, arm, slip, slipSpeed, .5f * GRAVITY * dt);

    float speed = length(b->v);
    float loss  = (.58f + .045f * speed) * dt;
    if (speed < loss) {
        b->v = b->w = vec3(0, 0, 0);
        return;
    }
    b->v = scale(b->v, 1 - loss / speed);
    b->w = scale(b->w, 1 - loss / speed);
}

void ball_ground(Ball *b, float dt)
{
    if (b->p.y > BALL_RADIUS) return;
    b->p.y          = BALL_RADIUS;
    float fallSpeed = -b->v.y;
    if (fallSpeed <= .55f) {
        ball_slide_on_grass(b, dt);
        return;
    }
    float bounce = lerp(.63f, .46f, smoothstep(3, 16, fallSpeed));
    float hit    = ball_collide(b, vec3(0, 1, 0), vec3(0, 0, 0), bounce, .42f);
    if (hit > 2) coreEvents |= EV_BOUNCE;
}

/* Turns what is drawn on the ball by its spin. */
void ball_roll(Ball *b, float dt)
{
    float spin = length(b->w);
    if (spin < .05f) return;
    Vec3 n      = scale(b->w, 1 / spin);
    float angle = spin * dt;
    float c = cosine(angle), s = sine(angle), t = 1 - c;
    float turn[9] = {t * n.x * n.x + c,       t * n.x * n.y + s * n.z, t * n.x * n.z - s * n.y,
                     t * n.x * n.y - s * n.z, t * n.y * n.y + c,       t * n.y * n.z + s * n.x,
                     t * n.x * n.z + s * n.y, t * n.y * n.z - s * n.x, t * n.z * n.z + c};
    float *rot    = b->rot, turned[9];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            turned[i * 3 + j] = turn[j] * rot[i * 3] + turn[3 + j] * rot[i * 3 + 1] + turn[6 + j] * rot[i * 3 + 2];
    /* Rounding would shear it after a few thousand steps. */
    Vec3 x = normalize(vec3(turned[0], turned[1], turned[2])), y = vec3(turned[3], turned[4], turned[5]);
    y                    = normalize(sub(y, scale(x, dot(x, y))));
    Vec3 z               = cross(x, y);
    const float clean[9] = {x.x, x.y, x.z, y.x, y.y, y.z, z.x, z.y, z.z};
    memcpy(rot, clean, sizeof clean);
}

Vec3 closest_on_segment(Vec3 p, Vec3 a, Vec3 b, float *t)
{
    Vec3 d        = sub(b, a);
    float squared = dot(d, d);
    *t            = squared > 1e-8f ? clampf(dot(sub(p, a), d) / squared, 0, 1) : 0;
    return add(a, scale(d, *t));
}

float ball_hit_capsule(Ball *b, Vec3 start, Vec3 end, float radius, Vec3 startV, Vec3 endV, float bounce,
                       float friction)
{
    float t;
    Vec3 closest   = closest_on_segment(b->p, start, end, &t);
    Vec3 away      = sub(b->p, closest);
    float distance = length(away);
    if (distance >= radius + BALL_RADIUS) return 0;
    Vec3 normal = distance > 1e-5f ? scale(away, 1 / distance) : vec3(0, 0, 1);
    b->p        = add(closest, scale(normal, radius + BALL_RADIUS));
    return ball_collide(b, normal, lerp3(startV, endV, t), bounce, friction);
}

static float ball_hit_post(Ball *b, Vec3 start, Vec3 end)
{
    Vec3 still = vec3(0, 0, 0);
    return ball_hit_capsule(b, start, end, POST_RADIUS, still, still, .72f, .15f);
}

void ball_hit_posts(Ball *b)
{
    const float x = GOAL_HALF_WIDTH + POST_RADIUS, y = GOAL_HEIGHT + POST_RADIUS;
    float hit = 0;
    for (int side = -1; side < 2; side += 2)
        hit = maxf(hit, ball_hit_post(b, vec3(side * x, 0, 0), vec3(side * x, y, 0)));
    hit = maxf(hit, ball_hit_post(b, vec3(-x, y, 0), vec3(x, y, 0)));
    if (hit <= .8f) return;
    coreEvents |= EV_POST;
    hitPoint = b->p;
    hitForce = hit;
}

/* ---- predictions ---- */

/* Starts from the throw without air and corrects it with what it misses by. */
Vec3 ball_solve_launch(Ball b, Vec3 target, float arrival)
{
    enum { ATTEMPTS = 9 };
    int steps = (int)(arrival / FLIGHT_STEP + .5f);
    Vec3 v =
        vec3((target.x - b.p.x) / arrival, (target.y - b.p.y) / arrival + 4.9f * arrival, (target.z - b.p.z) / arrival);
    for (int i = 0; i < ATTEMPTS; i++) {
        Ball trial = b;
        trial.v    = v;
        for (int k = 0; k < steps; k++)
            ball_fly(&trial, FLIGHT_STEP);
        v = add(v, scale(sub(target, trial.p), .9f / arrival));
    }
    return v;
}

Vec3 ball_predict_at(Ball b, float z, float *arrival)
{
    const float longest = 4; /* seconds */
    float t             = 0;
    while (b.p.z > z && t < longest && b.v.z < -.5f) {
        ball_fly(&b, FLIGHT_STEP);
        ball_ground(&b, FLIGHT_STEP);
        t += FLIGHT_STEP;
    }
    *arrival = t;
    return b.p;
}
