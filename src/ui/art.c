/* Ball, mascot, trophy, pads, kits, backgrounds and the furniture of every page. */
#include "internal.h"

/* ---- ball, mascot and logo ---- */

void draw_ball(float x, float y, float r, float turn)
{
    draw_disc(x + r * .12f, y + r * .14f, r * 1.12f, INK, .4f);
    draw_disc(x, y, r * 1.13f, INK, 1);
    draw_disc(x, y, r, CREAM, 1);
    draw_regular(x, y, r * .38f, 5, turn, RED, 1);
    for (int i = 0; i < 5; i++) {
        float angle = turn + i * TWO_PI / 5, s = sinf(angle), c = -cosf(angle);
        draw_line(x + s * r * .38f, y + c * r * .38f, x + s * r * .72f, y + c * r * .72f, r * .07f, INK, 1);
        float from = angle - .30f, to = angle + .30f;
        float patch[] = {x + s * r * .66f,
                         y + c * r * .66f,
                         x + sinf(to) * r * .82f,
                         y - cosf(to) * r * .82f,
                         x + sinf(to - .06f) * r * .98f,
                         y - cosf(to - .06f) * r * .98f,
                         x + sinf(from + .06f) * r * .98f,
                         y - cosf(from + .06f) * r * .98f,
                         x + sinf(from) * r * .82f,
                         y - cosf(from) * r * .82f};
        draw_polygon(patch, 5, i % 2 ? INK : RED, 1);
    }
}

/* x, y is the centre of the piece. The last piece is the mad ball, without its pupils. */
void draw_logo_piece(int i, float x, float y, float scale, float a)
{
    const LogoPiece *piece = LOGO + i;
    float w = piece->w * scale, h = piece->h * scale;
    draw_image(texLogo, x - w / 2, y - h / 2, w, h, piece->u / 512.f, piece->v / 256.f, (piece->u + piece->tw) / 512.f,
               (piece->v + piece->th) / 256.f, 0xffffff, a);
}

/* The mad ball. Its pupils never stay still, each one at its own pace. */
void draw_mascot(float x, float y, float r)
{
    draw_logo_piece(LOGO_PIECES - 1, x, y, r / LOGO_BALL_RADIUS, 1);
    for (int i = 0; i < 2; i++) {
        const float *eye = LOGO_EYES[i]; /* position and radius, for a ball of radius 1 */
        float eyeRadius  = eye[2] * r;
        float angle      = uiClock * (i ? -5.3f : 3.7f);
        float wander     = eyeRadius * (.30f + .22f * sinf(uiClock * (2.1f + i)));
        float pupilX = x + eye[0] * r + cosf(angle) * wander, pupilY = y + eye[1] * r + sinf(angle) * wander;
        float pupil = eyeRadius * (.36f + .10f * sinf(uiClock * 7 + i * 2));
        draw_disc(pupilX, pupilY, pupil, INK, 1);
        if (r > 24) draw_disc(pupilX - pupil * .32f, pupilY - pupil * .36f, pupil * .30f, 0xffffff, 1);
    }
}

/* ---- trophy ---- */

static void draw_trophy_handles(float x, float base, float metre, float width, unsigned c)
{
    const float step = .6283f; /* half a turn in five pieces */
    for (int side = -1; side < 2; side += 2)
        for (int i = 0; i < 5; i++) {
            float from = i * step, to = from + step;
            draw_line(x + side * (.095f + .075f * sinf(from)) * metre, base - (.32f - .036f * from) * metre,
                      x + side * (.095f + .075f * sinf(to)) * metre, base - (.32f - .036f * to) * metre, width, c, 1);
        }
}

/* One slice of the profile, between two of its points. */
static void draw_trophy_slice(float x, float base, float metre, const float *low, const float *high, unsigned c,
                              float outline, int shiny)
{
    if (high[1] - low[1] < .004f) return;
    float y0 = base - low[1] * metre + outline, y1 = base - high[1] * metre - outline;
    float r0 = low[0] * metre + outline, r1 = high[0] * metre + outline;
    float body[] = {x - r1, y1, x + r1, y1, x + r0, y0, x - r0, y0};
    draw_polygon(body, 4, c, 1);
    if (!shiny) return;
    float shine[] = {x - r1 * .7f, y1, x - r1 * .35f, y1, x - r0 * .35f, y0, x - r0 * .7f, y0};
    draw_polygon(shine, 4, color_mix(c, 0xffffff, .55f), 1);
}

/* The trophy of a mod, from its profile: first the ink around it and then the colours. */
static void draw_mod_trophy(const ModTrophy *trophy, float x, float y, float scale)
{
    float height = trophy->p[trophy->n - 1][1] + (trophy->ball ? .134f : 0);
    float metre  = 92 * scale / (height > .1f ? height : .1f);
    float base   = y + 46 * scale;
    for (int painted = 0; painted < 2; painted++) {
        float outline = painted ? 0 : 3.2f * scale;
        if (trophy->handles)
            draw_trophy_handles(x, base, metre, (painted ? 4 : 10) * scale, painted ? trophy->handleColor : INK);
        for (int i = 0; i < trophy->n - 1; i++) {
            const float *point = trophy->p[i];
            unsigned c         = point[2] > .5f ? trophy->metal : trophy->baseColor;
            draw_trophy_slice(x, base, metre, point, trophy->p[i + 1], painted ? c : INK, outline, painted);
        }
        if (trophy->ball)
            draw_disc(x, base - (height - .064f) * metre, .064f * metre + outline, painted ? trophy->ballColor : INK,
                      1);
    }
}

/* x, y is the centre. */
void draw_cup(float x, float y, float scale, float turn)
{
    static const float BASE[]       = {-20, 34, 20, 34, 24, 46, -24, 46};
    static const float PLINTH[]     = {-16, 26, 16, 26, 20, 35, -20, 35};
    static const float STEM[]       = {-6, 4, 6, 4, 14, 27, -14, 27};
    static const float LEFT_ARM[]   = {-27, -26, -17, -29, 7, 6, -5, 10, -20, -6};
    static const float RIGHT_ARM[]  = {27, -26, 17, -29, -7, 6, 5, 10, 20, -6};
    static const float ARM_SHINE[]  = {-27, -26, -22, -27.5f, -1, 8, -5, 10, -20, -6};
    static const float STEM_SHINE[] = {-3, 10, 1, 10, -2, 26, -10, 26};
    (void)turn;
    if (mod.trophy) {
        draw_mod_trophy(mod.trophy, x, y, scale);
        return;
    }
    float outline = scale * 3.2f;
    FIGURE(BASE, x, y, scale, 0, 0, outline);
    FIGURE(PLINTH, x, y, scale, 0, 0, outline);
    FIGURE(STEM, x, y, scale, 0, 0, outline);
    FIGURE(LEFT_ARM, x, y, scale, 0, 0, outline);
    FIGURE(RIGHT_ARM, x, y, scale, 0, 0, outline);
    FIGURE(BASE, x, y, scale, 0, PURPLE, 0);
    FIGURE(PLINTH, x, y, scale, 0, RGB(0xe08a12), 0);
    FIGURE(STEM, x, y, scale, 0, RGB(0xffc21f), 0);
    FIGURE(LEFT_ARM, x, y, scale, 0, GOLD, 0);
    FIGURE(RIGHT_ARM, x, y, scale, 0, RGB(0xffb01f), 0);
    FIGURE(ARM_SHINE, x, y, scale, 0, RGB(0xfff3b0), 0);
    FIGURE(STEM_SHINE, x, y, scale, 0, RGB(0xfff3b0), 0);
    draw_mascot(x, y - 26 * scale, 21 * scale);
}

/* ---- things of the main menu ---- */

void draw_pad(float x, float y, float scale, unsigned c, float turn)
{
    static const float BODY[]       = {-22, -13, 22, -13, 26, 6, -26, 6};
    static const float LEFT_GRIP[]  = {-26, -10, -14, -13, -12, 8, -24, 24, -34, 24, -37, 14};
    static const float RIGHT_GRIP[] = {26, -10, 14, -13, 12, 8, 24, 24, 34, 24, 37, 14};
    float outline                   = scale * 3.4f;
    FIGURE(LEFT_GRIP, x, y, scale, turn, 0, outline);
    FIGURE(RIGHT_GRIP, x, y, scale, turn, 0, outline);
    FIGURE(BODY, x, y, scale, turn, 0, outline);
    unsigned dark = color_mix(c, INK, .22f);
    FIGURE(LEFT_GRIP, x, y, scale, turn, dark, 0);
    FIGURE(RIGHT_GRIP, x, y, scale, turn, dark, 0);
    FIGURE(BODY, x, y, scale, turn, c, 0);
    float cosine = cosf(turn) * scale, sine = sinf(turn) * scale;
#define ON_PAD(a, b) x + (a) * cosine - (b) * sine, y + (a) * sine + (b) * cosine
    draw_line(ON_PAD(-26, -3), ON_PAD(-16, -3), scale * 4, INK, 1);
    draw_line(ON_PAD(-21, -8), ON_PAD(-21, 2), scale * 4, INK, 1);
    draw_disc(ON_PAD(21, -8), scale * 2.7f, INK, 1);
    draw_disc(ON_PAD(21, 2), scale * 2.7f, INK, 1);
    draw_disc(ON_PAD(16, -3), scale * 2.7f, INK, 1);
    draw_disc(ON_PAD(26, -3), scale * 2.7f, INK, 1);
    draw_disc(ON_PAD(-9, 4), scale * 5, INK, 1);
    draw_disc(ON_PAD(9, 4), scale * 5, INK, 1);
    draw_disc(ON_PAD(-9, 3), scale * 3, GREY, 1);
    draw_disc(ON_PAD(9, 3), scale * 3, GREY, 1);
#undef ON_PAD
}

void draw_gear(float x, float y, float r, float turn, unsigned c)
{
    float savedAxis = squeezeAxis;
    /* Off the centre by nothing: teeth beyond the edge of the screen would be stretched otherwise. */
    if (squeezeAxis == CENTER_AXIS) squeezeAxis = 320.01f;
    for (int painted = 0; painted < 2; painted++) {
        unsigned color = painted ? c : INK;
        float outline  = painted ? 0 : r * .09f;
        for (int i = 0; i < 8; i++) {
            float angle = turn + i * TWO_PI / 8, sine = sinf(angle), cosine = cosf(angle);
            float tip = r * .90f + outline;
            draw_line(x + sine * r * .5f, y - cosine * r * .5f, x + sine * tip, y - cosine * tip,
                      r * .30f + outline * 2, color, 1);
        }
        draw_disc(x, y, r * .78f + outline, color, 1);
    }
    draw_disc(x, y, r * .42f, INK, 1);
    draw_disc(x, y, r * .32f, CREAM, 1);
    squeezeAxis = savedAxis;
}

void draw_goal(float x, float y, float scale)
{
    float w = 74 * scale, h = 58 * scale; /* half the goal */
    draw_box(x - w, y - h, w * 2, h * 2, INK, .30f);
    for (int i = 1; i < 10; i++)
        draw_line(x - w + i * w / 5, y - h, x - w * .82f + i * w * .82f / 5, y + h, 1.4f, CREAM, .75f);
    for (int i = 1; i < 7; i++)
        draw_line(x - w, y - h + i * h / 3.5f, x + w, y - h + i * h / 3.5f, 1.4f, CREAM, .75f);
    for (int painted = 0; painted < 2; painted++) {
        float width = (painted ? 6.5f : 13) * scale;
        unsigned c  = painted ? 0xffffff : INK;
        draw_line(x - w, y + h, x - w, y - h, width, c, 1);
        draw_line(x + w, y + h, x + w, y - h, width, c, 1);
        draw_line(x - w, y - h, x + w, y - h, width, c, 1);
    }
}

/* ---- kit ---- */

typedef struct {
    float x, y, scale, turn;
} Placement;

#define FILL(points, c) FIGURE(points, at->x, at->y, at->scale, at->turn, c, 0)

static void draw_kit_pattern(const Placement *at, int pattern, unsigned c)
{
    switch (pattern) {
    case PATTERN_STRIPES:
        for (int i = 0; i < 3; i++) {
            float left     = -14 + i * 12;
            float stripe[] = {left, 6, left + 5, 6, left + 5, 62, left, 62};
            FILL(stripe, c);
        }
        break;
    case PATTERN_HOOPS:
        for (int i = 0; i < 3; i++) {
            float top = 16 + i * 16, w = 20.8f - top * .02f;
            float hoop[] = {-w, top, w, top, w, top + 7, -w, top + 7};
            FILL(hoop, c);
        }
        break;
    case PATTERN_SASH: {
        static const float SASH[] = {-21, 8, -21, 24, 20, 56, 20, 40};
        FILL(SASH, c);
        break;
    }
    case PATTERN_CHECKS:
        for (int row = 0; row < 5; row++)
            for (int column = row % 2; column < 4; column += 2) {
                float left = -20 + column * 10, top = 7 + row * 11;
                float check[] = {left, top, left + 10, top, left + 10, top + 11, left, top + 11};
                FILL(check, c);
            }
        break;
    }
}

/* Ink hatching down one side. */
static void draw_kit_shading(const Placement *at)
{
    for (int i = 0; i < 6; i++) {
        float top      = 14 + i * 8;
        float stroke[] = {20.4f, top, 20.3f, top + 4, 11, top + 9};
        FILL(stroke, INK);
    }
}

static unsigned number_color(unsigned shirt, unsigned trim, int keeper)
{
    if (keeper || color_luma(shirt) <= 150) return CREAM;
    return color_luma(trim) > 170 ? INK : trim;
}

static void draw_kit_number(const Placement *at, int number, unsigned c)
{
    float cosine = cosf(at->turn) * at->scale, sine = sinf(at->turn) * at->scale;
    draw_text(number_text(number), at->x - 2 * cosine - 41 * sine, at->y + 41 * cosine - 14 * at->scale, 27 * at->scale,
              c, 1, ALIGN_CENTER, FONT_AUTO, 34 * at->scale);
}

/* The whole kit, about 84 x 150 at scale 1. x is the centre and y the top. number 0 for none. */
void draw_kit(float x, float y, float scale, const Kit *kit, int number, int keeper, float turn)
{
    static const float SHIRT[]        = {-21, 6, 21, 6, 20, 62, -20, 62};
    static const float LEFT_SLEEVE[]  = {-20, 5, -8, 2, -17, 24, -34, 36, -43, 26};
    static const float RIGHT_SLEEVE[] = {20, 5, 8, 2, 17, 24, 34, 36, 43, 26};
    static const float LEFT_SHORTS[]  = {-20, 62, 1, 62, -2, 92, -25, 90};
    static const float RIGHT_SHORTS[] = {20, 62, -1, 62, 2, 92, 25, 90};
    static const float LEFT_SOCK[]    = {-21, 100, -6, 100, -8, 134, -19, 134};
    static const float RIGHT_SOCK[]   = {21, 100, 6, 100, 8, 134, 19, 134};
    static const float LEFT_BOOT[]    = {-20, 133, -7, 133, -7, 144, -28, 144, -27, 138};
    static const float RIGHT_BOOT[]   = {20, 133, 7, 133, 7, 144, 28, 144, 27, 138};
    static const float NECK[]         = {-9, 3, 9, 3, 0, 14};
    static const float SHOULDERS[]    = {-12, 1, 12, 1, 10, 7, -10, 7};
#define OUTLINE(points) FIGURE(points, x, y, scale, turn, 0, 3.1f)
    OUTLINE(LEFT_SLEEVE);
    OUTLINE(RIGHT_SLEEVE);
    OUTLINE(LEFT_SOCK);
    OUTLINE(RIGHT_SOCK);
    OUTLINE(LEFT_BOOT);
    OUTLINE(RIGHT_BOOT);
    OUTLINE(LEFT_SHORTS);
    OUTLINE(RIGHT_SHORTS);
    OUTLINE(SHIRT);
    OUTLINE(SHOULDERS);
#undef OUTLINE
    const Placement *at = &(Placement){x, y, scale, turn};
    unsigned shirt = keeper ? kit->keeper : kit->shirt, sleeve = keeper ? kit->keeper : kit->sleeve;
    FILL(LEFT_SOCK, kit->socks);
    FILL(RIGHT_SOCK, color_mix(kit->socks, INK, .18f));
    FILL(LEFT_BOOT, PURPLE);
    FILL(RIGHT_BOOT, PURPLE);
    FILL(LEFT_SHORTS, keeper ? INK : kit->shorts);
    FILL(RIGHT_SHORTS, keeper ? PURPLE : color_mix(kit->shorts, INK, .16f));
    FILL(LEFT_SLEEVE, sleeve);
    FILL(RIGHT_SLEEVE, color_mix(sleeve, INK, .16f));
    FILL(SHIRT, shirt);
    if (!keeper) draw_kit_pattern(at, kit->pattern, kit->trim);
    FILL(SHOULDERS, keeper ? PURPLE : kit->trim);
    FILL(NECK, RGB(0xc98a5c));
    draw_kit_shading(at);
    if (number) draw_kit_number(at, number, number_color(shirt, kit->trim, keeper));
}

/* ---- backgrounds ---- */

/* Rays that turn around x, y and two halftones that drift. */
void draw_background(unsigned back, unsigned rays, float x, float y)
{
    enum { RAYS = 12, RAY_LENGTH = 760 };
    draw_box(-20, -20, 680, 488, back, 1);
    for (int i = 0; i < RAYS; i++) {
        float from = uiClock * .10f + i * TWO_PI / RAYS, to = from + TWO_PI / (2 * RAYS);
        draw_triangle(x, y, x + sinf(from) * RAY_LENGTH, y - cosf(from) * RAY_LENGTH, x + sinf(to) * RAY_LENGTH,
                      y - cosf(to) * RAY_LENGTH, rays, 1);
    }
    float drift = sinf(uiClock * .5f) * 14;
    draw_halftone(-20 + minf(drift, 0), -20, 250, 490, 0, color_mix(rays, INK, .28f), .5f);
    draw_halftone(420 + maxf(drift, 0), -20, 250, 490, 1, color_mix(back, 0xffffff, .5f), .45f);
}

void draw_confetti(float t, int count)
{
    static const unsigned COLORS[5] = {RED, CREAM, TEAL, PINK, BLUE};
    float savedSqueeze              = squeeze;
    squeeze                         = 1;
    for (int i = 0; i < count; i++) {
        float speed = 60 + i * 37 % 70;
        float x = (i * 173 % 660) + sinf(t * 2 + i) * 18, y = fmodf(t * speed + i * 97, 500) - 30;
        float turn = t * (2 + i % 3) + i, w = 5 + i % 4;
        float points[] = {x + cosf(turn) * w, y + sinf(turn) * w, x - sinf(turn) * w * .5f, y + cosf(turn) * w * .5f,
                          x - cosf(turn) * w, y - sinf(turn) * w, x + sinf(turn) * w * .5f, y - cosf(turn) * w * .5f};
        draw_polygon(points, 4, COLORS[i % 5], 1);
    }
    squeeze = savedSqueeze;
}

/* ---- title and footer of the pages ---- */

void draw_title(const char *s, float t)
{
    float x = -340 + 366 * ease_bounce(t * 3), w = minf(text_width(s, 27, FONT_AUTO), 420);
    draw_slanted(x - 60, 24, w + 82, 40, INK, 1);
    draw_slanted(x - 60, 66, w * .7f * ease_smooth(t * 2 - .3f) + 50, 5, RED, 1);
    draw_text(s, x + 4, 31, 27, GOLD, 1, ALIGN_LEFT, FONT_AUTO, 420);
}

/* Returns the width it takes. */
static float draw_button_name(int button, float x, float y, float a)
{
    static const char *const NAMES[] = {
        [HELP_L1_R1] = "L1/R1", [HELP_START] = "START", [HELP_L1] = "L1", [HELP_R1] = "R1",        [HELP_L2] = "L2",
        [HELP_R2] = "R2",       [HELP_L3] = "L3",       [HELP_R3] = "R3", [HELP_SELECT] = "SELECT"};
    const char *name = button == HELP_STICK ? text(TXT_STICK) : NAMES[button];
    float w          = text_width(name, 10, FONT_PLAIN) + 12;
    draw_slanted(x - 1, y - 1, w + 2, 18, INK, a);
    draw_slanted(x, y, w, 16, RGB(0x6a5c84), a);
    draw_text(name, x + w / 2 + 1.5f, y + 3, 10, CREAM, a, ALIGN_CENTER, FONT_PLAIN, 0);
    return maxf(w + 7, 33);
}

float draw_button_help(int button, float x, float y, const char *s, float a)
{
    if (button <= HELP_TRIANGLE) {
        draw_sheet(x, y - 4, 24, 24, button * 30, 177, 28, 28, a);
        x += 27;
    } else
        x += draw_button_name(button, x, y, a);
    return x + draw_text(s, x, y + 2, 12, CREAM, a, ALIGN_LEFT, FONT_OUTLINED, 0) + 16;
}

void draw_footer(float t)
{
    const float top = 402;
    float y         = top + 60 * (1 - ease_smooth(t * 3));
    draw_slanted(-40, y, 760, 60, INK, 1);
    draw_slanted(-40, y - 5, 760, 3, INK, 1);
    shakeY += y - top;
}
