/* backdrop.c: the sky and the city around the stadium, and the stands themselves by sectors. */
#include "internal.h"
#include <math.h>
#include <string.h>

/* The sky is a cylinder with a lid: two quads per slice. The city is another cylinder in front of it. */
enum { SLICES = 24, SKY_VERTICES = 12, CITY_VERTICES = 6 };
enum { MAX_WEDGES = 64 };

static FkVertex sky[SLICES * SKY_VERTICES], city[SLICES * CITY_VERTICES];
static float sky_s[SLICES * SKY_VERTICES]; /* texture coordinates before the clouds move */

/* The box of each slice of the stadium with all its floors: lo and then hi. */
static float wedge_boxes[MAX_WEDGES][6];

/* From (radius_top, top) to (radius_bottom, bottom), between two angles. */
static void add_slice(FkVertex *o, int i, float radius_top, float top, float radius_bottom, float bottom, float laps,
                      const float edge[2])
{
    const unsigned COLOR = 0x80808080u;
    float a = i * 6.2831853f / SLICES, b = (i + 1) * 6.2831853f / SLICES;
    float cos_a = cosf(a), sin_a = sinf(a), cos_b = cosf(b), sin_b = sinf(b);
    float s0 = i * laps / SLICES, s1 = s0 + laps / SLICES;
    add_quad(o, vertex(cos_a * radius_top, top, CENTRE_Z + sin_a * radius_top, COLOR, s0, edge[0]),
             vertex(cos_a * radius_bottom, bottom, CENTRE_Z + sin_a * radius_bottom, COLOR, s0, edge[1]),
             vertex(cos_b * radius_bottom, bottom, CENTRE_Z + sin_b * radius_bottom, COLOR, s1, edge[1]),
             vertex(cos_b * radius_top, top, CENTRE_Z + sin_b * radius_top, COLOR, s1, edge[0]));
}

static void measure_wedges(void)
{
    for (int i = 0; i < MAX_WEDGES; i++)
        for (int k = 0; k < 6; k++)
            wedge_boxes[i][k] = k < 3 ? 1e9f : -1e9f;
    for (int i = 0; i < stadium.data->sector_count; i++) {
        const Sector *sector = &stadium.data->sectors[i];
        if (sector->wedge < 0) continue;
        float *box = wedge_boxes[sector->wedge];
        for (int k = 0; k < 3; k++) {
            box[k]     = fminf(box[k], sector->lo[k]);
            box[k + 3] = fmaxf(box[k + 3], sector->hi[k]);
        }
    }
}

void backdrop_load(void)
{
    static const float SKY_EDGE[2] = {.006f, .994f}, LID_EDGE[2] = {.004f, .004f}, CITY_EDGE[2] = {.01f, .99f};
    for (int i = 0; i < SLICES; i++) {
        FkVertex *slice = sky + i * SKY_VERTICES;
        add_slice(slice, i, 200, 150, 200, -14, 3.f, SKY_EDGE);
        add_slice(slice + 6, i, 10, 260, 200, 150, 3.f, LID_EDGE); /* the color of the top, up to the zenith */
        add_slice(city + i * CITY_VERTICES, i, 160, 70, 160, 12, 4.f, CITY_EDGE);
    }
    for (int i = 0; i < SLICES * SKY_VERTICES; i++)
        sky_s[i] = sky[i].s;
    measure_wedges();
}

static int is_slice_visible(int i)
{
    const FkVertex *a = sky + i * SKY_VERTICES, *b = a + 2;
    float lo[3] = {fminf(a->x, b->x), a[1].y, fminf(a->z, b->z)};
    float hi[3] = {fmaxf(a->x, b->x), a->y, fmaxf(a->z, b->z)};
    return box_visibility(lo, hi, 0) != OUTSIDE;
}

void draw_backdrop(float t)
{
    for (int i = 0; i < SLICES * SKY_VERTICES; i++)
        sky[i].s = sky_s[i] + fmodf(t * .0012f, 1);
    for (int i = 0; i < SLICES; i++) {
        int first = i;
        while (i < SLICES && is_slice_visible(i))
            i++;
        int count = i - first;
        if (!count) continue;
        fk_draw_triangles(sky + first * SKY_VERTICES, count * 4, stadium.sky_texture, FK_OPAQUE);
        fk_draw_triangles(city + first * CITY_VERTICES, count * 2, stadium.city_texture, FK_CUTOUT);
    }
}

/* Wedges first: one that is wholly inside or outside saves looking at its sectors. */
static void find_visible_sectors(u8 *visible)
{
    enum { UNKNOWN = -1 };
    signed char wedges[MAX_WEDGES];
    memset(wedges, UNKNOWN, sizeof wedges);
    for (int i = 0; i < stadium.data->sector_count; i++) {
        const Sector *sector = &stadium.data->sectors[i];
        int wedge            = sector->wedge;
        if (wedge >= 0 && wedges[wedge] == UNKNOWN)
            wedges[wedge] = box_visibility(wedge_boxes[wedge], wedge_boxes[wedge] + 3, 2);
        if (wedge >= 0 && wedges[wedge] != PARTLY_INSIDE)
            visible[i] = wedges[wedge];
        else
            visible[i] = box_visibility(sector->lo, sector->hi, 0);
    }
}

/* Neighbours go together: the triangles of the sectors follow each other. */
void draw_structure(u8 *visible)
{
    const Sector *sectors = stadium.data->sectors;
    int count             = stadium.data->sector_count;
    find_visible_sectors(visible);
    for (int i = 0; i < count; i++) {
        int first = i;
        while (i < count && visible[i])
            i++;
        if (i == first) continue;
        int start = sectors[first].first_triangle, end = sectors[i - 1].first_triangle + sectors[i - 1].triangles;
        fk_draw_triangles(stadium.data->structure + start * 3, end - start, stadium.props_texture, FK_CUTOUT);
    }
}
