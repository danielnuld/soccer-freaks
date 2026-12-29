/* The three fonts. */
#include "internal.h"

#define TITLE_SIZE   18.5f /* from here on FONT_AUTO is the big font */
#define SMALLEST_BIG 10.5f /* and it is still readable when it shrinks down to this */

typedef struct {
    const Glyph *glyphs;
    int count;
    const int *texture;
    float textureWidth, textureHeight;
    float capHeight, spacing; /* in texels */
} Font;

#define GLYPHS_OF(table) table, sizeof table / sizeof *table
static const Font FONTS[] = {
    [FONT_PLAIN]    = {GLYPHS_OF(GLYPHS_PLAIN), &texPlain, 256, 128, CAP_SMALL, .5f},
    [FONT_OUTLINED] = {GLYPHS_OF(GLYPHS_SMALL), &texSmall, 256, 128, CAP_SMALL, 1.3f},
    [FONT_BIG]      = {GLYPHS_OF(GLYPHS_BIG), &texBig, 512, 256, CAP_BIG, 3.4f},
};

int missingGlyphs;

static const Glyph *find_glyph(const Font *font, unsigned c)
{
    int low = 0, high = font->count - 1;
    while (low <= high) {
        int middle         = (low + high) / 2;
        const Glyph *glyph = font->glyphs + middle;
        if (glyph->c == c) return glyph;
        if (glyph->c < c)
            low = middle + 1;
        else
            high = middle - 1;
    }
    return NULL;
}

/* The fonts only have capitals, and the degree sign instead of the masculine ordinal. */
static unsigned to_capital(unsigned c)
{
    enum { ORDINAL = 0xba, DEGREE = 0xb0, A_GRAVE = 0xe0, DIVISION = 0xf7, Y_DIAERESIS = 0xff };
    if (c >= 'a' && c <= 'z') return c - 32;
    if (c >= A_GRAVE && c < Y_DIAERESIS && c != DIVISION) return c - 32;
    return c == ORDINAL ? DEGREE : c;
}

static unsigned next_letter(const char **s)
{
    const unsigned char *p = (const unsigned char *)*s;
    unsigned c             = *p++;
    if (c >= 0xc0 && c < 0xe0 && (*p & 0xc0) == 0x80)
        c = (c & 31) << 6 | (*p++ & 63);
    else if (c >= 0xe0 && p[0] && p[1]) {
        c = (c & 15) << 12 | (p[0] & 63) << 6 | (p[1] & 63);
        p += 2;
    }
    *s = (const char *)p;
    return to_capital(c);
}

static void draw_glyph(const Font *font, const Glyph *glyph, float x, float baseline, float scale, unsigned c, float a)
{
    draw_image(*font->texture, x + glyph->dx * scale, baseline + glyph->dy * scale, glyph->w * scale, glyph->h * scale,
               glyph->x / font->textureWidth, glyph->y / font->textureHeight,
               (glyph->x + glyph->w) / font->textureWidth, (glyph->y + glyph->h) / font->textureHeight, c, a);
}

/* Draws, or only measures when it is not visible. Returns the width. */
static float run_text(const char *s, float x, float y, float size, unsigned c, float a, int fontId, int visible)
{
    if (fontId == FONT_AUTO) fontId = size >= TITLE_SIZE ? FONT_BIG : FONT_OUTLINED;
    const float start = x;
    while (*s) {
        unsigned letter = next_letter(&s);
        if (letter == ' ') {
            x += size * .30f;
            continue;
        }
        const Font *font   = &FONTS[fontId];
        const Glyph *glyph = find_glyph(font, letter);
        float spacing      = font->spacing;
        if (!glyph && fontId == FONT_BIG) { /* it lacks some signs that the small one has */
            font    = &FONTS[FONT_OUTLINED];
            glyph   = find_glyph(font, letter);
            spacing = 0;
        }
        if (!glyph) {
            missingGlyphs++;
            continue;
        }
        float scale = size / font->capHeight;
        if (visible) draw_glyph(font, glyph, x, y + size, scale, c, a);
        x += (glyph->av + spacing) * scale;
    }
    return x - start;
}

float text_width(const char *s, float size, int font)
{
    return run_text(s, 0, 0, size, 0, 0, font, 0);
}

/* The size at which the text fits. A title that would become unreadable changes to the outlined font. */
static float shrink_to_fit(const char *s, float size, float width, float maxWidth, int *font)
{
    float shrunk = size * (maxWidth / width);
    if (*font != FONT_AUTO || size < TITLE_SIZE) return shrunk;
    if (shrunk >= SMALLEST_BIG) {
        *font = FONT_BIG;
        return shrunk;
    }
    *font = FONT_OUTLINED;
    width = text_width(s, size, *font);
    return width > maxWidth ? size * (maxWidth / width) : size;
}

float draw_text(const char *s, float x, float y, float size, unsigned c, float a, int align, int font, float maxWidth)
{
    float width = text_width(s, size, font);
    if (maxWidth > 0 && width > maxWidth) {
        float shrunk = shrink_to_fit(s, size, width, maxWidth, &font);
        y += (size - shrunk) / 2;
        size  = shrunk;
        width = text_width(s, size, font);
    }
    run_text(s, x - width * align / 2, y, size, c, a, font, 1);
    return width;
}

void ui_text(float x, float y, float size, unsigned color, int align, const char *utf8)
{
    float savedAlpha = globalAlpha, savedAxis = squeezeAxis;
    globalAlpha = 1;
    squeezeAxis = x;
    squeeze     = fk_video_aspect();
    draw_text(utf8, x, y, size, color & 0xffffff, (color >> 24) / 128.f, align, FONT_AUTO, 0);
    globalAlpha = savedAlpha;
    squeezeAxis = savedAxis;
}

/* The space closest to the middle, or -1. */
static int middle_space(const char *s)
{
    int length = strlen(s), best = -1;
    for (int i = 0; i < length; i++) {
        if (s[i] != ' ') continue;
        if (best < 0 || abs(i - length / 2) < abs(best - length / 2)) best = i;
    }
    return best;
}

/* In one line when it fits. */
void draw_text_two_lines(const char *s, float x, float y, float size, unsigned c, float maxWidth)
{
    char line[96];
    snprintf(line, sizeof line, "%s", s);
    int split = text_width(line, size, FONT_PLAIN) > maxWidth ? middle_space(line) : -1;
    if (split <= 0) {
        draw_text(line, x, y + size / 2, size, c, 1, ALIGN_CENTER, FONT_PLAIN, maxWidth);
        return;
    }
    line[split] = 0;
    draw_text(line, x + 1, y, size, c, 1, ALIGN_CENTER, FONT_PLAIN, maxWidth);
    draw_text(line + split + 1, x - 2, y + size + 4, size, c, 1, ALIGN_CENTER, FONT_PLAIN, maxWidth);
}

/* The letters fall one after another and then sway. */
void draw_text_wavy(const char *s, float x, float y, float size, unsigned c, float t, float amplitude)
{
    x -= text_width(s, size, FONT_AUTO) / 2;
    for (int i = 0; *s; i++) {
        const char *next = s;
        next_letter(&next);
        char letter[5] = {0};
        memcpy(letter, s, next - s);
        float landed = ease_bounce((t - i * .045f) * 3.2f), width = text_width(letter, size, FONT_AUTO);
        if (t > i * .045f) {
            float sway = sinf(uiClock * 4 - i * .6f) * amplitude;
            draw_text(letter, x + width / 2, y - (1 - landed) * 60 + sway + size * (1 - landed) / 2,
                      size * maxf(landed, .05f), c, 1, ALIGN_CENTER, FONT_AUTO, 0);
        }
        x += width;
        s = next;
    }
}

const char *number_text(int n)
{
    static char buffers[8][12];
    static int next;
    next = (next + 1) & 7;
    snprintf(buffers[next], sizeof buffers[next], "%d", n);
    return buffers[next];
}

const char *last_name(const char *fullName)
{
    const char *space = strchr(fullName, ' ');
    return space ? space + 1 : fullName;
}
