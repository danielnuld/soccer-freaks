/* The 2D interface: menus, match display and notices. Coordinates are those of a 640x448 virtual screen. */
#ifndef UI_H
#define UI_H
#include "match.h"
#include "teams.h"

/* ---- options ---- */

typedef struct {
    int video;      /* VIDEO_* of render.h */
    int language;   /* LANG_*, copied to the global `language` of teams.h */
    int minutes;    /* real minutes per half */
    int difficulty; /* 0..4 */
    int stadium;
    int rumble;
    int volume; /* 0..10 */
} Options;
extern Options options;
extern int ui_smooth;       /* antialiasing */
extern int ui_classic_mode; /* 1: matches without powers */

/* ---- menus ---- */

enum { MENU_STAY, MENU_PLAY };

/* What the menus show in 3D. Anything that is off gets a flat drawing instead. */
enum { UI_SHOW_PLAYER = 1, UI_SHOW_STADIUM = 2 };
extern int ui_3d_parts;

/* Uploads the textures (257 KB). Call it at start and again after every render_free() or render_video(). */
void ui_load(void);

/* One whole frame, from render_camera to fk_frame_end. Returns MENU_PLAY once match says what to play. It may change
   the video mode and load a stadium. */
int ui_menu_frame(const PadInput pads[2], float dt, MatchConfig *match);

/* Gallery of celebrations. main.c implements these: it already knows about hands and props. gallery_prepare goes before
   fk_frame_begin and returns 1 when the player has to be dressed again. */
float gallery_length(int celebration);
int gallery_prepare(int celebration, float t, int team, int player, Vec3 eyePos);
void gallery_draw_props(void);
void gallery_leave(void);

/* ---- match ---- */

/* Only for a match that does not come from ui_menu_frame. */
void ui_match_start(const MatchConfig *match);

/* Scoreboard, clock, radar, pointer, power and notices. Inside the frame, after the 3D. */
void ui_match_hud(float dt);

/* quit: left from the pause menu, which counts as a defeat in the cup. The next ui_menu_frame shows the statistics. */
void ui_match_over(int quit);

/* On top of the frame, after ui_match_hud. Returns 0 while paused, 1 to go on and 2 to quit. */
int ui_pause_frame(const PadInput pads[2], float dt);

/* event: EV_*. where: point of the pitch; the word comes out on the opposite side. */
void ui_comic_word(int event, Vec3 where);
unsigned ui_team_color(int side);
int ui_is_cup_final(void);

/* Champions sign over the frozen frame. Returns 1 when accepted. */
int ui_champion_frame(const PadInput pads[2], float dt);

/* ---- overlays ---- */

/* Television wipe, u in 0..1: change the camera at .5. On top of everything. */
void ui_wipe(float u, unsigned color);
void ui_replay_label(float dt, int canSkip);
void ui_skip_hint(void);

/* missing: one bit per disconnected pad. */
void ui_pad_missing(int missing, float y);
void ui_trophy_notice(float dt);

/* y is the top of the capitals and size their height; everything comes out in capitals. color is 0xAABBGGRR with alpha
   0..0x80. */
enum { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT };
void ui_text(float x, float y, float size, unsigned color, int align, const char *utf8);
#endif
