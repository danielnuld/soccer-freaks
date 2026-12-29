/* Wipe, replay label, missing pad and the pause menu. */
#include "internal.h"

/* ---- wipe between scenes: five diagonal bands close over the picture, show the logo and open again ---- */

enum { WIPE_BANDS = 5, BAND_STEP = 92, BAND_HEIGHT = 94 };

/* Speed lines that run along a band between x0 and x1. */
static void draw_band_lines(int band, float u, float x0, float x1, float y, int goesRight)
{
    float width    = x1 - x0;
    unsigned color = band == 2 ? INK : CREAM;
    for (int i = 0; i < 7; i++) {
        float lineY  = y + 8 + (i * 37 + band * 13) % 80;
        float length = 90 + (i * 53 + band * 29) % 170;
        float x      = x0 + fmodf(i * 131 + band * 71 + (goesRight ? u : 1 - u) * 1500, width + length) - length;
        float begin  = maxf(x, x0);
        float end    = minf(x + length, x1);
        if (end > begin) draw_line(begin, lineY, end, lineY, 1.5f + i % 3, color, .55f);
    }
}

static void draw_wipe_band(int band, float u, unsigned color)
{
    const unsigned colors[WIPE_BANDS] = {INK, color, CREAM, color_mix(color, INK, .35f), INK};
    unsigned dots                     = band == 2 ? color : band == 1 ? CREAM : color_mix(color, INK, band ? .6f : .2f);
    int goesRight                     = !(band & 1);
    float close                       = ease_smooth((u - band * .035f) / .27f);
    float open                        = clampf((u - .58f - band * .035f) / .27f, 0, 1);
    float y                           = -4 + band * BAND_STEP;
    open *= open;
    float x0 = goesRight ? lerp(-120, 780, open) : lerp(790, -120, close);
    float x1 = goesRight ? lerp(-150, 760, close) : lerp(760, -150, open);
    if (x1 - x0 < 1) return;

    float width     = x1 - x0;
    float corner[8] = {x0 + 24, y, x1 + 24, y, x1 - 10, y + BAND_HEIGHT, x0 - 10, y + BAND_HEIGHT};
    float front     = goesRight ? x1 : x0;
    draw_polygon(corner, 4, colors[band], 1);
    draw_halftone(x0 + (goesRight ? width * .45f : 0), y, width * .55f, BAND_STEP, goesRight, dots, .75f);
    draw_band_lines(band, u, x0, x1, y, goesRight);
    draw_line(front + 24, y, front - 10, y + BAND_HEIGHT, 7, INK, 1);
    draw_line(x0, y, x1, y, 4, INK, 1);
}

static void draw_wipe_logo(float u, unsigned color)
{
    static const float SHIELD[] = {-62, -66, 0, -82, 62, -66, 58, 18, 0, 78, -58, 18};
    static const float FIELD[]  = {-54, -59, 0, -73, 54, -59, 50, 14, 0, 67, -50, 14};
    const float x = 320, y = 214;
    float size = u < .5f ? ease_bounce((u - .13f) / .24f) : 1 - clampf((u - .62f) / .16f, 0, 1);
    if (u < .13f || size < .03f) return;
    squeeze = fk_video_aspect();
    draw_burst(x + 6, y + 8, 150 * size, 15, u * 1.5f, INK, .5f);
    draw_burst(x, y, 152 * size, 15, u * 1.5f, INK, 1);
    draw_burst(x, y, 140 * size, 15, u * 1.5f, color, 1);
    FIGURE(SHIELD, x, y, size, 0, 0, 5 * size);
    FIGURE(SHIELD, x, y, size, 0, GOLD, 0);
    FIGURE(FIELD, x, y, size, 0, RGB(0x2456b8), 0);
    draw_mascot(x, y - 18 * size, 54 * size);
    draw_ball(lerp(-80, 720, u), 372 - fabsf(sinf(u * 9)) * 60, 26, u * 16);
    draw_slanted(x - 94 * size, y + 24 * size, 184 * size, 32 * size, INK, 1);
    draw_slanted(x - 90 * size, y + 27 * size, 176 * size, 26 * size, RED, 1);
    draw_text("SOCCER FREAKS", x, y + 32 * size, 16 * size, CREAM, 1, 1, FONT_BIG, 160 * size);
}

/* u goes from 0 to 1. Between .42 and .58 nothing behind can be seen: that is when to change the scene. */
void ui_wipe(float u, unsigned color)
{
    if (u <= 0 || u >= 1) return;
    color &= 0xffffff;
    overlay_begin();
    squeeze = 1;
    for (int band = 0; band < WIPE_BANDS; band++)
        draw_wipe_band(band, u, color);
    draw_wipe_logo(u, color);
}

/* ---- labels ---- */

void ui_replay_label(float dt, int canSkip)
{
    uiClock += dt;
    overlay_begin();
    squeezeAxis = 0;
    float width = text_width(text(TXT_REPLAY), 13, FONT_PLAIN) + 40;
    draw_slanted(26, 22, width + 6, 26, INK, 1);
    draw_slanted(29, 25, width, 20, PURPLE, 1);
    if (fmodf(uiClock, 1) < .6f) draw_disc(43, 35, 5, RED, 1);
    draw_text(text(TXT_REPLAY), 56, 28.5f, 13, CREAM, 1, 0, FONT_PLAIN, 0);
    if (canSkip) {
        squeezeAxis = 640;
        draw_button_help(0, 598 - text_width(text(TXT_SKIP), 13, FONT_PLAIN), 26, text(TXT_SKIP), .85f);
    }
    squeezeAxis = 320;
}

void ui_skip_hint(void)
{
    overlay_begin();
    squeezeAxis = 640;
    float width = text_width(text(TXT_SKIP), 13, FONT_PLAIN) + 70;
    draw_slanted(628 - width, 22, width, 26, INK, .7f);
    draw_button_help(5, 636 - width, 28, text(TXT_SKIP), .95f);
    squeezeAxis = 320;
}

/* missing: bit 0 the first pad, bit 1 the second. */
void ui_pad_missing(int missing, float y)
{
    static const char *const PADS[4] = {"", "1", "2", "1, 2"};
    if (!missing) return;
    char message[64];
    snprintf(message, sizeof message, "%s (%s)", text(TXT_CONNECT_PAD), PADS[missing & 3]);
    overlay_begin();
    float width = text_width(message, 14, FONT_PLAIN) + 40;
    draw_slanted(320 - width / 2, y, width, 28, INK, .95f);
    draw_text(message, 322, y + 7, 14, GOLD, 1, 1, FONT_PLAIN, 0);
}

unsigned ui_team_color(int side)
{
    return side_color(side & 1);
}

/* ---- substitutions: the players on the pitch at the left, the bench at the right ---- */

static struct {
    int starter;    /* place on the pitch, from 1: the goalkeeper stays */
    int substitute; /* index in the squad, from TEAM_SIZE */
    int isOnBench;  /* which column the cursor is in */
} subs;

static void move_subs_cursor(int step)
{
    enum { FIELD_PLAYERS = TEAM_SIZE - 1, BENCH = SQUAD_SIZE - TEAM_SIZE };
    if (subs.isOnBench)
        subs.substitute = TEAM_SIZE + (subs.substitute - TEAM_SIZE + step + BENCH) % BENCH;
    else
        subs.starter = 1 + (subs.starter - 1 + step + FIELD_PLAYERS) % FIELD_PLAYERS;
}

/* Returns 1 to go back to the pause menu. */
static int subs_input(int side, int keys)
{
    if (keys & (KEY_UP | KEY_DOWN)) move_subs_cursor(keys & KEY_UP ? -1 : 1);
    if (keys & KEY_SQUARE) match_request_sub(side, subs.starter, -1);
    if (keys & KEY_BACK) {
        if (!subs.isOnBench) return 1;
        subs.isOnBench = 0;
    }
    if (keys & (KEY_ACCEPT | KEY_RIGHT) && !subs.isOnBench && match_player(side * TEAM_SIZE + subs.starter)->active)
        subs.isOnBench = 1;
    else if (keys & KEY_LEFT)
        subs.isOnBench = 0;
    else if (keys & KEY_ACCEPT && subs.isOnBench && match_request_sub(side, subs.starter, subs.substitute))
        subs.isOnBench = 0;
    return 0;
}

/* Panel with what both columns have in common. */
static void draw_squad_panel(int side, int squadIndex, float x, float y, float w, float h, int isSelected, int canPlay)
{
    const PlayerInfo *info = &TEAMS[matchSetup.team[side]].players[squadIndex];
    float condition        = match_condition(side, squadIndex);
    unsigned color         = !canPlay ? RGB(0x8a7ea0) : isSelected ? INK : CREAM;
    unsigned bar           = condition > .55f ? RGB(0x25d06a) : condition > .3f ? GOLD : RED;
    draw_panel(x, y, w, h, isSelected ? GOLD : PURPLE, 3);
    draw_text(number_text(info->number), x + 20, y + 5, 14, color, 1, 1, FONT_PLAIN, 0);
    draw_text(last_name(info->name), x + 36, y + 5, 14, color, 1, 0, FONT_PLAIN, 104);
    draw_text(number_text(player_rating(info, 0)), x + w - 12, y + 5, 15, canPlay && !isSelected ? GOLD : color, 1, 2,
              FONT_PLAIN, 0);
    draw_slanted(x + 34, y + h - 13, 104, 6, INK, 1);
    draw_slanted(x + 34, y + h - 13, 104 * condition, 6, bar, 1);
}

static void draw_starter(int side, int place)
{
    const float x = 28, w = 344, h = 40;
    const PlayerView *player = match_player(side * TEAM_SIZE + place);
    int squadIndex           = match_squad_index(side * TEAM_SIZE + place);
    int requested            = match_requested_sub(side, place);
    int isSelected           = subs.starter == place;
    float y                  = 104 + (place - 1) * 47;
    draw_squad_panel(side, squadIndex, x, y, w, h, isSelected, player->active);
    if (match_is_injured(side, squadIndex)) draw_cross(x + 152, y + h - 11, 6);
    if (player->yellows) draw_slanted(x + 164, y + h - 18, 9, 13, RGB(0xffc61a), 1);
    if (!player->active) draw_slanted(x + 164, y + h - 18, 9, 13, RGB(0xff3a2a), 1);
    if (requested < 0) {
        draw_text(text(TXT_POSITION + place), x + 188, y + h - 16, 10, isSelected ? INK : GREY, 1, 0, FONT_PLAIN, 100);
        return;
    }
    const char *name = TEAMS[matchSetup.team[side]].players[requested].name;
    draw_triangle(x + 190, y + h - 6, x + 200, y + h - 6, x + 195, y + h - 15, RGB(0x25d06a), 1);
    draw_text(last_name(name), x + 206, y + h - 17, 12, isSelected ? INK : RGB(0x8dff9f), 1, 0, FONT_PLAIN, 100);
}

static int active_player_from(int side, int squadIndex)
{
    for (int i = 0; i < TEAM_SIZE; i++) {
        if (match_squad_index(side * TEAM_SIZE + i) == squadIndex) return 1;
    }
    return 0;
}

static void draw_substitute(int side, int squadIndex)
{
    const float x = 410, w = 206, h = 54;
    int canEnter   = match_can_enter(side, squadIndex);
    int isSelected = subs.isOnBench && subs.substitute == squadIndex;
    float y        = 104 + (squadIndex - TEAM_SIZE) * 62;
    draw_squad_panel(side, squadIndex, x, y, w, h, isSelected, canEnter);
    if (canEnter) return;
    draw_text(text(active_player_from(side, squadIndex) ? TXT_ON_PITCH : TXT_ALREADY_OFF), x + w - 12, y + h - 17, 10,
              RGB(0x8a7ea0), 1, 2, FONT_PLAIN, 60);
}

/* pad: the one that asked. t: 0 when it has just opened. Returns 1 to go back. */
static int subs_menu(float t, int keys, int pad)
{
    int side = matchSetup.human[1] == pad && matchSetup.human[0] != pad;
    if (t <= 0) {
        subs.starter    = 1;
        subs.substitute = TEAM_SIZE;
        subs.isOnBench  = 0;
    }
    if (subs_input(side, keys)) return 1;
    draw_title(text(TXT_SUBS), t);
    draw_text(text(TXT_SUB_NOTE), 34, 80, 13, GOLD, 1, 0, FONT_OUTLINED, 340);
    draw_text(text(subs.isOnBench ? TXT_SUB_WHO : TXT_BENCH), 420, 80, 15, CREAM, 1, 0, FONT_OUTLINED, 190);
    for (int place = 1; place < TEAM_SIZE; place++)
        draw_starter(side, place);
    for (int squadIndex = TEAM_SIZE; squadIndex < SQUAD_SIZE; squadIndex++)
        draw_substitute(side, squadIndex);
    float x = draw_button_help(0, 30, 412, text(TXT_ACCEPT), 1);
    x       = draw_button_help(1, x, 412, text(TXT_BACK), 1);
    if (match_requested_sub(side, subs.starter) >= 0) draw_button_help(2, x, 412, text(TXT_CANCEL), 1);
    return 0;
}

/* ---- pause ---- */

typedef enum { PAUSE_MENU, PAUSE_CONTROLS, PAUSE_QUIT, PAUSE_SUBS } PauseScreen;
enum { ITEM_RESUME, ITEM_SUBS, ITEM_CONTROLS, ITEM_QUIT, PAUSE_ITEMS };
enum { ITEM_NO, ITEM_YES, QUIT_ITEMS };
enum { STAY_PAUSED, RESUME_MATCH, QUIT_MATCH }; /* what ui_pause_frame returns */

static struct {
    int isOpen;
    PauseScreen screen;
    float t; /* seconds in this screen */
    int cursor;
    int pad; /* the one making substitutions */
} pauseMenu;

static void enter_pause_screen(PauseScreen screen, int cursor, float t)
{
    pauseMenu.screen = screen;
    pauseMenu.cursor = cursor;
    pauseMenu.t      = t;
}

/* t is not zero, so that the entrance is not seen again in full. */
static void back_to_pause_menu(float t)
{
    enter_pause_screen(PAUSE_MENU, pauseMenu.cursor, t);
}

static void draw_pause_title(float t)
{
    float width = text_width(text(TXT_PAUSE), 44, FONT_AUTO);
    float x     = -300 + 330 * ease_bounce(t * 3);
    draw_slanted(x - 60, 58, width + 90, 66, INK, 1);
    draw_slanted(x - 60, 126, width + 40, 6, RED, 1);
    draw_text(text(TXT_PAUSE), x + 8, 69, 44, GOLD, 1, 0, FONT_AUTO, 0);
}

static void draw_pause_items(const short *labels, int count, float top, float t)
{
    for (int i = 0; i < count; i++) {
        int isSelected = i == pauseMenu.cursor;
        float shown    = ease_bounce((t - .06f - i * .06f) * 4);
        float x        = -340 + (372 - i * 10 + isSelected * 12) * shown;
        float y        = top + i * 56;
        float sway     = isSelected ? sinf(uiClock * 9) * 1.3f : 0;
        draw_panel(x + sway, y, 250 + isSelected * 26, 42, isSelected ? GOLD : PURPLE, 3);
        if (isSelected) draw_slanted(x, y, 12, 42, RED, 1);
        draw_text(text(labels[i]), x + 34, y + 11, 21, isSelected ? CREAM : GREY, 1, 0, FONT_AUTO, 224);
    }
}

/* Frames on time, the slowest one and the level of savings: to tune the game on a console. */
static void draw_performance(void)
{
    char line[48];
    snprintf(line, sizeof line, "%s %d%%   %d ms   N%d", text(TXT_SMOOTHNESS), fk_quality_smoothness(),
             (int)(fk_quality_worst() * 16.7f + .5f), fk_quality_level());
    draw_text(line, 620, 418, 10, GREY, .8f, 2, FONT_OUTLINED, 0);
}

static void draw_pause_menu(void)
{
    static const short MENU_LABELS[PAUSE_ITEMS] = {TXT_RESUME, TXT_SUBS, TXT_CONTROLS, TXT_QUIT};
    static const short QUIT_LABELS[QUIT_ITEMS]  = {TXT_NO, TXT_YES};
    draw_pause_title(pauseMenu.t);
    if (pauseMenu.screen == PAUSE_QUIT) {
        int warning = menu.mode == ENTRY_CUP && hasCup ? TXT_LOSES_CUP : TXT_LOSES_PROGRESS;
        draw_text(text(TXT_QUIT_SURE), 38, 154, 18, CREAM, 1, 0, FONT_OUTLINED, 420);
        draw_text(text(warning), 36, 180, 12, GOLD, 1, 0, FONT_OUTLINED, 420);
        draw_pause_items(QUIT_LABELS, QUIT_ITEMS, 214, pauseMenu.t);
    } else {
        draw_pause_items(MENU_LABELS, PAUSE_ITEMS, 164, pauseMenu.t);
    }
    float x = draw_button_help(0, 30, 404, text(TXT_ACCEPT), 1);
    draw_button_help(1, x, 404, text(TXT_BACK), 1);
    draw_performance();
}

static int quit_input(int keys)
{
    if (keys & KEY_START) return RESUME_MATCH;
    if (keys & KEY_ACCEPT && !(keys & KEY_BACK) && pauseMenu.cursor == ITEM_YES) return QUIT_MATCH;
    if (keys & (KEY_BACK | KEY_ACCEPT)) enter_pause_screen(PAUSE_MENU, ITEM_QUIT, .2f);
    return STAY_PAUSED;
}

static int menu_input(int keys)
{
    if (keys & (KEY_BACK | KEY_START)) return RESUME_MATCH;
    if (!(keys & KEY_ACCEPT)) return STAY_PAUSED;
    switch (pauseMenu.cursor) {
    case ITEM_RESUME:
        return RESUME_MATCH;
    case ITEM_SUBS:
        if (match_state()->half >= 3) break; /* shootout */
        pauseMenu.pad = pressed[0] & KEY_ACCEPT ? 0 : 1;
        enter_pause_screen(PAUSE_SUBS, ITEM_SUBS, 0);
        break;
    case ITEM_CONTROLS:
        enter_pause_screen(PAUSE_CONTROLS, ITEM_CONTROLS, 0);
        break;
    case ITEM_QUIT:
        enter_pause_screen(PAUSE_QUIT, ITEM_NO, 0);
        break;
    }
    return STAY_PAUSED;
}

static void open_pause(const PadInput pads[2])
{
    static const PadInput NO_INPUT[2];
    pauseMenu.isOpen = 1;
    enter_pause_screen(PAUSE_MENU, ITEM_RESUME, 0);
    read_input(NO_INPUT, 0);
    read_input(pads, 0);
    pressed[0] = 0; /* what was held when pausing does not count */
    pressed[1] = 0;
}

int ui_pause_frame(const PadInput pads[2], float dt)
{
    if (pauseMenu.isOpen)
        read_input(pads, dt);
    else
        open_pause(pads);
    uiClock += dt;
    pauseMenu.t += dt;
    overlay_begin();
    int keys = pressed[0] | pressed[1];
    menu_sound(keys);
    draw_box(-10, -10, 660, 468, INK, .55f * ease_smooth(pauseMenu.t * 4));
    draw_halftone(-30, -10, 340, 470, 0, INK, .9f * ease_smooth(pauseMenu.t * 4));

    if (pauseMenu.screen == PAUSE_CONTROLS) {
        draw_title(text(TXT_CONTROLS), 1);
        draw_controls(pauseMenu.t, keys);
        draw_button_help(1, 30, 412, text(TXT_BACK), 1);
        if (keys & (KEY_BACK | KEY_ACCEPT)) back_to_pause_menu(.4f);
        return STAY_PAUSED;
    }
    if (pauseMenu.screen == PAUSE_SUBS) {
        if (subs_menu(pauseMenu.t - dt, pressed[pauseMenu.pad], pauseMenu.pad)) back_to_pause_menu(.4f);
        return STAY_PAUSED;
    }
    draw_pause_menu();
    int isQuitting = pauseMenu.screen == PAUSE_QUIT;
    int count      = isQuitting ? QUIT_ITEMS : PAUSE_ITEMS;
    if (keys & KEY_UP) pauseMenu.cursor = (pauseMenu.cursor + count - 1) % count;
    if (keys & KEY_DOWN) pauseMenu.cursor = (pauseMenu.cursor + 1) % count;
    int result = isQuitting ? quit_input(keys) : menu_input(keys);
    if (result != STAY_PAUSED) pauseMenu.isOpen = 0;
    return result;
}
