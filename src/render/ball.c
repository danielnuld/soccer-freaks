/* ball.c: the ball, in any of its colourings, and the net. */
#include "internal.h"

#include "../data/models.h"
#include "../mod.h"
#include "../trophies.h"

#include <string.h>

int render_ball_skin = BALL_CLASSIC;
static int texture   = FK_NO_TEXTURE;

typedef struct {
    u8 light[3], dark[3], accent[3];
} BallColors;

static const BallColors colorings[BALLS_COUNT] = {
    [BALL_FIRE]  = {{255, 196, 40}, {120, 14, 8}, {255, 96, 16}},
    [BALL_ICE]   = {{226, 248, 255}, {28, 92, 176}, {110, 206, 255}},
    [BALL_NEON]  = {{40, 36, 66}, {60, 255, 150}, {255, 60, 200}},
    [BALL_GOLD]  = {{255, 222, 110}, {150, 92, 14}, {255, 250, 214}},
    [BALL_FREAK] = {{255, 246, 214}, {104, 44, 170}, {255, 64, 120}},
};

/* From dark to light by its brightness, and towards the accent where the classic ball is red. */
static u32 recolor(u32 color, const BallColors *to)
{
    int rgb[3] = {color & 255, color >> 8 & 255, color >> 16 & 255};
    int high = rgb[0], low = rgb[0];
    for (int c = 1; c < 3; c++) {
        if (rgb[c] > high) high = rgb[c];
        if (rgb[c] < low) low = rgb[c];
    }
    float saturation = high > 60 ? (float)(high - low) / high : 0;
    float lightness  = (rgb[0] + rgb[1] + rgb[2]) / 765.f;
    float accent     = saturation > .7f ? 1 : saturation > .35f ? (saturation - .35f) / .35f : 0;
    u32 result       = color & 0xff000000u;
    for (int c = 0; c < 3; c++) {
        float value = to->dark[c] + (to->light[c] - to->dark[c]) * lightness;
        value += (to->accent[c] - value) * accent;
        result |= (u32)value << c * 8;
    }
    return result;
}

void ball_forget(void)
{
    texture = FK_NO_TEXTURE;
}

static void create_texture(void)
{
    static u32 palette[256] __attribute__((aligned(64)));
    const u32 *classic = (const u32 *)PAL_BALL;
    for (int i = 0; i < 256; i++)
        palette[i] = render_ball_skin == BALL_CLASSIC ? classic[i] : recolor(classic[i], &colorings[render_ball_skin]);
    FkTexture image = {
        .pixels = T_BALL, .palette = palette, .width = BALL_TEXTURE_WIDTH, .height = BALL_TEXTURE_HEIGHT, .bits = 8};
    if (mod.ball) {
        image.palette = mod.ball;
        image.pixels  = mod.ball + sizeof palette;
    }
    texture = fk_texture_create(&image);
}

void render_ball(const Ball *ball, int shadow)
{
    static const FkSkinMesh mesh = {M_BALL, NQ_BALL, NT_BALL};
    Mat4 bone                    = {{0}};
    for (int column = 0; column < 3; column++)
        memcpy(&bone.m[column * 4], &ball->rot[column * 3], 3 * sizeof(float));
    bone.m[12] = ball->p.x;
    bone.m[13] = ball->p.y;
    bone.m[14] = ball->p.z;
    bone.m[15] = 1;
    if (shadow) {
        fk_draw_skinned_shadow(&mesh, &bone, 1);
        return;
    }
    if (texture == FK_NO_TEXTURE) create_texture();
    fk_draw_skinned(&mesh, texture, &bone, 1, 0);
}

/* ---- net ---- */

enum { MAX_CORDS = 2 * NET_POINTS };
static u16 cords[MAX_CORDS][2];
static int cord_count;

static void tie(int a, int b)
{
    cords[cord_count][0] = a;
    cords[cord_count][1] = b;
    cord_count++;
}

/* The top row hangs from the bar, which already draws that edge of the back panel. */
static void tie_panel(int first, int columns, int rows, int skips_top)
{
    for (int row = 0; row < rows; row++) {
        for (int column = 0; column < columns; column++) {
            int point = first + row * columns + column;
            if (column < columns - 1 && !(skips_top && row == 0)) tie(point, point + 1);
            if (row < rows - 1) tie(point, point + columns);
        }
    }
}

void render_net(const Vec3 *points)
{
    if (!cord_count) {
        tie_panel(0, NET_COLUMNS, NET_ROWS, 1);
        for (int side = 0; side < 2; side++)
            tie_panel(NET_COLUMNS * NET_ROWS + side * NET_SIDE_COLUMNS * NET_SIDE_ROWS, NET_SIDE_COLUMNS, NET_SIDE_ROWS,
                      0);
    }
    fk_draw_lines(points, NET_POINTS, cords, cord_count, FK_RGBA(255, 255, 255, 88));
}
