/* celebration_props.c: the shape of the scorer's hands, and what he takes out to celebrate: a bread roll, or a box of
   fries and an onion ring. */
#include "internal.h"
#include <math.h>
#include <string.h>

Vec3 palm_point(const Mat4 *hand, int side)
{
    return mat_point(hand, vec3(.60f * side, .93f, .03f));
}

/* ---- hands and face ---- */

/* From that second of the celebration on. */
static const struct {
    signed char celebration;
    float t;
    unsigned char left, right;
} GESTURES[] = {{CEL_SIU, 0, HAND_FIST, HAND_FIST},
                {CEL_SIU, 1.6f, HAND_OPEN, HAND_OPEN},
                {CEL_ENZO, 1.0f, HAND_PALM, HAND_PALM},
                {CEL_CHOUCHA, 2.35f, HAND_OPEN, HAND_POINT},
                {CEL_CHOUCHA, 3.38f, HAND_FIST, HAND_PALM},
                {CEL_CHOUCHA, 5.5f, HAND_OPEN, HAND_OPEN},
                {CEL_LOTUS, 1.65f, HAND_UP, HAND_UP},
                {CEL_HUSH, .55f, HAND_FIST, HAND_POINT},
                {CEL_SKY, .7f, HAND_POINT, HAND_POINT},
                {CEL_SKY, 5.0f, HAND_OPEN, HAND_OPEN},
                {CEL_PEACE, 1.1f, HAND_PALM, HAND_PALM},
                {CEL_PEACE, 5.2f, HAND_OPEN, HAND_OPEN},
                {CEL_BREAD, .4f, HAND_OPEN, HAND_FIST},
                {CEL_RING, .7f, HAND_FIST, HAND_FIST},
                {CEL_RING, 5.75f, HAND_FIST, HAND_OPEN},
                {CEL_RING, 6.6f, HAND_FIST, HAND_FIST},
                {CEL_CHINA, .7f, HAND_FIST, HAND_FIST},
                {CEL_BINOCULARS, .9f, HAND_FIST, HAND_FIST},
                {CEL_BINOCULARS, 2.8f, HAND_PALM, HAND_POINT},
                {CEL_BINOCULARS, 4.2f, HAND_OPEN, HAND_PALM},
                {CEL_BINOCULARS, 4.75f, HAND_OPEN, HAND_OPEN},
                {CEL_SNIPER, 1.45f, HAND_POINT, HAND_FIST},
                {CEL_SNIPER, 5.1f, HAND_OPEN, HAND_POINT},
                {CEL_SNIPER, 6.3f, HAND_OPEN, HAND_OPEN}};

/* The scorer keeps a straight face in these. */
static const unsigned SERIOUS = 1 << CEL_LOTUS | 1 << CEL_HUSH | 1 << CEL_CHOUCHA | 1 << CEL_PEACE | 1 << CEL_BREAD |
                                1 << CEL_BINOCULARS | 1 << CEL_SNIPER;

void set_hands_and_faces(void)
{
    const MatchState *state;
    memset(render_hands, 0, sizeof render_hands);
    if (!celebrating_scorer(&state)) return;
    int scorer = state->lead;
    for (unsigned i = 0; i < sizeof GESTURES / sizeof *GESTURES; i++) {
        if (GESTURES[i].celebration != state->celebration || state->celebrationTime < GESTURES[i].t) continue;
        render_hands[scorer][0] = GESTURES[i].left;
        render_hands[scorer][1] = GESTURES[i].right;
    }
    if (SERIOUS >> state->celebration & 1) render_happy &= ~(1u << scorer);
}

/* The bones of the scorer, or NULL when he is not doing this celebration. */
static const Mat4 *scorer_bones(int celebration, float *t)
{
    const MatchState *state;
    const PlayerView *scorer = celebrating_scorer(&state);
    if (!scorer || state->celebration != celebration) return NULL;
    *t = state->celebrationTime;
    return scorer->bones;
}

static int faces_camera(Vec3 point, Vec3 normal)
{
    return dot(normal, sub(camera.eye, point)) > 0;
}

/* Everything here is drawn twice: the front faces with their color, and the back faces, larger, as the outline. */
static int is_shown(Vec3 point, Vec3 normal, int outline)
{
    return faces_camera(point, normal) != outline;
}

/* ---- box of fries ---- */

/* A box with a square base that opens upwards. */
typedef struct {
    Vec3 base, x, y, z;
    float half_base, half_top, height;
} Box;

static FkVertex *add_box(FkVertex *o, const Box *box, float grow, unsigned color)
{
    static const u8 FACES[6][4] = {{0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}, {4, 5, 6, 7}, {3, 2, 1, 0}};
    Vec3 p[8], middle = vec3(0, 0, 0);
    for (int k = 0; k < 8; k++) {
        int is_top = k & 4, corner = k & 3;
        float half = (is_top ? box->half_top : box->half_base) + grow;
        float x    = corner == 0 || corner == 3 ? -half : half;
        float z    = corner < 2 ? -half * .7f : half * .7f;
        p[k]       = along(along(along(box->base, box->x, x), box->z, z), box->y, is_top ? box->height + grow : -grow);
    }
    for (int k = 0; k < 8; k++)
        middle = along(middle, p[k], .125f);
    for (int f = 0; f < 6; f++) {
        Vec3 a = p[FACES[f][0]], b = p[FACES[f][1]], c = p[FACES[f][2]], d = p[FACES[f][3]];
        Vec3 outwards = sub(lerp3(a, c, .5f), middle);
        if (!is_shown(a, outwards, grow > 0)) continue;
        unsigned face_color = f & 1 && grow == 0 ? shade(color, .78f) : color;
        o                   = shape_quad(o, a, b, c, d, face_color, face_color);
    }
    return o;
}

static FkVertex *add_inked_box(FkVertex *o, const Box *box, float ink_width, unsigned color)
{
    o = add_box(o, box, ink_width, INK);
    return add_box(o, box, 0, color);
}

#define BOX_DROP_TIME 6.15f /* seconds of celebration */

static FkVertex *add_fries(FkVertex *o, const Mat4 *bones, float t)
{
    static Vec3 released;
    Vec3 x = mat_dir(bones + BONE_CHEST, vec3(1, 0, 0)), y = vec3(0, 1, 0);
    Vec3 z    = mat_dir(bones + BONE_CHEST, vec3(0, 0, 1));
    Vec3 base = along(palm_point(bones + BONE_HAND_L, 1), y, .015f);
    float q   = t - BOX_DROP_TIME;
    if (q < 0)
        released = base;
    else
        base = along(along(released, y, .8f * q - 4.9f * q * q), z, .5f * q);
    if (base.y <= .02f) return o;
    Box box = {base, x, y, z, .055f, .085f, .10f};
    o       = add_inked_box(o, &box, .009f, 0x802424d8u);
    for (int k = 0; k < 9; k++) {
        int column = k % 3 - 1, row = k / 3 - 1;
        Vec3 foot = along(along(along(base, x, column * .042f), z, row * .030f), y, .07f);
        Vec3 lean = vec3(column * .25f + .08f * sinf(k * 5.f), 1, row * .2f);
        Box fry   = {foot, x, lean, z, .013f, .013f, .075f + .02f * sinf(k * 3.f)};
        o         = add_inked_box(o, &fry, .006f, 0x8048c8f8u);
    }
    return o;
}

/* ---- onion ring ---- */

#define RING_SHOW_TIME  1.95f
#define RING_THROW_TIME 5.72f
#define RING_GONE_TIME  6.9f
#define RING_RADIUS     .078f
#define RING_THICKNESS  .027f /* radius of the tube */

/* In the right hand, and then through the air. */
static Vec3 onion_ring_centre(const Mat4 *bones, float t)
{
    static Vec3 released, speed;
    Vec3 y = vec3(0, 1, 0), centre = along(palm_point(bones + BONE_HAND_R, -1), y, .115f);
    if (t < RING_THROW_TIME) {
        Vec3 x = mat_dir(bones + BONE_CHEST, vec3(1, 0, 0)), z = mat_dir(bones + BONE_CHEST, vec3(0, 0, 1));
        released = centre;
        speed    = along(along(vec3(0, 3.6f, 0), z, -2.6f), x, -1.2f);
        return centre;
    }
    float q = t - RING_THROW_TIME;
    return along(along(released, speed, q), y, -4.9f * q * q);
}

static unsigned batter_color(float height)
{
    if (height > .25f) return 0x8068c4f4u;
    return height > -.4f ? 0x803c98e0u : 0x802a6cb0u;
}

/* A doughnut seen from the front. */
static FkVertex *add_onion_ring(FkVertex *o, Vec3 centre, int outline)
{
    enum { AROUND = 12, ACROSS = 6 };
    Vec3 y = vec3(0, 1, 0), view = sub(camera.eye, centre);
    float l   = sqrtf(view.x * view.x + view.z * view.z) + .001f;
    Vec3 side = vec3(-view.z / l, 0, view.x / l), front = vec3(view.x / l, 0, view.z / l);
    float thick = RING_THICKNESS + outline * .009f;
    for (int i = 0; i < AROUND * ACROSS; i++) {
        Vec3 p[4], n[4];
        for (int k = 0; k < 4; k++) {
            float a = (i / ACROSS + (k == 1 || k == 2)) * .5236f, b = (i % ACROSS + (k > 1)) * 1.0472f;
            Vec3 spoke = along(vec3(side.x * cosf(a), 0, side.z * cosf(a)), y, sinf(a));
            n[k]       = along(scale(spoke, cosf(b)), front, sinf(b));
            p[k]       = along(along(centre, spoke, RING_RADIUS), n[k], thick);
        }
        Vec3 normal = lerp3(n[0], n[2], .5f);
        if (!is_shown(p[0], normal, outline)) continue;
        unsigned color = outline ? INK : batter_color(normal.y);
        o              = shape_quad(o, p[0], p[1], p[2], p[3], color, color);
    }
    return o;
}

void draw_fries(void)
{
    static FkVertex vertices[3600];
    float t;
    const Mat4 *bones = scorer_bones(CEL_RING, &t);
    if (!bones || t < .62f || t > 7.f) return;
    FkVertex *o = add_fries(vertices, bones, t);
    if (t > RING_SHOW_TIME && t < RING_GONE_TIME) {
        Vec3 centre = onion_ring_centre(bones, t);
        o           = add_onion_ring(o, centre, 0);
        o           = add_onion_ring(o, centre, 1);
    }
    fk_draw_triangles(vertices, (o - vertices) / 3, NO_TEXTURE, FK_OPAQUE);
}

/* ---- bread ---- */

enum { BREAD_RINGS = 6, BREAD_SIDES = 8 };
#define BREAD_SHOW_TIME .5f
#define BREAD_BITE_TIME 2.75f

/* An ellipsoid: its centre and its three half axes. */
typedef struct {
    Vec3 centre, axis, up, side;
    float length;
} Bread;

static Vec3 bread_point(const Bread *bread, int ring, int step, float grow)
{
    float a = ring * .5236f, b = step * .7854f, s = sinf(a);
    Vec3 p = along(bread->centre, bread->axis, cosf(a) * (bread->length + grow));
    p      = along(p, bread->up, s * cosf(b) * (.036f + grow));
    return along(p, bread->side, s * sinf(b) * (.030f + grow));
}

static unsigned crust_color(int step, float height)
{
    if (step == 1 || step == 2) return 0x805a96d2u;
    return height > -.005f ? 0x80468cd0u : 0x80305f9cu;
}

static FkVertex *add_bread(FkVertex *o, const Bread *bread, int outline)
{
    float grow = outline ? .008f : 0;
    for (int i = 0; i < BREAD_RINGS * BREAD_SIDES; i++) {
        int ring = i / BREAD_SIDES, step = i % BREAD_SIDES;
        Vec3 p[4] = {bread_point(bread, ring, step, grow), bread_point(bread, ring, step + 1, grow),
                     bread_point(bread, ring + 1, step + 1, grow), bread_point(bread, ring + 1, step, grow)};
        /* the first two corners of the first ring are the same point */
        Vec3 u = sub(ring ? p[1] : p[2], p[0]), v = sub(ring ? p[2] : p[3], p[0]);
        Vec3 normal   = cross(u, v);
        Vec3 outwards = vec3((p[0].x + p[2].x) / 2 - bread->centre.x, (p[0].y + p[2].y) / 2 - bread->centre.y,
                             (p[0].z + p[2].z) / 2 - bread->centre.z);
        if (dot(normal, outwards) < 0) normal = scale(normal, -1);
        if (!is_shown(p[0], normal, outline)) continue;
        unsigned color = outline ? INK : crust_color(step, outwards.y);
        o              = shape_quad(o, p[0], p[1], p[2], p[3], color, color);
    }
    return o;
}

/* A roll in the right hand. After the bite it is shorter. */
void draw_bread(void)
{
    static FkVertex vertices[2 * BREAD_RINGS * BREAD_SIDES * 6];
    float t;
    const Mat4 *bones = scorer_bones(CEL_BREAD, &t);
    if (!bones || t < BREAD_SHOW_TIME) return;
    const Mat4 *hand = bones + BONE_HAND_R;
    Bread bread      = {.centre = along(palm_point(hand, -1), mat_dir(hand, vec3(-.55f, -.35f, .75f)), .055f),
                        .axis   = mat_dir(hand, vec3(0, 0, 1)),
                        .up     = mat_dir(hand, vec3(.7f, .7f, 0)),
                        .side   = mat_dir(hand, vec3(-.7f, .7f, 0)),
                        .length = t > BREAD_BITE_TIME ? .050f : .080f};
    FkVertex *o      = add_bread(vertices, &bread, 0);
    o                = add_bread(o, &bread, 1);
    fk_draw_triangles(vertices, (o - vertices) / 3, NO_TEXTURE, FK_OPAQUE);
}
