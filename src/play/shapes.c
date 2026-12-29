/* shapes.c: small pieces of geometry made on the spot. */
#include "internal.h"
#include <math.h>

FkVertex *shape_triangle(FkVertex *o, Vec3 a, Vec3 b, Vec3 c, unsigned color)
{
    *o++ = (FkVertex){a.x, a.y, a.z, color, 0, 0};
    *o++ = (FkVertex){b.x, b.y, b.z, color, 0, 0};
    *o++ = (FkVertex){c.x, c.y, c.z, color, 0, 0};
    return o;
}

FkVertex *shape_quad(FkVertex *o, Vec3 a, Vec3 b, Vec3 c, Vec3 d, unsigned color_ab, unsigned color_cd)
{
    const Vec3 corners[6]    = {a, b, c, a, c, d};
    const unsigned colors[6] = {color_ab, color_ab, color_cd, color_ab, color_cd, color_cd};
    for (int i = 0; i < 6; i++)
        *o++ = (FkVertex){corners[i].x, corners[i].y, corners[i].z, colors[i], 0, 0};
    return o;
}

FkVertex *shape_ring(FkVertex *o, Vec3 centre, float inner, float outer, unsigned color, float turn, int dashed)
{
    enum { SEGMENTS = 24 };
    const float STEP   = .2618f; /* a full turn / SEGMENTS */
    const float HEIGHT = .025f;  /* clear of the grass */
    for (int i = 0; i < SEGMENTS; i++) {
        if (dashed && i % 6 > 3) continue;
        float a = turn + i * STEP, b = a + STEP;
        float sin_a = sinf(a), cos_a = cosf(a), sin_b = sinf(b), cos_b = cosf(b);
        Vec3 corners[4] = {{centre.x + sin_a * inner, HEIGHT, centre.z + cos_a * inner},
                           {centre.x + sin_a * outer, HEIGHT, centre.z + cos_a * outer},
                           {centre.x + sin_b * outer, HEIGHT, centre.z + cos_b * outer},
                           {centre.x + sin_b * inner, HEIGHT, centre.z + cos_b * inner}};
        o               = shape_quad(o, corners[0], corners[1], corners[2], corners[3], color, color);
    }
    return o;
}

unsigned shade(unsigned color, float k)
{
    unsigned shaded = 0x80000000u;
    for (int shift = 0; shift < 24; shift += 8) {
        int channel = (color >> shift & 255) * k;
        shaded |= (unsigned)(channel > 255 ? 255 : channel) << shift;
    }
    return shaded;
}
