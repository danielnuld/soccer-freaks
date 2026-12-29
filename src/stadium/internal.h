/* internal.h: what the pieces of the stadium share. The public part is ../stadium.h. */
#ifndef STADIUM_INTERNAL_H
#define STADIUM_INTERNAL_H
#include "../render.h"
#include "../sim/vec.h"
#include "../stadium.h"

#define CENTRE_Z   32   /* of the pitch */
#define GRASS_TILE 12.f /* metres that the drawing of the grass covers */

/* ---- the data file ---- */

/* A box with triangles and rows of crowd inside. */
typedef struct {
    float lo[3], hi[3];
    int first_triangle, triangles, first_row, rows;
    int wedge; /* slice of the stadium it belongs to, -1 none */
} Sector;

/* Two lines of people: cells of some 1.78 m, starting at first_cell. The drawing has four, and starts over. */
typedef struct {
    float x0, z0, x1, z1, y;
    u8 side;
    u8 seed; /* makes them different from the others */
    u8 top_light, bottom_light;
    u8 cells, first_cell, mirrored, unused;
} CrowdRow;

typedef struct {
    float x, y, z, dx, dz, size;
    int which; /* bit 0 side, bit 1 drawing */
    float phase;
} Flag;

typedef struct {
    float x, y, z, nx, nz, size;
} Floodlight;

typedef struct {
    const FkVertex *structure, *grass, *decals, *goals;
    const float *lines;   /* x0, z0, x1, z1, half width */
    const float *screens; /* two lower corners */
    const Sector *sectors;
    const CrowdRow *crowd;
    const Flag *flags;
    const Floodlight *lights;
    const u8 *grass_palette, *sky, *sky_palette, *city, *city_palette, *props, *props_palette;
    int grass_triangles, decal_triangles, goal_triangles;
    int line_count, screen_count, sector_count, row_count, flag_count, light_count;
} StadiumData;

/* ---- the one that is loaded ---- */

typedef struct {
    const StadiumData *data;
    int index;
    int winner;   /* see stadium_celebrate */
    int score[2]; /* see stadium_scoreboard */
    unsigned screen_colors[2];
    int crowd_texture, props_texture, grass_texture, sky_texture, city_texture, people_texture;
} Stadium;
extern Stadium stadium;

int is_night(void);
int is_celebrating(int side, float mood);

/* ---- shapes.c ---- */

/* Part of the props texture, in pixels. */
typedef struct {
    int x, y, w, h;
} AtlasArea;

FkVertex vertex(float x, float y, float z, unsigned color, float s, float t);
FkVertex *add_quad(FkVertex *o, FkVertex a, FkVertex b, FkVertex c, FkVertex d);
/* a and b are the left side, from the top; c and d the right one, from the bottom. */
FkVertex *add_sprite(FkVertex *o, Vec3 a, Vec3 b, Vec3 c, Vec3 d, AtlasArea area, unsigned left, unsigned right);
/* The same without a drawing. */
FkVertex *add_plain(FkVertex *o, Vec3 a, Vec3 b, Vec3 c, Vec3 d, unsigned color);
/* k = 1 leaves a texture as it is. */
unsigned grey(float k);
/* A sine from a table: good enough for jumps and flags. */
void quick_sine_load(void);
float quick_sine(float angle);
unsigned scramble(unsigned x);

/* ---- visibility.c: in virtual screen coordinates ---- */

enum { OUTSIDE, PARTLY_INSIDE, INSIDE };
/* A box that crosses the plane of the camera is halved up to that many times. */
int box_visibility(const float lo[3], const float hi[3], int halvings);
int is_near_screen(Vec3 p, float margin, float *x, float *y);

typedef struct {
    int in_front;
    float x, y;
} Projected;
Projected project(float x, float y, float z);
/* A segment with both ends behind the camera, or beyond the same edge of the screen. */
int is_segment_outside(Projected a, Projected b, float margin_x, float margin_y);

/* ---- the pieces ---- */

void backdrop_load(void);
void draw_backdrop(float t);
/* Fills visible, one byte per sector. */
void draw_structure(u8 *visible);

void draw_lines(void);
void draw_near_grass(void);

void crowd_load(void);
void draw_crowd(float t, float mood, const u8 *visible);

void boards_load(void);
/* Advertising boards, flags, confetti and giant screens. */
void draw_decorations(float t, float mood);
/* Ball boys, photographers and benches. */
void draw_sideline_people(float t, float mood);
/* The glow of the floodlights and the flashes of the cameras. */
void draw_glows(float t, float mood);
#endif
