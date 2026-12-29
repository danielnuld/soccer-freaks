/* loose_shirt.c: the shirt of the scorer who takes it off. The mesh of the worn shirt moves like cloth: the hem rides
   up with the hands and bunches, goes over the head as a tube, gathers in front and snaps open with the number towards
   the camera. Each vertex runs on its own time, by its height. The times follow the keys of the celebration clip. */
#include "../data/models.h"
#include "internal.h"
#include <math.h>

#define HEM_HEIGHT   .945f /* metres, of the shirt as it is worn */
#define OUTLINE_SIZE .011f
#define OFF_TIME     1.80f /* no vertex is on the body any more */

/* The mesh: x, y, z, weight of the first bone, first bone, second bone. */
typedef const float RestVertex[6];
/* Vertex, texture (the cloth first and then the patch with the number), s, t. Three per triangle. */
typedef const float Corner[4];

/* How the scorer holds the shirt on this frame. */
typedef struct {
    float t; /* seconds of celebration */
    const Mat4 *bones;
    Vec3 between_hands;
    Vec3 hand_to_hand; /* from right to left, one metre long */
    Vec3 front;        /* level, square to hand_to_hand */
    Vec3 body_x, body_z;
    Vec3 neck;  /* where the tube starts */
    float hem;  /* height it has reached */
    float lift; /* 0..1, how far up it is */
} Hold;

/* A vertex and what sets it apart from the others. */
typedef struct {
    Vec3 rest;
    int bone_a, bone_b;
    float weight;
    float down;    /* 0 at the collar, 1 at the hem */
    float radius;  /* from the axis of the body */
    float sleeve;  /* 0 body, 1 sleeve */
    float crumple; /* -1..1, a fixed pattern */
} ClothPoint;

static const Vec3 UP = {0, 1, 0};
static Vec3 position[PRE_NV], normal[PRE_NV];
static FkVertex vertices[(PRE_NE + 2) * 3];

static Hold hold_shirt(const Mat4 *bones, float t)
{
    Hold hold        = {.t = t, .bones = bones};
    const Mat4 *body = bones + BONE_CHEST;
    Vec3 left        = palm_point(bones + BONE_HAND_L, 1);
    Vec3 right       = palm_point(bones + BONE_HAND_R, -1);
    Vec3 axis        = sub(left, right);
    float l          = length(axis) + .001f;
    axis             = vec3(axis.x / l, axis.y / l, axis.z / l);
    float level      = sqrtf(axis.x * axis.x + axis.z * axis.z) + .001f;

    hold.between_hands = lerp3(left, right, .5f);
    hold.hand_to_hand  = axis;
    hold.front         = vec3(-axis.z / level, 0, axis.x / level);
    hold.body_x        = mat_dir(body, vec3(1, 0, 0));
    hold.body_z        = mat_dir(body, vec3(0, 0, 1));
    hold.neck =
        lerp3(mat_point(body, vec3(0, 1.50f, 0)), along(hold.between_hands, UP, -.10f), smoothstep(1.42f, 1.72f, t));
    hold.hem  = HEM_HEIGHT + .37f * smoothstep(.90f, 1.22f, t);
    hold.lift = smoothstep(.90f, 1.14f, t);
    return hold;
}

static ClothPoint cloth_point(const float *v)
{
    Vec3 p = vec3(v[0], v[1], v[2]);
    return (ClothPoint){.rest    = p,
                        .bone_a  = (int)v[4],
                        .bone_b  = (int)v[5],
                        .weight  = v[3],
                        .down    = clampf((1.53f - p.y) / .58f, 0, 1),
                        .radius  = sqrtf(p.x * p.x + p.z * p.z) + .001f,
                        .sleeve  = smoothstep(.17f, .27f, fabsf(p.x)),
                        .crumple = sinf(p.x * 31 + p.z * 23 + p.y * 9)};
}

/* ---- the four shapes it goes through ---- */

/* On the body: the hem goes up and what it passes bunches. */
static Vec3 worn(const Hold *hold, const ClothPoint *c)
{
    float bunch_top = hold->hem + .10f, bunched = 0;
    Vec3 p = c->rest;
    if (p.y < bunch_top && c->sleeve < .5f) {
        p.y     = hold->hem + (p.y - HEM_HEIGHT) * (bunch_top - hold->hem) / (bunch_top - HEM_HEIGHT);
        bunched = hold->lift * (1 - (p.y - hold->hem) / .10f);
    }
    float puff = .012f + hold->lift * .010f + bunched * (.030f + .014f * c->crumple);
    p.x += c->rest.x / c->radius * puff;
    p.z += c->rest.z / c->radius * puff;
    Vec3 skinned = lerp3(mat_point(hold->bones + c->bone_a, p), mat_point(hold->bones + c->bone_b, p), c->weight);
    Vec3 rigid   = mat_point(hold->bones + BONE_CHEST, p);
    return lerp3(skinned, rigid, hold->lift * (1 - c->sleeve) * c->down);
}

/* Over the head: a tube from the neck to the hands. */
static Vec3 as_tube(const Hold *hold, const ClothPoint *c)
{
    float radius = .165f + .018f * c->crumple;
    Vec3 p       = lerp3(hold->neck, hold->between_hands, c->down);
    p            = along(p, hold->body_x, c->rest.x / c->radius * radius * (1 + c->sleeve * .8f));
    return along(p, hold->body_z, c->rest.z / c->radius * radius * .95f);
}

/* A bundle between the hands. */
static Vec3 gathered(const Hold *hold, const ClothPoint *c)
{
    Vec3 rest = c->rest;
    Vec3 p    = along(hold->between_hands, hold->hand_to_hand, -rest.x * .55f);
    p         = along(p, UP, -.05f - (c->down - .5f) * .15f + .025f * c->crumple);
    return along(p, hold->front, .02f - rest.z * .5f + .035f * sinf(rest.y * 40 + rest.x * 17));
}

/* Hanging from the hands: it swings when it snaps open, and then ripples. */
static Vec3 hanging(const Hold *hold, const ClothPoint *c)
{
    Vec3 rest     = c->rest;
    float since   = hold->t - 2.06f - .16f * c->down;
    float swing   = since > 0 ? 1.5f * expf(-3.6f * since) * cosf(8.5f * since) : 1.5f;
    float drop    = 1.50f - rest.y;
    float ripple  = .030f * sinf(view_time * 5.5f + c->down * 5 + rest.x * 7) + .012f * c->crumple;
    float forward = drop * sinf(swing) * .8f + ripple * (.25f + c->down) - rest.z * .30f;
    float height  = .05f - drop * cosf(swing) - .05f * cosf(rest.x * 5) * (1 - c->down);
    Vec3 p        = along(hold->between_hands, hold->hand_to_hand, -rest.x * 1.22f);
    return along(along(p, UP, height), hold->front, forward);
}

static Vec3 cloth_position(const Hold *hold, const ClothPoint *c)
{
    float t = hold->t, late = (1 - c->down) * .22f, sleeve_late = c->sleeve * .10f;
    Vec3 p;
    if (t < OFF_TIME) {
        p          = worn(hold, c);
        float tube = smoothstep(1.20f + late + sleeve_late, 1.40f + late + sleeve_late, t);
        if (tube > 0) p = lerp3(p, as_tube(hold, c), tube);
        float gather = smoothstep(1.58f + .07f * c->down, OFF_TIME, t);
        if (gather > 0) p = lerp3(p, gathered(hold, c), gather);
    } else {
        p = gathered(hold, c);
    }
    float open = smoothstep(2.02f + .06f * c->down, 2.16f + .08f * c->down, t);
    return open > 0 ? lerp3(p, hanging(hold, c), open) : p;
}

/* ---- drawing ---- */

static void compute_normals(Corner *corners)
{
    for (int i = 0; i < PRE_NV; i++)
        normal[i] = vec3(0, 0, 0);
    for (int e = 0; e < PRE_NE; e += 3) {
        int a = (int)corners[e][0], b = (int)corners[e + 1][0], c = (int)corners[e + 2][0];
        Vec3 face = cross(sub(position[b], position[a]), sub(position[c], position[a]));
        normal[a] = add(normal[a], face);
        normal[b] = add(normal[b], face);
        normal[c] = add(normal[c], face);
    }
    for (int i = 0; i < PRE_NV; i++)
        normal[i] = unit(normal[i]);
}

/* Above 0 when the triangle faces the camera. */
static float facing(Vec3 a, Vec3 b, Vec3 c)
{
    return dot(cross(sub(b, a), sub(c, a)), sub(camera.eye, a));
}

#define PLAIN 0x80808080u /* the colours of the texture as they are: the light is painted on it */

static void draw_cloth(Corner *corners)
{
    FkVertex *o     = vertices;
    int cloth_count = 0; /* triangles before the patch with the number */
    for (int e = 0; e < PRE_NE; e += 3) {
        if (e && corners[e][1] != corners[e - 1][1]) cloth_count = e / 3;
        for (int k = 0; k < 3; k++) {
            const float *corner = corners[e + k];
            int i               = (int)corner[0];
            Vec3 p              = position[i];
            *o++                = (FkVertex){p.x, p.y, p.z, PLAIN, corner[2], corner[3]};
        }
    }
    render_loose_shirt(vertices, cloth_count, PRE_NE / 3 - cloth_count);
}

/* The back faces of a slightly larger shirt. */
static void draw_outline(Corner *corners)
{
    FkVertex *o = vertices;
    for (int e = 0; e < PRE_NE; e += 3) {
        Vec3 p[3];
        for (int k = 0; k < 3; k++) {
            int i = (int)corners[e + k][0];
            p[k]  = along(position[i], normal[i], OUTLINE_SIZE);
        }
        if (facing(p[0], p[1], p[2]) < 0) o = shape_triangle(o, p[0], p[1], p[2], INK);
    }
    fk_draw_triangles(vertices, (o - vertices) / 3, NO_TEXTURE, FK_OPAQUE);
}

void draw_loose_shirt(void)
{
    const MatchState *state;
    const PlayerView *scorer = celebrating_scorer(&state);
    if (shirtless < 0 || !scorer || !scorer->bones) return;
    RestVertex *rest = (RestVertex *)PRE_P;
    Corner *corners  = (Corner *)PRE_T;
    Hold hold        = hold_shirt(scorer->bones, state->celebrationTime);
    for (int i = 0; i < PRE_NV; i++) {
        ClothPoint point = cloth_point(rest[i]);
        position[i]      = cloth_position(&hold, &point);
    }
    compute_normals(corners);
    draw_cloth(corners);
    draw_outline(corners);
}
