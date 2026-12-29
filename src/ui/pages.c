/* Title, main menu, options, controls, credits and the question of the difficulty. */
#include "internal.h"

/* ---- title ---- */

/* The logo falls in one piece. Then the mad ball arrives, breaks it, and the letters bounce back into place. */
#define HIT_TIME .85f

static void draw_title_burst(float t)
{
    float grown = ease_bounce((t - .1f) * 2.2f), sway = sinf(uiClock * .8f);
    if (grown <= 0) return;
    draw_burst(320, 206, 224 * grown, 17, sway * .04f, INK, 1);
    draw_burst(320, 206, 209 * grown, 17, sway * .04f, TEAL, 1);
    draw_burst(320, 206, 158 * grown, 17, .1f - sway * .05f, CREAM, 1);
}

static void draw_title_letters(float t, float ballX, float ballY)
{
    float sinceHit = t - HIT_TIME, grown = ease_bounce((t - .15f) * 2.6f);
    if (grown <= .02f) return;
    for (int i = 0; i < LOGO_PIECES - 1; i++) {
        const LogoPiece *piece = LOGO + i;
        float x = piece->x + piece->w / 2.f, y = piece->y + piece->h / 2.f;
        float dx = x - ballX, dy = y - ballY, distance = sqrtf(dx * dx + dy * dy) + 1;
        float push = 0, swell = 0, sway = 0;
        if (sinceHit > 0) {
            push  = expf(-3.6f * sinceHit) * sinf(sinceHit * 15 + .35f + i * .13f) * (150 - distance * .12f);
            swell = expf(-5 * sinceHit) * .22f * cosf(sinceHit * 17 + i);
        }
        if (sinceHit > 1.6f) sway = sinf(uiClock * 3 - i * .55f) * 1.6f;
        draw_logo_piece(i, x + dx / distance * push, y + dy / distance * push * .8f + sway, grown * (1 + swell), 1);
    }
}

static void draw_title_ball(float t, float ballX, float ballY)
{
    float sinceHit = t - HIT_TIME, flight = clampf((t - .45f) / .40f, 0, 1), near = flight * flight;
    if (flight <= 0) return;
    float x = lerp(900, ballX, near), y = lerp(-160, ballY, near);
    float wobble = sinceHit > 0 ? 1 + expf(-5 * sinceHit) * .5f * cosf(sinceHit * 16) + .02f * sinf(uiClock * 5) : 1;
    float r      = lerp(150, LOGO_BALL_RADIUS, near) * wobble;
    if (flight < 1)
        for (int i = 1; i < 7; i++)
            draw_disc(x + i * 34, y - i * 21, r * (.8f - i * .1f), CREAM, .5f - i * .07f);
    if (sinceHit > 0 && sinceHit < .22f)
        draw_burst(ballX, ballY, 90 + sinceHit * 900, 13, .2f, CREAM, 1 - sinceHit * 4.5f);
    draw_mascot(x, y, r);
}

static void draw_press_start(float t)
{
    if (t <= 1.1f) return;
    const char *message = text(TXT_PRESS_START);
    float drop = 100 * (1 - ease_bounce((t - 1.1f) * 3)), scale = 1 + .04f * sinf(uiClock * 6);
    float w = text_width(message, 25, FONT_AUTO) * scale;
    draw_slanted(320 - w / 2 - 24, 341 + drop, w + 40, 47, INK, 1);
    draw_slanted(320 - w / 2 - 17, 346 + drop, w + 26, 37, fmodf(uiClock, 1) < .62f ? RED : RGB(0xd6300f), 1);
    draw_text(message, 320, 352 + drop, 25 * scale, CREAM, 1, ALIGN_CENTER, FONT_AUTO, 0);
}

void page_title(void)
{
    float t               = menu.t;
    const LogoPiece *ball = LOGO + LOGO_PIECES - 1;
    float ballX = ball->x + ball->w / 2.f, ballY = ball->y + ball->h / 2.f;
    if (ui_3d_parts & UI_SHOW_STADIUM) {
        draw_halftone(-60, -40, 330, 540, 0, INK, .55f);
        draw_halftone(400, -40, 330, 540, 1, INK, .55f);
    } else
        draw_background(GOLD, RGB(0xffb31a), 320, 190);
    float shake = t < HIT_TIME ? 0 : maxf(0, 1 - (t - HIT_TIME) * 3);
    shakeX      = sinf(t * 90) * 9 * shake;
    shakeY      = cosf(t * 77) * 7 * shake;
    draw_title_burst(t);
    draw_title_letters(t, ballX, ballY);
    draw_title_ball(t, ballX, ballY);
    shakeX = 0;
    shakeY = 0;
    draw_press_start(t);
    if (t > .6f && (pressed[0] | pressed[1]) & (KEY_START | KEY_ACCEPT)) go_to_page(PAGE_MENU);
}

/* ---- main menu ---- */

/* Background and rays of each entry. */
const unsigned ENTRY_COLORS[MENU_ENTRIES][2] = {{GOLD, RGB(0xffb31a)},          {RGB(0x18bdb4), RGB(0x0f9d97)},
                                                {PINK, RGB(0xf0407f)},          {RGB(0x4cc84a), RGB(0x2fae42)},
                                                {RGB(0xff7a2f), RGB(0xf2641a)}, {RGB(0x3f4fc4), RGB(0x3342ab)},
                                                {RGB(0x8a5fd6), RGB(0x7447c4)}};

/* The colours blend from the previous entry to the new one. */
static void draw_menu_background(void)
{
    static unsigned back, rays;
    static const float BAND[] = {300, -10, 330, -10, 236, 460, 206, 460};
    const unsigned *wanted    = ENTRY_COLORS[menu.entry];
    if (menu.t < .03f) {
        back = wanted[0];
        rays = wanted[1];
    }
    back = color_mix(back, wanted[0], .2f);
    rays = color_mix(rays, wanted[1], .2f);
    if (menu.sinceMove > .4f) {
        back = wanted[0];
        rays = wanted[1];
    }
    draw_background(back, rays, 470, 200);
    draw_polygon(BAND, 4, INK, .16f);
}

static void draw_running_ball(float x, float y, float r, float bounce)
{
    for (int i = 0; i < 5; i++)
        draw_line(x - 112 + i * 9, y - 48 + i * 24, x - 62, y - 48 + i * 24, 5 - i % 2 * 2, INK, 1);
    draw_ball(x + 14, y + bounce, r, uiClock * 5);
}

static void draw_penalty_icon(float x, float y, float scale)
{
    float u = fmodf(uiClock * .8f, 1), flown = ease_smooth(u);
    draw_goal(x, y - 6, 1.1f * scale);
    draw_ball(lerp(x - 60, x + 46, flown), lerp(y + 84, y - 34, flown), lerp(30, 17, u) * scale, uiClock * 6);
}

/* The big drawing of the entry under the cursor. */
static void draw_menu_icon(void)
{
    const float x = 474, y = 192;
    float t = uiClock, grown = ease_bounce(menu.sinceMove * 4.5f);
    float scale = grown * (1 + .025f * sinf(t * 5)), bounce = sinf(t * 5) * 5;
    draw_burst(x + 7, y + 9, 146 * grown, 15, t * .12f, INK, .4f);
    draw_burst(x, y, 150 * grown, 15, t * .12f, INK, 1);
    draw_burst(x, y, 139 * grown, 15, t * .12f, CREAM, 1);
    switch (menu.entry) {
    case ENTRY_CUP:
        draw_cup(x, y - 2 + bounce * .5f, 1.9f * scale, t * .7f);
        break;
    case ENTRY_QUICK:
        draw_running_ball(x, y, 62 * scale, bounce);
        break;
    case ENTRY_VERSUS:
        draw_pad(x - 34 - bounce, y - 34, 1.55f * scale, GOLD, -.22f + bounce * .01f);
        draw_pad(x + 34 + bounce, y + 42, 1.55f * scale, BLUE, .2f - bounce * .01f);
        draw_text(text(TXT_VS), x, y - 8, 30 * scale, RED, 1, ALIGN_CENTER, FONT_AUTO, 0);
        break;
    case ENTRY_PENALTIES:
        draw_penalty_icon(x, y, scale);
        break;
    case ENTRY_CELEBRATIONS:
        draw_dancer(fmodf(t / 9.7f, 1), x, y + 92, 98 * scale, RED, BLUE);
        break;
    case ENTRY_TROPHIES:
        draw_medal(TR_PLATINUM, x, y, 74 * scale, 1, 1);
        break;
    case ENTRY_OPTIONS:
        draw_gear(x - 24, y - 12, 74 * scale, t * .8f, RGB(0x8a5fd6));
        draw_gear(x + 62, y + 52, 44 * scale, -t * 1.33f + .2f, GOLD);
        break;
    }
}

static void draw_game_name(void)
{
    float w = text_width("SOCCER FREAKS", 21, FONT_AUTO), x = -300 + 326 * ease_bounce(menu.t * 3);
    draw_slanted(x - 60, 24, w + 128, 34, INK, 1);
    draw_text("SOCCER FREAKS", x + 46, 31, 21, GOLD, 1, ALIGN_LEFT, FONT_AUTO, 0);
    draw_mascot(x + 14, 40, 25);
}

static const char *menu_entry_name(int i)
{
    static const short NAMES[MENU_ENTRIES] = {TXT_CUP_MODE, TXT_MATCH,    TXT_VS_PLAYER, TXT_PENALTIES,
                                              TXT_GALLERY,  TXT_TROPHIES, TXT_OPTIONS};
    return text(i == ENTRY_CUP && cup_can_continue() ? TXT_CUP_CONTINUES : NAMES[i]);
}

static void draw_menu_entry(int i)
{
    static float openness[MENU_ENTRIES]; /* 1 under the cursor, 0 the rest; it changes smoothly */
    int selected = i == menu.entry;
    openness[i] += (selected - openness[i]) * .28f;
    float open = openness[i], landed = ease_bounce((menu.t - .08f - i * .055f) * 3.4f);
    float w = 236 + 38 * open, h = 31 + 14 * open;
    float x = -330 + (376 + 12 * open - i * 7) * landed, y = 77 + i * 45 - open * 7;
    float sway = selected ? sinf(uiClock * 9) * 1.3f : 0;
    unsigned c = !selected ? PURPLE : i == ENTRY_CUP ? CREAM : GOLD; /* the cup already has a golden background */
    draw_panel(x + sway, y, w, h, c, 3);
    if (open > .3f) draw_slanted(x + sway, y + h - 7, w, 7, RED, open);
    draw_slanted(x + 5 + sway, y + h * .5f - 4, 9, 9, selected ? RED : color_mix(PURPLE, GREY, .4f), 1);
    draw_text(menu_entry_name(i), x + 30 + sway, y + h / 2 - (9.5f + 3 * open) - 2 * open, 19 + 5 * open,
              selected ? CREAM : GREY, 1, ALIGN_LEFT, FONT_AUTO, w - 44);
}

static void draw_menu_footer(void)
{
    static const short ABOUT[MENU_ENTRIES] = {TXT_CUP,           TXT_VS_CPU,  TXT_VS, TXT_YOU_SHOOT, TXT_GALLERY_FOOTER,
                                              TXT_TROPHY_FOOTER, TXT_CONTROLS};
    char built[48];
    const char *about = text(ABOUT[menu.entry]);
    float maxWidth    = 300;
    float savedShake  = shakeY;
    draw_footer(menu.t);
    float x = draw_button_help(HELP_CROSS, 30, 412, text(TXT_ACCEPT), 1);
    draw_button_help(HELP_CIRCLE, x, 412, text(TXT_BACK), 1);
    if (menu.entry == ENTRY_VERSUS) {
        snprintf(built, sizeof built, "%s %s %s", text(TXT_P1), text(TXT_VS), text(TXT_P2));
        about    = built;
        maxWidth = 260;
    } else if (menu.entry == ENTRY_CUP && cup_can_continue()) {
        snprintf(built, sizeof built, "%s - %s", TEAMS[cup.mine[0]].code, text(TXT_ROUND + cup.round));
        about = built;
    }
    draw_text(about, 616, 414, 13, GOLD, 1, ALIGN_RIGHT, FONT_OUTLINED, maxWidth);
    shakeY = savedShake;
}

static void accept_menu_entry(void)
{
    menu.mode     = menu.entry;
    menu.ready[0] = 0;
    menu.ready[1] = 0;
    menu.chooser  = 0;
    menu.player   = 4;
    menu.flash    = 1;
    if (menu.sel[0] == menu.sel[1]) menu.sel[1] = (menu.sel[0] + 1) % COUNTRIES;
    switch (menu.entry) {
    case ENTRY_CELEBRATIONS:
        galleryMenu.t = 0;
        go_to_page(PAGE_GALLERY);
        break;
    case ENTRY_TROPHIES:
        go_to_page(PAGE_TROPHIES);
        break;
    case ENTRY_OPTIONS:
        menu.backPage = PAGE_MENU;
        menu.option   = 0;
        go_to_page(PAGE_OPTIONS);
        break;
    default:
        go_to_page(menu.entry == ENTRY_CUP && hasCup ? PAGE_BRACKET : PAGE_TEAM);
    }
}

void page_menu(int keys)
{
    draw_menu_background();
    draw_menu_icon();
    draw_game_name();
    for (int i = 0; i < MENU_ENTRIES; i++)
        draw_menu_entry(i);
    draw_menu_footer();
    if (keys & KEY_UP) menu.entry = (menu.entry + MENU_ENTRIES - 1) % MENU_ENTRIES;
    if (keys & KEY_DOWN) menu.entry = (menu.entry + 1) % MENU_ENTRIES;
    if (keys & (KEY_UP | KEY_DOWN)) menu.sinceMove = 0;
    if (keys & KEY_BACK) go_to_page(PAGE_TITLE);
    if (keys & (KEY_ACCEPT | KEY_START)) accept_menu_entry();
}

/* ---- controls: four sheets, in the options and in the pause menu ---- */

enum { SHEET_TOP = 92 };

static void draw_sheet_panel(int title, float maxWidth)
{
    draw_panel(50, SHEET_TOP, 500, 296, PURPLE, 3);
    draw_slanted(50 + 266 * SLANT, SHEET_TOP, 500, 30, RED, 1);
    draw_text(text(title), 122, 98, 19, CREAM, 1, ALIGN_LEFT, FONT_AUTO, maxWidth);
}

/* The two rows after the buttons: the directional pad changes tactic and formation during the match. */
static void draw_tactic_help(float x, int firstRow)
{
    const unsigned grey = RGB(0x6a5c84);
    for (int i = 0; i < 2; i++) {
        float y = 131 + (firstRow + i) * 28.5f, middle = x + 64 - (firstRow + i) * 6;
        draw_box(middle - 11, y + 4, 22, 8, grey, 1);
        draw_box(middle - 4, y - 3, 8, 22, grey, 1);
        if (i) {
            draw_box(middle - 11, y + 4, 6, 8, GOLD, 1);
            draw_box(middle + 5, y + 4, 6, 8, GOLD, 1);
        } else {
            draw_box(middle - 4, y - 3, 8, 6, GOLD, 1);
            draw_box(middle - 4, y + 13, 8, 6, GOLD, 1);
        }
        draw_text(text(i ? TXT_C_FORMATION : TXT_C_TACTIC), middle + 15, y + 2, 12, CREAM, 1, ALIGN_LEFT, FONT_OUTLINED,
                  0);
    }
}

/* Two panels that come in from the sides: with the ball and without it. */
static void draw_buttons_sheet(float t)
{
    enum { NOTHING = -1 };
    static const struct {
        signed char button, andShoot; /* andShoot: with the ball it goes together with the button of the shot */
        short withBall, withoutBall;
    } ROWS[] = {{HELP_CROSS, 0, TXT_C_PASS, TXT_C_PRESS},   {HELP_TRIANGLE, 0, TXT_C_THROUGH, TXT_C_KEEPER},
                {HELP_SQUARE, 0, TXT_C_CROSS, TXT_C_SLIDE}, {HELP_CIRCLE, 0, TXT_C_SHOOT, TXT_C_TACKLE},
                {HELP_R2, 0, TXT_C_RUN, TXT_C_RUN},         {HELP_R1, 1, TXT_C_PLACED, TXT_C_MATE},
                {HELP_L1, 1, TXT_C_CHIP, TXT_C_SWITCH},     {HELP_L2, 1, TXT_KICK_OUTSIDE, NOTHING},
                {HELP_STICK, 0, TXT_C_SKILL, NOTHING}};
    for (int defending = 0; defending < 2; defending++) {
        float x = (defending ? 322 : 20) + (defending ? 1 : -1) * 340 * (1 - ease_smooth((t - .05f) * 3));
        draw_panel(x, SHEET_TOP, 238, 296, PURPLE, 3);
        draw_slanted(x + 266 * SLANT, SHEET_TOP, 238, 30, defending ? RGB(0x1a7fb0) : RED, 1);
        draw_text(text(defending ? TXT_WITHOUT_BALL : TXT_WITH_BALL), x + 74, 98, 19, CREAM, 1, ALIGN_LEFT, FONT_AUTO,
                  200);
        int row = 0;
        for (unsigned i = 0; i < sizeof ROWS / sizeof *ROWS; i++) {
            int action = defending ? ROWS[i].withoutBall : ROWS[i].withBall, button = ROWS[i].button;
            if (action == NOTHING) continue;
            float left = x + 48 - row * 6, y = 131 + row * 28.5f;
            if (!defending && ROWS[i].andShoot) {
                left = draw_button_help(button, left, y, "", 1) - 15;
                draw_text("+", left, y, 14, CREAM, 1, ALIGN_LEFT, FONT_OUTLINED, 0);
                left += 14;
                button = HELP_CIRCLE;
            }
            draw_button_help(button, left, y, text(action), 1);
            row++;
        }
        if (defending) draw_tactic_help(x, row);
    }
}

/* The stick, moving towards an angle (0 is up). */
static void draw_stick(float x, float y, float angle)
{
    float s = sinf(angle), c = -cosf(angle), pushed = 5 + 2.5f * sinf(uiClock * 5);
    draw_disc(x, y, 15, INK, 1);
    draw_disc(x, y, 13, RGB(0x6a5c84), 1);
    draw_disc(x + s * pushed, y + c * pushed, 9, INK, 1);
    draw_disc(x + s * pushed, y + c * pushed, 7, CREAM, 1);
    draw_triangle(x + s * 15 - c * 9, y + c * 15 + s * 9, x + s * 15 + c * 9, y + c * 15 - s * 9, x + s * 25,
                  y + c * 25, GOLD, 1);
}

static void draw_skills_sheet(void)
{
    enum { SKILLS_SHOWN = 5, NUTMEG = 4 };
    static const float ANGLES[SKILLS_SHOWN] = {0, .785f, 1.571f, 3.1416f, 0};
    draw_sheet_panel(TXT_C_SKILL, 200);
    for (int i = 0; i < SKILLS_SHOWN; i++) {
        float y = 148 + i * 43 + (i == NUTMEG) * 9, x = 161.6f - y * SLANT;
        draw_stick(x, y, ANGLES[i]);
        if (i == NUTMEG) { /* the same direction as the first one, but with L2 */
            draw_button_help(HELP_L2, x + 48, y - 8, "", 1);
            draw_text("+", x + 84, y - 8, 14, CREAM, 1, ALIGN_LEFT, FONT_OUTLINED, 0);
        }
        draw_text(text(TXT_SKILLS + i), x + 104, y - 11, 22, GOLD, 1, ALIGN_LEFT, FONT_AUTO, 170);
        draw_text(text(TXT_SKILLS_ABOUT + i), x + 290, y - 7, 15, CREAM, 1, ALIGN_LEFT, FONT_PLAIN, 150);
    }
    draw_text(text(TXT_SKILLS_NOTE), 276, 369, 11, CREAM, 1, ALIGN_CENTER, FONT_PLAIN, 440);
}

/* Four groups of four: the button alone, with R1, with L1 and with both. */
static void draw_celebrations_sheet(void)
{
    draw_sheet_panel(TXT_C_CELEBRATION, 240);
    for (int i = 0; i < 15; i++) {
        int group = i / 4, isLastGroup = group == 3;
        float y = 128 + group * 59 + i % 4 / 2 * 27;
        float x = 170 - y * SLANT + i % 2 * 236 + isLastGroup * 40 + (i == 13) * 30;
        if (group) draw_button_help(group == 1 ? HELP_R1 : HELP_L1, x - 44, y, "", 1);
        if (isLastGroup) draw_button_help(HELP_R1, x - 82, y, "", 1);
        draw_button_help(CELEBRATION_BUTTONS[i % 4], x, y, "", 1);
        draw_text(text(TXT_CELEBRATIONS + i), x + 30, y, 16, group & 1 ? GOLD : CREAM, 1, ALIGN_LEFT, FONT_OUTLINED,
                  156);
    }
    draw_text(text(TXT_CELEBRATIONS_NOTE), 276, 369, 11, CREAM, 1, ALIGN_CENTER, FONT_PLAIN, 440);
}

static void draw_powers_sheet(void)
{
    enum { POWERS_SHOWN = 4 };
    static const unsigned COLORS[POWERS_SHOWN] = {RGB(0xff5a1f), RGB(0xb78cff), RGB(0xff4fc0), RGB(0x7fe0ff)};
    draw_sheet_panel(TXT_POWERS, 200);
    float next = draw_button_help(HELP_SELECT, 336, 100, text(TXT_POWER_PICK), 1);
    draw_button_help(HELP_R3, next, 100, text(TXT_POWER_LAUNCH), 1);
    draw_text(text(TXT_POWER_FULL), 318, 130, 11.5f, CREAM, 1, ALIGN_CENTER, FONT_PLAIN, 420);
    for (int i = 0; i < POWERS_SHOWN; i++) {
        float y = 152 + i * 47, x = 116 - (y - SHEET_TOP) * SLANT * .5f;
        draw_slanted(x - 14, y, 12, 36, COLORS[i], 1);
        draw_text(text(TXT_POWER + i), x + 8, y + 7, 21, GOLD, 1, ALIGN_LEFT, FONT_AUTO, 206);
        draw_text(text(TXT_POWER_ABOUT + i), x + 226, y + 11, 14, CREAM, 1, ALIGN_LEFT, FONT_PLAIN, 194);
    }
    draw_text(text(TXT_POWER_COUNTER), 290, 350, 14, GOLD, 1, ALIGN_CENTER, FONT_PLAIN, 440);
}

/* Top right, between two arrows: the title of the sheet that comes next. */
static void draw_next_sheet_name(const char *name)
{
    float nudge = sinf(uiClock * 9) * 2, w = text_width(name, 14, FONT_OUTLINED);
    draw_triangle(566 - w - nudge, 60, 577 - w - nudge, 52, 577 - w - nudge, 68, GOLD, 1);
    draw_text(name, 584 - w, 53, 14, CREAM, 1, ALIGN_LEFT, FONT_OUTLINED, 0);
    draw_triangle(602 + nudge, 60, 591 + nudge, 52, 591 + nudge, 68, GOLD, 1);
}

void draw_controls(float t, int keys)
{
    enum { BUTTONS, SKILLS, CELEBRATION, POWERS, SHEETS };
    static const short NEXT_NAMES[SHEETS] = {TXT_C_SKILL, TXT_C_CELEBRATION, TXT_POWERS, TXT_CONTROLS};
    static int sheet;
    if (t < .06f) sheet = BUTTONS;
    if (keys & KEY_RIGHT)
        sheet = (sheet + 1) % SHEETS;
    else if (keys & KEY_LEFT)
        sheet = (sheet + SHEETS - 1) % SHEETS;
    draw_next_sheet_name(text(NEXT_NAMES[sheet]));
    switch (sheet) {
    case BUTTONS:
        draw_buttons_sheet(t);
        break;
    case SKILLS:
        draw_skills_sheet();
        break;
    case CELEBRATION:
        draw_celebrations_sheet();
        break;
    case POWERS:
        draw_powers_sheet();
        break;
    }
}

static void draw_back_footer(void)
{
    float savedShake = shakeY;
    draw_footer(menu.t);
    draw_button_help(HELP_CIRCLE, 30, 412, text(TXT_BACK), 1);
    shakeY = savedShake;
}

void page_controls(int keys)
{
    draw_background(ENTRY_COLORS[ENTRY_OPTIONS][0], ENTRY_COLORS[ENTRY_OPTIONS][1], 320, 224);
    draw_title(text(TXT_CONTROLS), menu.t);
    draw_controls(menu.t, keys);
    draw_back_footer();
    if (keys & (KEY_BACK | KEY_ACCEPT)) go_to_page(PAGE_OPTIONS);
}

/* ---- options ---- */

enum { MINUTE_CHOICES = 6, VIDEO_MODES = 3, VOLUMES = 11 };
static const signed char MINUTES[MINUTE_CHOICES] = {1, 2, 3, 5, 8, 10};

int chosenBall;

void apply_ball(void)
{
    int skin = trophies_ball_unlocked(chosenBall) ? chosenBall : BALL_CLASSIC;
    if (skin == render_ball_skin) return;
    render_ball_skin = skin;
    reload_textures();
}

static const char *on_or_off(int on)
{
    return text(on ? TXT_ON : TXT_OFF);
}

static const char *mod_state_name(void)
{
    if (mod_status < 0) return text(TXT_MOD_BROKEN);
    return mod_enabled ? mod_name : text(TXT_OFF);
}

static const char *option_value(int option)
{
    switch (option) {
    case OPT_LANGUAGE:
        return text(TXT_LANGUAGE_NAME + options.language);
    case OPT_VIDEO:
        return text(TXT_VIDEO_MODE + (menu.videoTrial > 0 ? options.video : menu.wantedVideo));
    case OPT_MINUTES:
        return number_text(options.minutes);
    case OPT_DIFFICULTY:
        return text(TXT_LEVEL + options.difficulty);
    case OPT_POWERS:
        return text(ui_classic_mode ? TXT_MODE_CLASSIC : TXT_MODE_FREAK);
    case OPT_VOLUME:
        return number_text(options.volume);
    case OPT_RUMBLE:
        return on_or_off(options.rumble);
    case OPT_SMOOTH:
        return on_or_off(ui_smooth);
    case OPT_BALL: /* a locked ball says how to win it; the classic one never is */
        return text(trophies_ball_unlocked(chosenBall) ? TXT_BALLS + chosenBall : TXT_BALLS_HOW + chosenBall - 1);
    case OPT_MOD:
        return mod_state_name();
    }
    return ">"; /* leads to another page */
}

static void draw_option(int i, int count)
{
    static const short NAMES[OPTIONS_COUNT] = {TXT_LANGUAGE, TXT_VIDEO,    TXT_MINUTES, TXT_DIFFICULTY,
                                               TXT_POWERS,   TXT_VOLUME,   TXT_RUMBLE,  TXT_SMOOTH,
                                               TXT_BALL,     TXT_CONTROLS, TXT_CREDITS};
    int selected = i == menu.option, isTight = count > OPTIONS_COUNT;
    float landed = ease_bounce((menu.t - .06f - i * .05f) * 3.4f);
    float x = -560 + (636 - i * 9 + selected * 8) * landed, y = 74 + i * (isTight ? 27 : 29.5f);
    float h = isTight ? 24.5f : 27;
    draw_panel(x, y, 520, h, selected ? CREAM : PURPLE, 3);
    if (selected) draw_slanted(x, y, 14, h, RED, 1);
    draw_text(i == OPT_MOD ? "MOD" : text(NAMES[i]), x + 34, y + 7, 16, selected ? INK : CREAM, 1, ALIGN_LEFT,
              FONT_PLAIN, 216);
    draw_slanted(x + 266, y + 3, 246, h - 6, selected ? GOLD : INK, 1);
    draw_text(option_value(i), x + 392, y + 6, 16, selected ? INK : GREY, 1, ALIGN_CENTER, FONT_PLAIN, 190);
    int canChange = i < OPT_CONTROLS || (i == OPT_MOD && mod_status > 0);
    if (!selected || !canChange) return;
    float nudge = sinf(uiClock * 9) * 2;
    draw_triangle(x + 283 - nudge, y + 14, x + 294 - nudge, y + 6, x + 294 - nudge, y + 22, RED, 1);
    draw_triangle(x + 503 + nudge, y + 14, x + 492 + nudge, y + 6, x + 492 + nudge, y + 22, RED, 1);
}

static void draw_options_footer(void)
{
    int isVideo      = menu.option == OPT_VIDEO;
    float savedShake = shakeY;
    draw_footer(menu.t);
    float x = draw_button_help(HELP_CROSS, 30, 412, text(isVideo ? TXT_ACCEPT : TXT_CHANGE), 1);
    x       = draw_button_help(HELP_CIRCLE, x, 412, text(TXT_BACK), 1);
    if (isVideo) draw_text(text(TXT_VIDEO_CABLE), 616, 415, 11, GOLD, 1, ALIGN_RIGHT, FONT_OUTLINED, 616 - x);
    shakeY = savedShake;
}

/* Can you see this? With the seconds left before the previous mode comes back. */
static void draw_video_question(void)
{
    float beat = menu.videoTrial - (int)menu.videoTrial; /* 1..0 every second */
    draw_box(-10, -10, 660, 468, INK, .72f);
    draw_panel(96, 138, 420, 168, CREAM, 5);
    draw_slanted(96 + 137 * SLANT, 138, 420, 34, RED, 1);
    draw_text(text(TXT_VIDEO_MODE + options.video), 332, 145, 19, CREAM, 1, ALIGN_CENTER, FONT_AUTO, 380);
    draw_text(text(TXT_VIDEO_SURE), 320, 186, 17, INK, 1, ALIGN_CENTER, FONT_PLAIN, 370);
    draw_burst(320, 238, 32 + 4 * beat, 11, uiClock, INK, 1);
    draw_burst(320, 238, 27 + 4 * beat, 11, uiClock, GOLD, 1);
    draw_text(number_text((int)ceilf(menu.videoTrial)), 319, 226, 24, CREAM, 1, ALIGN_CENTER, FONT_AUTO, 0);
    draw_text(text(TXT_VIDEO_REVERTS), 306, 281, 11, INK, 1, ALIGN_CENTER, FONT_PLAIN, 380);
    float x = draw_button_help(HELP_CROSS, 210, 318, text(TXT_YES), 1);
    draw_button_help(HELP_CIRCLE, x + 40, 318, text(TXT_NO), 1);
}

static int cycle(int value, int step, int count)
{
    return (value + count + step) % count;
}

static int next_minutes(int step)
{
    int current = 0;
    for (int i = 0; i < MINUTE_CHOICES; i++)
        if (MINUTES[i] == options.minutes) current = i;
    return MINUTES[cycle(current, step, MINUTE_CHOICES)];
}

/* step: -1 or 1. The new video mode waits for the accept key, which menu.c handles together with the mod. */
static void change_option(int step)
{
    switch (menu.option) {
    case OPT_LANGUAGE:
        options.language = cycle(options.language, step, LANGUAGES);
        language         = options.language;
        break;
    case OPT_MINUTES:
        options.minutes = next_minutes(step);
        break;
    case OPT_DIFFICULTY:
        options.difficulty = cycle(options.difficulty, step, DIFFICULTIES);
        break;
    case OPT_POWERS:
        ui_classic_mode ^= 1;
        break;
    case OPT_VOLUME:
        options.volume = cycle(options.volume, step, VOLUMES);
        break;
    case OPT_RUMBLE:
        options.rumble ^= 1;
        break;
    case OPT_SMOOTH:
        ui_smooth ^= 1;
        break;
    case OPT_BALL:
        chosenBall = cycle(chosenBall, step, BALLS_COUNT);
        apply_ball();
        break;
    }
}

void page_options(int keys)
{
    const int count = OPTIONS_COUNT + !!mod_status;
    draw_background(ENTRY_COLORS[ENTRY_OPTIONS][0], ENTRY_COLORS[ENTRY_OPTIONS][1], 560, 120);
    draw_gear(536, 120, 96, uiClock * .4f, RGB(0xa98ae8));
    draw_gear(580, 270, 60, -uiClock * .64f, RGB(0x6a3fbf));
    draw_title(text(TXT_OPTIONS), menu.t);
    for (int i = 0; i < count; i++)
        draw_option(i, count);
    draw_options_footer();
    if (menu.videoTrial > 0) {
        draw_video_question();
        return;
    }
    if (menu.wipe > 0) return;

    if (keys & KEY_UP) menu.option = cycle(menu.option, -1, count);
    if (keys & KEY_DOWN) menu.option = cycle(menu.option, 1, count);
    if (keys & (KEY_UP | KEY_DOWN)) menu.wantedVideo = options.video;
    int step = keys & KEY_LEFT ? -1 : 1;
    if (keys & (KEY_LEFT | KEY_RIGHT | KEY_ACCEPT)) change_option(step);
    if (keys & (KEY_LEFT | KEY_RIGHT) && menu.option == OPT_VIDEO)
        menu.wantedVideo = cycle(menu.wantedVideo, step, VIDEO_MODES);
    if (keys & KEY_ACCEPT && menu.option == OPT_CONTROLS) go_to_page(PAGE_CONTROLS);
    if (keys & KEY_ACCEPT && menu.option == OPT_CREDITS) go_to_page(PAGE_CREDITS);
    if (keys & KEY_BACK) go_to_page(menu.backPage);
}

/* ---- credits ---- */

static void draw_author(void)
{
    float shown = ease_smooth(menu.t * 3);
    draw_text(text(TXT_CREDIT_AUTHOR), 306, 89, 11, CREAM, shown, ALIGN_CENTER, FONT_PLAIN, 300);
    draw_text("DANIEL NOÉ", 306, 107, 25, GOLD, shown, ALIGN_CENTER, FONT_AUTO, 400);
    draw_text("YouTube: danielnuld", 306, 138, 14, CREAM, shown, ALIGN_CENTER, FONT_PLAIN, 400);
}

void page_credits(int keys)
{
    static const struct {
        short what;
        const char *who;
    } CREDITS[] = {{TXT_CREDIT_BODIES, "Quaternius (CC0)"},
                   {TXT_CREDIT_CAPTURE, "mocap.cs.cmu.edu (NSF EIA-0196217)"},
                   {TXT_C_SLIDE, "Progressive Soccer"},
                   {TXT_CREDIT_BICYCLE, "Ercio Novaes"},
                   {TXT_POSITION, "Tony Dibs, AtlantaFireUnited"},
                   {TXT_C_SKILL, "Football Sage Sunao Takanashi"},
                   {TXT_CREDIT_TRAP, "FDB Soccer"},
                   {TXT_CREDIT_FONT, "Ubuntu Condensed (UFL 1.0)"}};
    draw_background(ENTRY_COLORS[ENTRY_OPTIONS][0], ENTRY_COLORS[ENTRY_OPTIONS][1], 320, 224);
    draw_title(text(TXT_CREDITS), menu.t);
    draw_panel(30, 84, 540, 306, PURPLE, 3);
    draw_author();
    for (int i = 0; i < (int)(sizeof CREDITS / sizeof *CREDITS); i++) {
        float shown = ease_smooth(menu.t * 3 - i * .15f), y = 168 + i * 24, x = 78 - i * 4.8f;
        draw_text(text(CREDITS[i].what), x, y, 13, GOLD, shown, ALIGN_LEFT, FONT_PLAIN, 190);
        draw_text(CREDITS[i].who, x + 200, y, 13, CREAM, shown, ALIGN_LEFT, FONT_PLAIN, 280);
    }
    draw_text(text(TXT_CREDIT_NOTE), 306, 366, 11, GREY, 1, ALIGN_CENTER, FONT_PLAIN, 500);
    draw_back_footer();
    if (keys & (KEY_BACK | KEY_ACCEPT)) go_to_page(PAGE_OPTIONS);
}

/* ---- difficulty: a staircase on top of the current page ---- */

static unsigned level_color(int level)
{
    static const unsigned COLORS[5] = {RGB(0x25d06a), RGB(0xb8dc2a), GOLD, RGB(0xff8a1f), RGB(0xff3a2a)};
    return COLORS[level * 4 / (DIFFICULTIES - 1)];
}

static void draw_difficulty_step(int i)
{
    const float w = 62, base = 262;
    int selected = i == options.difficulty, isReached = i <= options.difficulty;
    float grown = ease_bounce((menu.askTime - .08f - i * .05f) * 4);
    float h     = (34 + i * 72.f / (DIFFICULTIES - 1)) * grown;
    float x     = 320 - DIFFICULTIES * 38 + i * 76 + 3;
    float swell = selected ? 4 + sinf(uiClock * 8) * 1.5f : 0;
    if (h < 2) return;
    draw_slanted(x - 3 - swell, base - h - 3 - swell, w + 6 + swell * 2, h + 6 + swell * 2,
                 selected ? CREAM : RGB(0x0c0812), 1);
    draw_slanted(x, base - h, w, h, isReached ? level_color(i) : PURPLE, 1);
}

static void draw_difficulty_question(void)
{
    float a = ease_smooth(menu.askTime * 5), away = 700 * (1 - a);
    unsigned c = level_color(options.difficulty);
    draw_box(-20, -20, 680, 488, INK, .66f * a);
    draw_slanted(-60 - away, 96, 760, 280, INK, 1);
    draw_slanted(-60 - away, 102, 760, 3, c, 1);
    draw_slanted(-60 + away, 367, 760, 3, c, 1);
    draw_halftone(-20, 106, 230, 260, 0, PURPLE, a);
    draw_text(text(TXT_DIFFICULTY), 336, 114, 20, GREY, a, ALIGN_CENTER, FONT_AUTO, 400);
    for (int i = 0; i < DIFFICULTIES; i++)
        draw_difficulty_step(i);
    draw_text(text(TXT_LEVEL + options.difficulty), 320, 284, 36, c, a, ALIGN_CENTER, FONT_AUTO, 520);
    float nudge = sinf(uiClock * 9) * 3;
    for (int side = -1; side < 2; side += 2) {
        float tip = 320 + side * (276 + nudge), back = 320 + side * (260 + nudge);
        draw_triangle(tip, 302, back, 290, back, 314, GOLD, a);
    }
    float x = draw_button_help(HELP_CROSS, 230, 338, text(TXT_ACCEPT), a);
    draw_button_help(HELP_CIRCLE, x, 338, text(TXT_BACK), a);
}

void draw_difficulty(int keys)
{
    draw_difficulty_question();
    if (keys & (KEY_LEFT | KEY_DOWN) && options.difficulty > 0) options.difficulty--;
    if (keys & (KEY_RIGHT | KEY_UP) && options.difficulty < DIFFICULTIES - 1) options.difficulty++;
    if (keys & (KEY_ACCEPT | KEY_START)) {
        if (menu.mode == ENTRY_CUP) { /* the cup in progress is lost here and not before */
            cup_start(&cup, menu.sel[0], clock_seed());
            hasCup = 1;
        }
        go_to_page(menu.asking);
        menu.asking = 0;
    } else if (keys & KEY_BACK) {
        menu.asking              = 0;
        menu.ready[menu.chooser] = 0;
    }
}
