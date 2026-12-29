/* decorations.c: advertising boards, flags, confetti and giant screens, which go out together. */
#include "../data/stadium_data.h"
#include "internal.h"
#include <math.h>

/* ---- advertising boards ---- */

typedef struct {
    float x0, z0, x1, z1, nx, nz; /* ends, and the normal towards the outside */
} Board;

enum { MAX_BOARDS = 48 };
static Board boards[MAX_BOARDS];
static int board_count;

/* With a small gap between boards. */
static void add_board_line(float x0, float z0, float x1, float z1, int count, float nx, float nz)
{
    for (int i = 0; i < count; i++) {
        float a = (i + .01f) / count, b = (i + .99f) / count;
        boards[board_count++] =
            (Board){x0 + (x1 - x0) * a, z0 + (z1 - z0) * a, x0 + (x1 - x0) * b, z0 + (z1 - z0) * b, nx, nz};
    }
}

void boards_load(void)
{
    const float X = 24.3f, NEAR_Z = -4.6f, FAR_Z = 68.6f;
    board_count = 0;
    add_board_line(X, NEAR_Z, X, FAR_Z, 14, 1, 0);
    add_board_line(X, FAR_Z, -X, FAR_Z, 9, 0, 1);
    add_board_line(-X, FAR_Z, -X, NEAR_Z, 14, -1, 0);
    add_board_line(-X, NEAR_Z, X, NEAR_Z, 9, 0, -1);
}

/* One in two is an advertisement, and they change in a row. The others are a frieze or the name of the stadium. */
static AtlasArea board_drawing(int i, float t)
{
    enum { ADVERTS = 6, NAME = 6, FRIEZE, WIDTH = 128, HEIGHT = 24 };
    int turn = (int)(t * .125f), drawing;
    float u  = t * .125f - turn;
    if (i & 1)
        drawing = i & 2 ? NAME : FRIEZE;
    else
        drawing = (i / 2 + (u < i * .01f ? turn - 1 : turn) + ADVERTS) % ADVERTS;
    return (AtlasArea){drawing % 2 * WIDTH, drawing / 2 * HEIGHT, WIDTH, HEIGHT};
}

static int is_seen_from_behind(Vec3 a, Vec3 b, Vec3 c)
{
    Projected p = project(a.x, a.y, a.z), q = project(b.x, b.y, b.z), r = project(c.x, c.y, c.z);
    if (!p.in_front || !q.in_front || !r.in_front) return 0;
    return (q.x - p.x) * (r.y - p.y) - (r.x - p.x) * (q.y - p.y) > 0;
}

static FkVertex *add_boards(FkVertex *o, float t)
{
    const float LEAN = .16f, TOP = 1.02f, BOTTOM = -.12f;
    for (int i = 0; i < board_count; i++) {
        const Board *board = &boards[i];
        if (is_segment_outside(project(board->x0, .5f, board->z0), project(board->x1, .5f, board->z1), 0, 60)) continue;
        Vec3 a = vec3(board->x0 + board->nx * LEAN, TOP, board->z0 + board->nz * LEAN);
        Vec3 b = vec3(board->x0, BOTTOM, board->z0), c = vec3(board->x1, BOTTOM, board->z1);
        Vec3 d = vec3(board->x1 + board->nx * LEAN, TOP, board->z1 + board->nz * LEAN);
        if (is_seen_from_behind(a, b, c))
            o = add_plain(o, a, b, c, d, 0x80181410u);
        else
            o = add_sprite(o, a, b, c, d, board_drawing(i, t), grey(1), grey(1));
    }
    return o;
}

/* ---- flags ---- */

static FkVertex *add_flag_pole(FkVertex *o, const Flag *flag, float height)
{
    const float WIDTH = .07f;
    float top = flag->y + height + .1f, bottom = flag->y - 1.1f;
    float x = flag->x + flag->dx * WIDTH, z = flag->z + flag->dz * WIDTH;
    return add_plain(o, vec3(flag->x, top, flag->z), vec3(flag->x, bottom, flag->z), vec3(x, bottom, z),
                     vec3(x, top, z), 0x80608090u);
}

/* The cloth waves in up to four pieces, darker or lighter by their slope. */
static FkVertex *add_flag(FkVertex *o, const Flag *flag, float t, float mood)
{
    static const AtlasArea FIRST = {A_BANA};
    int side = flag->which & 1, drawing = flag->which >> 1;
    float width = flag->size, height = width * .6f;
    float rhythm     = is_celebrating(side, mood) ? 1.6f : .7f + mood * .4f;
    float swing      = quick_sine(t * 1.7f * rhythm + flag->phase) * .35f * rhythm;
    Projected bottom = project(flag->x, flag->y, flag->z), top = project(flag->x, flag->y + height, flag->z);
    float pixels = top.in_front ? fabsf(bottom.y - top.y) : 99;
    int pieces   = pixels > 22 ? 4 : pixels > 10 ? 2 : 1;
    float slope  = 0;
    Vec3 last    = vec3(flag->x, flag->y, flag->z);
    for (int k = 0; k < pieces; k++) {
        float u = (k + 1.f) / pieces, out = width * u;
        float wave     = quick_sine(t * 5.2f * rhythm - u * 4.6f + flag->phase) * .20f * width * u;
        Vec3 next      = vec3(flag->x + flag->dx * out - flag->dz * wave, flag->y + swing * out * .5f,
                              flag->z + flag->dz * out + flag->dx * wave);
        AtlasArea area = {FIRST.x + drawing * 64 + k * 64 / pieces, FIRST.y + side * 32, 64 / pieces, 32};
        unsigned left  = grey(1 - slope);
        slope          = (wave > 0 ? 1.4f : -.3f) * wave / width;
        o    = add_sprite(o, vec3(last.x, last.y + height, last.z), last, next, vec3(next.x, next.y + height, next.z),
                          area, left, grey(1 - slope));
        last = next;
    }
    return pieces > 1 ? add_flag_pole(o, flag, height) : o; /* from farther away the pole is not seen */
}

static FkVertex *add_flags(FkVertex *o, const FkVertex *limit, float t, float mood)
{
    float x, y;
    for (int i = 0; i < stadium.data->flag_count && o < limit; i++) {
        const Flag *flag = &stadium.data->flags[i];
        if (is_near_screen(vec3(flag->x, flag->y, flag->z), 60, &x, &y)) o = add_flag(o, flag, t, mood);
    }
    return o;
}

/* ---- confetti ---- */

/* Around the pitch, never over the play. */
static Vec3 confetti_position(int i, float t, unsigned random)
{
    const float FALL = 13;
    float u = (random & 1023) / 1023.f, speed = (random >> 10 & 255) / 255.f;
    float fallen = t * (1.5f + speed) + speed * 14;
    float y      = FALL - (fallen - (int)(fallen / FALL) * FALL);
    float out    = (random >> 18 & 7) * .55f + quick_sine(t * 1.1f + i) * .5f;
    switch (i & 3) {
    case 0:
        return vec3(24.9f + out, y, u * 64);
    case 1:
        return vec3(-24.9f - out, y, u * 64);
    case 2:
        return vec3(u * 50 - 25, y, -2.8f - out);
    default:
        return vec3(u * 50 - 25, y, 66.8f + out);
    }
}

static FkVertex *add_confetti(FkVertex *o, float t)
{
    enum { PIECES = 60 };
    static const AtlasArea FLAG = {A_BANA};
    const float SIZE            = .13f;
    for (int i = 0; i < PIECES; i++) {
        unsigned random = scramble(i + 1);
        Vec3 p          = confetti_position(i, t, random);
        float x, y;
        if (!is_near_screen(p, 9, &x, &y)) continue;
        float spin = t * (3 + 4 * ((random >> 10 & 255) / 255.f)) + i;
        float c = quick_sine(spin) * SIZE, s = quick_sine(spin + 1.57f) * SIZE;
        Vec3 corners[4] = {vec3(p.x - s, p.y + SIZE, p.z - c), vec3(p.x - s, p.y - c, p.z - c),
                           vec3(p.x + s, p.y - SIZE, p.z + c), vec3(p.x + s, p.y + c, p.z + c)};
        if (i % 3 == 0) {
            o = add_plain(o, corners[0], corners[1], corners[2], corners[3], 0x80808080u);
            continue;
        }
        int side        = stadium.winner < 0 ? i >> 2 & 1 : stadium.winner;
        AtlasArea cloth = {FLAG.x + 8, FLAG.y + side * 32 + 3, 4, 4}; /* a bit of the color of the flag */
        o = add_sprite(o, corners[0], corners[1], corners[2], corners[3], cloth, 0x80a0a0a0u, 0x80808080u);
    }
    return o;
}

/* ---- giant screens: the colors of the teams and a score made of bulbs ---- */

#define SCREEN_HEIGHT 7.8f
#define BULBS         0x8060d8ffu

/* x0, y0, x1, y1 from the bottom left corner, 0..1. */
typedef float Panel[4];

/* layer: how many steps in front of the screen. */
static FkVertex *add_panel(FkVertex *o, const float *screen, const Panel panel, int layer, unsigned color)
{
    float dx = screen[3] - screen[0], dz = screen[5] - screen[2];
    float step   = screen[2] > CENTRE_Z ? -.25f : .25f; /* towards the pitch */
    float z      = screen[2] + layer * step;
    float bottom = screen[1] + SCREEN_HEIGHT * panel[1], top = screen[1] + SCREEN_HEIGHT * panel[3];
    float x0 = screen[0] + dx * panel[0], z0 = z + dz * panel[0];
    float x1 = screen[0] + dx * panel[2], z1 = z + dz * panel[2];
    return add_plain(o, vec3(x0, top, z0), vec3(x0, bottom, z0), vec3(x1, bottom, z1), vec3(x1, top, z1), color);
}

static FkVertex *add_digit(FkVertex *o, const float *screen, int digit, float left)
{
    /* seven segments: top, upper right, lower right, bottom, lower left, upper left, middle */
    static const u8 LIT[10]        = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
    static const Panel SEGMENTS[7] = {{0, .88f, 1, 1},   {.82f, .5f, 1, 1}, {.82f, 0, 1, .5f}, {0, 0, 1, .12f},
                                      {0, 0, .18f, .5f}, {0, .5f, .18f, 1}, {0, .44f, 1, .56f}};
    for (int i = 0; i < 7; i++) {
        if (!(LIT[digit] >> i & 1)) continue;
        const float *s = SEGMENTS[i];
        Panel panel    = {left + s[0] * .26f, .13f + s[1] * .58f, left + s[2] * .26f, .13f + s[3] * .58f};
        o              = add_panel(o, screen, panel, 2, BULBS);
    }
    return o;
}

static FkVertex *add_screens(FkVertex *o)
{
    static const Panel BACKGROUND = {.03f, .05f, .97f, .95f}, DASH = {.47f, .38f, .53f, .46f};
    static const Panel TEAM_BARS[2] = {{.03f, .78f, .495f, .95f}, {.505f, .78f, .97f, .95f}};
    for (int i = 0; i < stadium.data->screen_count; i++) {
        const float *screen = stadium.data->screens + i * 6;
        float lo[3]         = {fminf(screen[0], screen[3]), screen[1], fminf(screen[2], screen[5])};
        float hi[3]         = {fmaxf(screen[0], screen[3]), screen[1] + SCREEN_HEIGHT, fmaxf(screen[2], screen[5])};
        if (!box_visibility(lo, hi, 0)) continue;
        o = add_panel(o, screen, BACKGROUND, 1, 0x80180a10u);
        o = add_panel(o, screen, TEAM_BARS[0], 2, stadium.screen_colors[0]);
        o = add_panel(o, screen, TEAM_BARS[1], 2, stadium.screen_colors[1]);
        o = add_panel(o, screen, DASH, 2, BULBS);
        for (int side = 0; side < 2; side++)
            o = add_digit(o, screen, stadium.score[side] > 9 ? 9 : stadium.score[side], .13f + side * .48f);
    }
    return o;
}

/* The score takes turns with the logo, and stays after a goal. */
static int shows_score(float t, float mood)
{
    if (stadium.score[0] < 0 || stadium.score[1] < 0) return 0;
    return mood > 1 || (int)(t * .14f) & 1;
}

void draw_decorations(float t, float mood)
{
    enum { MAX_VERTICES = 1700, LAST_FLAG = 1000 };
    static FkVertex vertices[MAX_VERTICES];
    FkVertex *o = add_boards(vertices, t);
    o           = add_flags(o, vertices + LAST_FLAG, t, mood);
    if (mood > 1) o = add_confetti(o, t);
    if (shows_score(t, mood)) o = add_screens(o);
    fk_draw_triangles(vertices, (o - vertices) / 3, stadium.props_texture, FK_CUTOUT);
}
