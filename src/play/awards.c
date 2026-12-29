/* awards.c: the podium, the cup, the medals and the confetti of the champions, and the card of the referee. All of it
   is made of plain triangles with an ink outline. */
#include "../mod.h"
#include "internal.h"
#include <math.h>

#define PODIUM_CENTRE_X 9.f
#define PODIUM_CENTRE_Z 32.f
#define PODIUM_HEIGHT   .45f
#define DARK_INK        0x26121cu
#define GOLD            0x1fd2ff
#define FULL_TURN       6.2831853f

enum { MAX_VERTICES = 9000 };
enum { ACT_HUG, ACT_MEDALS, ACT_CUP }; /* values of match_champion_act */

static FkVertex vertices[MAX_VERTICES];
static int vertex_count;

static void triangle(Vec3 a, Vec3 b, Vec3 c, unsigned color_a, unsigned color_b, unsigned color_c)
{
    if (vertex_count > MAX_VERTICES - 3) return;
    FkVertex *o = vertices + vertex_count;
    o[0]        = (FkVertex){a.x, a.y, a.z, color_a, 0, 0};
    o[1]        = (FkVertex){b.x, b.y, b.z, color_b, 0, 0};
    o[2]        = (FkVertex){c.x, c.y, c.z, color_c, 0, 0};
    vertex_count += 3;
}

static void quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, unsigned color)
{
    triangle(a, b, c, color, color, color);
    triangle(a, c, d, color, color, color);
}

static void flush(void)
{
    if (vertex_count) fk_draw_triangles(vertices, vertex_count / 3, NO_TEXTURE, FK_OPAQUE);
    vertex_count = 0;
}

/* ---- podium ---- */

/* The camera is always on the side of negative x: the back and the bottom are never seen. */
static void block(Vec3 a, Vec3 b, unsigned top, unsigned side)
{
    quad(vec3(a.x, b.y, a.z), vec3(b.x, b.y, a.z), vec3(b.x, b.y, b.z), vec3(a.x, b.y, b.z), top);
    quad(vec3(a.x, a.y, a.z), vec3(a.x, b.y, a.z), vec3(a.x, b.y, b.z), vec3(a.x, a.y, b.z), side);
    quad(vec3(a.x, a.y, a.z), vec3(b.x, a.y, a.z), vec3(b.x, b.y, a.z), vec3(a.x, b.y, a.z), side);
    quad(vec3(a.x, a.y, b.z), vec3(b.x, a.y, b.z), vec3(b.x, b.y, b.z), vec3(a.x, b.y, b.z), side);
}

static void ink_line(Vec3 a, Vec3 b)
{
    const float HALF = .025f, FRONT = .012f;
    quad(vec3(a.x - FRONT, a.y - HALF, a.z), vec3(a.x - FRONT, a.y + HALF, a.z), vec3(b.x - FRONT, b.y + HALF, b.z),
         vec3(b.x - FRONT, b.y - HALF, b.z), shade(DARK_INK, 1));
}

static const float FRONT_X = PODIUM_CENTRE_X - 1.75f, BACK_X = PODIUM_CENTRE_X + 1.3f;
static const float LEFT_Z = PODIUM_CENTRE_Z - 4.1f, RIGHT_Z = PODIUM_CENTRE_Z + 4.1f;

static void add_stage(const unsigned colors[3])
{
    enum { STRIPES = 14 };
    const float TOP = PODIUM_HEIGHT, CARPET_Y = TOP - .006f, STEP_X = FRONT_X - .5f, STRIPE_X = FRONT_X - .006f;
    block(vec3(FRONT_X, -.1f, LEFT_Z), vec3(BACK_X, TOP - .012f, RIGHT_Z), shade(0xe8f2f6, 1), shade(colors[0], .8f));
    quad(vec3(FRONT_X + .15f, CARPET_Y, LEFT_Z + .2f), vec3(BACK_X - .1f, CARPET_Y, LEFT_Z + .2f),
         vec3(BACK_X - .1f, CARPET_Y, RIGHT_Z - .2f), vec3(FRONT_X + .15f, CARPET_Y, RIGHT_Z - .2f),
         shade(0x2a2ad0, 1));
    block(vec3(STEP_X, -.1f, LEFT_Z + 1.6f), vec3(FRONT_X, TOP * .5f, RIGHT_Z - 1.6f), shade(0xd8e4ea, 1),
          shade(colors[0], .62f));
    for (int i = 1; i < STRIPES; i += 2) {
        float a = LEFT_Z + i * (RIGHT_Z - LEFT_Z) / STRIPES, b = a + (RIGHT_Z - LEFT_Z) / STRIPES;
        quad(vec3(STRIPE_X, .06f, a), vec3(STRIPE_X, TOP - .1f, a + .18f), vec3(STRIPE_X, TOP - .1f, b + .18f - .3f),
             vec3(STRIPE_X, .06f, b - .3f), shade(colors[2], 1));
    }
    ink_line(vec3(FRONT_X, TOP, LEFT_Z), vec3(FRONT_X, TOP, RIGHT_Z));
    ink_line(vec3(STEP_X, TOP * .5f, LEFT_Z + 1.6f), vec3(STEP_X, TOP * .5f, RIGHT_Z - 1.6f));
    ink_line(vec3(FRONT_X, 0, LEFT_Z), vec3(FRONT_X, 0, RIGHT_Z));
}

/* The wall behind, with diamonds in the colors of the champion. */
static void add_backdrop(const unsigned colors[3])
{
    enum { ROWS = 4, COLUMNS = 12 };
    const float BOTTOM = PODIUM_HEIGHT, TOP = 3.05f, FRONT = BACK_X - .01f, SIZE = .2f;
    block(vec3(BACK_X, BOTTOM, LEFT_Z), vec3(BACK_X + .15f, TOP, RIGHT_Z), shade(colors[0], .5f),
          shade(colors[0], .62f));
    for (int row = 0; row < ROWS; row++)
        for (int column = 0; column < COLUMNS; column++) {
            float z = LEFT_Z + .35f + column * .68f + (row & 1) * .34f, y = BOTTOM + .38f + row * .62f;
            if (z > RIGHT_Z - .25f) continue;
            unsigned color = (row + column) % 3 ? shade(colors[2], .82f) : shade(GOLD, .95f);
            quad(vec3(FRONT, y + SIZE, z), vec3(FRONT, y, z + SIZE), vec3(FRONT, y - SIZE, z), vec3(FRONT, y, z - SIZE),
                 color);
        }
    ink_line(vec3(BACK_X - .02f, TOP, LEFT_Z), vec3(BACK_X - .02f, TOP, RIGHT_Z));
    block(vec3(BACK_X - .03f, TOP - .16f, LEFT_Z), vec3(BACK_X + .16f, TOP, RIGHT_Z), shade(GOLD, 1),
          shade(GOLD, .92f));
}

/* Where the cup waits. */
static void add_table(void)
{
    block(vec3(PODIUM_CENTRE_X - .28f, PODIUM_HEIGHT, PODIUM_CENTRE_Z - 3.75f),
          vec3(PODIUM_CENTRE_X + .28f, PODIUM_HEIGHT + .95f, PODIUM_CENTRE_Z - 3.2f), shade(0xffffff, 1),
          shade(0xe0d8d8, .85f));
}

void draw_podium(const unsigned colors[3])
{
    add_stage(colors);
    add_backdrop(colors);
    if (match_champion_act() < ACT_CUP) add_table();
    flush();
}

/* ---- cup: 44 cm turned on a lathe, two handles and a ball on top ---- */

/* The one the game brings; a mod may bring another. */
static const ModTrophy OWN_CUP = {.n           = 13,
                                  .handles     = 1,
                                  .ball        = 1,
                                  .metal       = 0x28bcff,
                                  .baseColor   = 0x40242e,
                                  .handleColor = 0x20a4f0,
                                  .ballColor   = 0x50d8ff,
                                  .patchColor  = 0x1c56c8,
                                  .p           = {{0, .000f, 0},
                                                  {.085f, 0, 0},
                                                  {.085f, .045f, 0},
                                                  {.070f, .055f, 1},
                                                  {.070f, .085f, 1},
                                                  {.030f, .110f, 1},
                                                  {.024f, .160f, 1},
                                                  {.040f, .185f, 1},
                                                  {.075f, .225f, 1},
                                                  {.100f, .290f, 1},
                                                  {.112f, .345f, 1},
                                                  {.098f, .350f, 1},
                                                  {0, .335f, 1}}};

/* Where the cup is. It is drawn twice: the outline, a little larger and seen from behind, and the cup itself. */
typedef struct {
    const ModTrophy *model;
    Vec3 origin, x, y, z;
    int outline;
} PlacedCup;

enum { LATHE_SIDES = 12 };

static float lathe_sine(int side)
{
    static float sines[LATHE_SIDES];
    if (sines[1] == 0)
        for (int i = 0; i < LATHE_SIDES; i++)
            sines[i] = sinf(i * FULL_TURN / LATHE_SIDES);
    return sines[side % LATHE_SIDES];
}

/* From the axes of the cup to the world. */
static Vec3 cup_direction(const PlacedCup *cup, float x, float y, float z)
{
    return add(add(scale(cup->x, x), scale(cup->z, z)), scale(cup->y, y));
}

/* Whether a face whose normal leans this much towards the camera is not for this pass. */
static int is_hidden(const PlacedCup *cup, float towards_camera)
{
    return cup->outline ? towards_camera >= 0 : towards_camera < 0;
}

static unsigned metal_color(const ModTrophy *model, int is_metal, Vec3 normal, Vec3 to_camera)
{
    unsigned color = is_metal ? model->metal : model->baseColor;
    if (!is_metal) return shade(color, .8f);
    if (dot(unit(add(to_camera, render_light)), normal) > .93f) return shade(0xd8ffff, 1); /* glint */
    float light = dot(normal, render_light);
    return shade(color, light > .35f ? 1.12f : light > -.1f ? .92f : .62f);
}

/* One face of the lathe, between rows row and row + 1 of the profile. */
static void add_lathe_face(const PlacedCup *cup, int row, int side)
{
    const float(*profile)[3] = cup->model->p;
    float dr = profile[row + 1][0] - profile[row][0], dy = profile[row + 1][1] - profile[row][1];
    float l = 1 / (sqrtf(dr * dr + dy * dy) + 1e-6f), grow = cup->outline ? .010f : 0;
    Vec3 p[4], n[4];
    unsigned colors[4];
    for (int i = 0; i < 4; i++) {
        const float *ring = profile[row + (i >> 1)];
        int step          = side + (i == 1 || i == 2);
        float c = lathe_sine(step + LATHE_SIDES / 4), s = lathe_sine(step);
        n[i] = cup_direction(cup, c * dy * l, -dr * l, s * dy * l);
        p[i] = add(cup->origin, cup_direction(cup, c * ring[0], ring[1], s * ring[0]));
        p[i] = along(p[i], n[i], grow);
    }
    Vec3 middle    = scale(add(add(p[0], p[1]), add(p[2], p[3])), .25f);
    Vec3 to_camera = sub(camera.eye, middle);
    if (is_hidden(cup, dot(add(n[0], n[1]), to_camera))) return;
    for (int i = 0; i < 4; i++)
        colors[i] =
            cup->outline ? shade(DARK_INK, 1) : metal_color(cup->model, profile[row][2] != 0, n[i], unit(to_camera));
    triangle(p[0], p[1], p[2], colors[0], colors[1], colors[2]);
    triangle(p[0], p[2], p[3], colors[0], colors[2], colors[3]);
}

/* side: -1 or 1. A flat strip that faces the camera. */
static void add_handle(const PlacedCup *cup, int side)
{
    enum { PIECES = 7 };
    const float HALF_TURN = 3.1416f;
    unsigned color        = shade(cup->outline ? DARK_INK : cup->model->handleColor, 1);
    float half            = cup->outline ? .021f : .012f;
    Vec3 previous         = add(cup->origin, add(scale(cup->x, side * .105f), scale(cup->y, .32f)));
    for (int i = 1; i <= PIECES; i++) {
        float t   = i / (float)PIECES * HALF_TURN;
        float out = side * (.105f - .03f * t / HALF_TURN + .075f * sinf(t));
        float up  = .32f - .115f * t / HALF_TURN + .02f * sinf(t * 2);
        Vec3 next = add(cup->origin, add(scale(cup->x, out), scale(cup->y, up)));

        Vec3 to_camera = sub(camera.eye, next);
        Vec3 width     = scale(unit(cross(unit(sub(next, previous)), to_camera)), half);
        Vec3 behind    = cup->outline ? scale(unit(to_camera), -.012f) : vec3(0, 0, 0);
        quad(add(add(previous, width), behind), add(add(next, width), behind), add(sub(next, width), behind),
             add(sub(previous, width), behind), color);
        previous = next;
    }
}

static unsigned ball_color(const ModTrophy *model, int ring, int step, float light)
{
    if ((ring * 3 + step) % 5 == 0) return shade(model->patchColor, light > 0 ? 1 : .7f);
    return shade(model->ballColor, light > .3f ? 1.1f : light > -.1f ? .9f : .62f);
}

static void add_cup_ball(const PlacedCup *cup)
{
    enum { RINGS = 6, STEPS = 10 };
    const ModTrophy *model = cup->model;
    float radius           = cup->outline ? .074f : .064f;
    Vec3 centre            = along(cup->origin, cup->y, model->p[model->n - 1][1] + .070f);
    for (int i = 0; i < RINGS * STEPS; i++) {
        int ring = i / STEPS, step = i % STEPS;
        Vec3 n[4], p[4];
        for (int k = 0; k < 4; k++) {
            float a = (ring + (k >> 1)) * 3.1416f / RINGS, b = (step + (k == 1 || k == 2)) * .62832f;
            n[k] = cup_direction(cup, sinf(a) * cosf(b), -cosf(a), sinf(a) * sinf(b));
            p[k] = along(centre, n[k], radius);
        }
        Vec3 normal = unit(add(add(n[0], n[1]), add(n[2], n[3])));
        if (is_hidden(cup, dot(normal, sub(camera.eye, along(centre, normal, radius))))) continue;
        quad(p[0], p[1], p[2], p[3],
             cup->outline ? shade(DARK_INK, 1) : ball_color(model, ring, step, dot(normal, render_light)));
    }
}

/* side: from one handle to the other. */
static void draw_cup(Vec3 origin, Vec3 up, Vec3 side)
{
    PlacedCup cup = {.model = mod.trophy ? mod.trophy : &OWN_CUP, .origin = origin};
    cup.y         = unit(up);
    cup.z         = unit(cross(side, cup.y));
    cup.x         = cross(cup.y, cup.z);
    for (cup.outline = 1; cup.outline >= 0; cup.outline--) {
        for (int row = 0; row < cup.model->n - 1; row++)
            for (int step = 0; step < LATHE_SIDES; step++)
                add_lathe_face(&cup, row, step);
        if (cup.model->handles) {
            add_handle(&cup, -1);
            add_handle(&cup, 1);
        }
        if (cup.model->ball) add_cup_ball(&cup);
        flush();
    }
}

/* ---- medals ---- */

static void add_disc(Vec3 centre, Vec3 x, Vec3 y, float radius, unsigned middle, unsigned edge)
{
    const float STEP = .62832f;
    for (int i = 0; i < 10; i++) {
        float a = i * STEP, b = a + STEP;
        triangle(centre, add(centre, add(scale(x, cosf(a) * radius), scale(y, sinf(a) * radius))),
                 add(centre, add(scale(x, cosf(b) * radius), scale(y, sinf(b) * radius))), middle, edge, edge);
    }
}

/* The ribbon hangs from left and right; the disc faces along normal. */
static void add_medal(Vec3 left, Vec3 right, Vec3 disc, Vec3 normal, unsigned ribbon)
{
    Vec3 x = unit(sub(right, left)), y = unit(cross(normal, x));
    if (y.y < 0) y = scale(y, -1);
    Vec3 half = scale(x, .013f), knot = along(disc, y, .045f);
    quad(sub(left, half), add(left, half), add(knot, half), sub(knot, half), shade(ribbon, 1));
    quad(sub(right, half), add(right, half), add(knot, half), sub(knot, half), shade(ribbon, .8f));
    add_disc(along(disc, normal, .004f), x, y, .058f, shade(DARK_INK, 1), shade(DARK_INK, 1));
    add_disc(along(disc, normal, .010f), x, y, .046f, shade(0x90f4ff, 1), shade(0x30ccff, 1));
}

static void add_worn_medal(const Mat4 *chest, unsigned ribbon)
{
    Vec3 forward = unit(sub(mat_point(chest, vec3(0, 1.2f, 1)), mat_point(chest, vec3(0, 1.2f, 0))));
    add_medal(mat_point(chest, vec3(.075f, 1.475f, .085f)), mat_point(chest, vec3(-.075f, 1.475f, .085f)),
              mat_point(chest, vec3(0, 1.185f, .172f)), forward, ribbon);
}

static Vec3 fingers(const PlayerView *player, int bone, int side)
{
    return mat_point(player->bones + bone, vec3(.585f * side, .97f, .015f));
}

/* Between the hands of whoever gives it, as long as they are a ribbon apart. */
static void add_held_medal(const PlayerView *holder, unsigned ribbon)
{
    Vec3 left = fingers(holder, BONE_HAND_L, 1), right = fingers(holder, BONE_HAND_R, -1);
    float apart = length(sub(left, right));
    if (apart >= .5f || apart <= .05f) return;
    Vec3 middle  = scale(add(left, right), .5f);
    Vec3 forward = unit(cross(unit(sub(right, left)), vec3(0, 1, 0)));
    add_medal(left, right, vec3(middle.x, middle.y - .27f, middle.z), forward, ribbon);
}

/* ---- ceremony ---- */

static void draw_lifted_cup(const PlayerView *captain)
{
    const Mat4 *chest = captain->bones + BONE_CHEST;
    Vec3 left = fingers(captain, BONE_HAND_L, 1), right = fingers(captain, BONE_HAND_R, -1);
    Vec3 up = unit(sub(mat_point(chest, vec3(0, 2, 0)), mat_point(chest, vec3(0, 1, 0))));
    up      = unit(add(up, vec3(0, 1.5f, 0)));
    draw_cup(sub(scale(add(left, right), .5f), scale(up, .12f)), up, sub(left, right));
}

/* Each piece is a function of the time and its number: nothing to store. */
static void draw_confetti(float t, const unsigned colors[3], float centre_x, int pieces)
{
    const float SIZE = .055f;
    for (int i = 0; i < pieces; i++) {
        unsigned r = i * 2654435761u;
        float u = (r >> 8 & 1023) / 1023.f, w = (r >> 18 & 1023) / 1023.f, fall = .8f + (r & 63) / 90.f;
        float y = 7 - fmodf(t * fall + u * 31 + i * .37f, 7.2f), spin = t * (2 + w * 3) + i;
        Vec3 p        = vec3(centre_x + (u - .5f) * 9 + sinf(t * 1.3f + i) * .25f, y, PODIUM_CENTRE_Z + (w - .5f) * 12);
        Vec3 from_eye = sub(p, camera.eye);
        if (y < .02f || dot(from_eye, from_eye) < 5) continue;
        Vec3 a         = vec3(cosf(spin) * SIZE, sinf(spin * 1.3f) * SIZE, sinf(spin) * SIZE);
        Vec3 b         = vec3(-sinf(spin) * SIZE * .6f, cosf(spin * .7f) * SIZE, cosf(spin) * SIZE * .6f);
        unsigned color = i % 4 == 3 ? shade(GOLD, 1) : shade(colors[i % 3], sinf(spin) > 0 ? 1.05f : .8f);
        quad(sub(p, a), add(p, b), add(p, a), sub(p, b), color);
    }
    flush();
}

void draw_awards(float t, const unsigned colors[3])
{
    enum { COACH = PLAYERS };
    int act         = match_champion_act();
    unsigned ribbon = colors[2] == colors[0] ? colors[1] : colors[2];
    for (int i = 0; i < COACH; i++)
        if (match_has_medal(i)) add_worn_medal(match_player(i)->bones + BONE_CHEST, ribbon);
    if (match_has_medal(COACH)) add_held_medal(match_player(COACH), ribbon);
    flush();
    if (act == ACT_CUP) draw_lifted_cup(match_player(match_state()->lead));
    if (act == ACT_MEDALS)
        draw_cup(vec3(PODIUM_CENTRE_X, PODIUM_HEIGHT + .95f, PODIUM_CENTRE_Z - 3.47f), vec3(0, 1, 0), vec3(0, 0, 1));
    if (act == ACT_CUP) draw_confetti(t, colors, PODIUM_CENTRE_X - 2.4f, 150);
    if (act == ACT_HUG) draw_confetti(t, colors, 0, 80);
}

/* ---- the referee's card ---- */

/* corners: in the order of a strip. */
void draw_card(const Vec3 corners[4], int is_red)
{
    static const int AROUND[4] = {0, 1, 3, 2};
    Vec3 normal                = unit(cross(sub(corners[1], corners[0]), sub(corners[2], corners[0])));
    Vec3 middle                = scale(add(add(corners[0], corners[1]), add(corners[2], corners[3])), .25f);
    Vec3 edge[4];
    for (int i = 0; i < 4; i++)
        edge[i] = along(middle, sub(corners[AROUND[i]], middle), 1.22f);
    quad(edge[0], edge[1], edge[2], edge[3], shade(DARK_INK, 1));
    for (int side = -1; side < 2; side += 2) {
        Vec3 off = scale(normal, side * .006f);
        quad(add(corners[0], off), add(corners[1], off), add(corners[3], off), add(corners[2], off),
             shade(is_red ? 0x2020f0 : 0x10d8ff, 1.05f));
    }
    flush();
}
