/* crowd.c: the people in the stands, on strips that hold several people each. */
#include "internal.h"
#include <math.h>

#define PERSON_HEIGHT 1.78f
enum { MAX_ROWS = 2600, MAX_STRIPS = 1300 };

typedef enum { CALM, CALM_2, TENSE, CHEER, CHEER_2, LAMENT, POSES } Pose;

/* ---- drawings ---- */

/* The same people in three sizes, so that from far away they neither change nor shimmer. The small one has four poses
   and holds the strip twice. */
enum { DETAILS = 3, SMALL = 2, PEOPLE_PER_STRIP = 4 };
#define SHEET_SIZE 512

typedef struct {
    float left, top, bottom;
} Strip;

static Strip strips[DETAILS][POSES][2];
static u8 row_angles[MAX_ROWS]; /* around the pitch, 256 to the turn */

static Strip strip_in_sheet(int detail, int pose, int side)
{
    static const u8 SMALL_POSES[POSES] = {0, 0, 1, 2, 2, 3};
    static const int TOPS[DETAILS]     = {0, 384, 480};
    int index                          = (detail == SMALL ? SMALL_POSES[pose] : pose) * 2 + side;
    int width = detail ? 128 : 256, height = 64 >> detail, columns = SHEET_SIZE / width;
    float top = TOPS[detail] + index / columns * height;
    return (Strip){.left   = index % columns * width / (float)SHEET_SIZE,
                   .top    = (top + .5f) / SHEET_SIZE,
                   .bottom = (top + height - .5f) / SHEET_SIZE};
}

void crowd_load(void)
{
    for (int detail = 0; detail < DETAILS; detail++)
        for (int pose = 0; pose < POSES; pose++)
            for (int side = 0; side < 2; side++)
                strips[detail][pose][side] = strip_in_sheet(detail, pose, side);
    for (int i = 0; i < stadium.data->row_count && i < MAX_ROWS; i++) {
        const CrowdRow *row = &stadium.data->crowd[i];
        row_angles[i]       = (int)(atan2f(row->z0 + row->z1 - 2 * CENTRE_Z, row->x0 + row->x1) * 40.7437f) & 255;
    }
}

/* ---- size on the screen ---- */

typedef struct {
    float feet, head; /* where they fall */
    float inverse_height;
} RowSize;

static int measure_row(const CrowdRow *row, RowSize *size)
{
    Projected feet = project(row->x0, row->y, row->z0), head = project(row->x0, row->y + PERSON_HEIGHT, row->z0);
    if (!feet.in_front || !head.in_front) return 0;
    float dx = head.x - feet.x, dy = head.y - feet.y;
    *size = (RowSize){feet.y, head.y, 1 / sqrtf(dx * dx + dy * dy + 1e-4f)};
    return 1;
}

/* The rows of one sector. Only the first and the last are measured, and the others go in between. */
typedef struct {
    int is_measured;
    float first_y, rise;
    RowSize first, last;
} SectorSize;

static SectorSize measure_sector(const Sector *sector)
{
    const CrowdRow *first = &stadium.data->crowd[sector->first_row], *last = first + sector->rows - 1;
    SectorSize size  = {.first_y = first->y, .rise = last->y - first->y};
    size.is_measured = measure_row(first, &size.first) && measure_row(last, &size.last);
    return size;
}

typedef struct {
    float y;
    int is_hidden;
    int detail;
} RowView;

static RowView view_row(const CrowdRow *row, const SectorSize *sector)
{
    RowView view = {.y = row->y, .is_hidden = 1};
    RowSize size;
    if (sector->is_measured) {
        float u = sector->rise > .1f ? (row->y - sector->first_y) / sector->rise : 0;
        size = (RowSize){lerp(sector->first.feet, sector->last.feet, u), lerp(sector->first.head, sector->last.head, u),
                         lerp(sector->first.inverse_height, sector->last.inverse_height, u)};
    } else if (!measure_row(row, &size)) {
        return view;
    }
    float height = 1 / size.inverse_height;
    view.detail  = height > 40 ? 0 : height > 21 ? 1 : SMALL;
    /* the television camera goes into the stand: whoever is against the lens is not drawn */
    view.is_hidden = size.feet < -130 || size.head > 578 || height > 150;
    return view;
}

/* ---- what they do ---- */

/* The Mexican wave goes round while the match is calm. */
#define WAVE_LAP 1.8f /* laps between one wave and the next */
#define NO_WAVE  -1000.f

static float wave_angle(float t, float mood)
{
    float laps = t * .085f;
    laps -= (int)(laps / WAVE_LAP) * WAVE_LAP;
    return mood < .75f && laps < 1.05f ? laps * 256 : NO_WAVE;
}

/* Two poses in turn. */
static Pose cheer(float beat)
{
    return (int)beat & 1 ? CHEER : CHEER_2;
}

static Pose after_goal(const CrowdRow *row, float t, float mood, float *lift)
{
    float phase = row->seed * .19f;
    if (is_celebrating(row->side, mood)) {
        *lift = fabsf(quick_sine(t * 7.5f + phase)) * .30f * clampf((mood - .8f) * 2, .3f, 1);
        return cheer(t * 3.4f + phase);
    }
    *lift = -.05f + .03f * quick_sine(t * 1.3f + phase);
    return row->seed % 7 == 0 ? CALM_2 : LAMENT;
}

/* lift: metres they jump. */
static Pose pose_of(const CrowdRow *row, float t, float mood, float *lift)
{
    int seed    = row->seed;
    float phase = seed * .19f;
    if (mood > 1) return after_goal(row, t, mood, lift);
    if (mood * 256 > 150 + (seed & 63)) {
        *lift = .05f + .05f * quick_sine(t * 4 + phase);
        return seed % 9 == 0 ? CALM : seed % 5 == 0 ? CHEER : TENSE;
    }
    if (seed > 236) { /* there is always somebody cheering */
        *lift = .08f + .08f * quick_sine(t * 6 + phase);
        return cheer(t * 2.2f + phase);
    }
    *lift = .025f * quick_sine(t * (1.3f + (seed & 7) * .12f) + phase);
    if ((seed & 3) == 0) return TENSE;
    return seed & 4 ? CALM : CALM_2;
}

/* ---- drawing ---- */

/* People from first to last of the row, 0..1, with the drawing from s0 to s1. */
static FkVertex *add_people(FkVertex *o, Vec3 a, Vec3 b, const unsigned light[2], const Strip *strip, float s0,
                            float s1)
{
    float top = a.y + PERSON_HEIGHT;
    return add_quad(
        o, vertex(a.x, top, a.z, light[0], s0, strip->top), vertex(a.x, a.y, a.z, light[1], s0, strip->bottom),
        vertex(b.x, a.y, b.z, light[1], s1, strip->bottom), vertex(b.x, top, b.z, light[0], s1, strip->top));
}

static unsigned light_color(u8 light)
{
    return light * 0x010101u | 0x80000000u;
}

static FkVertex *add_row(FkVertex *o, const CrowdRow *row, const Strip *strip, int detail, float y)
{
    const float CELL = (64 >> detail) / (float)SHEET_SIZE, HALF_TEXEL = .5f / SHEET_SIZE;
    const unsigned light[2] = {light_color(row->top_light), light_color(row->bottom_light)};
    int first = row->first_cell, end = first + row->cells;
    float left = strip->left;
    Vec3 a = vec3(row->x0, y, row->z0), b = vec3(row->x1, y, row->z1);
    float s0 = left + first * CELL + HALF_TEXEL;
    if (detail == SMALL || end <= PEOPLE_PER_STRIP) {
        float s1 = left + end * CELL - HALF_TEXEL;
        return row->mirrored ? add_people(o, a, b, light, strip, s1, s0) : add_people(o, a, b, light, strip, s0, s1);
    }
    /* it goes past the end of the drawing: two quads */
    int over      = end - PEOPLE_PER_STRIP;
    float u       = (row->mirrored ? over : PEOPLE_PER_STRIP - first) / (float)row->cells;
    Vec3 middle   = vec3(lerp(row->x0, row->x1, u), y, lerp(row->z0, row->z1, u));
    float s_end   = left + PEOPLE_PER_STRIP * CELL - HALF_TEXEL;
    float s_start = left + HALF_TEXEL, s_over = left + over * CELL - HALF_TEXEL;
    if (row->mirrored) {
        o = add_people(o, a, middle, light, strip, s_over, s_start);
        return add_people(o, middle, b, light, strip, s_end, s0);
    }
    o = add_people(o, a, middle, light, strip, s0, s_end);
    return add_people(o, middle, b, light, strip, s_start, s_over);
}

static FkVertex *add_sector(FkVertex *o, const FkVertex *limit, const Sector *sector, float t, float mood)
{
    float wave      = wave_angle(t, mood);
    SectorSize size = measure_sector(sector);
    RowView view    = {.y = -99};
    const int END   = sector->first_row + sector->rows;
    for (int i = sector->first_row; i < END && o < limit; i++) {
        const CrowdRow *row = &stadium.data->crowd[i];
        if (row->y != view.y) view = view_row(row, &size);
        if (view.is_hidden) continue;
        float lift, behind_wave = wave - row_angles[i];
        Pose pose = pose_of(row, t, mood, &lift);
        if (behind_wave > 0 && behind_wave < 17) {
            pose = behind_wave < 9 ? CHEER : CHEER_2;
            lift = .38f * quick_sine(behind_wave * .185f);
        }
        o = add_row(o, row, &strips[view.detail][pose][row->side], view.detail, row->y + lift);
    }
    return o;
}

void draw_crowd(float t, float mood, const u8 *visible)
{
    static FkVertex vertices[MAX_STRIPS * 6];
    const FkVertex *limit = vertices + (MAX_STRIPS - 2) * 6;
    FkVertex *o           = vertices;
    for (int i = 0; i < stadium.data->sector_count; i++) {
        const Sector *sector = &stadium.data->sectors[i];
        if (visible[i] && sector->rows) o = add_sector(o, limit, sector, t, mood);
    }
    fk_draw_triangles(vertices, (o - vertices) / 3, stadium.crowd_texture, FK_CUTOUT);
}
