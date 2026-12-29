/* Notices, substitutions, comic words and penalty help over the match. */
#include "internal.h"

/* At the bottom left, away from the score and the radar. */
void ui_trophy_notice(float dt)
{
    static int lastTrophy = -1;
    float progress;
    int trophy = trophies_notice(dt, &progress);
    if (trophy != lastTrophy && trophy >= 0) sound_play(SND_ACCEPT, .8f, 0);
    lastTrophy = trophy;
    if (trophy < 0) return;

    const char *name = text(TXT_TROPHY + trophy);
    float shown      = ease_smooth(progress * 9) * ease_smooth((1 - progress) * 9);
    float width      = maxf(text_width(name, 14, FONT_PLAIN), 120) + 74;
    float x          = 26 - (width + 60) * (1 - shown);
    float alpha      = globalAlpha;
    overlay_begin();
    squeezeAxis = 0;
    draw_slanted(x - 3, 331, width + 6, 40, INK, .85f);
    draw_slanted(x, 334, width, 34, PURPLE, .9f);
    draw_medal(trophy, x + 24, 351, 13, 1, 1);
    draw_text(text(TXT_TROPHY_NEW), x + 46, 338, 9, GOLD, 1, 0, FONT_PLAIN, 0);
    draw_text(name, x + 44, 351, 14, CREAM, 1, 0, FONT_PLAIN, 0);
    squeezeAxis = 320;
    globalAlpha = alpha;
}

/* ---- substitutions and injuries, under the score ---- */

typedef struct {
    float timeLeft;
    const char *player;
    const char *substitute; /* 0: the player is hurt */
    int side;
} SquadNotice;

enum { SQUAD_NOTICES = 4 };
static SquadNotice squadNotices[SQUAD_NOTICES];

static void push_squad_notice(SquadNotice notice)
{
    int oldest = 0;
    for (int i = 1; i < SQUAD_NOTICES; i++) {
        if (squadNotices[i].timeLeft < squadNotices[oldest].timeLeft) oldest = i;
    }
    squadNotices[oldest] = notice;
}

/* Compares who is on the pitch with the frame before. */
static void watch_squads(void)
{
    static signed char lastIndex[PLAYERS];
    static unsigned char wasInjured[PLAYERS];
    if (firstFrame) memset(squadNotices, 0, sizeof squadNotices);
    for (int i = 0; i < PLAYERS; i++) {
        int side                = i / TEAM_SIZE;
        int index               = match_squad_index(i);
        int isInjured           = match_is_injured(side, index);
        const PlayerInfo *squad = TEAMS[matchSetup.team[side]].players;
        if (!firstFrame && index != lastIndex[i])
            push_squad_notice((SquadNotice){4.5f, squad[lastIndex[i]].name, squad[index].name, side});
        else if (!firstFrame && isInjured && !wasInjured[i])
            push_squad_notice((SquadNotice){6, squad[index].name, 0, side});
        lastIndex[i]  = index;
        wasInjured[i] = isInjured;
    }
}

static void draw_squad_notice(const SquadNotice *notice, float y)
{
    int asksForSub = !notice->substitute && matchSetup.human[notice->side] >= 0;
    float x        = 42;
    draw_slanted(28, y, asksForSub ? 268 : 226, 20, INK, .85f);
    draw_slanted(28, y, 6, 20, kits[notice->side].shirt, 1);
    if (notice->substitute) {
        draw_triangle(x, y + 6, x + 10, y + 6, x + 5, y + 15, RGB(0xff3a2a), 1);
        draw_text(last_name(notice->player), x + 14, y + 4, 12, GREY, 1, 0, FONT_PLAIN, 84);
        draw_triangle(x + 104, y + 15, x + 114, y + 15, x + 109, y + 6, RGB(0x25d06a), 1);
        draw_text(last_name(notice->substitute), x + 118, y + 4, 12, CREAM, 1, 0, FONT_PLAIN, 84);
        return;
    }
    draw_cross(x + 6, y + 10, 7);
    draw_text(last_name(notice->player), x + 18, y + 4, 12, CREAM, 1, 0, FONT_PLAIN, 84);
    if (asksForSub) draw_button_help(5, x + 112, y + 2, text(TXT_SUBS), 1);
}

float draw_subs(float dt, float y)
{
    watch_squads();
    for (int i = 0; i < SQUAD_NOTICES; i++) {
        SquadNotice *notice = &squadNotices[i];
        if (notice->timeLeft <= 0) continue;
        notice->timeLeft -= dt;
        squeezeAxis = 0;
        globalAlpha = minf(1, notice->timeLeft * 4);
        draw_squad_notice(notice, y);
        y += 24;
    }
    globalAlpha = 1;
    squeezeAxis = 320;
    return y;
}

/* After pressing the d-pad: the formation and the tactic that were left. */
void draw_tactics(float dt, float y)
{
    static const char *const FORMATION_NAMES[FORMATIONS] = {"3-2-1", "2-3-1", "2-2-2"};
    static int lastChoice[2]                             = {-1, -1};
    static float timeLeft[2];
    for (int side = 0; side < 2; side++) {
        if (matchSetup.human[side] < 0) continue;
        int formation = match_formation(side);
        int tactic    = match_tactic(side);
        int choice    = formation * TACTICS + tactic;
        if (firstFrame)
            timeLeft[side] = 0;
        else if (choice != lastChoice[side])
            timeLeft[side] = 2.4f;
        lastChoice[side] = choice;
        timeLeft[side] -= dt;
        if (timeLeft[side] <= 0) continue;
        squeezeAxis = 0;
        globalAlpha = minf(1, timeLeft[side] * 4);
        draw_slanted(28, y, 176, 20, INK, .85f);
        draw_slanted(28, y, 6, 20, PAD_COLORS[matchSetup.human[side] & 1], 1);
        draw_text(FORMATION_NAMES[formation], 42, y + 4, 12.5f, GOLD, 1, 0, FONT_PLAIN, 0);
        draw_text(text(TXT_TACTIC + tactic), 82, y + 4, 12.5f, CREAM, 1, 0, FONT_PLAIN, 114);
        globalAlpha = 1;
        squeezeAxis = 320;
        y += 24;
    }
}

/* ---- notices, at the top right ---- */

void push_notice(int textId, int side, int player, float seconds)
{
    hud.notice       = textId;
    hud.noticeSide   = side;
    hud.noticePlayer = player;
    hud.noticeLength = seconds;
    hud.noticeTime   = 0;
    hud.noticeCard   = 0;
}

static void announce_goal(const MatchState *s, int leadSide)
{
    int isOwnGoal = s->lead >= 0 && s->lastGoal >= 0 && leadSide != s->lastGoal;
    int side      = s->lastGoal & 1;
    push_notice(isOwnGoal ? TXT_OWN_GOAL : TXT_GOAL, side, s->lead, 4.2f);
    hud.scorePulse[side] = 1;
    hud.minute           = s->minute;
}

static void announce_card(const MatchState *s, int side)
{
    int textId = s->card == 1 ? TXT_YELLOW_CARD : s->card == 2 ? TXT_SECOND_YELLOW : TXT_RED_CARD;
    push_notice(textId, side, s->lead, 3.6f);
    hud.noticeCard = s->card;
}

static void announce_phase(const MatchState *s)
{
    int side     = s->possession & 1;
    int leadSide = s->lead >= 0 && s->lead < PLAYERS ? s->lead / TEAM_SIZE : side;
    switch (s->phase) {
    case PH_GOAL:
        announce_goal(s, leadSide);
        break;
    case PH_FOUL:
        push_notice(TXT_FOUL, leadSide, s->lead, 2.2f);
        break;
    case PH_CARD:
        announce_card(s, leadSide);
        break;
    case PH_FREE_KICK:
        push_notice(TXT_FREE_KICK, side, -1, 1.8f);
        break;
    case PH_PENALTY:
        push_notice(TXT_PENALTY, side, -1, 2.4f);
        break;
    case PH_THROW_IN:
        push_notice(TXT_THROW_IN, side, -1, 1.5f);
        break;
    case PH_GOAL_KICK:
        push_notice(TXT_GOAL_KICK, side, -1, 1.5f);
        break;
    case PH_CORNER:
        push_notice(TXT_CORNER, side, -1, 1.6f);
        break;
    case PH_FULL_TIME:
        push_notice(TXT_FULL_TIME, -1, -1, 5);
        break;
    case PH_SHOOTOUT:
        push_notice(TXT_TO_PENALTIES, -1, -1, 2.6f);
        break;
    case PH_KICK_OFF:
        if (hud.phase != PH_GOAL) push_notice(s->half == 2 ? TXT_HALF2 : TXT_HALF1, -1, -1, 1.6f);
        break;
    }
}

static unsigned notice_color(void)
{
    if (hud.notice == TXT_GOAL) return RED;
    if (hud.noticeCard) return hud.noticeCard == 1 ? RGB(0xe0a800) : RGB(0xd6200f);
    return PURPLE;
}

/* The card or the flag before the text. Returns the width it takes. */
static float notice_icon_width(void)
{
    if (hud.noticeCard) return 26;
    return hud.noticeSide >= 0 && hud.notice != TXT_GOAL ? 38 : 0;
}

/* Returns where the text starts. */
static float draw_notice_icon(float x, float y)
{
    float t = hud.noticeTime;
    if (hud.noticeCard) {
        float size = 1 + .15f * sinf(t * 10) * maxf(0, 1 - t);
        draw_sheet(x, y - 1, 25 * size, 30 * size, hud.noticeCard == 1 ? 125 : 157, 178, 30, 36, 1);
        return x + 27;
    }
    if (hud.noticeSide < 0 || hud.notice == TXT_GOAL) return x;
    draw_flag(TEAMS[matchSetup.team[hud.noticeSide]].flag, x, y + 3, 33, 1);
    return x + 38;
}

/* player: 0 when the notice names nobody. */
static void draw_notice(const char *title, const char *player, float dt)
{
    const float y   = 22;
    int isGoal      = hud.notice == TXT_GOAL;
    float t         = hud.noticeTime;
    float size      = isGoal || hud.notice == TXT_OWN_GOAL ? 23 : 19;
    float maxTitle  = player ? 116 : 176;
    float maxPlayer = isGoal ? 124 : 80;
    float titleW    = minf(text_width(title, size, FONT_AUTO), maxTitle);
    float playerW   = player ? minf(text_width(player, 13, FONT_PLAIN), maxPlayer) + 12 : 0;
    float iconW     = notice_icon_width();
    float width     = titleW + playerW + iconW + 30;
    float shown     = ease_smooth(t * 5) * ease_smooth((hud.noticeLength - t) * 5);
    float x         = 612 - width + (width + 60) * (1 - shown);
    squeezeAxis     = 640;
    globalAlpha     = fade_if_covering(FADE_NOTICE, 612 - width, y, width, 34, dt);
    draw_slanted(x - 3, y - 3, width + 6, 34, INK, 1);
    draw_slanted(x, y, titleW + iconW + 20, 28, notice_color(), 1);
    if (isGoal) { /* a glint that sweeps the panel */
        float sweep = fmodf(t * 1.3f, 1);
        draw_slanted(x + sweep * (titleW + iconW), y, 16, 28, 0xffffff, .5f * (1 - sweep));
    }
    float titleX = draw_notice_icon(x + 11, y);
    draw_text(title, titleX, y + 14 - size / 2, size, isGoal ? GOLD : CREAM, 1, 0, FONT_AUTO, maxTitle);
    if (player) draw_text(player, x + width - 3, y + 8, 13, CREAM, 1, 2, FONT_PLAIN, maxPlayer);
    globalAlpha = 1;
    squeezeAxis = 320;
}

void draw_notices(const MatchState *s, float dt)
{
    hud.noticeTime += dt;
    if (s->phase != hud.phase) {
        announce_phase(s);
        hud.phase = s->phase;
    }
    int isAnyGoal = hud.notice == TXT_GOAL || hud.notice == TXT_OWN_GOAL;
    if (hud.noticeTime >= hud.noticeLength || (isAnyGoal && s->phase != PH_GOAL)) return;

    const char *player = hud.noticePlayer >= 0 ? last_name(hud_player(hud.noticePlayer)->name) : 0;
    char scorer[40];
    if (player && hud.notice == TXT_GOAL) {
        snprintf(scorer, sizeof scorer, "%s %d'", player, hud.minute + 1);
        player = scorer;
    }
    draw_notice(text(hud.notice), player, dt);
}

/* ---- comic words, on the side of the screen away from the play ---- */

/* The first three take turns when the ball is kicked. */
enum { KICK_WORDS = 3, WORD_HANDS = KICK_WORDS, WORD_POST, WORD_CATCH, WORD_BODY, WORDS };

static const char *const COMIC_WORDS[WORDS][LANGUAGES] = {
    {"¡PUM!", "BAM!", "PUM!"},       {"¡ZAS!", "WHAM!", "ZÁS!"},   {"¡TOC!", "TAP!", "TOC!"}, {"¡PAF!", "PAF!", "PAF!"},
    {"¡CLANG!", "CLANG!", "CLANG!"}, {"¡MÍA!", "MINE!", "MINHA!"}, {"¡UF!", "OOF!", "UFA!"}};

static int word_for(int events)
{
    static int kicks;
    if (events & EV_POST) return WORD_POST;
    if (events & EV_CATCH) return WORD_CATCH;
    if (events & (EV_HAND | EV_SAVE)) return WORD_HANDS;
    if (events & (EV_BODY | EV_FOUL)) return WORD_BODY;
    return events & EV_KICK ? kicks++ % KICK_WORDS : -1;
}

void ui_comic_word(int events, Vec3 where)
{
    float x, y;
    int word = word_for(events);
    if (word < 0 || (word < KICK_WORDS && hud.wordTime < .25f)) return;
    hud.word     = word;
    hud.wordTime = 0;
    hud.wordSide = fk_project(where, &x, &y) && x > 320 ? -1 : 1;
}

/* It pops up too large, settles and shrinks away. */
static float comic_word_size(float t)
{
    if (t < .07f) return .4f + t / .07f * .8f;
    if (t < .14f) return 1.2f - (t - .07f) / .07f * .2f;
    return t > .52f ? (.62f - t) / .1f : 1;
}

void draw_comic_word(float dt)
{
    static const unsigned COLORS[WORDS] = {RGB(0xff8a1f), RGB(0xffc61a), RGB(0xff9ad0), RGB(0xc9f23a),
                                           RGB(0x7fe0ff), RGB(0xc9f23a), RGB(0xff9ad0)};
    hud.wordTime += dt;
    if (hud.wordTime > .62f) return;
    float size  = comic_word_size(hud.wordTime);
    float x     = 320 + hud.wordSide * 246;
    float y     = 318;
    squeezeAxis = hud.wordSide > 0 ? 640 : 0;
    globalAlpha = fade_if_covering(FADE_COMIC_WORD, x - 52, y - 30, 104, 60, dt);
    if (globalAlpha > .5f) {
        globalAlpha = 1;
        draw_burst(x, y, 45 * size, 13, .1f, INK, 1);
        draw_burst(x, y, 39 * size, 13, .1f, COLORS[hud.word], 1);
        draw_burst(x, y, 27 * size, 13, .3f, CREAM, 1);
        draw_text(COMIC_WORDS[hud.word][language], x, y - 12 * size, 23 * size, RED, 1, 1, FONT_AUTO, 88);
    }
    globalAlpha = 1;
    squeezeAxis = 320;
}

static float balloon_size(float t)
{
    if (t < .12f) return .5f + t / .12f * .6f;
    if (t < .2f) return 1.1f - (t - .12f) / .08f * .1f;
    return t > 2.55f ? (2.7f - t) / .15f : 1;
}

/* What the scorer says in the peace celebration, without covering them. */
void draw_peace_balloon(const MatchState *s)
{
    enum { LINES = 3 };
    if (s->phase != PH_GOAL || s->celebration != CEL_PEACE || s->lead < 0 || s->lead >= PLAYERS) return;
    float t = s->celebrationTime - .75f;
    if (t < 0 || t > 2.7f) return;
    float size  = balloon_size(t);
    float x     = 118;
    float y     = 176;
    float w     = 96 * size;
    float h     = 52 * size;
    squeezeAxis = 0;
    for (int layer = 0; layer < 2; layer++) {
        float border   = layer ? 0 : 5;
        unsigned color = layer ? CREAM : INK;
        draw_triangle(x + w * .55f - border, y + h * .2f - border, x + w * .55f, y + h * .95f + border,
                      x + w * 1.42f + border * 2, y + h * .55f, color, 1);
        draw_burst(x, y, w + border, 11, .1f, color, 1);
    }
    for (int i = 0; i < LINES; i++) {
        draw_text(text(TXT_PEACE + i), x, y - 38 * size + i * 26 * size, 21 * size, i == 1 ? RED : INK, 1, 1,
                  FONT_PLAIN, 132 * size);
    }
    squeezeAxis = 320;
}

/* ---- penalties ---- */

static void draw_penalty_aim(int pad)
{
    Vec3 target;
    float x, y;
    if (!match_penalty_aim(pad, &target) || !fk_project(target, &x, &y)) return;
    float r     = 11 + sinf(uiClock * 7) * 1.2f;
    squeezeAxis = x;
    for (int layer = 0; layer < 2; layer++) {
        for (int i = 0; i < 4; i++) {
            float angle = i * TWO_PI / 4;
            float s     = sinf(angle);
            float c     = cosf(angle);
            draw_line(x + s * r * .45f, y - c * r * .45f, x + s * (r + 3), y - c * (r + 3), layer ? 3 : 6,
                      layer ? PAD_COLORS[pad] : INK, 1);
        }
    }
    squeezeAxis = 320;
}

/* Before the kick: where it is aimed and, in a shootout, what to do in this turn. */
void draw_penalty_help(const MatchState *s)
{
    Vec3 v   = match_ball()->v;
    int side = s->lead / TEAM_SIZE;
    if (side > 1 || v.x * v.x + v.y * v.y + v.z * v.z > .1f) return;
    int shoots = matchSetup.human[side] >= 0;
    int saves  = matchSetup.human[!side] >= 0;
    if (shoots) draw_penalty_aim(matchSetup.human[side] & 1);
    if (s->phase != PH_SHOOTOUT || (!shoots && !saves)) return;

    const char *turn = text(shoots ? TXT_YOU_SHOOT : TXT_YOU_SAVE);
    const char *help = text(shoots ? TXT_HOLD : TXT_DIVE);
    float width      = maxf(text_width(turn, 17, FONT_AUTO), text_width(help, 11, FONT_PLAIN)) + 40;
    draw_slanted(320 - width / 2 - 3, 389, width + 6, 44, INK, .85f);
    draw_slanted(320 - width / 2, 392, 8, 38, shoots ? RED : BLUE, 1);
    draw_text(turn, 324, 395, 17, GOLD, 1, 1, FONT_AUTO, 0);
    draw_text(help, 324, 417, 11, CREAM, 1, 1, FONT_PLAIN, 0);
}

/* ---- walk-out ---- */

static void draw_lineup_team(int side, float shown)
{
    const TeamInfo *team = TEAMS + matchSetup.team[side];
    const float y        = 386;
    float x              = side ? 322 + 400 * (1 - shown) : 26 - 400 * (1 - shown);
    draw_slanted(x - 3, y - 3, 288, 46, INK, 1);
    draw_slanted(x, y, 282, 40, color_mix(side_color(side), INK, .12f), 1);
    draw_halftone(side ? x + 100 : x, y, 180, 40, side, INK, .4f);
    draw_flag(team->flag, side ? x + 228 : x + 12, y + 3, 50, 1);
    draw_text(team->name[language], side ? x + 220 : x + 68, y + 9, 22, CREAM, 1, side ? 2 : 0, FONT_AUTO, 176);
}

/* Only during the wide shot: in the close ones it would cover the players. */
void draw_lineup_card(const MatchState *s)
{
    float t     = s->phaseTime;
    float shown = ease_smooth((t - .3f) * 2.5f) * ease_smooth((3.3f - t) * 4);
    if (shown <= 0) return;
    draw_lineup_team(0, shown);
    draw_lineup_team(1, shown);
    draw_slanted(292, 380, 52, 52, INK, shown);
    draw_text(text(TXT_VS), 322, 394, 24, GOLD, shown, 1, FONT_AUTO, 0);

    char place[96];
    int isCup = menu.mode == ENTRY_CUP && cup.round < CUP_ROUNDS && hasCup;
    if (isCup)
        snprintf(place, sizeof place, "%s  -  %s", text(TXT_ROUND + cup.round), STADIUM_NAMES[options.stadium]);
    else
        snprintf(place, sizeof place, "%s", STADIUM_NAMES[options.stadium]);
    draw_slanted(180, 361, 284, 20, isCup ? RED : INK, shown);
    draw_text(place, 322, 365, 12, CREAM, shown, 1, FONT_PLAIN, 270);
}
