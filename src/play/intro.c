/* intro.c: plays the opening film. The last blow of the music falls when the ball breaks the logo of the title page. */
#include "../sound.h"
#include "../stadium.h"
#include "internal.h"
#include <math.h>

#define BLACK_BAR 44 /* height of each one: the film is wider than the screen */
#define INK_TEXT  0x80181010u
#define WHITE     0x80f2fdffu
#define YELLOW    0x801fd2ffu

/* 0x80 is opaque. */
static unsigned faded(unsigned color, float alpha)
{
    return (unsigned)alpha << 24 | color;
}

/* Lines from the edges that leave the centre clear. They change 18 times per second. */
static void draw_speed_lines(float strength, unsigned color)
{
    enum { LINES = 26 };
    int seed       = (int)(view_time * 18);
    unsigned faint = faded(color, 0x58 * minf(1, strength));
    for (int i = 0; i < LINES; i++) {
        unsigned r     = (unsigned)(i * 7919 + seed * 104729) * 2654435761u;
        float angle    = (i + (r >> 8 & 255) / 255.f) * .2417f;
        float start    = .62f + (r >> 16 & 255) / 255.f * .22f + (1 - strength) * .2f;
        float half     = .012f + (r >> 24) / 255.f * .016f;
        float points[] = {320 + sinf(angle) * start * 400, 224 + cosf(angle) * start * 260,
                          320 + sinf(angle - half) * 560,  224 + cosf(angle - half) * 400,
                          320 + sinf(angle + half) * 560,  224 + cosf(angle + half) * 400};
        fk_polygon(points, 3, faint);
    }
}

/* The name of the star and, once it is out, the power in its color. since: seconds since then. */
static void draw_hero_card(int hero, int power, float since)
{
    const char *name = star_name(hero);
    ui_text(43, 325, 30, INK_TEXT, 0, name);
    ui_text(40, 322, 30, WHITE, 0, name);
    if (!power) return;
    float opened       = since < .16f ? since / .16f : 1;
    float right        = 40 + 400 * opened;
    unsigned color     = 0x80000000u | POWER_COLORS[power];
    float background[] = {30, 398, 42, 360, right + 12, 360, right, 398};
    float mark[]       = {34, 395, 44, 363, 56, 363, 46, 395};
    fk_polygon(background, 4, INK_TEXT);
    fk_polygon(mark, 4, color);
    if (opened < 1) return;
    float size = 30 + (since < .3f ? (.3f - since) * 30 : 0);
    ui_text(66, 363, size, color, 0, text(TXT_POWER + power - 1));
}

/* The first three lines tell the story; the last two shout. */
static void draw_caption(int caption)
{
    const char *line = text(TXT_INTRO + caption);
    float size       = caption < 3 ? 25 : caption == 3 ? 40 : 30;
    ui_text(322, 352, size, INK_TEXT, 1, line);
    ui_text(320, 350, size, caption < 3 ? WHITE : YELLOW, 1, line);
}

static unsigned half_white(unsigned color)
{
    return (color >> 1 & 0x7f7f7f) + 0x7f7f7f;
}

static void draw_titles(const IntroShot *shot, float t, float power_time)
{
    const float FLASH = .12f, FADE_IN = .5f;
    fk_rect(0, 0, 640, BLACK_BAR, 0x80000000);
    fk_rect(0, 448 - BLACK_BAR, 640, BLACK_BAR, 0x80000000);
    if (shot->speed_lines > 0)
        draw_speed_lines(shot->speed_lines, shot->power ? half_white(POWER_COLORS[shot->power]) : 0xffffff);
    if (shot->hero || shot->power) draw_hero_card(shot->hero, shot->power, power_time);
    if (shot->caption >= 0) draw_caption(shot->caption);
    if (shot->since_impact < FLASH)
        fk_rect(0, BLACK_BAR, 640, 360, faded(0xffffff, 0x60 * (1 - shot->since_impact / FLASH)));
    if (t < FADE_IN) fk_rect(0, 0, 640, 448, faded(0, 0x80 * (1 - t * 2)));
    if (t > 1) ui_skip_hint();
}

/* A button already down when the film starts does not count. */
static int is_skipped(const PadInput pads[2])
{
    static int was_released;
    int pressed = (pads[0].buttons | pads[1].buttons) & (BTN_START | BTN_PASS);
    if (!pressed) was_released = 1;
    return pressed && was_released;
}

static void draw_shot(const IntroShot *shot, float t, float power_time, float dt)
{
    draw_world();
    if (ui_smooth) fk_antialias();
    fk_depth_write(0);
    draw_titles(shot, t, power_time);
    fk_depth_write(1);
    sound_frame(MIX_REPLAY, 0, crowd_mood, dt);
    fk_frame_end();
}

static void run_film(void)
{
    float t = 0, power_time = 0;
    int music_on = 0, last_power = POWER_NONE;
    pads_restart_clock();
    for (;;) {
        PadInput pads[2];
        float dt = pads_read(pads);
        t += pads_real_time();
        view_time += dt;
        if (t >= INTRO_LENGTH) return;
        if (is_skipped(pads)) {
            sound_hush();
            return;
        }
        if (!music_on && t >= PROLOGUE_LENGTH) {
            music_on = 1;
            t        = PROLOGUE_LENGTH; /* the first bar starts with the music */
            sound_play(SND_INTRO, 1, 0);
        }
        IntroShot shot = intro_stage(t);
        power_time     = shot.power == last_power ? power_time + dt : 0;
        last_power     = shot.power;
        draw_shot(&shot, t, power_time, dt);
    }
}

void intro_play(void)
{
    static const MatchConfig STAGE = {
        .team = {1, 6}, .human = {-1, -1}, .minutes = 1, .difficulty = 2, .knockout = 1, .seed = 3};
    session_start(&STAGE);
    stadium_celebrate(-1);
    dress_stars();
    sound_volume(options.volume, options.volume);
    run_film();
    intro_strike_set();
    render_free();
    ui_load();
    view_time = 0;
}
