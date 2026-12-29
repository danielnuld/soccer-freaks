/* What goes over the match: score, radar, markers and power meters. */
#include "internal.h"

#define GREEN      RGB(0x25d06a)
#define BRIGHT_RED RGB(0xff3a2a)

enum { PANEL_LEFT_X = 30, PANEL_RIGHT_X = 440 }; /* panels of the first and the second pad */
enum { SHOOTOUT_HALF = 3 };                      /* MatchState.half during the shootout */

HudState hud;
int firstFrame;

void ui_match_start(const MatchConfig *config)
{
    matchSetup = *config;
    firstFrame = 1;
    kits_choose(config->team[0], config->team[1], kits);
    memset(&hud, 0, sizeof hud);
    hud.phase      = -1;
    hud.noticeTime = 99; /* long gone */
    hud.wordTime   = 99;
    hud.radarSignX = 1;
    hud.radarSignZ = 1;
    for (int i = 0; i < FADES; i++)
        hud.fade[i] = 1;
}

/* Leaving a cup match loses it by three goals. In the cup the player is always team 0. */
static void lose_by_walkover(MatchState *s)
{
    s->score[0] = 0;
    if (s->score[1] < 3) s->score[1] = 3;
    s->penaltiesTaken[0] = 0;
    s->penaltiesTaken[1] = 0;
}

void ui_match_over(int quit)
{
    int isCup = menu.mode == ENTRY_CUP && hasCup;
    lastMatch = *match_state();
    if (quit && !isCup) return;
    if (quit) lose_by_walkover(&lastMatch);
    if (isCup) {
        cup_report(&cup, lastMatch.score[0], lastMatch.score[1], shootout_goals(&lastMatch, 0),
                   shootout_goals(&lastMatch, 1));
    }
    menu.page      = PAGE_STATS;
    menu.t         = 0;
    menu.sinceMove = 0;
    menu.wipe      = .5f;
    hasLastMatch   = 1;
}

void overlay_begin(void)
{
    squeeze     = fk_video_aspect();
    squeezeAxis = 320;
    globalAlpha = 1;
    shakeX      = 0;
    shakeY      = 0;
}

const PlayerInfo *hud_player(int i)
{
    return &TEAMS[matchSetup.team[i / TEAM_SIZE]].players[match_squad_index(i)];
}

/* ---- pieces that turn transparent when they cover the play ---- */

typedef struct {
    float x, y, w, h;
} Area;

static int is_under(const Area *area, Vec3 point)
{
    enum { MARGIN = 10 };
    float x, y;
    if (!fk_project(point, &x, &y)) return 0;
    return x > area->x - MARGIN && x < area->x + area->w + MARGIN && y > area->y - MARGIN &&
           y < area->y + area->h + MARGIN;
}

static int is_player_under(const Area *area, const PlayerView *player)
{
    for (int i = 0; i < 3; i++) { /* feet, waist and head */
        Vec3 point = player->pos;
        point.y    = i * .9f;
        if (is_under(area, point)) return 1;
    }
    return 0;
}

static int is_goal_under(const Area *area, int side)
{
    float x0 = 1e9f;
    float y0 = 1e9f;
    float x1 = -1e9f;
    float y1 = -1e9f;
    for (int i = 0; i < 4; i++) {
        Vec3 corner = {i & 1 ? GOAL_HALF_WIDTH : -GOAL_HALF_WIDTH, i & 2 ? GOAL_HEIGHT : 0, side * PITCH_LENGTH};
        float x, y;
        if (!fk_project(corner, &x, &y)) return 0;
        x0 = minf(x0, x);
        x1 = maxf(x1, x);
        y0 = minf(y0, y);
        y1 = maxf(y1, y);
    }
    return x0 < area->x + area->w && x1 > area->x && y0 < area->y + area->h && y1 > area->y;
}

float fade_if_covering(int fade, float x, float y, float w, float h, float dt)
{
    static const float COVERING = .16f, COVERING_OTHERS = .24f;
    Area area    = {squeezeAxis + (x - squeezeAxis) * squeeze, y, w * squeeze, h};
    float target = 1;
    if (is_under(&area, match_ball()->p)) target = COVERING;
    for (int i = 0; i < PLAYERS; i++) {
        const PlayerView *player = match_player(i);
        int isControlled         = player->controller >= 0;
        if (!player->active || (!isControlled && fade != FADE_RADAR)) continue;
        if (is_player_under(&area, player)) target = minf(target, isControlled ? COVERING : COVERING_OTHERS);
    }
    if (is_goal_under(&area, 0) || is_goal_under(&area, 1)) target = minf(target, COVERING);
    hud.fade[fade] += (target - hud.fade[fade]) * minf(1, dt * 9);
    return hud.fade[fade];
}

void draw_cross(float x, float y, float r)
{
    draw_box(x - r, y - r, 2 * r, 2 * r, CREAM, 1);
    draw_box(x - r * .7f, y - r * .28f, r * 1.4f, r * .56f, BRIGHT_RED, 1);
    draw_box(x - r * .28f, y - r * .7f, r * .56f, r * 1.4f, BRIGHT_RED, 1);
}

/* ---- scoreboard ---- */

enum { BOARD_X = 28, BOARD_Y = 22, BOARD_H = 28 };

static void draw_board_teams(const TeamInfo *left, const TeamInfo *right)
{
    const float x = BOARD_X, y = BOARD_Y, h = BOARD_H;
    draw_slanted(x + 3, y + 4, 242, h, INK, .4f);
    draw_slanted(x - 3, y - 3, 248, h + 6, INK, 1);
    draw_slanted(x, y, 242, h, PURPLE, 1);
    draw_slanted(x, y, 9, h, kits[0].shirt, 1);
    draw_slanted(x + 9, y, 3, h, kits[0].trim, 1);
    draw_slanted(x + 233, y, 9, h, kits[1].shirt, 1);
    draw_slanted(x + 230, y, 3, h, kits[1].trim, 1);
    draw_flag(left->flag, x + 17, y + 3, 33, 1);
    draw_text(left->code, x + 54, y + 7, 14.5f, CREAM, 1, 0, FONT_PLAIN, 36);
    draw_text(right->code, x + 194, y + 7, 14.5f, CREAM, 1, 2, FONT_PLAIN, 36);
    draw_flag(right->flag, x + 197, y + 3, 33, 1);
}

static void draw_board_goals(const MatchState *s, float dt)
{
    const float x = BOARD_X, y = BOARD_Y, h = BOARD_H;
    draw_slanted(x + 93, y - 5, 58, h + 10, INK, 1);
    draw_slanted(x + 95, y - 3, 54, h + 6, GOLD, 1);
    for (int i = 0; i < 2; i++) {
        float pulse       = maxf(0, hud.scorePulse[i] - dt * 1.4f);
        float size        = 1 + pulse * .9f * fabsf(sinf(pulse * 9));
        hud.scorePulse[i] = pulse;
        draw_text(number_text(s->score[i]), x + 110 + i * 30, y + 14 - 10 * size, 20 * size, pulse > 0 ? RED : CREAM, 1,
                  1, FONT_AUTO, 0);
    }
    draw_slanted(x + 121, y + 12, 7, 5, INK, 1);
}

static void draw_board_clock(const MatchState *s)
{
    const float x = BOARD_X, y = BOARD_Y, h = BOARD_H;
    char clock[16];
    if (s->half == SHOOTOUT_HALF)
        snprintf(clock, sizeof clock, "%s", text(TXT_PEN));
    else
        snprintf(clock, sizeof clock, "%02d:%02d", s->minute, s->second);
    draw_slanted(x + 248, y - 3, 54, h + 6, INK, 1);
    draw_text(clock, x + 278, y + 7, 14.5f, CREAM, 1, 1, FONT_PLAIN, 50);
    if (s->addedTime <= 0 || s->half >= SHOOTOUT_HALF) return;
    snprintf(clock, sizeof clock, "+%d", s->addedTime);
    draw_slanted(x + 304, y - 3, 28, h + 6, RED, .85f + .15f * sinf(uiClock * 6));
    draw_text(clock, x + 321, y + 7, 14.5f, CREAM, 1, 1, FONT_PLAIN, 0);
}

static void draw_red_cards(const MatchState *s)
{
    float y = BOARD_Y + BOARD_H + 5 + (matchSetup.classic ? 0 : 7); /* the power meters go in between */
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i < s->reds[side] && i < 4; i++)
            draw_slanted(side ? BOARD_X + 218 - i * 9 : BOARD_X + 14 + i * 9, y, 6, 9, BRIGHT_RED, 1);
    }
}

/* The last five kicks of one side. */
static void draw_shootout_dots(const MatchState *s, int side)
{
    enum { DOTS = 5 };
    float x   = BOARD_X - side * 4;
    float y   = BOARD_Y + BOARD_H + 9 + side * 19;
    int taken = s->penaltiesTaken[side];
    int first = taken > DOTS ? taken - DOTS : 0;
    draw_slanted(x - 8, y, 142, 17, INK, 1);
    draw_text(TEAMS[matchSetup.team[side]].code, x - 1, y + 3, 11, CREAM, 1, 0, FONT_PLAIN, 0);
    for (int i = 0; i < DOTS; i++) {
        float dotX = x + 45 + i * 18;
        float dotY = y + 8.5f;
        if (first + i >= taken) {
            draw_disc(dotX, dotY, 6.5f, RGB(0x6a5c84), 1);
            continue;
        }
        int scored = s->shootout[side][first + i];
        draw_disc(dotX, dotY, 6.5f, scored ? GREEN : BRIGHT_RED, 1);
        if (scored) continue;
        draw_line(dotX - 3, dotY - 3, dotX + 3, dotY + 3, 2, CREAM, 1);
        draw_line(dotX + 3, dotY - 3, dotX - 3, dotY + 3, 2, CREAM, 1);
    }
}

static void draw_scoreboard(const MatchState *s, float dt)
{
    squeezeAxis = 0;
    globalAlpha = fade_if_covering(FADE_SCOREBOARD, 26, 20, 306, 56, dt);
    draw_board_teams(TEAMS + matchSetup.team[0], TEAMS + matchSetup.team[1]);
    draw_board_goals(s, dt);
    draw_board_clock(s);
    draw_red_cards(s);
    if (s->half == SHOOTOUT_HALF || s->phase == PH_SHOOTOUT) {
        draw_shootout_dots(s, 0);
        draw_shootout_dots(s, 1);
    }
    globalAlpha = 1;
    squeezeAxis = 320;
}

/* ---- powers: a meter per team under the score, and what each player can do with it ---- */

static void announce_powers(const PowerState *powers)
{
    static int lastKind;
    static float lastCounterTime = 9;
    if (powers->kind && powers->kind != lastKind)
        push_notice(TXT_POWER + powers->kind - 1, powers->caster / TEAM_SIZE, powers->caster, 1.8f);
    if (powers->countered && powers->counterTime < lastCounterTime) push_notice(TXT_COUNTER, -1, -1, 1.4f);
    lastKind        = powers->kind;
    lastCounterTime = powers->counterTime;
}

static void draw_power_bar(float meter, int side, int isFull)
{
    const unsigned pink = RGB(0xff4fc0);
    float x             = side ? 149 : 28;
    unsigned color      = isFull ? color_mix(GOLD, pink, .5f + .5f * sinf(uiClock * 9)) : pink;
    squeezeAxis         = 0;
    globalAlpha         = hud.fade[FADE_SCOREBOARD];
    draw_slanted(x - 2, 53, 121, 8, INK, 1);
    draw_slanted(x, 55, 117, 4, RGB(0x43355f), 1);
    draw_slanted(side ? x + 117 * (1 - meter) : x, 55, 117 * meter, 4, color, 1);
    globalAlpha = 1;
    squeezeAxis = 320;
}

/* A rival is casting: when to press R3. */
static void draw_counter_prompt(const PowerState *powers, float x)
{
    const float y  = 355;
    int isNow      = powers->timeLeft < COUNTER_WINDOW;
    float size     = 1 + isNow * .12f;
    unsigned color = isNow ? CREAM : GREY;
    draw_slanted(x - 3, y - 3, 176, 24, INK, .9f);
    draw_slanted(x, y, 170, 18, isNow ? RED : PURPLE, 1);
    draw_button_help(11, x + 12, y + 1, "", 1);
    draw_text(text(isNow ? TXT_NOW : TXT_COUNTER), x + 104, y + 2, 14 * size, color, 1, 1, FONT_AUTO, 110);
}

/* The chosen power and its charge. When full it says what is missing to cast it. */
static void draw_power_panel(const PowerState *powers, int side, int pad, int isFull, float dt)
{
    static const unsigned COLORS[4] = {RGB(0xff5a1f), RGB(0xb78cff), RGB(0xff4fc0), RGB(0x7fe0ff)};
    static float lastMeter[2];
    static float flash[2]; /* seconds left of the blink after gaining charge */
    const float y  = 340;
    float x        = pad ? PANEL_RIGHT_X : PANEL_LEFT_X;
    float meter    = powers->meter[side];
    int isReady    = powers->ready[side] == PWR_READY;
    unsigned color = COLORS[(powers->power[side] + 3) & 3];
    if (meter > lastMeter[side] + .02f) flash[side] = .5f;
    lastMeter[side] = meter;
    flash[side]     = maxf(0, flash[side] - dt);

    float refused = powers->refusedTime[side];
    float shake   = refused < .35f ? sinf(refused * 60) * 5 : 0;
    x += shake;
    globalAlpha = fade_if_covering(FADE_POWER + pad, x, y, 172, 38, dt);
    draw_slanted(x - 3, y - 3, 176, 41, shake ? RED : INK, .85f);
    draw_slanted(x, y, 8, 35, color, 1);
    draw_text(text(TXT_POWER + powers->power[side] - 1), x + 15, y + 2, 12, CREAM, 1, 0, FONT_OUTLINED, 96);
    draw_button_help(13, x + 116, y + 1, "", 1);

    unsigned fill = flash[side] > 0 ? CREAM : color;
    if (isFull) fill = isReady ? color_mix(GOLD, color, .5f + .5f * sinf(uiClock * 8)) : GREY;
    draw_slanted(x + 11, y + 19, 156, 15, PURPLE, 1);
    draw_slanted(x + 11, y + 19, 156 * meter, 15, fill, 1);
    if (isFull) {
        if (isReady) draw_button_help(11, x + 20, y + 18, "", 1);
        draw_text(text(TXT_POWER_READY + powers->ready[side] - 1), x + (isReady ? 104 : 90), y + 20, 12.5f, INK, 1, 1,
                  FONT_PLAIN, 144);
    } else {
        char percent[8];
        snprintf(percent, sizeof percent, "%d%%", (int)(meter * 100));
        draw_text(percent, x + 90, y + 21, 11, flash[side] > 0 && meter > .45f ? INK : CREAM, 1, 1, FONT_PLAIN, 0);
    }
    globalAlpha = 1;
}

static void draw_powers(const MatchState *s, float dt)
{
    const PowerState *powers = match_powers();
    if (matchSetup.classic || s->half == SHOOTOUT_HALF) return;
    announce_powers(powers);
    for (int side = 0; side < 2; side++) {
        int human  = matchSetup.human[side];
        int isFull = powers->meter[side] >= 1 && (human < 0 || powers->ready[side] != PWR_CHARGING);
        draw_power_bar(powers->meter[side], side, isFull);
        if (human < 0 || s->phase != PH_PLAY) continue;
        int pad     = human & 1;
        squeezeAxis = pad ? 640 : 0;
        if (powers->kind && powers->caster / TEAM_SIZE != side)
            draw_counter_prompt(powers, pad ? PANEL_RIGHT_X : PANEL_LEFT_X);
        else
            draw_power_panel(powers, side, pad, isFull, dt);
        squeezeAxis = 320;
    }
}

/* ---- radar ---- */

enum { RADAR_Y = 356, RADAR_W = 124, RADAR_H = 76, RADAR_BORDER = 5 };
enum { RADAR_PITCH_W = RADAR_W - 2 * RADAR_BORDER, RADAR_PITCH_H = RADAR_H - 2 * RADAR_BORDER };

/* The radar shows the pitch as the camera does: which way each axis grows on the screen is measured around the ball. */
static void turn_radar(Vec3 ball)
{
    float x0, y0, x1, y1;
    Vec3 before = {ball.x, 0, ball.z - 3};
    Vec3 after  = {ball.x, 0, ball.z + 3};
    if (fk_project(before, &x0, &y0) && fk_project(after, &x1, &y1) && fabsf(x1 - x0) > 14)
        hud.radarSignZ = x1 > x0 ? 1 : -1;
    before = (Vec3){ball.x - 3, 0, ball.z};
    after  = (Vec3){ball.x + 3, 0, ball.z};
    if (fk_project(before, &x0, &y0) && fk_project(after, &x1, &y1) && fabsf(y1 - y0) > 5)
        hud.radarSignX = y1 > y0 ? 1 : -1;
}

/* Pitch metres to pixels. The length of the pitch lies across the radar, whose left edge is x0. */
static float radar_x(float x0, float z)
{
    float x = x0 + RADAR_W / 2 + (z - PITCH_LENGTH / 2) * hud.radarSignZ * RADAR_PITCH_W / PITCH_LENGTH;
    return clampf(x, x0, x0 + RADAR_W);
}

static float radar_y(float x)
{
    float y = RADAR_Y + RADAR_H / 2 + x * hud.radarSignX * RADAR_PITCH_H / (2 * PITCH_HALF_WIDTH);
    return clampf(y, RADAR_Y, RADAR_Y + RADAR_H);
}

static void draw_radar_line(float x0, float y0, float x1, float y1, float width)
{
    draw_line(x0, y0, x1, y1, width, CREAM, .7f);
}

/* A box of the pitch, open on the goal line. sign: -1 left goal, 1 right goal. depth and halfWidth in metres. */
static void draw_radar_area(float goalX, float y, int sign, float depth, float halfWidth, float width)
{
    float x    = goalX - sign * (depth * RADAR_PITCH_W / PITCH_LENGTH);
    float half = halfWidth * RADAR_PITCH_H / PITCH_HALF_WIDTH / 2;
    draw_radar_line(x, y - half, x, y + half, width);
    draw_radar_line(goalX, y - half, x, y - half, width);
    draw_radar_line(goalX, y + half, x, y + half, width);
}

static void draw_radar_pitch(float x0)
{
    enum { CORNER = 9 };
    const float y0 = RADAR_Y, w = RADAR_W, h = RADAR_H;
    const float outline[16] = {
        x0 + CORNER,     y0,     x0 + w - CORNER, y0,     x0 + w, y0 + CORNER,     x0 + w, y0 + h - CORNER,
        x0 + w - CORNER, y0 + h, x0 + CORNER,     y0 + h, x0,     y0 + h - CORNER, x0,     y0 + CORNER};
    draw_polygon(outline, 8, INK, .55f);

    float left    = x0 + RADAR_BORDER;
    float right   = x0 + w - RADAR_BORDER;
    float top     = y0 + RADAR_BORDER;
    float bottom  = y0 + h - RADAR_BORDER;
    float centerX = x0 + w / 2;
    float centerY = y0 + h / 2;
    draw_box(left, top, RADAR_PITCH_W, RADAR_PITCH_H, RGB(0x2f9e48), .42f);
    draw_radar_line(left, top, right, top, 1.5f);
    draw_radar_line(left, bottom, right, bottom, 1.5f);
    draw_radar_line(left, top, left, bottom, 1.5f);
    draw_radar_line(right, top, right, bottom, 1.5f);
    draw_radar_line(centerX, top, centerX, bottom, 1.5f);
    for (int sign = -1; sign < 2; sign += 2) {
        float goalX = sign < 0 ? left : right;
        draw_radar_area(goalX, centerY, sign, AREA_DEPTH, AREA_HALF_WIDTH, 1.5f);
        draw_radar_area(goalX, centerY, sign, 4.5f, 6.5f, 1.2f); /* goal area */
    }
}

static void draw_radar_players(float x0, int controlled)
{
    for (int i = 0; i < PLAYERS; i++) {
        const PlayerView *player = match_player(i);
        if (!player->active || player->sentOff || (player->controller >= 0) != controlled) continue;
        const Kit *kit = kits + i / TEAM_SIZE;
        float x        = radar_x(x0, player->pos.z);
        float y        = radar_y(player->pos.x);
        if (controlled) draw_disc(x, y, 6.6f + sinf(uiClock * 7), PAD_COLORS[player->controller & 1], 1);
        draw_disc(x, y, 4.6f, INK, 1);
        draw_disc(x, y, 3.4f, i % TEAM_SIZE ? kit->shirt : kit->keeper, 1);
    }
}

static void draw_radar(float dt)
{
    int hasSecondPad = matchSetup.human[0] == 1 || matchSetup.human[1] == 1; /* its card takes the right corner */
    float x0         = hasSecondPad ? 258 : 486;
    Vec3 ball        = match_ball()->p;
    if (!hasSecondPad) squeezeAxis = 640;
    globalAlpha = fade_if_covering(FADE_RADAR, x0, RADAR_Y, RADAR_W, RADAR_H, dt);
    turn_radar(ball);
    draw_radar_pitch(x0);
    draw_radar_players(x0, 0);
    draw_radar_players(x0, 1);
    draw_disc(radar_x(x0, ball.z), radar_y(ball.x), 3.8f, INK, 1);
    draw_disc(radar_x(x0, ball.z), radar_y(ball.x), 2.6f, 0xffffff, 1);
    globalAlpha = 1;
    squeezeAxis = 320;
}

/* ---- controlled players ---- */

static const float TOO_HARD = .86f; /* charge from which a shot flies over the goal */

/* Where the marker of a player ended up on the screen. */
typedef struct {
    float x, y;
    int isAhead; /* 0: behind the camera */
} Marker;

static int is_ball_over_name(float x, float y)
{
    float ballX, ballY;
    if (!fk_project(match_ball()->p, &ballX, &ballY)) return 0;
    return fabsf(ballX - x) < 44 && ballY > y - 14 && ballY < y + 16;
}

static void draw_marker_over_head(int i, int pad, float x, float y, int isCharging, float dt)
{
    static int lastPlayer[2] = {-1, -1};
    static float held[2]; /* seconds with the same player: the name starts larger */
    if (lastPlayer[pad] != i) {
        lastPlayer[pad] = i;
        held[pad]       = 0;
    }
    held[pad] += dt;
    squeezeAxis = x;
    draw_triangle(x - 14, y - 16, x + 14, y - 16, x, y + 4, INK, 1);
    draw_triangle(x - 9.5f, y - 13.5f, x + 9.5f, y - 13.5f, x, y, PAD_COLORS[pad], 1);
    float nameY = y - 29;
    if (isCharging || nameY <= 6 || is_ball_over_name(x, nameY)) return;
    draw_text(last_name(hud_player(i)->name), x, nameY, held[pad] < 1.5f ? 12 : 10.5f, PAD_COLORS[pad], .95f, 1,
              FONT_OUTLINED, 90);
}

/* Out of the picture: an arrow at the edge, towards the player. */
static void draw_edge_arrow(int i, int pad, float bounce, Marker *marker)
{
    Vec3 waist = match_player(i)->pos;
    float x, y;
    waist.y = 1;
    if (!fk_project(waist, &x, &y)) {
        x = 640 - marker->x;
        y = 600;
    }
    float dx     = x - 320;
    float dy     = y - 224;
    float length = sqrtf(dx * dx + dy * dy) + .01f;
    dx /= length;
    dy /= length;
    float reach = minf(282 / maxf(fabsf(dx), .001f), 168 / maxf(fabsf(dy), .001f));
    x           = 320 + dx * reach + dx * bounce;
    y           = 224 + dy * reach + dy * bounce;
    squeezeAxis = x;
    draw_triangle(x + dx * 21, y + dy * 21, x - dx * 9 - dy * 17, y - dy * 9 + dx * 17, x - dx * 9 + dy * 17,
                  y - dy * 9 - dx * 17, INK, 1);
    draw_triangle(x + dx * 15, y + dy * 15, x - dx * 6 - dy * 12, y - dy * 6 + dx * 12, x - dx * 6 + dy * 12,
                  y - dy * 6 - dx * 12, PAD_COLORS[pad], 1);
    draw_text(number_text(hud_player(i)->number), x - dx * 24, y - dy * 24 - 7, 14, PAD_COLORS[pad], 1, 1,
              FONT_OUTLINED, 0);
    marker->x = x;
    marker->y = y;
}

static Marker draw_marker(int i, int pad, int isCharging, float dt)
{
    const PlayerView *player = match_player(i);
    const Mat4 *bones        = player->bones;
    Vec3 head                = player->pos;
    Marker marker            = {320, 0, 0};
    float bounce             = fabsf(sinf(uiClock * 4.5f)) * 4;
    head.y                   = bones ? bones[BONE_HEAD].m[5] * 1.82f + bones[BONE_HEAD].m[13] + .12f : 1.95f;
    marker.isAhead           = fk_project(head, &marker.x, &marker.y);
    if (marker.isAhead && marker.x > 14 && marker.x < 626 && marker.y > 26 && marker.y < 440) {
        marker.y -= 8 + bounce;
        draw_marker_over_head(i, pad, marker.x, marker.y, isCharging, dt);
    } else {
        draw_edge_arrow(i, pad, bounce, &marker);
    }
    return marker;
}

/* Beside the player. The line marks where a shot starts to fly over. */
static void draw_charge_bar(const Marker *marker, float charge)
{
    const float height = 58, step = 4, block = 3.2f;
    float x      = marker->x + (marker->x > 560 ? -36 : 22);
    float y      = marker->y - 2;
    float filled = height * clampf(charge, 0, 1);
    squeezeAxis  = x;
    draw_box(x - 3, y - 3, 17, height + 6, INK, .9f);
    draw_box(x, y, 11, height, PURPLE, 1);
    for (float done = 0; done < filled; done += step) {
        float level    = done / height;
        unsigned color = color_mix(GREEN, GOLD, level * 2);
        if (level > .84f)
            color = BRIGHT_RED;
        else if (level > .5f)
            color = color_mix(GOLD, RGB(0xff8a1f), (level - .5f) * 3);
        draw_box(x, y + height - minf(done + block, filled), 11, minf(block, filled - done), color, 1);
    }
    draw_box(x - 3, y + height * .14f - 1, 17, 2, CREAM, 1);
}

/* Where the shot being charged goes. */
static void draw_shot_aim(int pad)
{
    enum { AIM_SHOT = 2 };
    Vec3 target;
    int receiver = -1;
    float x, y;
    if (match_aim(pad, &target, &receiver) != AIM_SHOT || match_state()->phase == PH_PENALTY) return;
    if (!fk_project(target, &x, &y) || x <= 8 || x >= 632 || y <= 8 || y >= 440) return;
    squeezeAxis = x;
    for (int layer = 0; layer < 2; layer++) {
        for (int i = 0; i < 4; i++) {
            float angle = i * TWO_PI / 4 + uiClock * 2;
            float s     = sinf(angle);
            float c     = cosf(angle);
            draw_line(x + s * 4, y - c * 4, x + s * 11, y - c * 11, layer ? 2.5f : 5, layer ? PAD_COLORS[pad] : INK, 1);
        }
    }
}

/* Card at the bottom: number, name, stamina (over the condition, which only goes down) and charge. */
static void draw_player_card(int i, int pad, float charge, float dt)
{
    enum { CARD_Y = 384, BAR = 132 };
    const PlayerInfo *info = hud_player(i);
    const float y          = CARD_Y;
    float x                = pad ? PANEL_RIGHT_X : PANEL_LEFT_X;
    int side               = i / TEAM_SIZE;
    int squadIndex         = match_squad_index(i);
    squeezeAxis            = pad ? 640 : 0;
    globalAlpha            = fade_if_covering(FADE_CARD + pad, x, y, 172, 40, dt);
    draw_slanted(x - 3, y - 3, 176, 41, INK, .85f);
    draw_slanted(x, y, 30, 35, PAD_COLORS[pad], 1);
    draw_text(number_text(info->number), x + 19, y + 9, 17, INK, 1, 1, FONT_PLAIN, 26);
    draw_text(last_name(info->name), x + 40, y + 3, 12.5f, CREAM, 1, 0, FONT_PLAIN, 124);

    draw_slanted(x + 34, y + 19, BAR, 5, RGB(0x5a1f2c), 1);
    draw_slanted(x + 34, y + 19, BAR * (.35f + .65f * match_condition(side, squadIndex)), 5, PURPLE, 1);
    if (match_is_injured(side, squadIndex)) draw_cross(x + 158, y + 10, 7);
    float stamina = clampf(match_player(i)->stamina, 0, 1);
    draw_slanted(x + 34, y + 19, BAR * stamina, 5, stamina > .5f ? GREEN : stamina > .25f ? GOLD : RED, 1);

    draw_slanted(x + 33, y + 26, BAR, 8, PURPLE, 1);
    if (charge >= 0) {
        unsigned color = charge > TOO_HARD ? BRIGHT_RED : color_mix(GOLD, RED, charge);
        draw_slanted(x + 33, y + 26, BAR * clampf(charge, 0, 1), 8, color, 1);
    }
    draw_slanted(x + 33 + BAR * TOO_HARD, y + 26, 2, 8, CREAM, .9f);
    globalAlpha = 1;
    squeezeAxis = 320;
}

static void draw_controlled_players(float dt)
{
    for (int i = 0; i < PLAYERS; i++) {
        const PlayerView *player = match_player(i);
        if (!player->active || player->controller < 0) continue;
        int pad        = player->controller & 1;
        float charge   = match_charge(pad);
        int isCharging = charge >= 0;
        Marker marker  = draw_marker(i, pad, isCharging, dt);
        if (isCharging && marker.isAhead) draw_charge_bar(&marker, charge);
        if (isCharging) draw_shot_aim(pad);
        draw_player_card(i, pad, charge, dt);
    }
}

/* ---- everything ---- */

static void note_goals(const MatchState *s)
{
    for (int i = 0; i < 2; i++) {
        if (s->score[i] > hud.score[i]) hud.scorePulse[i] = 1;
        hud.score[i] = s->score[i];
    }
}

static void draw_half_time(const MatchState *s)
{
    float t   = s->phaseTime - .8f;
    hud.phase = s->phase;
    draw_box(-10, -10, 660, 468, INK, .45f * ease_smooth(t * 3));
    draw_stats_table(s, t, TXT_HALF_TIME);
    draw_button_help(5, 440, 408, text(TXT_RESUME), 1);
}

/* Taking too long over a set piece: the seconds left. */
static void draw_countdowns(void)
{
    for (int pad = 0; pad < 2; pad++) {
        float left = match_hurry(pad);
        if (left > 0) ui_text(320, 320, 26, 0x801ed2ff, 1, number_text((int)left + 1));
    }
}

static int is_ball_in_play(int phase)
{
    return phase == PH_PLAY || phase == PH_KICK_OFF || (phase >= PH_FREE_KICK && phase <= PH_CORNER);
}

void ui_match_hud(float dt)
{
    const MatchState *s = match_state();
    uiClock += dt;
    overlay_begin();
    note_goals(s);
    if (s->phase == PH_WALKOUT) {
        hud.phase = -1;
        draw_lineup_card(s);
        if (matchSetup.human[0] >= 0 || matchSetup.human[1] >= 0) ui_skip_hint();
        return;
    }
    if (s->phase == PH_HALF_TIME && s->phaseTime > .8f) {
        draw_half_time(s);
        return;
    }
    draw_scoreboard(s, dt);
    draw_powers(s, dt);
    draw_tactics(dt, draw_subs(dt, 72));
    firstFrame = 0;
    if (is_ball_in_play(s->phase)) {
        draw_radar(dt);
        draw_controlled_players(dt);
    }
    if (s->phase == PH_PENALTY || s->phase == PH_SHOOTOUT) draw_penalty_help(s);
    draw_notices(s, dt);
    draw_comic_word(dt);
    draw_peace_balloon(s);
    draw_countdowns();
}
