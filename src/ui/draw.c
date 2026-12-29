/* Shapes, panels, halftones and icons of the comic style. */
#include "internal.h"

/* The widest polygon is a burst of 24 points. */
enum { MAX_POINTS = 24, MAX_FIGURE_POINTS = 12 };
#define INVISIBLE   .008f /* less alpha than this is not worth drawing */
#define EDGE_MARGIN 8     /* how far out something must be to count as reaching the edge */

const unsigned PAD_COLORS[2] = {GOLD, BLUE};
Options options              = {.language = LANG_ES, .minutes = 3, .difficulty = 1, .rumble = 1, .volume = 8};
int ui_3d_parts;

float globalAlpha = 1;
float shakeX, shakeY;
float uiClock;
int texBig, texSmall, texPlain, texSheet, texHalftone, texLogo;
float squeeze = 1, squeezeAxis = CENTER_AXIS;

/* ---- easing and colour ---- */

float ease_bounce(float t)
{
    t = clampf(t, 0, 1) - 1;
    return 1 + 2.7f * t * t * t + 1.7f * t * t;
}

float ease_smooth(float t)
{
    t = clampf(t, 0, 1);
    return 1 - (1 - t) * (1 - t) * (1 - t);
}

unsigned color_mix(unsigned a, unsigned b, float t)
{
    unsigned mixed = 0;
    for (int shift = 0; shift < 24; shift += 8)
        mixed |= (unsigned)lerp(a >> shift & 255, b >> shift & 255, t) << shift;
    return mixed;
}

int color_similar(unsigned a, unsigned b)
{
    int difference = 0;
    for (int shift = 0; shift < 24; shift += 8)
        difference += abs((int)(a >> shift & 255) - (int)(b >> shift & 255));
    return difference < 90;
}

int color_luma(unsigned c)
{
    return ((c & 255) * 3 + (c >> 8 & 255) * 6 + (c >> 16 & 255)) / 10;
}

/* ---- shapes ---- */

static int fills_the_screen(void)
{
    return squeeze < 1 && squeezeAxis == CENTER_AXIS;
}

static float squeeze_x(float x)
{
    if (fills_the_screen()) {
        if (x < -EDGE_MARGIN)
            x -= 120;
        else if (x > 640 + EDGE_MARGIN)
            x += 120;
    }
    return squeezeAxis + (x - squeezeAxis) * squeeze;
}

static unsigned with_alpha(unsigned c, float a)
{
    return c | (unsigned)(clampf(a * globalAlpha, 0, 1) * 128) << 24;
}

void draw_polygon(const float *points, int count, unsigned c, float a)
{
    if (a * globalAlpha < INVISIBLE) return;
    float placed[MAX_POINTS * 2];
    for (int i = 0; i < count; i++) {
        placed[i * 2]     = squeeze_x(points[i * 2]) + shakeX;
        placed[i * 2 + 1] = points[i * 2 + 1] + shakeY;
    }
    fk_polygon(placed, count, with_alpha(c, a));
}

void draw_triangle(float x0, float y0, float x1, float y1, float x2, float y2, unsigned c, float a)
{
    float points[] = {x0, y0, x1, y1, x2, y2};
    draw_polygon(points, 3, c, a);
}

void draw_slanted(float x, float y, float w, float h, unsigned c, float a)
{
    if (w <= 0) return;
    float lean     = h * SLANT;
    float points[] = {x + lean, y, x + w + lean, y, x + w, y + h, x, y + h};
    draw_polygon(points, 4, c, a);
}

void draw_box(float x, float y, float w, float h, unsigned c, float a)
{
    float points[] = {x, y, x + w, y, x + w, y + h, x, y + h};
    draw_polygon(points, 4, c, a);
}

void draw_line(float x0, float y0, float x1, float y1, float width, unsigned c, float a)
{
    float dx = x1 - x0, dy = y1 - y0;
    float distance = sqrtf(dx * dx + dy * dy);
    if (distance < .01f) return;
    dx *= width / 2 / distance;
    dy *= width / 2 / distance;
    float points[] = {x0 - dx + dy, y0 - dy - dx, x1 + dx + dy, y1 + dy - dx,
                      x1 + dx - dy, y1 + dy + dx, x0 - dx - dy, y0 - dy + dx};
    draw_polygon(points, 4, c, a);
}

void draw_regular(float x, float y, float r, int sides, float turn, unsigned c, float a)
{
    float points[MAX_POINTS * 2];
    for (int i = 0; i < sides; i++) {
        points[i * 2]     = x + sinf(turn + i * TWO_PI / sides) * r;
        points[i * 2 + 1] = y - cosf(turn + i * TWO_PI / sides) * r;
    }
    draw_polygon(points, sides, c, a);
}

void draw_disc(float x, float y, float r, unsigned c, float a)
{
    int sides = r < 8 ? 8 : r < 26 ? 12 : 24;
    draw_regular(x, y, r, sides, .26f, c, a);
}

void draw_panel(float x, float y, float w, float h, unsigned c, float border)
{
    draw_slanted(x + 5, y + 5, w, h, INK, .45f);
    draw_slanted(x - border * 1.1f, y - border, w + border * 2.2f, h + border * 2, INK, 1);
    draw_slanted(x, y, w, h, c, 1);
}

void draw_figure(const float *points, int count, float x, float y, float scale, float turn, unsigned c, float outline)
{
    float placed[MAX_FIGURE_POINTS * 2];
    float cosine = cosf(turn) * scale, sine = sinf(turn) * scale;
    for (int i = 0; i < count; i++) {
        const float *point = points + i * 2;
        placed[i * 2]      = x + point[0] * cosine - point[1] * sine;
        placed[i * 2 + 1]  = y + point[0] * sine + point[1] * cosine;
    }
    if (outline <= 0) {
        draw_polygon(placed, count, c, 1);
        return;
    }
    for (int i = 0; i < count; i++) {
        const float *from = placed + i * 2, *to = placed + (i + 1) % count * 2;
        draw_line(from[0], from[1], to[0], to[1], outline * 2, INK, 1);
    }
}

/* ---- images ---- */

void draw_image(int texture, float x, float y, float w, float h, float u0, float v0, float u1, float v1, unsigned c,
                float a)
{
    if (a * globalAlpha < INVISIBLE) return;
    if (fills_the_screen()) {
        if (x < -EDGE_MARGIN)
            x -= 106;
        else if (x + w > 640 + EDGE_MARGIN)
            x += 106;
    }
    unsigned halved = (c >> 1 & 0x7f7f7f); /* a textured colour of 0x80 leaves the texture as it is */
    fk_image(texture, squeezeAxis + (x - squeezeAxis) * squeeze + shakeX, y + shakeY, w * squeeze, h, u0, v0, u1, v1,
             with_alpha(halved, a) + 0x010101u);
}

void draw_sheet(float x, float y, float w, float h, int u, int v, int texelsWide, int texelsHigh, float a)
{
    draw_image(texSheet, x, y, w, h, u / 256.f, v / 256.f, (u + texelsWide) / 256.f, (v + texelsHigh) / 256.f, 0xffffff,
               a);
}

/* Repeats downwards, so that the dots keep their shape. */
void draw_halftone(float x, float y, float w, float h, int mirrored, unsigned c, float a)
{
    while (h > 0) {
        float part = minf(h, w);
        draw_image(texHalftone, x, y, w, part, mirrored ? 1 : 0, 0, mirrored ? 0 : 1, part / w, c, a);
        y += part;
        h -= part;
    }
}

/* ---- icons ---- */

/* Spikes of slightly different length, with an inner point after each one. */
static float burst_radius(int i, float r)
{
    return i % 2 ? r * .74f : r * (1 + .07f * sinf(i * 7.3f));
}

void draw_burst(float x, float y, float r, int spikes, float turn, unsigned c, float a)
{
    for (int i = 0; i < spikes * 2; i++) {
        float from = turn + i * TWO_PI / 2 / spikes, to = from + TWO_PI / 2 / spikes;
        float r0 = burst_radius(i, r), r1 = burst_radius((i + 1) % (2 * spikes), r);
        draw_triangle(x, y, x + sinf(from) * r0 * 1.07f, y - cosf(from) * r0, x + sinf(to) * r1 * 1.07f,
                      y - cosf(to) * r1, c, a);
    }
}

static void draw_star(float x, float y, float r, unsigned c, float a)
{
    const float half = TWO_PI / 10;
    for (int i = 0; i < 5; i++) {
        float tip = i * TWO_PI / 5;
        draw_triangle(x, y, x + sinf(tip) * r, y - cosf(tip) * r, x + sinf(tip + half) * r * .42f,
                      y - cosf(tip + half) * r * .42f, c, a);
        draw_triangle(x, y, x + sinf(tip - half) * r * .42f, y - cosf(tip - half) * r * .42f, x + sinf(tip) * r,
                      y - cosf(tip) * r, c, a);
    }
}

/* The flag of the two teams that are not countries. */
static void draw_crest(int team, float x, float y, float w, float a)
{
    int isLegends = team == TEAM_LEGENDS;
    float h = w * .60f, border = w * .035f;
    x += w * .03f;
    y += w * .04f;
    w *= .84f;
    draw_slanted(x - border, y - border, w + border * 2, h + border * 2, INK, a);
    draw_slanted(x, y, w, h, isLegends ? RGB(0xf4ecd6) : RGB(0x24194f), a);
    if (isLegends) draw_slanted(x, y + h * .76f, w, h * .24f, INK, a);
    draw_star(x + w / 2 + h * SLANT / 2, y + h / 2, h * .43f, isLegends ? RGB(0xd9a520) : RGB(0x22d3ee), a);
}

void draw_flag(int flag, float x, float y, float w, float a)
{
    enum { FLAG_WIDTH = 64, FLAG_HEIGHT = 44, FLAGS_PER_ROW = 4 };
    if (flag >= COUNTRIES) {
        draw_crest(flag, x, y, w, a);
        return;
    }
    draw_sheet(x, y, w, w * FLAG_HEIGHT / FLAG_WIDTH, flag % FLAGS_PER_ROW * FLAG_WIDTH,
               flag / FLAGS_PER_ROW * FLAG_HEIGHT, FLAG_WIDTH, FLAG_HEIGHT, a);
}

void draw_padlock(float x, float y, float scale)
{
    draw_box(x - 7 * scale, y - 11 * scale, 14 * scale, 13 * scale, INK, 1);
    draw_box(x - 4 * scale, y - 8 * scale, 8 * scale, 9 * scale, GREY, 1);
    draw_box(x - 1.6f * scale, y - 5 * scale, 3.2f * scale, 6 * scale, INK, 1);
    draw_box(x - 10 * scale, y - 2 * scale, 20 * scale, 15 * scale, INK, 1);
    draw_box(x - 8 * scale, y, 16 * scale, 11 * scale, GOLD, 1);
    draw_box(x - 1.5f * scale, y + 3 * scale, 3 * scale, 5 * scale, INK, 1);
}
