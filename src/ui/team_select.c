/* Team, side and stadium selection. */
#include "internal.h"

/* ---- colours of a team ---- */

/* A locked team is a silhouette. */
Kit home_kit(int team)
{
    const TeamInfo *info = &TEAMS[team];
    if (!trophies_team_unlocked(team)) return (Kit){INK, INK, INK, INK, INK, INK, 0};
    return (Kit){.shirt   = info->shirt,
                 .sleeve  = info->sleeve,
                 .shorts  = info->shorts,
                 .socks   = info->socks,
                 .trim    = info->trim,
                 .keeper  = info->keeper,
                 .pattern = info->pattern};
}

static int is_whitish(unsigned c)
{
    return color_luma(c) > 215 && c >> 16 > 150;
}

/* The shirt, unless it is too white or too dark for a background. */
unsigned team_accent(int team)
{
    if (!trophies_team_unlocked(team)) return RGB(0x4a3a78);
    unsigned c = TEAMS[team].shirt;
    if (is_whitish(c)) c = TEAMS[team].trim;
    if (is_whitish(c)) c = TEAMS[team].shorts;
    return color_luma(c) < 45 ? color_mix(c, RGB(0x6a6ad0), .45f) : c;
}

/* Background of the second team, different from that of the first. */
static unsigned team_accent_against(int first, int second)
{
    unsigned taken = team_accent(first), c = team_accent(second);
    if (!trophies_team_unlocked(second)) return c;
    if (color_similar(c, taken)) c = TEAMS[second].shorts;
    if (color_similar(c, taken) || color_luma(c) > 215) c = TEAMS[second].trim;
    return color_similar(c, taken) || color_luma(c) > 215 ? RGB(0x2f7be0) : c;
}

/* ---- grid of teams: four rows of countries and a last one with two double cells ---- */

enum { GRID_COLUMNS = 4, GRID_ROWS = 5, LAST_ROW = GRID_ROWS - 1 };

typedef struct {
    float x, y, cellWidth, cellHeight;
} Grid;

static int grid_row(int team)
{
    return team < COUNTRIES ? team / GRID_COLUMNS : LAST_ROW;
}

static int grid_column(int team)
{
    return team < COUNTRIES ? team % GRID_COLUMNS : (team - COUNTRIES) * 2;
}

int grid_move(int team, int keys)
{
    int column = grid_column(team), row = grid_row(team), step = row == LAST_ROW ? 2 : 1;
    if (keys & KEY_LEFT) column = (column + GRID_COLUMNS - step) % GRID_COLUMNS;
    if (keys & KEY_RIGHT) column = (column + step) % GRID_COLUMNS;
    if (keys & KEY_UP) row = (row + GRID_ROWS - 1) % GRID_ROWS;
    if (keys & KEY_DOWN) row = (row + 1) % GRID_ROWS;
    return row < LAST_ROW ? row * GRID_COLUMNS + column : COUNTRIES + column / 2;
}

/* Who has chosen the team: bit 0 the first side, bit 1 the second one. */
static int team_choosers(int team)
{
    int choosers = 0;
    for (int k = 0; k < 2; k++) {
        int hasChosen = menu.mode == ENTRY_VERSUS || k <= menu.chooser;
        if (hasChosen && menu.sel[k] == team) choosers |= 1 << k;
    }
    return choosers;
}

static unsigned cell_color(int choosers)
{
    switch (choosers) {
    case 0:
        return PURPLE;
    case 1:
        return PAD_COLORS[0];
    case 2:
        return menu.mode == ENTRY_VERSUS ? PAD_COLORS[1] : RED;
    }
    return CREAM;
}

static void draw_cell_panel(float x, float y, float w, float h, float swell, int choosers)
{
    unsigned c = cell_color(choosers);
    if (!choosers) {
        draw_slanted(x + 4, y + 4, w, h, INK, .4f);
        draw_slanted(x - 2, y - 2, w + 4, h + 4, INK, 1);
        draw_slanted(x, y, w, h, c, 1);
        return;
    }
    draw_panel(x - swell, y - swell * .8f, w + swell * 2, h + swell * 1.6f, c, 3);
}

static void draw_cell_flag(int team, float x, float y, float w, float h, float landed, float swell, int choosers)
{
    if (!trophies_team_unlocked(team)) {
        draw_text("?", x + w / 2 - 8, y + h / 2 - 12 * landed, 25 * landed, choosers ? CREAM : GREY, 1, ALIGN_CENTER,
                  FONT_AUTO, 0);
        draw_padlock(x + w - 20, y + h / 2 - 2, .85f * landed);
        return;
    }
    float flagWidth = minf(52, h * 1.32f) + swell * 1.6f;
    draw_flag(TEAMS[team].flag, x + w / 2 + 4 - flagWidth / 2 * landed, y + h / 2 - flagWidth * .344f * landed,
              flagWidth * landed, 1);
}

static void draw_cell(const Grid *grid, int team, int choosers)
{
    int row = grid_row(team), column = grid_column(team);
    float landed = ease_bounce((menu.t - .1f - (column + row) * .035f) * 3.5f);
    if (landed <= 0) return;
    float x      = grid->x + column * grid->cellWidth - row * grid->cellHeight * SLANT + 9;
    float y      = grid->y + row * grid->cellHeight;
    float w      = (row == LAST_ROW ? grid->cellWidth * 2 - 9 : grid->cellWidth - 9) * landed;
    float h      = (grid->cellHeight - 9) * landed;
    int isActive = choosers && (menu.mode == ENTRY_VERSUS || choosers >> menu.chooser & 1); /* still being picked */
    float swell  = isActive ? 6 + sinf(uiClock * 8) * 1.2f : 0;
    draw_cell_panel(x, y, w, h, swell, choosers);
    draw_cell_flag(team, x, y, w, h, landed, swell, choosers);
    if (menu.mode != ENTRY_VERSUS) return;
    for (int k = 0; k < 2; k++) {
        if (!(choosers >> k & 1)) continue;
        float tagX = k ? x + w - 12 : x - 14;
        draw_slanted(tagX, y - 15, 26, 16, INK, 1);
        draw_text(text(k ? TXT_P2 : TXT_P1), tagX + 15, y - 12, 11, PAD_COLORS[k], 1, ALIGN_CENTER, FONT_OUTLINED, 0);
    }
}

/* The chosen cells are larger, so they go last. */
static void draw_team_grid(const Grid *grid)
{
    for (int chosen = 0; chosen < 2; chosen++)
        for (int team = 0; team < TEAMS_COUNT; team++) {
            int choosers = team_choosers(team);
            if (!!choosers == chosen) draw_cell(grid, team, choosers);
        }
}

/* ---- team page ---- */

static void draw_rating(float x, float y, float r, int rating, float scale)
{
    draw_burst(x + 3, y + 4, r * scale, 11, uiClock * .3f, INK, .4f);
    draw_burst(x, y, r * 1.1f * scale, 11, uiClock * .3f, INK, 1);
    draw_burst(x, y, r * .96f * scale, 11, uiClock * .3f, RED, 1);
    draw_text(number_text(rating), x - 1, y - 15 * scale, 26 * scale, CREAM, 1, ALIGN_CENTER, FONT_AUTO, 0);
    draw_text(text(TXT_RATING), x, y + 13 * scale, 9 * scale, GOLD, 1, ALIGN_CENTER, FONT_OUTLINED, r * 1.3f);
}

/* The colours blend from the previous team to the new one. */
static void draw_team_background(int team, float x, float y)
{
    static unsigned back, rays;
    unsigned accent     = team_accent(team);
    unsigned wantedBack = color_mix(accent, 0xffffff, .10f), wantedRays = color_mix(accent, INK, .22f);
    if (menu.t < .03f) {
        back = wantedBack;
        rays = wantedRays;
    }
    back = color_mix(back, wantedBack, .16f);
    rays = color_mix(rays, wantedRays, .16f);
    if (menu.sinceMove > .5f) {
        back = wantedBack;
        rays = wantedRays;
    }
    draw_background(back, rays, x, y);
}

static void draw_rival_background(void)
{
    static const float RIGHT_HALF[] = {366, -10, 660, -10, 660, 460, 274, 460};
    static unsigned c;
    unsigned wanted = team_accent_against(menu.sel[0], menu.sel[1]);
    int isSettled   = menu.sinceMove > .5f || menu.t < .03f;
    c               = isSettled ? wanted : color_mix(c, wanted, .16f);
    draw_polygon(RIGHT_HALF, 4, c, 1);
    draw_halftone(380, 160, 290, 310, 1, color_mix(c, INK, .35f), .7f);
    draw_line(368, -12, 272, 462, 9, INK, 1);
}

static void draw_versus_team(int k)
{
    int team = menu.sel[k], isLocked = !trophies_team_unlocked(team);
    const TeamInfo *info = &TEAMS[team];
    Kit kit              = home_kit(team);
    float x = k ? 536 : 104, slide = (k ? -1 : 1) * (1 - ease_bounce(menu.sinceMove * 4)) * 60;
    draw_slanted(k ? 430 : -20, 74, 230, 36, INK, 1);
    draw_text(isLocked ? "???" : info->name[language], k ? 620 : 26, 80, 25, PAD_COLORS[k], 1,
              k ? ALIGN_RIGHT : ALIGN_LEFT, FONT_AUTO, 180);
    draw_kit(x - slide, 150, 1.38f, &kit, isLocked ? 0 : info->players[menu.player].number, 0,
             sinf(uiClock * 2 + k) * .03f);
    if (isLocked) {
        draw_text("?", x - slide + 2, 176, 40, GREY, 1, ALIGN_CENTER, FONT_AUTO, 0);
        draw_slanted(x - 92, 222, 184, 44, INK, 1);
        draw_text(text(TXT_TEAM_SECRET), x, 227, 17, GOLD, 1, ALIGN_CENTER, FONT_AUTO, 170);
        draw_text(text(TXT_TEAM_HOW + team - COUNTRIES), x - 3, 249, 11, CREAM, 1, ALIGN_CENTER, FONT_PLAIN, 174);
    } else
        draw_rating(k ? 588 : 52, 334, 31, team_rating(team), 1);
    if (menu.ready[k]) {
        float stamp = 1 + maxf(0, .25f - menu.sinceAccept) * 4;
        draw_slanted(x - 72 * stamp, 226 - 21 * stamp, 140 * stamp, 42 * stamp, INK, 1);
        draw_text(text(TXT_READY), x, 226 - 13 * stamp, 26 * stamp, RGB(0x4ae07a), 1, ALIGN_CENTER, FONT_AUTO,
                  130 * stamp);
    }
}

/* Two players: one team per side and the grid in the middle. */
static void draw_versus_teams(void)
{
    static const Grid GRID = {176, 140, 72, 45};
    draw_team_background(menu.sel[0], 320, 224);
    draw_rival_background();
    draw_team_grid(&GRID);
    draw_versus_team(0);
    draw_versus_team(1);
    draw_title(text(TXT_PICK_TEAM), menu.t);
}

static void draw_squad(const TeamInfo *team)
{
    const float h = 18;
    for (int i = 0; i < TEAM_SIZE; i++) {
        const PlayerInfo *player = &team->players[i];
        int selected = i == menu.player, isKeeper = !i;
        float x = 476 - i * 4.7f + 160 * (1 - ease_smooth((menu.t - .15f - i * .04f) * 4)), y = 141 + i * 23.5f;
        unsigned tag = selected ? RED : isKeeper ? TEAL : color_mix(PURPLE, GREY, .25f);
        draw_slanted(x - 2 - selected * 8, y - 2, 146 + selected * 12, h + 4, INK, 1);
        draw_slanted(x - selected * 8, y, 142 + selected * 12, h, selected ? GOLD : PURPLE, 1);
        draw_slanted(x - selected * 8, y, 24, h, tag, 1);
        draw_text(number_text(player->number), x + 14 - selected * 8, y + 3.5f, 11, CREAM, 1, ALIGN_CENTER, FONT_PLAIN,
                  0);
        draw_text(last_name(player->name), x + 30 - selected * 6, y + 3.5f, 11.5f, selected ? INK : CREAM, 1,
                  ALIGN_LEFT, FONT_PLAIN, 80);
        draw_text(number_text(player_rating(player, isKeeper)), x + 142, y + 2.5f, 13, selected ? INK : GOLD, 1,
                  ALIGN_RIGHT, FONT_PLAIN, 0);
    }
}

static unsigned stat_color(int value)
{
    if (value >= 85) return RGB(0x25d06a);
    if (value >= 75) return GOLD;
    return value >= 65 ? RGB(0xff9a2a) : RED;
}

static void draw_stat_bar(float x, float y, float w, int name, int value, float t)
{
    float filled = ease_smooth(t);
    draw_text(text(name), x, y, 12, GREY, 1, ALIGN_LEFT, FONT_PLAIN, 32);
    draw_slanted(x + 35, y, w - 66, 12, INK, 1);
    draw_slanted(x + 37, y + 2, (w - 70) * value / 100 * filled, 8, stat_color(value), 1);
    draw_text(number_text((int)(value * filled + .5f)), x + w, y - 1, 14, CREAM, 1, ALIGN_RIGHT, FONT_PLAIN, 0);
}

/* What goes at the bottom comes up from below the screen. */
static float card_top(void)
{
    return 306 + 160 * (1 - ease_smooth((menu.t - .2f) * 3));
}

static void draw_player_card(const PlayerInfo *player)
{
    int isKeeper = !menu.player;
    float y      = card_top();
    char about[48];
    draw_panel(24, y, 262, 88, PURPLE, 3);
    draw_slanted(24 + 68 * SLANT, y, 262, 20, INK, 1);
    draw_text(player->name, 46, y + 4, 13, GOLD, 1, ALIGN_LEFT, FONT_PLAIN, 116);
    snprintf(about, sizeof about, "%s - %s", text(TXT_POSITION + menu.player),
             text(TXT_STRONG_FOOT + player_strong_foot(player)));
    draw_text(about, 296, y + 5, 10, GREY, 1, ALIGN_RIGHT, FONT_PLAIN, 128);
    for (int i = 0; i < STATS; i++) {
        int row = i / 2, column = i % 2;
        draw_stat_bar((column ? 163 : 38) - row * 4 + 6, y + 27 + row * 20, 116,
                      (isKeeper ? TXT_SHORT_KEEPER : TXT_SHORT) + i, player->stat[i], menu.sinceMove * 2.5f);
    }
}

static void draw_trait_card(int trait)
{
    float y = 318 + 200 * (1 - ease_smooth((menu.t - .3f) * 3));
    draw_panel(452, y, 158, 64, trait == TRAIT_NONE ? PURPLE : RED, 3);
    draw_text(text(TXT_TRAITS + trait), 538, y + 7, 19, GOLD, 1, ALIGN_CENTER, FONT_AUTO, 140);
    draw_text_two_lines(text(TXT_TRAITS_ABOUT + trait), 531, y + 33, 10.5f, CREAM, 142);
}

/* A locked team only says how to win it. */
static void draw_locked_team(int team)
{
    float y = card_top();
    draw_text("?", 500, 122, 130, RGB(0x6a5c84), 1, ALIGN_CENTER, FONT_AUTO, 0);
    draw_text("?", 392, 176, 44, GREY, 1, ALIGN_CENTER, FONT_AUTO, 0);
    draw_panel(24, y, 586, 76, PURPLE, 3);
    draw_padlock(76, y + 34, 1.9f);
    draw_text(text(TXT_TEAM_SECRET), 116, y + 14, 24, GOLD, 1, ALIGN_LEFT, FONT_AUTO, 460);
    draw_text(text(TXT_TEAM_HOW + team - COUNTRIES), 110, y + 47, 15, CREAM, 1, ALIGN_LEFT, FONT_PLAIN, 470);
}

/* One player: the grid on the left, and the team with its players on the right. */
static void draw_single_team(void)
{
    static const Grid GRID = {28, 84, 67, 43};
    int team = menu.sel[menu.chooser], isLocked = !trophies_team_unlocked(team);
    const TeamInfo *info     = &TEAMS[team];
    const PlayerInfo *player = &info->players[menu.player];
    float landed             = ease_bounce(menu.sinceMove * 4);
    draw_team_background(team, 390, 240);
    draw_title(text(menu.chooser ? TXT_PICK_RIVAL : TXT_PICK_TEAM), menu.t);
    draw_team_grid(&GRID);
    draw_slanted(330, 74, 360, 42, INK, 1);
    draw_text(isLocked ? "???" : info->name[language], 350 + 40 * (1 - landed), 82, 28, CREAM, 1, ALIGN_LEFT, FONT_AUTO,
              176);
    if (isLocked || !(ui_3d_parts & UI_SHOW_PLAYER)) {
        Kit kit = home_kit(team);
        draw_kit(392, 134, 1.62f * lerp(.8f, 1, landed), &kit, isLocked ? 0 : player->number, !menu.player,
                 sinf(uiClock * 2) * .035f);
    }
    if (isLocked) {
        draw_locked_team(team);
        return;
    }
    draw_rating(584, 92, 37, team_rating(team), lerp(.6f, 1, landed));
    draw_squad(info);
    draw_player_card(player);
    draw_trait_card(player->trait);
}

static void draw_team_footer(void)
{
    int showsSquad   = menu.mode != ENTRY_VERSUS && trophies_team_unlocked(menu.sel[menu.chooser]);
    float savedShake = shakeY;
    draw_footer(menu.t);
    float x = draw_button_help(HELP_CROSS, 30, 412, text(TXT_ACCEPT), 1);
    x       = draw_button_help(HELP_CIRCLE, x, 412, text(TXT_BACK), 1);
    if (showsSquad) x = draw_button_help(HELP_L1_R1, x, 414, text(TXT_LINEUP), 1);
    draw_button_help(HELP_SQUARE, x, 412, text(TXT_RANDOM), 1);
    shakeY = savedShake;
}

static void change_team(int who, int keys)
{
    int before = menu.sel[who];
    if (keys & KEY_ARROWS) menu.sel[who] = grid_move(before, keys);
    if (keys & KEY_SQUARE) menu.sel[who] = (before + 1 + (int)(uiClock * 977) % (COUNTRIES - 1)) % COUNTRIES;
    /* against the CPU the rival skips the team of the player */
    if (menu.mode != ENTRY_VERSUS && menu.chooser && menu.sel[1] == menu.sel[0])
        menu.sel[1] = keys & KEY_SQUARE ? (menu.sel[1] + 5) % COUNTRIES : grid_move(menu.sel[1], keys & KEY_ARROWS);
    if (menu.sel[who] != before) menu.sinceMove = 0;
}

static void start_choosing_rival(void)
{
    menu.chooser   = 1;
    menu.ready[1]  = 0;
    menu.sinceMove = 0;
    if (menu.sel[1] == menu.sel[0]) menu.sel[1] = (menu.sel[0] + 1) % COUNTRIES;
}

static void accept_team(int who)
{
    int isTaken = menu.mode == ENTRY_VERSUS && menu.ready[!who] && menu.sel[0] == menu.sel[1];
    if (isTaken || !trophies_team_unlocked(menu.sel[who])) {
        menu.flash = 1;
        return;
    }
    menu.ready[who]  = 1;
    menu.sinceAccept = 0;
    if (menu.mode == ENTRY_VERSUS) return; /* page_team waits for both */
    if (menu.mode == ENTRY_CUP)
        ask_difficulty(PAGE_BRACKET);
    else if (!menu.chooser)
        start_choosing_rival();
    else if (menu.mode == ENTRY_PENALTIES)
        ask_difficulty(PAGE_MATCH);
    else
        go_to_page(PAGE_SIDE);
}

static void leave_team(void)
{
    if (menu.mode == ENTRY_VERSUS || !menu.chooser) {
        go_to_page(PAGE_MENU);
        return;
    }
    menu.chooser   = 0;
    menu.ready[0]  = 0;
    menu.sinceMove = 0;
}

static void choose_team(int who, int keys)
{
    if (menu.ready[who]) {
        if (menu.mode == ENTRY_VERSUS && keys & KEY_BACK && menu.wipe <= 0) menu.ready[who] = 0;
        return;
    }
    change_team(who, keys);
    if (keys & (KEY_ACCEPT | KEY_START)) accept_team(who);
    if (keys & KEY_BACK) leave_team();
}

void page_team(int keys)
{
    if (menu.mode == ENTRY_VERSUS)
        draw_versus_teams();
    else
        draw_single_team();
    draw_team_footer();
    if (menu.mode == ENTRY_VERSUS) {
        choose_team(0, pressed[0]);
        choose_team(1, pressed[1]);
        if (menu.ready[0] && menu.ready[1] && menu.sinceAccept > .7f) go_to_page(PAGE_SIDE);
        return;
    }
    if (keys & (KEY_PREVIOUS | KEY_NEXT)) {
        menu.player    = (menu.player + (keys & KEY_NEXT ? 1 : TEAM_SIZE - 1)) % TEAM_SIZE;
        menu.sinceMove = minf(menu.sinceMove, .12f);
    }
    choose_team(menu.chooser, keys);
}

/* ---- side page ---- */

static void draw_side_background(void)
{
    float open        = ease_smooth(menu.t * 2.6f);
    unsigned left     = team_accent(menu.sel[0]);
    unsigned right    = team_accent_against(menu.sel[0], menu.sel[1]);
    float leftHalf[]  = {-20, 80, 306 + 40 * open, 80, 236 + 40 * open, 398, -20, 398};
    float rightHalf[] = {434 - 40 * open, 80, 660, 80, 660, 398, 364 - 40 * open, 398};
    draw_background(RGB(0x4cc84a), RGB(0x2fae42), 320, 224);
    draw_polygon(leftHalf, 4, left, open);
    draw_polygon(rightHalf, 4, right, open);
    draw_halftone(-20, 80, 260, 318, 0, color_mix(left, INK, .4f), .6f * open);
    draw_halftone(400, 80, 260, 318, 1, color_mix(right, INK, .4f), .6f * open);
    draw_line(371, 76, 299, 402, 10, INK, 1);
}

static void draw_side_team(int i)
{
    const TeamInfo *team = &TEAMS[menu.sel[i]];
    float away = 200 * (1 - ease_bounce((menu.t - .15f) * 3)), x = i ? 540 + away : 100 - away;
    int side = i ? 1 : -1;
    draw_flag(team->flag, x - 60, 88, 120, 1);
    draw_slanted(x - 92, 176, 178, 31, INK, 1);
    draw_text(team->name[language], x, 181, 21, CREAM, 1, ALIGN_CENTER, FONT_AUTO, 160);
    if (menu.side[0] == side || menu.side[1] == side) return;
    draw_slanted(x - 40, 362, 76, 26, INK, .8f);
    draw_text(text(TXT_CPU), x, 367, 16, GREY, 1, ALIGN_CENTER, FONT_OUTLINED, 0);
}

static void draw_side_pad(int pad)
{
    static float padX[2];
    int side = menu.side[pad];
    /* in the middle the two pads step aside a little, to not be aligned */
    float wanted = 320 + side * 210 - (pad ? 14 : -14) * !side;
    if (menu.t < .03f) padX[pad] = wanted;
    padX[pad] += (wanted - padX[pad]) * .22f;
    float landed = ease_bounce((menu.t - .25f - pad * .1f) * 3), below = 200 * (1 - landed);
    float x = padX[pad], y = 254 + pad * 76;
    if (pad && menu.mode != ENTRY_VERSUS) globalAlpha = .45f;
    draw_pad(x, y + below, 1.05f, PAD_COLORS[pad], (wanted - x) * .004f + sinf(uiClock * 5 + pad) * .03f);
    draw_text(text(pad ? TXT_P2 : TXT_P1), x, y - 34 + below, 15, PAD_COLORS[pad], 1, ALIGN_CENTER, FONT_OUTLINED, 0);
    float arrow = 52 + sinf(uiClock * 8) * 4;
    if (side >= 0) draw_triangle(x - arrow, y - 10, x - arrow, y + 10, x - arrow - 13, y, INK, landed);
    if (side <= 0) draw_triangle(x + arrow, y - 10, x + arrow, y + 10, x + arrow + 13, y, INK, landed);
    globalAlpha = 1;
}

static void move_pad(int pad, int step)
{
    int side    = (int)clampf(menu.side[pad] + step, -1, 1);
    int isTaken = side && menu.side[!pad] == side;
    if (isTaken)
        menu.flash = 1;
    else
        menu.side[pad] = side;
}

void page_side(void)
{
    draw_side_background();
    draw_title(text(TXT_CONTROLS), menu.t);
    draw_side_team(0);
    draw_side_team(1);
    draw_side_pad(0);
    draw_side_pad(1);
    int isReady      = menu.side[0] || menu.side[1];
    float savedShake = shakeY;
    draw_footer(menu.t);
    float x = draw_button_help(HELP_CROSS, 30, 412, text(TXT_ACCEPT), isReady ? 1 : .35f);
    draw_button_help(HELP_CIRCLE, x, 412, text(TXT_BACK), 1);
    shakeY = savedShake;

    for (int pad = 0; pad < 2; pad++) {
        int keys = pressed[pad];
        if (keys & (KEY_LEFT | KEY_RIGHT)) move_pad(pad, keys & KEY_RIGHT ? 1 : -1);
        if (keys & (KEY_ACCEPT | KEY_START)) {
            if (isReady)
                go_to_page(PAGE_STADIUM);
            else
                menu.flash = 1;
        }
        if (keys & KEY_BACK) {
            menu.ready[0] = 0;
            menu.ready[1] = 0;
            menu.chooser  = 0;
            go_to_page(PAGE_TEAM);
        }
    }
}

/* ---- stadium page ---- */

static void draw_stadium_arrows(float y)
{
    float nudge = sinf(uiClock * 8) * 4;
    for (int painted = 0; painted < 2; painted++)
        for (int side = -1; side < 2; side += 2) {
            float x = 320 + side * (282 + nudge), outline = painted ? 0 : 5;
            draw_triangle(x + side * (18 + outline), y + 38, x - side * outline, y + 18 - outline, x - side * outline,
                          y + 58 + outline, painted ? GOLD : INK, 1);
        }
}

static void draw_stadium_sign(void)
{
    float landed = ease_bounce(menu.sinceMove * 4), y = 296 + 150 * (1 - ease_smooth(menu.t * 3));
    draw_slanted(56, y, 512, 76, INK, .92f);
    draw_slanted(62, y + 6, 6 + 494 * landed, 64, RED, 1);
    draw_halftone(300, y + 6, 260, 64, 1, GOLD, .55f);
    draw_text(STADIUM_NAMES[options.stadium], 322 + 60 * (1 - landed), y + 20, 32, CREAM, 1, ALIGN_CENTER, FONT_AUTO,
              420);
    for (int i = 0; i < STADIUMS; i++) {
        float x = 320 + (i - (STADIUMS - 1) * .5f) * 30;
        draw_slanted(x - 12, 384, 22, 9, INK, 1);
        draw_slanted(x - 10, 386, 18, 5, i == options.stadium ? GOLD : GREY, 1);
    }
    draw_stadium_arrows(y);
}

static void draw_stadium_footer(void)
{
    char match[48];
    float savedShake = shakeY;
    draw_footer(menu.t);
    float x = draw_button_help(HELP_CROSS, 30, 412, text(TXT_PLAY), 1);
    draw_button_help(HELP_CIRCLE, x, 412, text(TXT_BACK), 1);
    snprintf(match, sizeof match, "%s %s %s", TEAMS[menu.sel[0]].code, text(TXT_VS), TEAMS[menu.sel[1]].code);
    draw_text(match, 616, 413, 15, GOLD, 1, ALIGN_RIGHT, FONT_OUTLINED, 0);
    shakeY = savedShake;
}

void page_stadium(int keys)
{
    if (ui_3d_parts & UI_SHOW_STADIUM)
        draw_halftone(-40, -30, 260, 520, 0, INK, .5f);
    else
        draw_background(RGB(0xff9a5a), RGB(0xff7f45), 320, 260);
    draw_title(text(TXT_PICK_STADIUM), menu.t);
    draw_stadium_sign();
    draw_stadium_footer();
    int stadium = options.stadium;
    if (keys & KEY_LEFT) stadium = (stadium + STADIUMS - 1) % STADIUMS;
    if (keys & KEY_RIGHT) stadium = (stadium + 1) % STADIUMS;
    if (stadium != options.stadium) {
        options.stadium = stadium;
        menu.sinceMove  = 0;
    }
    if (keys & KEY_BACK) go_to_page(PAGE_SIDE);
    if (keys & (KEY_ACCEPT | KEY_START)) ask_difficulty(PAGE_MATCH);
}
