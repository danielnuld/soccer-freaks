/* shapes.c: quads for fk_draw_triangles, and the cheap maths of whatever moves in the stands. */
#include "../data/stadium_data.h"
#include "internal.h"
#include <math.h>

enum { SINES = 64 };
static float sines[SINES];

FkVertex vertex(float x, float y, float z, unsigned color, float s, float t)
{
    return (FkVertex){x, y, z, color, s, t};
}

FkVertex *add_quad(FkVertex *o, FkVertex a, FkVertex b, FkVertex c, FkVertex d)
{
    o[0] = a;
    o[1] = b;
    o[2] = c;
    o[3] = a;
    o[4] = c;
    o[5] = d;
    return o + 6;
}

FkVertex *add_sprite(FkVertex *o, Vec3 a, Vec3 b, Vec3 c, Vec3 d, AtlasArea area, unsigned left, unsigned right)
{
    const float TEXEL = 1 / 256.f;
    float s0 = (area.x + .5f) * TEXEL, s1 = (area.x + area.w - .5f) * TEXEL;
    float t0 = (area.y + .5f) * TEXEL, t1 = (area.y + area.h - .5f) * TEXEL;
    return add_quad(o, vertex(a.x, a.y, a.z, left, s0, t0), vertex(b.x, b.y, b.z, left, s0, t1),
                    vertex(c.x, c.y, c.z, right, s1, t1), vertex(d.x, d.y, d.z, right, s1, t0));
}

FkVertex *add_plain(FkVertex *o, Vec3 a, Vec3 b, Vec3 c, Vec3 d, unsigned color)
{
    static const AtlasArea WHITE = {A_BLANCO};
    AtlasArea middle             = {WHITE.x + 6, WHITE.y + 6, 4, 4};
    return add_sprite(o, a, b, c, d, middle, color, color);
}

unsigned grey(float k)
{
    unsigned v = clampf(k * 128, 0, 255);
    return v | v << 8 | v << 16 | 0x80000000u;
}

void quick_sine_load(void)
{
    for (int i = 0; i < SINES; i++)
        sines[i] = sinf(i * .09817477f);
}

float quick_sine(float angle)
{
    return sines[(int)(angle * 10.18592f + 65536) & (SINES - 1)];
}

unsigned scramble(unsigned x)
{
    x = (x ^ 61) ^ (x >> 16);
    x *= 9;
    x ^= x >> 4;
    x *= 0x27d4eb2d;
    return x ^ (x >> 15);
}
