/* Vector and matrix helpers, own trigonometry so console and PC agree to the last bit. */
#ifndef SIM_VEC_H
#define SIM_VEC_H
#include "../core.h"
#define PI      3.14159265f
#define DT      (1.f / 240.f) /* seconds in a physics step */
#define GRAVITY 9.81f

/* ---- scalars ---- */

static inline float absf(float a)
{
    return a < 0 ? -a : a;
}

static inline float minf(float a, float b)
{
    return a < b ? a : b;
}

static inline float maxf(float a, float b)
{
    return a > b ? a : b;
}

static inline float clampf(float a, float low, float high)
{
    return a < low ? low : a > high ? high : a;
}

static inline float root(float a)
{
    return __builtin_sqrtf(a);
}

/* Takes x to [-PI/2, PI/2] and evaluates a polynomial there. */
static inline float sine(float x)
{
    int halfTurns = (int)(x / PI + (x < 0 ? -.5f : .5f));
    x -= halfTurns * PI;
    float s = x * x;
    float r = x * (1 + s * (-.16666667f + s * (.0083333310f + s * (-.00019840874f + s * 2.7525562e-6f))));
    return halfTurns & 1 ? -r : r;
}

static inline float cosine(float x)
{
    return sine(x + PI * .5f);
}

static inline float arctan2(float y, float x)
{
    float a = absf(x), b = absf(y);
    float t = minf(a, b) / maxf(maxf(a, b), 1e-9f);
    float s = t * t;
    float r = ((-.0464964749f * s + .15931422f) * s - .327622764f) * s * t + t;
    if (b > a) r = PI * .5f - r;
    if (x < 0) r = PI - r;
    return y < 0 ? -r : r;
}

static inline float smoothstep(float a, float b, float x)
{
    x = clampf((x - a) / (b - a), 0, 1);
    return x * x * (3 - 2 * x);
}

static inline float lerp(float a, float b, float t)
{
    return a + (b - a) * t;
}

/* ---- vectors ---- */

static inline Vec3 vec3(float x, float y, float z)
{
    Vec3 r = {x, y, z};
    return r;
}

static inline Vec3 add(Vec3 a, Vec3 b)
{
    return vec3(a.x + b.x, a.y + b.y, a.z + b.z);
}

static inline Vec3 sub(Vec3 a, Vec3 b)
{
    return vec3(a.x - b.x, a.y - b.y, a.z - b.z);
}

static inline Vec3 scale(Vec3 a, float s)
{
    return vec3(a.x * s, a.y * s, a.z * s);
}

static inline float dot(Vec3 a, Vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static inline Vec3 cross(Vec3 a, Vec3 b)
{
    return vec3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

static inline float length(Vec3 a)
{
    return root(dot(a, a));
}

/* Straight up when there is no direction to keep. */
static inline Vec3 normalize(Vec3 a)
{
    float l = length(a);
    return l > 1e-6f ? scale(a, 1 / l) : vec3(0, 1, 0);
}

static inline Vec3 lerp3(Vec3 a, Vec3 b, float t)
{
    return add(a, scale(sub(b, a), t));
}

/* From the axes of a body that faces yaw to those of the world, and back. yaw 0 looks along +z. */
static inline Vec3 yaw_to_world(Vec3 v, float yaw)
{
    float c = cosine(yaw), s = sine(yaw);
    return vec3(c * v.x + s * v.z, v.y, -s * v.x + c * v.z);
}

static inline Vec3 yaw_to_local(Vec3 v, float yaw)
{
    float c = cosine(yaw), s = sine(yaw);
    return vec3(c * v.x - s * v.z, v.y, s * v.x + c * v.z);
}

/* ---- matrices ---- */

static inline Mat4 mat_mul(const Mat4 *a, const Mat4 *b)
{
    Mat4 o;
    for (int c = 0; c < 4; c++)
        for (int r = 0; r < 4; r++)
            o.m[c * 4 + r] = a->m[r] * b->m[c * 4] + a->m[4 + r] * b->m[c * 4 + 1] + a->m[8 + r] * b->m[c * 4 + 2] +
                             a->m[12 + r] * b->m[c * 4 + 3];
    return o;
}

static inline Vec3 mat_point(const Mat4 *m, Vec3 p)
{
    const float *a = m->m;
    return vec3(a[0] * p.x + a[4] * p.y + a[8] * p.z + a[12], a[1] * p.x + a[5] * p.y + a[9] * p.z + a[13],
                a[2] * p.x + a[6] * p.y + a[10] * p.z + a[14]);
}

static inline Vec3 mat_dir(const Mat4 *m, Vec3 p)
{
    const float *a = m->m;
    return vec3(a[0] * p.x + a[4] * p.y + a[8] * p.z, a[1] * p.x + a[5] * p.y + a[9] * p.z,
                a[2] * p.x + a[6] * p.y + a[10] * p.z);
}

static inline Mat4 mat_axes(Vec3 x, Vec3 y, Vec3 z, Vec3 origin)
{
    Mat4 r = {{x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, origin.x, origin.y, origin.z, 1}};
    return r;
}

/* Moves m so that it takes the point `from` to the point `to`. */
static inline void mat_pin(Mat4 *m, Vec3 from, Vec3 to)
{
    Vec3 origin = sub(to, mat_dir(m, from));
    m->m[12]    = origin.x;
    m->m[13]    = origin.y;
    m->m[14]    = origin.z;
}

/* Turns around a point, yaw * roll * pitch, and then moves. */
static inline Mat4 mat_turn(Vec3 center, float pitch, float yaw, float roll, Vec3 move)
{
    float cp = cosine(pitch), sp = sine(pitch);
    float cy = cosine(yaw), sy = sine(yaw);
    float cr = cosine(roll), sr = sine(roll);
    Mat4 x = {{1, 0, 0, 0, 0, cp, sp, 0, 0, -sp, cp, 0, 0, 0, 0, 1}};
    Mat4 y = {{cy, 0, -sy, 0, 0, 1, 0, 0, sy, 0, cy, 0, 0, 0, 0, 1}};
    Mat4 z = {{cr, sr, 0, 0, -sr, cr, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
    Mat4 r = mat_mul(&y, &z);
    r      = mat_mul(&r, &x);
    mat_pin(&r, center, add(center, move));
    return r;
}
#endif
