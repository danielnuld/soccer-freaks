/* internal.h: what the files that put a match on the screen share. What the rest of the game calls is in ../game.h. */
#ifndef PLAY_INTERNAL_H
#define PLAY_INTERNAL_H
#include "../game.h"
#include "../render.h"
#include "../sim/vec.h"

/* ---- vectors, besides those of vec.h ---- */

static inline Vec3 along(Vec3 a, Vec3 direction, float distance)
{
    return add(a, scale(direction, distance));
}
static inline float distance(Vec3 a, Vec3 b)
{
    return length(sub(a, b));
}
/* normalize() turns a tiny vector into up; this one leaves it tiny. */
static inline Vec3 unit(Vec3 a)
{
    return scale(a, 1 / (length(a) + 1e-9f));
}

/* ---- shapes.c: triangles for fk_draw_triangles. Each returns where the next vertex goes ---- */

enum { NO_TEXTURE = -1 };
#define INK 0x8016060eu /* outline of the things in a player's hands */

FkVertex *shape_triangle(FkVertex *o, Vec3 a, Vec3 b, Vec3 c, unsigned color);
/* ab has one color and cd the other. */
FkVertex *shape_quad(FkVertex *o, Vec3 a, Vec3 b, Vec3 c, Vec3 d, unsigned color_ab, unsigned color_cd);
/* Flat on the grass. dashed leaves four gaps. */
FkVertex *shape_ring(FkVertex *o, Vec3 centre, float inner, float outer, unsigned color, float turn, int dashed);
/* An opaque color, k times as bright. */
unsigned shade(unsigned color, float k);

/* ---- camera.c ---- */

typedef struct {
    Vec3 eye, target;
    float fov;
} Camera;
extern Camera camera;

/* CAMERA_CUT: television again, jumping to its place instead of gliding there. */
typedef enum { CAMERA_CUT = -1, CAMERA_TV, CAMERA_SCENE } CameraMode;
extern CameraMode camera_mode;

void camera_reset(void);
void camera_follow_play(float dt);

/* Direction of the floodlights in play. */
#define LIGHT_X .4556f
#define LIGHT_Z .4936f
enum { LIGHT_AT_ONCE = 4 }; /* a step of more than half a turn */
void light_reset(void);
/* Turns the light towards (x, z), at most max_step radians. */
void light_turn(float x, float z, float max_step);

/* ---- session.c ---- */

extern MatchConfig match_config;
extern float view_time;  /* seconds; drives whatever moves by itself */
extern float crowd_mood; /* see stadium_draw */

typedef enum { REPLAY_NOT_ASKED, REPLAY_ASKED, REPLAY_SHOWN } ReplayRequest;
typedef enum { WIPE_INTO_REPLAY, WIPE_OUT_OF_REPLAY } WipeGoal;
typedef struct {
    int on; /* what is drawn is the recording, and the match waits */
    ReplayRequest request;
    float wipe; /* 0..1 while the wipe crosses the screen; the change happens halfway */
    WipeGoal wipe_goal;
    unsigned color, digest; /* color of the wipe; state of the match when it stopped */
} Replay;
extern Replay replay;

/* ---- gallery.c: a pretend goal with one player, so that the menus show the same celebrations ---- */

typedef struct {
    int on, team, player;
    int must_dress; /* the shirt is back on: the menu has to dress the player */
    MatchState state;
    PlayerView view;
} Gallery;
extern Gallery gallery;

/* The scorer who is celebrating, or NULL. state gets the match or the pretend one. */
const PlayerView *celebrating_scorer(const MatchState **state);

/* ---- dressing.c ---- */

extern int shirtless; /* who has taken the shirt off, or -1 */

/* player: place in the squad. */
Look player_look(int team, int player, const Kit *kit, int keeper);
void dress_everyone(void);
void dress_after_substitution(void);
void dress_coach(int side, unsigned colors[3]);
unsigned crowd_color(const Kit *kit);
void update_shirt_celebration(void);

/* ---- drawn with the players ---- */

void draw_guides(void);
extern const unsigned POWER_COLORS[]; /* by POWER_* */
void draw_powers(const Ball *ball);
void draw_loose_shirt(void);
/* A point of the palm. hand: bones of BONE_HAND_L or BONE_HAND_R; side: 1 left, -1 right. */
Vec3 palm_point(const Mat4 *hand, int side);
void set_hands_and_faces(void);
void draw_bread(void);
void draw_fries(void);

/* ---- awards.c ---- */

void draw_podium(const unsigned colors[3]);
void draw_awards(float t, const unsigned colors[3]);
void draw_card(const Vec3 corners[4], int is_red);

/* ---- world.c ---- */

extern unsigned smiling_players;    /* one bit each, when the match itself gives nobody a reason to smile */
extern unsigned champion_colors[3]; /* shirt, shorts and trim */
void draw_world(void);

/* ---- intro_shots.c ---- */

#define PROLOGUE_LENGTH 7.2f                      /* seconds, silent */
#define BAR_LENGTH      (28 * 128 * 16 / 24000.f) /* one bar of SND_INTRO */
#define INTRO_LENGTH    (PROLOGUE_LENGTH + BAR_LENGTH * 8 - .85f)

typedef struct {
    int caption;        /* line of the story, from TXT_INTRO on; -1 none */
    int hero;           /* who is about to use a power; 0 nobody */
    int power;          /* POWER_*, once it is out */
    float speed_lines;  /* strength, 0 none */
    float since_impact; /* seconds since the last blow, which flashes */
} IntroShot;

void dress_stars(void);
const char *star_name(int star);
/* Poses the players, the ball and the camera for second t. */
IntroShot intro_stage(float t);
void intro_strike_set(void);
#endif
