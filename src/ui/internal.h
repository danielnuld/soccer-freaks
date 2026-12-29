/* What the files of the interface share. Nothing outside src/ui includes this. */
#ifndef UI_INTERNAL_H
#define UI_INTERNAL_H
#include "../data/ui_data.h"
#include "../game.h"
#include "../mod.h"
#include "../render.h"
#include "../save.h"
#include "../showcase.h"
#include "../sim/vec.h"
#include "../sound.h"
#include "../stadium.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- draw.c ---- */

/* Colours are 0xBBGGRR; RGB takes the usual 0xRRGGBB. */
#define INK    RGB(0x1c1226)
#define CREAM  RGB(0xfffdf2)
#define GOLD   RGB(0xffd21f)
#define RED    RGB(0xff4a26)
#define PURPLE RGB(0x3a3148)
#define GREY   RGB(0xd9d2e6)
#define BLUE   RGB(0x3cc8ff)
#define TEAL   RGB(0x12b0aa)
#define PINK   RGB(0xff5f9e)
#define TWO_PI 6.2831853f
#define SLANT  .2f /* how far every panel leans, per unit of height */
extern const unsigned PAD_COLORS[2];

/* t goes from 0 to 1. ease_bounce overshoots a little before it settles. */
float ease_bounce(float t);
float ease_smooth(float t);

unsigned color_mix(unsigned a, unsigned b, float t);
int color_similar(unsigned a, unsigned b);
int color_luma(unsigned c); /* 0..255 */

extern float globalAlpha;    /* multiplies the alpha of everything */
extern float shakeX, shakeY; /* added to the position of everything */
extern float uiClock;        /* seconds since the start */
extern int texBig, texSmall, texPlain, texSheet, texHalftone, texLogo;

/* In 16:9 everything narrows around squeezeAxis, so that it does not look fat. An axis at the centre means a layout for
   the whole screen: what sticks out of the picture is then pushed further, to still reach the edge. */
#define CENTER_AXIS 320
extern float squeeze, squeezeAxis;

/* c: colour, a: alpha 0..1. Points are x and y interleaved. */
void draw_polygon(const float *points, int count, unsigned c, float a);
void draw_triangle(float x0, float y0, float x1, float y1, float x2, float y2, unsigned c, float a);
void draw_slanted(float x, float y, float w, float h, unsigned c, float a); /* x: bottom left corner */
void draw_box(float x, float y, float w, float h, unsigned c, float a);
void draw_line(float x0, float y0, float x1, float y1, float width, unsigned c, float a);
void draw_regular(float x, float y, float r, int sides, float turn, unsigned c, float a);
void draw_disc(float x, float y, float r, unsigned c, float a);
void draw_panel(float x, float y, float w, float h, unsigned c, float border);

/* A small drawing given by its points: scaled, turned and moved to x, y. With an outline (its width) only the ink
   around it is drawn, and c is ignored. */
void draw_figure(const float *points, int count, float x, float y, float scale, float turn, unsigned c, float outline);
#define FIGURE(points, ...) draw_figure(points, sizeof(points) / (2 * sizeof(float)), __VA_ARGS__)

void draw_image(int texture, float x, float y, float w, float h, float u0, float v0, float u1, float v1, unsigned c,
                float a);
void draw_sheet(float x, float y, float w, float h, int u, int v, int texelsWide, int texelsHigh, float a);
void draw_flag(int flag, float x, float y, float w, float a);
void draw_halftone(float x, float y, float w, float h, int mirrored, unsigned c, float a);
void draw_burst(float x, float y, float r, int spikes, float turn, unsigned c, float a);
void draw_padlock(float x, float y, float scale);

/* ---- text.c ---- */

/* FONT_AUTO takes the big one for titles and the outlined one below that. */
enum { FONT_AUTO, FONT_PLAIN, FONT_OUTLINED, FONT_BIG };
extern int missingGlyphs; /* the tests check that every text can be drawn */
float text_width(const char *s, float size, int font);

/* Returns the width. A text wider than maxWidth shrinks; 0 for no limit. */
float draw_text(const char *s, float x, float y, float size, unsigned c, float a, int align, int font, float maxWidth);
void draw_text_two_lines(const char *s, float x, float y, float size, unsigned c, float maxWidth);
void draw_text_wavy(const char *s, float x, float y, float size, unsigned c, float t, float amplitude);
const char *number_text(int n); /* good for the next seven calls */
const char *last_name(const char *fullName);

/* ---- art.c ---- */
void draw_ball(float x, float y, float r, float turn);
void draw_logo_piece(int i, float x, float y, float scale, float a);
void draw_mascot(float x, float y, float r);
void draw_cup(float x, float y, float scale, float turn);
void draw_pad(float x, float y, float scale, unsigned c, float turn);
void draw_gear(float x, float y, float r, float turn, unsigned c);
void draw_goal(float x, float y, float scale);
void draw_kit(float x, float y, float scale, const Kit *kit, int number, int keeper, float turn);
void draw_background(unsigned back, unsigned rays, float x, float y);
void draw_confetti(float t, int count);
void draw_title(const char *s, float t);

/* Buttons that draw_button_help can show. The first four are pictures. */
enum {
    HELP_CROSS,
    HELP_CIRCLE,
    HELP_SQUARE,
    HELP_TRIANGLE,
    HELP_L1_R1,
    HELP_START,
    HELP_L1,
    HELP_R1,
    HELP_L2,
    HELP_R2,
    HELP_L3,
    HELP_R3,
    HELP_STICK,
    HELP_SELECT
};
float draw_button_help(int button, float x, float y, const char *s, float a); /* returns where the next one goes */

/* The bar at the bottom. It slides in and leaves shakeY moved, so that the texts of the bar slide with it: the caller
   restores shakeY after them. */
void draw_footer(float t);

/* ---- menu.c ---- */
enum {
    PAGE_TITLE,
    PAGE_MENU,
    PAGE_TEAM,
    PAGE_SIDE,
    PAGE_STADIUM,
    PAGE_OPTIONS,
    PAGE_CONTROLS,
    PAGE_BRACKET,
    PAGE_STATS,
    PAGE_CREDITS,
    PAGE_GALLERY,
    PAGE_TROPHIES,
    PAGE_MATCH = 101 /* not a page: leaves the menus and plays */
};
enum {
    ENTRY_CUP,
    ENTRY_QUICK,
    ENTRY_VERSUS,
    ENTRY_PENALTIES,
    ENTRY_CELEBRATIONS,
    ENTRY_TROPHIES,
    ENTRY_OPTIONS,
    MENU_ENTRIES
};
enum {
    KEY_UP       = 1,
    KEY_DOWN     = 2,
    KEY_LEFT     = 4,
    KEY_RIGHT    = 8,
    KEY_ARROWS   = KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT,
    KEY_ACCEPT   = 16,
    KEY_BACK     = 32,
    KEY_START    = 64,
    KEY_SQUARE   = 128,
    KEY_PREVIOUS = 256,
    KEY_NEXT     = 512
};
typedef struct {
    int page, nextPage;
    int backPage;    /* where the options go back to */
    float t;         /* seconds in this page */
    float wipe;      /* page change, 0..1; the page changes at .5. 0 when there is none */
    int entry, mode; /* ENTRY_*: the one under the cursor and the one being set up */
    int sel[2], ready[2];
    int chooser; /* with one player: which of the two teams is being picked */
    int player;  /* whose card is on show */
    int side[2]; /* of each pad: -1 left, 0 nobody, 1 right */
    float flash; /* 1..0, shakes the screen: a refused key, or an entry of the main menu accepted */
    float sinceMove;
    int backdrop; /* stadium loaded behind the menus, -1 none */
    int option;   /* OPT_* */
    int previousVideo;
    float videoTrial; /* seconds left to confirm the new video mode */
    int wantedVideo;
    float sinceAccept;
    int asking; /* page that waits for the difficulty, 0 when it is not being asked */
    float askTime;
} MenuState;
extern MenuState menu;
extern Cup cup;
extern int hasCup;
extern MatchConfig matchSetup; /* of the match being played, and its kits */
extern Kit kits[2];
extern MatchState lastMatch;
extern int hasLastMatch;
extern int pressed[2]; /* KEY_* that went down in this frame, per pad */
void read_input(const PadInput pads[2], float dt);
void menu_sound(int keys);
void go_to_page(int page);
void ask_difficulty(int page); /* go_to_page, but against the CPU it asks for the difficulty first */
void setup_match(MatchConfig *match);
int cup_can_continue(void);
unsigned clock_seed(void);
void reload_textures(void); /* only between frames */

/* ---- pages.c ---- */

/* The functions page_* draw a page and answer to keys. */
enum {
    OPT_LANGUAGE,
    OPT_VIDEO,
    OPT_MINUTES,
    OPT_DIFFICULTY,
    OPT_POWERS,
    OPT_VOLUME,
    OPT_RUMBLE,
    OPT_SMOOTH,
    OPT_BALL,
    OPT_CONTROLS,
    OPT_CREDITS,
    OPTIONS_COUNT,
    OPT_MOD = OPTIONS_COUNT /* only there when the disc carries a mod */
};
enum { DIFFICULTIES = TXT_STADIUM - TXT_LEVEL }; /* as many as texts.h names */
extern const unsigned ENTRY_COLORS[MENU_ENTRIES][2];
extern int chosenBall; /* while it is locked the classic one is used */
void apply_ball(void);
void page_title(void);
void page_menu(int keys);
void draw_controls(float t, int keys);
void page_controls(int keys);
void page_options(int keys);
void page_credits(int keys);
void draw_difficulty(int keys); /* on top of the current page */

/* ---- gallery.c ---- */
typedef struct {
    int selected; /* selected trophy */
    float y;      /* first row in sight; follows k smoothly */
} TrophyList;
extern TrophyList trophyList;
typedef struct {
    signed char celebration;
    short name;
} GalleryEntry;
typedef struct {
    int selected, player; /* player: team * TEAM_SIZE + position */
    float t;
} GalleryState;
extern const GalleryEntry GALLERY[CELEBRATIONS];
extern GalleryState galleryMenu;
extern const signed char CELEBRATION_BUTTONS[4]; /* HELP_*. They repeat: alone, with R1, with L1 and with both */
void draw_dancer(float u, float x, float y, float metre, unsigned c1, unsigned c2);
void draw_medal(int trophy, float x, float y, float r, int done, float a);
void page_gallery(int keys, int has3dPlayer);
void page_trophies(int keys);

/* ---- hud_notices.c ---- */
/* textId: TXT_*. side and player: -1 when it is about none. seconds: how long it stays. */
void push_notice(int textId, int side, int player, float seconds);
float draw_subs(float dt, float y); /* starts at height y and returns where it ended */
void draw_tactics(float dt, float y);
void draw_notices(const MatchState *s, float dt);
void draw_comic_word(float dt);
void draw_peace_balloon(const MatchState *s);
void draw_penalty_help(const MatchState *s);
void draw_lineup_card(const MatchState *s);

/* ---- team_select.c ---- */
int grid_move(int team, int keys);
Kit home_kit(int team);
unsigned team_accent(int team);
void page_team(int keys);
void page_side(void);
void page_stadium(int keys);

/* ---- results.c ---- */
enum { SHOOTOUT_CELLS = 10 }; /* kicks per side that MatchState.shootout keeps */
int shootout_goals(const MatchState *s, int side);
unsigned side_color(int side);
void draw_stats_table(const MatchState *s, float t, int title); /* title: TXT_*. t: seconds on the screen */
void page_stats(int keys);
void page_bracket(int keys);

/* ---- hud.c ---- */
/* Pieces of the screen that fade when they cover the play. The cards and the powers have one for each pad. */
enum {
    FADE_SCOREBOARD,
    FADE_RADAR,
    FADE_CARD,
    FADE_NOTICE = FADE_CARD + 2,
    FADE_POWER,
    FADE_COMIC_WORD = FADE_POWER, /* shared with the powers of the first pad */
    FADES           = FADE_POWER + 2
};
typedef struct {
    int phase, score[2], minute; /* what was last seen of the match, to notice changes */
    float scorePulse[2];         /* 1..0 after a goal */
    int notice, noticeSide, noticePlayer;
    int noticeCard; /* MatchState.card when the notice is a card */
    float noticeTime, noticeLength;
    int word, wordSide; /* comic word; side of the screen: -1 left, 1 right */
    float wordTime;
    float fade[FADES];
    float radarSignX, radarSignZ;
} HudState;
extern HudState hud;
extern int firstFrame;    /* of the match: changes are noted, not announced */
void overlay_begin(void); /* back to the usual aspect, opacity and no shake */
const PlayerInfo *hud_player(int i);
/* Opacity for the piece in that rectangle. fade: FADE_*. */
float fade_if_covering(int fade, float x, float y, float w, float h, float dt);
void draw_cross(float x, float y, float r); /* the red cross of the injured */
#endif
