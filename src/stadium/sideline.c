/* sideline.c: the people around the pitch, the glow of the floodlights and the flashes of the cameras. */
#include "../data/stadium_data.h"
#include "internal.h"
#include <math.h>

/* ---- people around the pitch ---- */

enum { BALL_BOY, PHOTOGRAPHER, BENCH_A, BENCH_B };
enum { STANDING, SEATED, COACH };

typedef struct {
    float x, z;
    u8 kind, posture;
} Bystander;

static const Bystander BYSTANDERS[] = {
    {23.6f, 8, BALL_BOY, STANDING},
    {23.6f, 56, BALL_BOY, STANDING},
    {-23.6f, 14, BALL_BOY, STANDING},
    {-23.6f, 50, BALL_BOY, STANDING},
    {11.6f, -3.9f, BALL_BOY, STANDING},
    {-11.6f, 67.9f, BALL_BOY, STANDING},
    {-9.8f, -3.9f, PHOTOGRAPHER, STANDING},
    {-11.2f, -4, PHOTOGRAPHER, STANDING},
    {14, -3.9f, PHOTOGRAPHER, STANDING},
    {15.6f, -4, PHOTOGRAPHER, STANDING},
    {-16, -4, PHOTOGRAPHER, STANDING},
    {9.8f, 67.9f, PHOTOGRAPHER, STANDING},
    {11.4f, 68, PHOTOGRAPHER, STANDING},
    {-14, 67.9f, PHOTOGRAPHER, STANDING},
    {-15.6f, 68, PHOTOGRAPHER, STANDING},
    {17, 68, PHOTOGRAPHER, STANDING},
    {25.7f, 21.4f, BENCH_A, SEATED},
    {25.7f, 22.9f, BENCH_A, SEATED},
    {25.7f, 24.4f, BENCH_A, SEATED},
    {25.7f, 25.9f, BENCH_A, SEATED},
    {25.7f, 37.4f, BENCH_B, SEATED},
    {25.7f, 38.9f, BENCH_B, SEATED},
    {25.7f, 40.4f, BENCH_B, SEATED},
    {25.7f, 41.9f, BENCH_B, SEATED},
    {23.5f, 26, BENCH_A, COACH},
    {23.5f, 38, BENCH_B, COACH},
};
enum { BYSTANDER_COUNT = sizeof BYSTANDERS / sizeof *BYSTANDERS };

/* Not all of the ones who belong to no team care about a goal. */
static int is_happy(int i, float mood)
{
    int kind = BYSTANDERS[i].kind;
    return kind >= BENCH_A ? is_celebrating(kind - BENCH_A, mood) : mood > 1 && i % 3 != 1;
}

/* Where the feet are. */
static Vec3 bystander_position(int i, float t, int happy)
{
    const Bystander *b = &BYSTANDERS[i];
    Vec3 p             = vec3(b->x, -.08f, b->z);
    if (b->posture == COACH) p.z += 1.8f * quick_sine(t * .35f + i);
    if (b->posture == SEATED) {
        if (happy)
            p.x = 24.95f; /* off the bench */
        else
            p.y = -.62f;
    }
    if (happy) p.y += fabsf(quick_sine(t * (6 + i % 3) + i * 1.7f)) * .30f;
    return p;
}

/* A sheet of 4 x 2 drawings: each kind calm and happy. */
static FkVertex *add_bystander(FkVertex *o, Vec3 p, float x, float z, int drawing)
{
    const float TEXEL = .5f / 128, TOP = p.y + 1.95f;
    const unsigned COLOR = is_night() ? 0x80807870u : 0x80808080u;
    float s0 = (drawing & 3) * .25f + TEXEL, s1 = (drawing & 3) * .25f + .25f - TEXEL;
    float t0 = (drawing >> 2) * .5f + TEXEL, t1 = (drawing >> 2) * .5f + .5f - TEXEL;
    return add_quad(o, vertex(p.x - x, TOP, p.z - z, COLOR, s0, t0), vertex(p.x - x, p.y, p.z - z, COLOR, s0, t1),
                    vertex(p.x + x, p.y, p.z + z, COLOR, s1, t1), vertex(p.x + x, TOP, p.z + z, COLOR, s1, t0));
}

void draw_sideline_people(float t, float mood)
{
    static FkVertex vertices[BYSTANDER_COUNT * 6];
    const float HALF_WIDTH = .49f, WAIST = .9f;
    FkVertex *o = vertices;
    for (int i = 0; i < BYSTANDER_COUNT; i++) {
        int happy = is_happy(i, mood);
        Vec3 p    = bystander_position(i, t, happy);
        float x, y;
        float bench_x = BYSTANDERS[i].x;
        if (!is_near_screen(vec3(bench_x, WAIST, p.z), 60, &x, &y)) continue;
        /* level, and along whatever goes to the right on the screen: so they always face the camera */
        Projected right = project(p.x + .25f, WAIST, p.z), ahead = project(p.x, WAIST, p.z + .25f);
        if (!right.in_front || !ahead.in_front) continue;
        float dx = right.x - x, dz = ahead.x - x, l = sqrtf(dx * dx + dz * dz);
        if (l < 1 || l > 70) continue; /* against the lens */
        o = add_bystander(o, p, dx * (HALF_WIDTH / l), dz * (HALF_WIDTH / l), BYSTANDERS[i].kind * 2 + happy);
    }
    if (o > vertices) fk_draw_triangles(vertices, (o - vertices) / 3, stadium.people_texture, FK_CUTOUT);
}

/* ---- lights ---- */

static FkVertex *add_glow(FkVertex *o, Vec3 centre, float dx, float dy, float dz, unsigned color)
{
    static const AtlasArea GLOW = {A_BRILLO};
    float x0 = centre.x - dx, x1 = centre.x + dx, z0 = centre.z - dz, z1 = centre.z + dz;
    float top = centre.y + dy, bottom = centre.y - dy;
    return add_sprite(o, vec3(x0, top, z0), vec3(x0, bottom, z0), vec3(x1, bottom, z1), vec3(x1, top, z1), GLOW, color,
                      color);
}

static FkVertex *add_floodlights(FkVertex *o)
{
    static const unsigned COLORS[STADIUMS] = {0x28808080u, 0x28808080u, 0x50709080u, 0x70808080u};
    for (int i = 0; i < stadium.data->light_count; i++) {
        const Floodlight *light = &stadium.data->lights[i];
        o = add_glow(o, vec3(light->x, light->y, light->z), -light->nz * light->size * .5f, light->size / 2,
                     light->nx * light->size * .5f, COLORS[stadium.index]);
    }
    return o;
}

#define FLASH 0x80ffffffu

/* Cameras in the stands: each slot flashes somewhere else every time. */
static FkVertex *add_crowd_flashes(FkVertex *o, float t, float mood)
{
    int slots = mood > .55f ? 9 : 3;
    for (int i = 0; i < slots; i++) {
        float phase = t * 2.6f + i * .377f;
        int count   = (int)phase;
        phase -= count;
        if (phase > .28f) continue;
        const CrowdRow *row = stadium.data->crowd + scramble(count * 31 + i * 977) % stadium.data->row_count;
        float size = 1.5f - phase * 3, dx = row->x1 - row->x0, dz = row->z1 - row->z0;
        float l = size * .5f / sqrtf(dx * dx + dz * dz + .01f);
        Vec3 p  = vec3((row->x0 + row->x1) * .5f + dz * .1f, row->y + 1.1f, (row->z0 + row->z1) * .5f - dx * .1f);
        o       = add_glow(o, p, dx * l, size / 2, dz * l, FLASH);
    }
    return o;
}

static FkVertex *add_photographer_flashes(FkVertex *o, float t, float mood)
{
    const float HALF = .55f;
    for (int i = 0; i < BYSTANDER_COUNT; i++) {
        if (BYSTANDERS[i].kind != PHOTOGRAPHER) continue;
        float phase = t * (mood > 1 ? 1.7f : .45f) + i * .377f;
        int count   = (int)phase;
        phase -= count;
        Vec3 p = vec3(BYSTANDERS[i].x, 1.35f, BYSTANDERS[i].z);
        if (phase > .09f || scramble(count * 13 + i) & 1 || !project(p.x, p.y, p.z).in_front) continue;
        o = add_glow(o, p, HALF, HALF, 0, FLASH);
    }
    return o;
}

void draw_glows(float t, float mood)
{
    enum { MAX_VERTICES = 900 };
    static FkVertex vertices[MAX_VERTICES];
    FkVertex *o = add_floodlights(vertices);
    o           = add_crowd_flashes(o, t, mood);
    o           = add_photographer_flashes(o, t, mood);
    fk_draw_triangles(vertices, (o - vertices) / 3, stadium.props_texture, FK_BLEND);
}
