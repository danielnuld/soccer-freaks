/* Statistics, bracket and champion screens. */
#include "internal.h"

enum { ONLY_SHOOTOUT = 2 };     /* MatchConfig.knockout: the whole match is a shootout */
enum { START_THE_MATCH = 101 }; /* for go_to_page: from 100 on it is not a page, the menus end */

/* ---- statistics, at half time and at the end ---- */

/* The shirt colour, unless it would be lost on the panels or be confused with the other side. */
unsigned side_color(int side)
{
    enum { TOO_LIGHT = 225, TOO_DARK = 40 }; /* luma, 0..255 */
    const Kit *kit = &kits[side];
    unsigned color = kit->shirt;
    if (color_luma(color) > TOO_LIGHT) color = color_luma(kit->trim) < 200 ? kit->trim : kit->shorts;
    if (color_luma(color) < TOO_DARK) color = color_luma(kit->trim) > 50 ? kit->trim : PURPLE;
    if (side && color_similar(color, side_color(0))) color = color_similar(color, BLUE) ? RED : BLUE;
    return color;
}

int shootout_goals(const MatchState *s, int side)
{
    int goals = 0;
    for (int i = 0; i < s->penaltiesTaken[side] && i < SHOOTOUT_CELLS; i++)
        goals += s->shootout[side][i];
    return goals;
}

static void draw_stats_header(float shown)
{
    const TeamInfo *left  = TEAMS + matchSetup.team[0];
    const TeamInfo *right = TEAMS + matchSetup.team[1];
    draw_slanted(-40 - 700 * (1 - shown), 84, 372, 74, side_color(0), 1);
    draw_slanted(331 + 700 * (1 - shown), 84, 372, 74, side_color(1), 1);
    draw_halftone(-10 - 700 * (1 - shown), 84, 200, 74, 0, INK, .35f);
    draw_halftone(450 + 700 * (1 - shown), 84, 200, 74, 1, INK, .35f);
    draw_slanted(-40, 80, 760, 4, INK, shown);
    draw_slanted(-40, 158, 760, 5, INK, shown);
    draw_flag(left->flag, 28, 94, 76, shown);
    draw_flag(right->flag, 536, 94, 76, shown);
    draw_text(left->code, 116, 107, 30, CREAM, shown, 0, FONT_AUTO, 0);
    draw_text(right->code, 524, 107, 30, CREAM, shown, 2, FONT_AUTO, 0);
}

static void draw_final_score(const MatchState *s, float t)
{
    int isShootout = matchSetup.knockout == ONLY_SHOOTOUT;
    int left       = isShootout ? shootout_goals(s, 0) : s->score[0];
    int right      = isShootout ? shootout_goals(s, 1) : s->score[1];
    float size     = ease_bounce((t - .2f) * 3.5f);
    draw_slanted(320 - 66 * size, 120 - 44 * size, 132 * size, 88 * size, INK, 1);
    if (size <= .1f) return;
    draw_text(number_text(left), 294, 121 - 21 * size, 42 * size, GOLD, 1, 1, FONT_AUTO, 0);
    draw_text("-", 320, 121 - 14 * size, 28 * size, CREAM, 1, 1, FONT_AUTO, 0);
    draw_text(number_text(right), 346, 121 - 21 * size, 42 * size, GOLD, 1, 1, FONT_AUTO, 0);
}

static void draw_stats_title(const char *title, float t)
{
    float width = minf(text_width(title, 26, FONT_AUTO), 480);
    draw_slanted(320 - width / 2 - 22, 26 - 90 * (1 - ease_smooth(t * 4)), width + 36, 39, RED, 1);
    draw_text(title, 322, 33 - 90 * (1 - ease_smooth(t * 4)), 26, CREAM, 1, 1, FONT_AUTO, 480);
}

/* Small tag under the score of a match that was tied. */
static void draw_shootout_tag(const MatchState *s, float shown)
{
    char tag[32];
    snprintf(tag, sizeof tag, "%d - %d %s", shootout_goals(s, 0), shootout_goals(s, 1), text(TXT_PEN));
    draw_slanted(262, 167, 110, 20, INK, shown);
    draw_text(tag, 320, 171, 12, GOLD, shown, 1, FONT_OUTLINED, 0);
}

/* One side of the shootout, kick by kick. */
static void draw_shootout_row(const MatchState *s, int side, float t)
{
    enum { REGULAR_KICKS = 5 };
    float shown = ease_smooth((t - .35f - side * .15f) * 3);
    float x     = 70 - side * 14;
    float y     = 224 + side * 74;
    int taken   = s->penaltiesTaken[side] > SHOOTOUT_CELLS ? SHOOTOUT_CELLS : s->penaltiesTaken[side];
    int cells   = taken > REGULAR_KICKS ? taken : REGULAR_KICKS;
    float width = cells > REGULAR_KICKS ? 28 : 46;
    if (shown <= 0) return;
    draw_slanted(x, y, 500, 54, INK, .88f * shown);
    draw_slanted(x, y, 78, 54, side_color(side), shown);
    draw_flag(TEAMS[matchSetup.team[side]].flag, x + 12, y + 11, 48, shown);
    for (int i = 0; i < cells; i++) {
        float cellX = x + 100 + i * (width + 6);
        float open  = ease_smooth((t - .6f - (i * 2 + side) * .09f) * 5);
        draw_slanted(cellX, y + 14, width, 26, PURPLE, shown);
        if (i >= taken || open <= 0) continue;
        unsigned color = s->shootout[side][i] ? RGB(0x2fc25b) : RED;
        draw_slanted(cellX + width * (1 - open) / 2, y + 14, width * open, 26, color, 1);
    }
    draw_text(number_text(shootout_goals(s, side)), x + 468, y + 11, 34, GOLD, shown, 1, FONT_AUTO, 0);
}

typedef struct {
    short label;
    int value[2];
    int isPercent;
} StatRow;

static void draw_stat_row(const StatRow *row, int index, float t)
{
    enum { BAR = 104 }; /* pixels of a full bar */
    float shown = ease_smooth((t - .35f - index * .06f) * 3);
    float x     = 82 - index * 5;
    float y     = 193 + index * 25.5f;
    int left    = row->value[0];
    int right   = row->value[1];
    int whole   = row->isPercent ? 100 : left + right;
    float a     = whole ? (float)left / whole : 0;
    float b     = whole ? (float)right / whole : 0;
    if (shown <= 0) return;
    draw_slanted(x + 12, y, 470, 21, INK, .86f * shown);
    draw_slanted(x + 172 - BAR * a * shown, y + 5, BAR * a * shown, 11, side_color(0), 1);
    draw_slanted(x + 326, y + 5, BAR * b * shown, 11, side_color(1), 1);
    draw_slanted(x + 170, y, 156, 21, PURPLE, shown);
    draw_text(text(row->label), x + 250, y + 5, 11, CREAM, shown, 1, FONT_PLAIN, 142);

    const char *format = row->isPercent ? "%d%%" : "%d";
    char number[12];
    snprintf(number, sizeof number, format, left);
    draw_text(number, x + 26, y + 4, 14, left >= right ? GOLD : CREAM, shown, 0, FONT_PLAIN, 0);
    snprintf(number, sizeof number, format, right);
    draw_text(number, x + 474, y + 4, 14, right >= left ? GOLD : CREAM, shown, 2, FONT_PLAIN, 0);
}

static int pass_accuracy(const MatchState *s, int side)
{
    return s->passes[side] ? s->goodPasses[side] * 100 / s->passes[side] : 0;
}

static int left_possession(const MatchState *s)
{
    const float *share = s->possessionShare;
    return (int)(100 * (share[0] + share[1] > 0 ? share[0] / (share[0] + share[1]) : .5f) + .5f);
}

static void draw_stat_rows(const MatchState *s, float t)
{
    int possession       = left_possession(s);
    const StatRow rows[] = {{TXT_POSSESSION, {possession, 100 - possession}, 1},
                            {TXT_SHOTS, {s->shots[0], s->shots[1]}, 0},
                            {TXT_ON_TARGET, {s->onTarget[0], s->onTarget[1]}, 0},
                            {TXT_PASSES, {s->passes[0], s->passes[1]}, 0},
                            {TXT_ACCURACY, {pass_accuracy(s, 0), pass_accuracy(s, 1)}, 1},
                            {TXT_FOULS, {s->fouls[0], s->fouls[1]}, 0},
                            {TXT_YELLOWS, {s->yellows[0], s->yellows[1]}, 0},
                            {TXT_REDS, {s->reds[0], s->reds[1]}, 0}};
    for (int i = 0; i < (int)(sizeof rows / sizeof *rows); i++)
        draw_stat_row(&rows[i], i, t);
}

void draw_stats_table(const MatchState *s, float t, int title)
{
    int hadShootout = s->penaltiesTaken[0] + s->penaltiesTaken[1] > 0;
    float shown     = ease_smooth(t * 3);
    draw_stats_header(shown);
    draw_final_score(s, t);
    draw_stats_title(text(title), t);
    if (!hadShootout) {
        draw_stat_rows(s, t);
        return;
    }
    if (matchSetup.knockout != ONLY_SHOOTOUT) draw_shootout_tag(s, shown);
    draw_shootout_row(s, 0, t);
    draw_shootout_row(s, 1, t);
}

static void leave_stats(int keys)
{
    int isCup = menu.mode == ENTRY_CUP;
    if (keys & (KEY_ACCEPT | KEY_START)) {
        int wonCup = isCup && cup.round >= CUP_ROUNDS && cup.alive;
        if (wonCup) hasCup = 0;
        go_to_page(isCup && !wonCup ? PAGE_BRACKET : PAGE_MENU);
    } else if (keys & KEY_SQUARE && !isCup) {
        go_to_page(START_THE_MATCH);
    }
}

void page_stats(int keys)
{
    int user      = matchSetup.human[0] >= 0 ? 0 : 1;
    int isNeutral = (matchSetup.human[0] >= 0) == (matchSetup.human[1] >= 0); /* two players or none: nobody loses */
    int lead      = lastMatch.score[user] - lastMatch.score[!user];
    if (!lead) lead = shootout_goals(&lastMatch, user) - shootout_goals(&lastMatch, !user);

    int title = TXT_FULL_TIME;
    if (!isNeutral) title = lead > 0 ? TXT_YOU_WIN : lead < 0 ? TXT_YOU_LOSE : TXT_DRAW;
    if (isNeutral || lead > 0) {
        draw_background(GOLD, RGB(0xffb31a), 320, 120);
        draw_confetti(menu.t, 18);
    } else if (lead < 0) {
        draw_background(RGB(0x6a5c84), RGB(0x584a72), 320, 120);
    } else {
        draw_background(RGB(0x3cb0d8), RGB(0x2f9cc4), 320, 120);
    }
    draw_stats_table(&lastMatch, menu.t, title);

    float shake = shakeY; /* the footer moves it, and its buttons go along */
    draw_footer(menu.t);
    float x = draw_button_help(0, 30, 412, text(TXT_RESUME), 1);
    if (menu.mode != ENTRY_CUP) draw_button_help(2, x, 412, text(TXT_REMATCH), 1);
    shakeY = shake;
    if (menu.t > .8f) leave_stats(keys);
}

/* ---- bracket of 16. Nodes are numbered as in Cup: 0..15 the teams, then the winners of each round ---- */

enum { BOX_HEIGHT = 24 };

typedef struct {
    float x, y, w;
} NodeBox;

/* 0 the sixteen teams, 3 the two finalists. */
static int node_column(int node)
{
    if (node < 16) return 0;
    if (node < 24) return 1;
    return node < 28 ? 2 : 3;
}

static int node_parent(int node)
{
    return CUP_FIRST_MATCH + node / 2;
}

/* Half of each round goes on each side of the screen, and the finalists one over the other in the middle. */
static NodeBox node_box(int node)
{
    static const float LEFT[4]  = {22, 124, 200, 266};
    static const float WIDTH[4] = {92, 66, 66, 108};
    static const int FIRST[4]   = {0, 16, 24, 28};
    int column                  = node_column(node);
    int perSide                 = 8 >> column;
    int index                   = node - FIRST[column];
    int isRight                 = index >= perSide;
    if (column == 3) return (NodeBox){LEFT[column], isRight ? 268 : 214, WIDTH[column]};
    if (isRight) index -= perSide;
    float step = 39.5f * (1 << column);
    float y    = 78 + (index + .5f) * step - 13;
    return (NodeBox){isRight ? 640 - LEFT[column] - WIDTH[column] : LEFT[column], y, WIDTH[column]};
}

static unsigned winner_color(int team)
{
    return team == cup.mine[0] ? GOLD : CREAM;
}

/* The line from a team to the match it plays to reach. */
static void draw_node_link(int node, float t)
{
    int parent  = node_parent(node);
    NodeBox box = node_box(node);
    NodeBox to  = node_box(parent);
    int isRight = box.x > 320;
    int won     = cup.teams[parent] >= 0 && cup.teams[parent] == cup.teams[node];
    float shown = ease_smooth((t - .25f - (node >= 16) * .15f - (node >= 24) * .15f) * 3);
    if (shown <= .05f) return;

    float x0     = isRight ? box.x : box.x + box.w;
    float x1     = isRight ? to.x + to.w : to.x;
    float y0     = box.y + BOX_HEIGHT / 2;
    float y1     = to.y + BOX_HEIGHT / 2;
    float middle = (x0 + x1) / 2;
    if (node_column(parent) == 3) middle = isRight ? x0 - 6 : x0 + 6;
    unsigned color = won ? winner_color(cup.teams[node]) : RGB(0x10275e);
    float width    = won ? 4 : 3;
    draw_line(x0, y0, lerp(x0, middle, shown), y0, width, color, 1);
    draw_line(middle, y0, middle, lerp(y0, y1, shown), width, color, 1);
    if (!won && node & 1) return; /* both teams share the last stretch */
    if (cup.teams[parent] >= 0) color = winner_color(cup.teams[parent]);
    draw_line(middle, y1, lerp(middle, x1, shown), y1, width, color, 1);
}

/* First round: goals inside the box, penalties small beside them. */
static void draw_first_round_score(int node, NodeBox box, int isMine, int isOut)
{
    int match      = node_parent(node);
    unsigned color = isMine ? INK : isOut ? GREY : GOLD;
    draw_text(number_text(cup.goals[match][node & 1]), box.x + box.w - 1, box.y + 5, 15, color, 1, 2, FONT_PLAIN, 0);
    if (cup.penalties[match][0] < 0) return;
    draw_text(number_text(cup.penalties[match][node & 1]), box.x + box.w - 15, box.y + 13, 8, isMine ? INK : GREY, 1, 2,
              FONT_PLAIN, 0);
}

static void draw_final_round_score(int node, NodeBox box, int isMine)
{
    int match        = node_parent(node);
    int hasPenalties = cup.penalties[match][0] >= 0;
    float right      = box.x + box.w - 3;
    draw_text(number_text(cup.goals[match][node & 1]), right - hasPenalties * 17, box.y + 5, 15, isMine ? INK : GOLD, 1,
              2, FONT_PLAIN, 0);
    if (!hasPenalties) return;
    char penalties[12];
    snprintf(penalties, sizeof penalties, "(%d)", cup.penalties[match][node & 1]);
    draw_text(penalties, right, box.y + 9, 9, isMine ? INK : GREY, 1, 2, FONT_PLAIN, 0);
}

/* The boxes in between are narrow: the score hangs from them. */
static void draw_middle_round_score(int node, NodeBox box, int isOut)
{
    int match = node_parent(node);
    char score[12];
    if (cup.penalties[match][0] >= 0)
        snprintf(score, sizeof score, "%d(%d)", cup.goals[match][node & 1], cup.penalties[match][node & 1]);
    else
        snprintf(score, sizeof score, "%d", cup.goals[match][node & 1]);
    float width = text_width(score, 11, FONT_PLAIN) + 9;
    draw_slanted(box.x + box.w / 2 - width / 2, box.y + 25, width, 14, INK, 1);
    draw_text(score, box.x + box.w / 2 + 1, box.y + 27, 11, isOut ? GREY : GOLD, 1, 1, FONT_PLAIN, 0);
}

/* playsNext: it is in the next match of the player, so its box pulses. */
static void draw_node(int node, int playsNext, float t)
{
    int column   = node_column(node);
    int team     = cup.teams[node];
    int winner   = cup.teams[node_parent(node)];
    int isPlayed = winner >= 0;
    int isOut    = isPlayed && winner != team;
    int isMine   = team == cup.mine[0];
    NodeBox box  = node_box(node);
    float size   = ease_bounce((t - .1f - column * .15f - node % 8 * .03f) * 3.4f);
    if (size <= 0) return;

    float pulse   = playsNext ? 1.5f + 1.5f * sinf(uiClock * 7) : 0;
    unsigned back = isMine ? GOLD : isOut ? RGB(0x2b2440) : team < 0 ? RGB(0x23407e) : PURPLE;
    box.x += box.w * (1 - size) / 2;
    draw_slanted(box.x - 2 - pulse, box.y - 2 - pulse, box.w * size + 4 + pulse * 2, BOX_HEIGHT + 4 + pulse * 2, INK,
                 1);
    draw_slanted(box.x, box.y, box.w * size, BOX_HEIGHT, back, 1);
    if (team < 0) {
        draw_text("?", box.x + box.w / 2 + 2, box.y + 5, 14, RGB(0x6f90d8), 1, 1, FONT_PLAIN, 0);
        return;
    }
    if (size < .8f) return;
    globalAlpha = isOut ? .5f : 1;
    draw_flag(TEAMS[team].flag, box.x + 4, box.y + 2, 29, 1);
    draw_text(TEAMS[team].code, box.x + 35, box.y + 6, 13, isMine ? INK : CREAM, 1, 0, FONT_PLAIN, box.w - 38);
    globalAlpha = 1;
    if (!isPlayed) return;
    if (column == 0)
        draw_first_round_score(node, box, isMine, isOut);
    else if (column == 3)
        draw_final_round_score(node, box, isMine);
    else
        draw_middle_round_score(node, box, isOut);
}

static void draw_cup_champion(int team)
{
    draw_slanted(256, 339, 124, 38, INK, 1);
    draw_slanted(259, 342, 118, 32, GOLD, 1);
    draw_flag(TEAMS[team].flag, 270, 344, 40, 1);
    draw_text(TEAMS[team].code, 318, 349, 18, INK, 1, 0, FONT_PLAIN, 0);
    draw_text(text(TXT_CHAMPION), 324, 379, 13, GOLD, 1, 1, FONT_OUTLINED, 120);
}

static void draw_next_match(int mine, int rival, float t)
{
    float y    = 345 + 120 * (1 - ease_smooth((t - .6f) * 3));
    float sway = sinf(uiClock * 7) * 1.5f;
    draw_slanted(238, y - 3, 160, 48, INK, .8f);
    draw_text(text(TXT_NEXT), 323, y, 11, GOLD, 1, 1, FONT_OUTLINED, 140);
    draw_flag(TEAMS[mine].flag, 246 - sway, y + 14, 44, 1);
    draw_flag(TEAMS[rival].flag, 350 + sway, y + 14, 44, 1);
    draw_text(text(TXT_VS), 320, y + 19, 21, RED, 1, 1, FONT_AUTO, 0);
}

static void draw_bracket_footer(int hasNext, float t)
{
    float shake = shakeY;
    draw_footer(t);
    float x = draw_button_help(0, 30, 412, text(hasNext ? TXT_PLAY : TXT_RESUME), 1);
    x       = draw_button_help(1, x, 412, text(TXT_BACK), 1);
    draw_button_help(2, x, 412, text(TXT_CUP_MODE_NEW), 1);
    shakeY = shake;
}

static void leave_bracket(int keys, int hasNext, int mine, int rival)
{
    if (keys & (KEY_ACCEPT | KEY_START)) {
        if (hasNext) {
            menu.sel[0]     = mine;
            menu.sel[1]     = rival;
            options.stadium = (cup.round + cup.mine[0]) % STADIUMS;
            go_to_page(START_THE_MATCH);
        } else {
            hasCup = 0;
            go_to_page(PAGE_MENU);
        }
    }
    if (keys & KEY_BACK) go_to_page(PAGE_MENU);
    if (keys & KEY_SQUARE) {
        menu.mode     = ENTRY_CUP;
        menu.ready[0] = 0;
        menu.chooser  = 0;
        go_to_page(PAGE_TEAM);
    }
}

void page_bracket(int keys)
{
    float t      = menu.t;
    int mine     = 0;
    int rival    = 0;
    int hasNext  = cup_next_match(&cup, &mine, &rival);
    int champion = cup.teams[CUP_FINAL];
    int round    = cup.round < CUP_ROUNDS ? cup.round : CUP_ROUNDS - 1;
    draw_background(RGB(0x2456b8), RGB(0x1c479e), 320, 200);
    draw_title(text(champion >= 0 ? TXT_KNOCKED_OUT : TXT_ROUND + round), t);
    for (int node = 0; node_parent(node) < CUP_FINAL; node++)
        draw_node_link(node, t);
    for (int node = 0; node < CUP_FINAL; node++) {
        int team      = cup.teams[node];
        int isWaiting = team >= 0 && cup.teams[node_parent(node)] < 0;
        draw_node(node, hasNext && isWaiting && (team == mine || team == rival), t);
    }
    draw_cup(320, 150 + sinf(uiClock * 2) * 3, .92f * ease_bounce((t - .5f) * 3), uiClock * .6f);
    if (champion >= 0)
        draw_cup_champion(champion);
    else if (hasNext)
        draw_next_match(mine, rival, t);
    draw_bracket_footer(hasNext, t);
    if (menu.wipe <= 0) leave_bracket(keys, hasNext, mine, rival);
}

/* ---- champions ---- */

static void draw_champion_banner(int team, float t)
{
    float shown = ease_smooth(t * 3);
    draw_slanted(-60, -30 - 60 * (1 - shown), 780, 92, INK, 1);
    draw_slanted(-60, 64 - 60 * (1 - shown), 780, 5, GOLD, 1);
    draw_halftone(-10, -24 - 60 * (1 - shown), 220, 86, 0, RED, .8f);
    draw_text_wavy(text(TXT_CHAMPIONS), 326, 20, language == LANG_EN ? 34 : 28, GOLD, t - .2f, 2);

    const char *name = TEAMS[team].name[language];
    float y          = 366 + 100 * (1 - ease_smooth(t * 3 - .4f));
    float width      = minf(text_width(name, 28, FONT_AUTO), 260) + 112;
    draw_slanted(320 - width / 2 - 4, y - 4, width + 8, 46, INK, 1);
    draw_slanted(320 - width / 2, y, width, 38, color_mix(team_accent(team), INK, .15f), 1);
    draw_flag(TEAMS[team].flag, 320 - width / 2 + 16, y + 3, 47, 1);
    draw_text(name, 320 - width / 2 + 76, y + 5, 28, CREAM, 1, 0, FONT_AUTO, 260);
}

/* Over the last frame of the final: only bands above and below, to leave the team and the cup in sight. */
int ui_champion_frame(const PadInput pads[2], float dt)
{
    static const PadInput NO_INPUT[2];
    static float t;
    static int isOpen;
    if (!isOpen) {
        isOpen = 1;
        t      = 0;
        read_input(NO_INPUT, 0);
    }
    read_input(pads, dt);
    int accepted = (pressed[0] | pressed[1]) & (KEY_ACCEPT | KEY_START);
    if (t > 1.2f) menu_sound(accepted);
    uiClock += dt;
    t += dt;
    overlay_begin();
    int isCup = menu.mode == ENTRY_CUP && hasCup;
    draw_champion_banner(isCup ? cup.mine[0] : matchSetup.team[matchSetup.human[0] >= 0 ? 0 : 1], t);
    if (t <= 1.2f) return 0;
    draw_button_help(0, 500, 418, text(TXT_RESUME), 1);
    if (!accepted) return 0;
    isOpen = 0;
    return 1;
}

int ui_is_cup_final(void)
{
    return menu.mode == ENTRY_CUP && hasCup && cup.round == CUP_ROUNDS - 1;
}
