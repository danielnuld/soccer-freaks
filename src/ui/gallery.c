/* Celebrations gallery and trophies. */
#include "data/icon_dance.h"
#include "internal.h"

/* In the order of the page of controls; the ones that take turns with another follow it. */
const GalleryEntry GALLERY[CELEBRATIONS] = {
    {CEL_SIU, TXT_CELEBRATIONS},          {CEL_ENZO, TXT_CELEBRATIONS + 1},   {CEL_CHOUCHA, TXT_CELEBRATIONS + 2},
    {CEL_BINOCULARS, TXT_GALLERY_CHEQUE}, {CEL_SNIPER, TXT_GALLERY_SNIPER},   {CEL_PLANE, TXT_CELEBRATIONS + 3},
    {CEL_LOTUS, TXT_CELEBRATIONS + 4},    {CEL_HUSH, TXT_CELEBRATIONS + 5},   {CEL_SKY, TXT_CELEBRATIONS + 6},
    {CEL_SHIRT, TXT_CELEBRATIONS + 7},    {CEL_PEACE, TXT_CELEBRATIONS + 8},  {CEL_CHINA, TXT_CELEBRATIONS + 9},
    {CEL_DANCE, TXT_CELEBRATIONS + 10},   {CEL_KNEES, TXT_CELEBRATIONS + 11}, {CEL_BREAD, TXT_CELEBRATIONS + 12},
    {CEL_RING, TXT_CELEBRATIONS + 13},    {CEL_KICKS, TXT_CELEBRATIONS + 14}};
const signed char CELEBRATION_BUTTONS[4] = {HELP_CROSS, HELP_SQUARE, HELP_TRIANGLE, HELP_CIRCLE};
GalleryState galleryMenu                 = {.player = 4};
TrophyList trophyList;

/* ---- the dancer of the main menu ---- */

/* Joints of DANCE */
enum {
    HEAD,
    LEFT_SHOULDER,
    RIGHT_SHOULDER,
    LEFT_ELBOW,
    RIGHT_ELBOW,
    LEFT_HAND,
    RIGHT_HAND,
    LEFT_HIP,
    RIGHT_HIP,
    LEFT_KNEE,
    RIGHT_KNEE,
    LEFT_FOOT,
    RIGHT_FOOT
};

static void dancer_joints(float u, float x, float y, float metre, float joints[DANCE_POINTS][2])
{
    float frame = clampf(u, 0, 1) * (DANCE_FRAMES - 1);
    int before  = (int)frame;
    int after   = before + 1 < DANCE_FRAMES ? before + 1 : before;
    for (int i = 0; i < DANCE_POINTS; i++) {
        const signed char *from = DANCE[before][i], *to = DANCE[after][i];
        joints[i][0] = x + lerp(from[0], to[0], frame - before) / 64 * metre;
        joints[i][1] = y - .85f * metre + lerp(from[1], to[1], frame - before) / 64 * metre;
    }
}

/* Inked dancer at instant u (0..1) of its dance. x, y: hips over the ground; metre: in pixels. */
void draw_dancer(float u, float x, float y, float metre, unsigned c1, unsigned c2)
{
    /* the two joints of each limb and its colour */
    enum { FIRST, SECOND, TRUNK };
    static const signed char LIMBS[][3] = {
        {RIGHT_SHOULDER, RIGHT_ELBOW, SECOND}, {RIGHT_ELBOW, RIGHT_HAND, SECOND},      {RIGHT_HIP, RIGHT_KNEE, SECOND},
        {RIGHT_KNEE, RIGHT_FOOT, SECOND},      {LEFT_SHOULDER, RIGHT_SHOULDER, TRUNK}, {LEFT_HIP, RIGHT_HIP, TRUNK},
        {LEFT_SHOULDER, LEFT_HIP, TRUNK},      {RIGHT_SHOULDER, RIGHT_HIP, TRUNK},     {LEFT_HIP, LEFT_KNEE, FIRST},
        {LEFT_KNEE, LEFT_FOOT, FIRST},         {LEFT_SHOULDER, LEFT_ELBOW, FIRST},     {LEFT_ELBOW, LEFT_HAND, FIRST}};
    const unsigned colors[3] = {c1, c2, GOLD};
    float joints[DANCE_POINTS][2];
    dancer_joints(u, x, y, metre, joints);
    const float *head = joints[HEAD], *left = joints[LEFT_SHOULDER], *right = joints[RIGHT_SHOULDER];
    float neckX = (left[0] + right[0]) / 2, neckY = (left[1] + right[1]) / 2;
    float thickness = metre * .105f;
    for (int painted = 0; painted < 2; painted++) {
        float edge = painted ? 0 : 5;
        for (unsigned i = 0; i < sizeof LIMBS / sizeof *LIMBS; i++) {
            const float *from = joints[LIMBS[i][0]], *to = joints[LIMBS[i][1]];
            unsigned c = painted ? colors[LIMBS[i][2]] : INK;
            draw_line(from[0], from[1], to[0], to[1], thickness + edge, c, 1);
            draw_disc(to[0], to[1], (thickness + edge) / 2, c, 1);
            draw_disc(from[0], from[1], (thickness + edge) / 2, c, 1);
        }
        if (painted) {
            const float *leftHip = joints[LEFT_HIP], *rightHip = joints[RIGHT_HIP];
            float trunk[] = {left[0], left[1], right[0], right[1], rightHip[0], rightHip[1], leftHip[0], leftHip[1]};
            draw_polygon(trunk, 4, GOLD, 1);
        }
        draw_line(neckX, neckY, head[0], head[1], thickness + edge, painted ? GOLD : INK, 1);
        draw_disc(head[0], head[1] - metre * .03f, metre * .115f + edge / 2, painted ? GOLD : INK, 1);
    }
}

/* ---- gallery of celebrations: one player alone in the middle ---- */

static void draw_celebration_name(void)
{
    const char *name = text(GALLERY[galleryMenu.selected].name);
    float w          = minf(text_width(name, 22, FONT_AUTO), 300);
    float pop = ease_bounce(menu.sinceMove * 4 + .3f), nudge = sinf(uiClock * 9) * 2;
    draw_slanted(320 - w / 2 - 34, 72, w + 68, 32, INK, 1);
    draw_text(name, 320, 79, 22 * minf(pop, 1.1f), CREAM, 1, ALIGN_CENTER, FONT_AUTO, 300);
    float left = 320 - w / 2, right = 320 + w / 2;
    draw_triangle(left - 50 - nudge, 88, left - 38 - nudge, 78, left - 38 - nudge, 98, INK, 1);
    draw_triangle(right + 50 + nudge, 88, right + 38 + nudge, 78, right + 38 + nudge, 98, INK, 1);
}

static void draw_gallery_player(void)
{
    const TeamInfo *team     = &TEAMS[galleryMenu.player / TEAM_SIZE];
    const PlayerInfo *player = &team->players[galleryMenu.player % TEAM_SIZE];
    float w                  = minf(text_width(player->name, 12, FONT_PLAIN), 150);
    draw_slanted(528 - w - 50, 30, w + 58, 22, INK, 1);
    draw_flag(team->flag, 528 - w - 38, 32, 26, 1);
    draw_text(player->name, 524, 35, 12, CREAM, 1, ALIGN_RIGHT, FONT_PLAIN, 150);
}

/* The buttons that make this celebration in a match, from right to left. x: where the free space begins. */
static void draw_celebration_shortcut(float x)
{
    int name = GALLERY[galleryMenu.selected].name;
    /* the ones that take turns share the buttons of the one before them */
    int i      = name >= TXT_GALLERY_CHEQUE ? 2 : name - TXT_CELEBRATIONS;
    int group  = i / 4;
    float left = 596;
    draw_button_help(CELEBRATION_BUTTONS[i % 4], left, 412, "", 1);
    if (group & 1) {
        left -= 38;
        draw_button_help(HELP_R1, left, 412, "", 1);
    }
    if (group > 1) {
        left -= 38;
        draw_button_help(HELP_L1, left, 412, "", 1);
    }
    draw_text(text(TXT_CELEBRATIONS_NOTE), left - 10, 415, 10, GOLD, 1, ALIGN_RIGHT, FONT_OUTLINED, left - 20 - x);
}

static void draw_gallery(int has3dPlayer)
{
    float t = menu.t, grown = ease_smooth(t * 3);
    char count[16];
    draw_background(PINK, RGB(0xf0407f), 320, 246);
    draw_title(text(TXT_GALLERY), t);
    snprintf(count, sizeof count, "%d/%d", galleryMenu.selected + 1, CELEBRATIONS);
    draw_text(count, 612, 36, 17, CREAM, 1, ALIGN_RIGHT, FONT_AUTO, 0);
    draw_burst(320, 246, 152 * grown, 17, uiClock * .12f, INK, .9f);
    draw_burst(320, 246, 143 * grown, 17, uiClock * .12f, CREAM, 1);
    if (!has3dPlayer) draw_box(285, 130, 70, 236, RGB(0x888888), 1);
    draw_celebration_name();
    float played = clampf(galleryMenu.t / gallery_length(GALLERY[galleryMenu.selected].celebration), 0, 1);
    draw_slanted(40, 384, 560, 7, INK, 1);
    draw_slanted(41, 385, 558 * played, 5, GOLD, 1);
    draw_gallery_player();
    float savedShake = shakeY;
    draw_footer(t);
    float x = draw_button_help(HELP_SQUARE, 30, 412, text(TXT_GALLERY_SLOW), 1);
    x       = draw_button_help(HELP_CIRCLE, x, 412, text(TXT_BACK), 1);
    draw_celebration_shortcut(x);
    shakeY = savedShake;
}

/* step may be negative. Goalkeepers do not celebrate. */
static void change_gallery_player(int step)
{
    enum { CANDIDATES = COUNTRIES * TEAM_SIZE };
    galleryMenu.t = 0;
    do {
        galleryMenu.player = (galleryMenu.player + CANDIDATES + step) % CANDIDATES;
    } while (galleryMenu.player % TEAM_SIZE == 0);
}

void page_gallery(int keys, int has3dPlayer)
{
    draw_gallery(has3dPlayer);
    int k = galleryMenu.selected;
    if (keys & (KEY_LEFT | KEY_PREVIOUS)) k = (k + CELEBRATIONS - 1) % CELEBRATIONS;
    if (keys & (KEY_RIGHT | KEY_NEXT)) k = (k + 1) % CELEBRATIONS;
    if (k != galleryMenu.selected) {
        galleryMenu.selected = k;
        galleryMenu.t        = 0;
        menu.sinceMove       = 0;
    }
    if (keys & KEY_UP)
        change_gallery_player(-1);
    else if (keys & KEY_DOWN)
        change_gallery_player(1);
    if (keys & (KEY_BACK | KEY_START)) go_to_page(PAGE_MENU);
}

/* ---- trophies ---- */

enum { MEDAL_BRONZE, MEDAL_SILVER, MEDAL_GOLD, MEDAL_PLATINUM, MEDALS }; /* what trophy_grade returns */
enum { ROWS_IN_SIGHT = 5 };

static const unsigned MEDAL_COLORS[MEDALS][2] = {{RGB(0xd98548), RGB(0x9a5426)},
                                                 {RGB(0xcfd8e6), RGB(0x8d98ad)},
                                                 {GOLD, RGB(0xe09a10)},
                                                 {RGB(0x9fe8ff), RGB(0x3fa9d8)}};

static int trophy_done(int i)
{
    return trophies.done >> i & 1;
}

static void draw_medal_star(float x, float y, float r, float a)
{
    float points[20];
    for (int k = 0; k < 10; k++) {
        float angle = k * .6283f, radius = r * (k & 1 ? .24f : .56f);
        points[k * 2]     = x + sinf(angle) * radius;
        points[k * 2 + 1] = y - cosf(angle) * radius;
    }
    for (int k = 0; k < 5; k++) {
        const float *tip = points + k * 4, *before = points + (k * 2 + 9) % 10 * 2, *after = tip + 2;
        float spike[] = {x, y, before[0], before[1], tip[0], tip[1], after[0], after[1]};
        draw_polygon(spike, 4, CREAM, a);
    }
}

static void draw_medal_padlock(float x, float y, float r, float a)
{
    const unsigned c = RGB(0x9a90b0);
    draw_box(x - r * .32f, y - r * .05f, r * .64f, r * .5f, c, a);
    draw_box(x - r * .22f, y - r * .42f, r * .12f, r * .4f, c, a);
    draw_box(x + r * .10f, y - r * .42f, r * .12f, r * .4f, c, a);
    draw_box(x - r * .22f, y - r * .48f, r * .44f, r * .12f, c, a);
}

void draw_medal(int trophy, float x, float y, float r, int done, float a)
{
    int grade      = trophy_grade(trophy);
    unsigned front = done ? MEDAL_COLORS[grade][0] : RGB(0x5a5070);
    unsigned rim   = done ? MEDAL_COLORS[grade][1] : RGB(0x3d3552);
    if (grade == MEDAL_PLATINUM) {
        float turn = done ? uiClock * .5f : 0;
        draw_burst(x, y, r * 1.28f, 12, turn, INK, a);
        draw_burst(x, y, r * 1.12f, 12, turn, rim, a);
    } else {
        draw_disc(x, y, r + 2.5f, INK, a);
        draw_disc(x, y, r, rim, a);
    }
    draw_disc(x, y, r * .76f, front, a);
    if (done)
        draw_medal_star(x, y, r, a);
    else
        draw_medal_padlock(x, y, r, a);
}

static void draw_trophies_header(void)
{
    int done = 0, needed, progress = trophy_progress(TR_PLATINUM, &needed);
    char count[16];
    for (int i = 0; i < TROPHIES_COUNT; i++)
        done += trophy_done(i);
    draw_title(text(TXT_TROPHIES), menu.t);
    snprintf(count, sizeof count, "%d/%d", done, TROPHIES_COUNT);
    draw_text(count, 612, 32, 22, CREAM, 1, ALIGN_RIGHT, FONT_AUTO, 0);
    draw_slanted(330, 40, 190, 14, INK, 1);
    draw_slanted(332, 42, 186.f * progress / needed, 10, MEDAL_COLORS[MEDAL_PLATINUM][0], 1);
}

static void draw_trophy_progress(float x, float y, int progress, int needed, int done, int selected)
{
    char count[16];
    snprintf(count, sizeof count, "%d/%d", progress, needed);
    draw_slanted(x + 408, y + 32, 92, 9, INK, 1);
    draw_slanted(x + 410, y + 34, 88.f * progress / needed, 5, done ? RGB(0x25d06a) : GOLD, 1);
    draw_text(count, x + 498, y + 11, 13, selected ? INK : CREAM, 1, ALIGN_RIGHT, FONT_PLAIN, 0);
}

static void draw_trophy_row(int i)
{
    float row = i - trophyList.y;
    if (row < -.4f || row > 4.7f) return;
    int selected = i == trophyList.selected, done = trophy_done(i);
    int needed, progress                          = trophy_progress(i, &needed);
    float landed = ease_bounce((menu.t - .05f - clampf(row, 0, ROWS_IN_SIGHT) * .05f) * 3.4f);
    float x = -620 + (680 - row * 7 + selected * 8) * landed, y = 84 + row * 63;
    globalAlpha = clampf(1 + minf(row + .1f, 4.4f - row) * 3, 0, 1); /* the first and the last one fade */
    draw_panel(x, y, 520, 52, selected ? CREAM : PURPLE, 3);
    if (selected) draw_slanted(x, y, 10, 52, RED, 1);
    draw_medal(i, x + 38, y + 26, 19, done, 1);
    draw_text(text(TXT_TROPHY + i), x + 68, y + 8, 18,
              selected ? INK
              : done   ? GOLD
                       : GREY,
              1, ALIGN_LEFT, FONT_PLAIN, 300);
    draw_text(text(TXT_TROPHY_ABOUT + i), x + 64, y + 32, 11.5f, selected ? RGB(0x5a4a70) : CREAM, 1, ALIGN_LEFT,
              FONT_PLAIN, needed > 1 ? 330 : 430);
    if (needed > 1) draw_trophy_progress(x, y, progress, needed, done, selected);
    globalAlpha = 1;
}

static void draw_trophy_list(void)
{
    float wanted = clampf(trophyList.selected - 2, 0, TROPHIES_COUNT - ROWS_IN_SIGHT);
    trophyList.y += (wanted - trophyList.y) * .3f;
    if (fabsf(wanted - trophyList.y) < .01f) trophyList.y = wanted;
    for (int i = 0; i < TROPHIES_COUNT; i++)
        draw_trophy_row(i);
    draw_box(622, 88, 6, 300, INK, .5f);
    draw_box(622, 88 + 300 * trophyList.y / TROPHIES_COUNT, 6, 300 * 5.f / TROPHIES_COUNT, GOLD, 1);
}

/* How many are done of each grade, next to the medal of one of them. */
static void draw_grade_counts(void)
{
    static const signed char EXAMPLES[MEDALS] = {TR_GOAL, TR_CHIP, TR_BICYCLE_KICK, TR_PLATINUM};
    for (int grade = 0; grade < MEDALS; grade++) {
        int total = 0, done = 0;
        char count[16];
        for (int i = 0; i < TROPHIES_COUNT; i++) {
            if (trophy_grade(i) != grade) continue;
            total++;
            done += trophy_done(i);
        }
        snprintf(count, sizeof count, "%d/%d", done, total);
        draw_medal(EXAMPLES[grade], 300 + grade * 84, 420, 10, 1, 1);
        draw_text(count, 315 + grade * 84, 414, 13, CREAM, 1, ALIGN_LEFT, FONT_PLAIN, 0);
    }
}

void page_trophies(int keys)
{
    draw_background(RGB(0x3f4fc4), RGB(0x3342ab), 520, 120);
    draw_trophies_header();
    draw_trophy_list();
    float savedShake = shakeY;
    draw_footer(menu.t);
    draw_button_help(HELP_CIRCLE, 30, 412, text(TXT_BACK), 1);
    draw_grade_counts();
    shakeY = savedShake;

    /* one by one goes round; a whole page stops at the ends */
    if (keys & KEY_UP)
        trophyList.selected = (trophyList.selected - 1 + TROPHIES_COUNT) % TROPHIES_COUNT;
    else if (keys & KEY_DOWN)
        trophyList.selected = (trophyList.selected + 1) % TROPHIES_COUNT;
    else if (keys & (KEY_LEFT | KEY_PREVIOUS))
        trophyList.selected = (int)clampf(trophyList.selected - ROWS_IN_SIGHT, 0, TROPHIES_COUNT - 1);
    else if (keys & (KEY_RIGHT | KEY_NEXT))
        trophyList.selected = (int)clampf(trophyList.selected + ROWS_IN_SIGHT, 0, TROPHIES_COUNT - 1);
    if (keys & (KEY_BACK | KEY_START | KEY_ACCEPT)) go_to_page(PAGE_MENU);
}
