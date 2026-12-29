/* pitch.c: the lines of the pitch, and the blades of grass near the camera. */
#include "internal.h"
#include <math.h>

/* ---- lines ---- */

/* Half the width that makes the line at least a pixel and a half thick at (x, z), whatever the distance. (dx, dz) is
   the direction of the line; at, where that point falls on the screen. */
static float half_width(float x, float z, float dx, float dz, float half, Projected at)
{
    Projected side = project(x - dz * .5f, 0, z + dx * .5f), ahead = project(x + dx * .5f, 0, z + dz * .5f);
    if (!side.in_front || !ahead.in_front) return half;
    float bx = side.x - at.x, by = side.y - at.y, cx = ahead.x - at.x, cy = ahead.y - at.y;
    float area = fabsf(bx * cy - by * cx) * 2, l = sqrtf(cx * cx + cy * cy);
    return clampf(area > .01f * l ? .75f * l / area : half, half, .7f);
}

void draw_lines(void)
{
    enum { FLOATS_PER_LINE = 5, MAX_LINES = 200 };
    static FkVertex vertices[MAX_LINES * 6];
    const float WHITE_S  = 248 / 256.f;
    const unsigned COLOR = is_night() ? 0x807c8078u : 0x80848884u;
    FkVertex *o          = vertices;
    Projected start = {0}, end = {0};
    int continues   = 0; /* it starts where the last one drawn ended */
    float end_width = 0, last_dx = 0, last_dz = 0;
    for (int i = 0; i < stadium.data->line_count; i++) {
        const float *line = stadium.data->lines + i * FLOATS_PER_LINE;
        float x0 = line[0], z0 = line[1], x1 = line[2], z1 = line[3], half = line[4];
        int is_joined = i && x0 == line[-3] && z0 == line[-2];
        start         = is_joined ? end : project(x0, 0, z0);
        end           = project(x1, 0, z1);
        continues &= is_joined;
        if (is_segment_outside(start, end, 9, 9)) {
            continues = 0;
            continue;
        }
        float dx = x1 - x0, dz = z1 - z0, l = 1 / sqrtf(dx * dx + dz * dz);
        dx *= l;
        dz *= l;
        float a = half;
        if (continues && dx * last_dx + dz * last_dz > .97f)
            a = end_width;
        else if (start.in_front)
            a = half_width(x0, z0, dx, dz, half, start);
        float b   = end.in_front ? half_width(x1, z1, dx, dz, half, end) : half;
        o         = add_quad(o, vertex(x0 - dz * a, 0, z0 + dx * a, COLOR, WHITE_S, WHITE_S),
                             vertex(x0 + dz * a, 0, z0 - dx * a, COLOR, WHITE_S, WHITE_S),
                             vertex(x1 + dz * b, 0, z1 - dx * b, COLOR, WHITE_S, WHITE_S),
                             vertex(x1 - dz * b, 0, z1 + dx * b, COLOR, WHITE_S, WHITE_S));
        continues = 1;
        end_width = b;
        last_dx   = dx;
        last_dz   = dz;
    }
    fk_draw_triangles(vertices, (o - vertices) / 3, stadium.props_texture, FK_OPAQUE);
}

/* ---- blades of grass: a second layer that fades in where the ground is close ---- */

#define BEHIND_CAMERA 999 /* pixels per metre */
#define FADE_START    60
enum { TILES = 4, TILE_SIZE = 4, BLOCK_SIZE = TILES * TILE_SIZE, BLOCKS_X = 4, BLOCKS_Z = 5 };
enum { MAX_GRASS_VERTICES = 900 };

static float screen_change(Vec3 p, float x, float y)
{
    float px, py;
    if (!fk_project(p, &px, &py)) return BEHIND_CAMERA;
    return fabsf(px - x) + fabsf(py - y);
}

static float pixels_per_metre(float ground_x, float ground_z)
{
    float x, y;
    if (!fk_project(vec3(ground_x, 0, ground_z), &x, &y)) return BEHIND_CAMERA;
    float along_x = screen_change(vec3(ground_x + .5f, 0, ground_z), x, y);
    if (along_x == BEHIND_CAMERA) return BEHIND_CAMERA;
    float along_z = screen_change(vec3(ground_x, 0, ground_z + .5f), x, y);
    if (along_z == BEHIND_CAMERA) return BEHIND_CAMERA;
    return 2 * maxf(along_x, along_z);
}

/* corners: pixels per metre, in the order of the quad. */
static FkVertex *add_grass_tile(FkVertex *o, float x, float z, const float corners[4])
{
    const float HEIGHT = -.04f;
    unsigned colors[4];
    int close = 0, behind = 0;
    for (int k = 0; k < 4; k++) {
        close += corners[k] > FADE_START;
        behind += corners[k] > BEHIND_CAMERA - 1;
        colors[k] = 0x00808080u | (unsigned)clampf((corners[k] - FADE_START) * .7f, 0, 84) << 24;
    }
    if (!close || behind == 4) return o;
    return add_quad(o, vertex(x, HEIGHT, z, colors[0], 0, 0), vertex(x, HEIGHT, z + TILE_SIZE, colors[1], 0, 1),
                    vertex(x + TILE_SIZE, HEIGHT, z + TILE_SIZE, colors[2], 1, 1),
                    vertex(x + TILE_SIZE, HEIGHT, z, colors[3], 1, 0));
}

static FkVertex *add_grass_block(FkVertex *o, const FkVertex *limit, float x, float z)
{
    float size[TILES + 1][TILES + 1];
    for (int j = 0; j <= TILES; j++)
        for (int i = 0; i <= TILES; i++)
            size[j][i] = pixels_per_metre(x + i * TILE_SIZE, z + j * TILE_SIZE);
    for (int j = 0; j < TILES; j++)
        for (int i = 0; i < TILES && o < limit; i++) {
            const float corners[4] = {size[j][i], size[j + 1][i], size[j + 1][i + 1], size[j][i + 1]};
            o                      = add_grass_tile(o, x + i * TILE_SIZE, z + j * TILE_SIZE, corners);
        }
    return o;
}

void draw_near_grass(void)
{
    static FkVertex vertices[MAX_GRASS_VERTICES];
    FkVertex *o = vertices;
    for (int j = 0; j < BLOCKS_Z; j++)
        for (int i = 0; i < BLOCKS_X; i++) {
            float lo[3] = {-30 + i * BLOCK_SIZE, -.1f, -8 + j * BLOCK_SIZE};
            float hi[3] = {lo[0] + BLOCK_SIZE, 0, lo[2] + BLOCK_SIZE};
            /* from the stand no block passes, and most of the work is saved */
            if (pixels_per_metre(lo[0] + BLOCK_SIZE / 2, lo[2] + BLOCK_SIZE / 2) < 40) continue;
            if (box_visibility(lo, hi, 0)) o = add_grass_block(o, vertices + MAX_GRASS_VERTICES - 10, lo[0], lo[2]);
        }
    if (o > vertices) fk_draw_triangles(vertices, (o - vertices) / 3, stadium.grass_texture, FK_BLEND);
}
