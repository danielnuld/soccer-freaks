/* Plays the whole game on a PC with the renderer replaced by a digest of every call it gets: one more vertex, one other
   colour, and the numbers change. check.sh compares them with tests/expected.
   Usage: test_drawing <scenario> [frames]
   0 intro and a match, 1 shootout, 2 cup final, 3 two people, 4 every celebration */
#include "game.h"
#include "mod.h"
#include "render.h"
#include "save.h"
#include "showcase.h"
#include "sound.h"
#include "stadium.h"
#include <freak/system.h>
#include <libpad.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { INTRO, SHOOTOUT, FINAL, TWO_PEOPLE, CELEBRATIONS_ONLY };
static int scenario, frames, lastFrame;
static unsigned long long digest = 1469598103934665603ull;
static u32 clockNow;
enum { CYCLES_PER_FRAME = 4915200 }; /* of the console's processor, at 60 frames per second */

static void mix(const void *data, size_t n)
{
    const unsigned char *b = data;
    while (n--)
        digest = (digest ^ *b++) * 1099511628211ull;
}

#define MIX(x) mix(&(x), sizeof(x))

static void mix_call(const char *name, const float *v, int n)
{
    mix(name, strlen(name));
    mix(v, n * sizeof *v);
}

#define CALL(...)                                                                                                      \
    do {                                                                                                               \
        const float v_[] = {0, ##__VA_ARGS__};                                                                         \
        mix_call(__func__, v_, sizeof v_ / sizeof *v_);                                                                \
    } while (0)

/* ---- renderer ---- */

int render_ball_skin;
unsigned render_happy;
unsigned char render_hands[PEOPLE][2];
Vec3 render_light = {.4556f, .7407f, .4936f};
static Vec3 eye, right, up, back;
static float zoom;

static float dot(Vec3 a, Vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static Vec3 cross(Vec3 a, Vec3 b)
{
    return (Vec3){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

static Vec3 unit(Vec3 a)
{
    float l = sqrtf(dot(a, a)) + 1e-9f;
    return (Vec3){a.x / l, a.y / l, a.z / l};
}

void render_init(void)
{
    CALL();
}

void render_camera(Vec3 e, Vec3 a, float fov)
{
    CALL(e.x, e.y, e.z, a.x, a.y, a.z, fov);
    eye   = e;
    back  = unit((Vec3){e.x - a.x, e.y - a.y, e.z - a.z});
    right = unit(cross((Vec3){0, 1, 0}, back));
    up    = cross(back, right);
    zoom  = 1 / tanf(fov / 2);
}

int fk_project(Vec3 p, float *x, float *y)
{
    Vec3 q  = {p.x - eye.x, p.y - eye.y, p.z - eye.z};
    float w = -dot(q, back);
    if (w < .25f) return 0;
    *x = 320 + dot(q, right) * zoom * 240 / w;
    *y = 224 - dot(q, up) * zoom * 224 / w;
    return 1;
}

void fk_frame_begin(u32 color)
{
    CALL(render_light.x, render_light.y, render_light.z);
    MIX(color);
}

static void print_digest(void)
{
    const MatchState *match = match_state();
    printf("%5d %016llx phase %d %d-%d\n", frames, digest, match->phase, match->score[0], match->score[1]);
}

void fk_frame_end(void)
{
    CALL();
    clockNow += CYCLES_PER_FRAME;
    if (++frames % 120 == 0) print_digest();
    if (frames >= lastFrame) exit(0);
}

void render_ball(const Ball *b, int shadow)
{
    CALL(shadow);
    MIX(b->p);
    MIX(b->rot);
}

void fk_rect(float x, float y, float w, float h, u32 c)
{
    CALL(x, y, w, h);
    MIX(c);
}

void fk_depth_write(int z)
{
    CALL(z);
}

u32 fk_system_cycles(void)
{
    return clockNow;
}

void render_video(FkVideoMode mode)
{
    CALL(mode);
}

static int textures;

int fk_texture_create(const FkTexture *t)
{
    CALL(t->width, t->height, t->bits, t->mip_levels);
    return textures++;
}

void render_free(void)
{
    CALL();
    textures = 0;
}

void fk_antialias(void)
{
    CALL();
}

int fk_quality_smoothness(void)
{
    return 100;
}

void fk_quality_reset(void)
{
    CALL();
}

int fk_quality_level(void)
{
    return 0;
}

int fk_frame_triangles(void)
{
    return 0;
}

float fk_video_aspect(void)
{
    return 1;
}

void fk_system_init(int argc, char **argv) {}
int fk_system_from_disc(void)
{
    return 0;
}

void render_loose_shirt(const FkVertex *v, int outside, int inside)
{
    CALL(outside, inside);
    mix(v, (outside + inside) * 3 * sizeof *v);
}

void fk_draw_triangles(const FkVertex *v, int triangles, int texture, FkSurface surface)
{
    CALL(triangles, texture, surface);
    mix(v, triangles * 3 * sizeof *v);
}

void render_net(const Vec3 *net)
{
    CALL();
    mix(net, 64 * sizeof *net);
}

void render_dress(int i, const Look *a)
{
    CALL(i);
    MIX(*a);
}

void render_players(const Mat4 *const bones[PEOPLE], const float distance[PEOPLE])
{
    CALL();
    MIX(render_happy);
    MIX(render_hands);
    for (int i = 0; i < PEOPLE; i++) {
        MIX(distance[i]);
        if (bones[i]) mix(bones[i], BONES * sizeof(Mat4));
    }
}

void fk_polygon(const float *xy, int n, unsigned c)
{
    CALL(n);
    mix(xy, n * 2 * sizeof *xy);
    MIX(c);
}

void fk_image(int t, float x, float y, float w, float h, float u0, float v0, float u1, float v1, unsigned c)
{
    CALL(t, x, y, w, h, u0, v0, u1, v1);
    MIX(c);
}

/* ---- menus: test_ui.c looks after them ---- */

Options options = {0, LANG_ES, 1, 1, 0, 1, 8};
int ui_3d_parts, ui_classic_mode, ui_smooth = 1;
void ui_load(void)
{
    CALL();
}

int ui_menu_frame(const PadInput e[2], float dt, MatchConfig *c)
{
    CALL(dt);
    static int played;
    if (played++) exit(0);
    static const MatchConfig CONFIGS[] = {
        [INTRO]             = {{0, 1}, {0, -1}, 1, 1, 0, 5},
        [SHOOTOUT]          = {{2, 3}, {0, -1}, 1, 1, 2, 6},
        [FINAL]             = {{4, 5}, {0, -1}, 1, 0, 2, 9},
        [TWO_PEOPLE]        = {{6, 7}, {0, 1}, 1, 1, 0, 8, {1, 2}, {1, 2}},
        [CELEBRATIONS_ONLY] = {{0, 1}, {0, -1}, 1, 1, 0, 5},
    };
    *c              = CONFIGS[scenario];
    options.stadium = scenario % STADIUMS;
    fk_frame_end();
    return MENU_PLAY;
}

void ui_match_start(const MatchConfig *c)
{
    CALL();
}

void ui_match_hud(float dt)
{
    CALL(dt);
}

void ui_match_over(int quit)
{
    CALL(quit);
}

int ui_pause_frame(const PadInput e[2], float dt)
{
    static int n;
    CALL(dt);
    return ++n % 20 == 0;
}

void ui_wipe(float u, unsigned color)
{
    CALL(u);
    MIX(color);
}

void ui_replay_label(float dt, int canSkip)
{
    CALL(dt, canSkip);
}

void ui_skip_hint(void)
{
    CALL();
}

void ui_pad_missing(int missing, float y)
{
    CALL(missing, y);
}

void ui_trophy_notice(float dt)
{
    CALL(dt);
}

unsigned ui_team_color(int side)
{
    return side ? 0x2244cc : 0xcc8822;
}

int ui_is_cup_final(void)
{
    return scenario == FINAL;
}

int ui_champion_frame(const PadInput e[2], float dt)
{
    static int n;
    CALL(dt);
    return ++n > 30;
}

void ui_text(float x, float y, float size, unsigned c, int align, const char *s)
{
    CALL(x, y, size, align);
    MIX(c);
    mix(s, strlen(s));
}

void ui_comic_word(int event, Vec3 at)
{
    CALL(event, at.x, at.y, at.z);
}

int ui_fill_save(SaveData *d)
{
    return 0;
}

void ui_apply_save(const SaveData *d, int everything)
{
    CALL(everything);
}

/* ---- sound, memory card and mods ---- */

void sound_init(void) {}

void sound_frame(MixScene where, int events, float mood, float dt)
{
    CALL(where, events, mood, dt);
}

void sound_hush(void)
{
    CALL();
}

void sound_play(int s, float volume, float side)
{
    CALL(s, volume, side);
}

void sound_volume(int music, int effects) {}
void save_init(void) {}

int fk_save_load(void)
{
    return 0;
}

int save_store(const SaveData *d, int overwrite)
{
    return 0;
}

FkSaveState save_update(float dt)
{
    return FK_SAVE_NO_CARD;
}

FkSaveState save_state(void)
{
    return FK_SAVE_NO_CARD;
}

int fk_save_is_busy(void)
{
    return 0;
}

float fk_save_state_time(void)
{
    return 9;
}

const SaveData *save_data(void)
{
    static SaveData none;
    return &none;
}

int mod_status, mod_enabled;
char mod_name[32];
Mod mod;
void mod_read(void (*progress)(float)) {}
void mod_dress(Look *a, int team, int j, const Kit *u) {}

/* ---- pads ---- */

int padRead(int port, int slot, struct padButtonStatus *b)
{
    static unsigned r[2] = {7, 99}, held[2];
    if (frames % 9 == 0) {
        r[port]    = r[port] * 1103515245u + 12345u;
        held[port] = r[port] >> 8;
    }
    unsigned h = held[port];
    int press  = 0;
    if ((h & 7) == 1) press = PAD_CROSS;
    if ((h & 7) == 2) press = PAD_CIRCLE;
    if ((h & 15) == 5) press = PAD_SQUARE;
    if ((h & 63) == 14) press = PAD_R3;
    if ((h & 127) == 23) press = PAD_START;
    if (h & 256) press |= PAD_R2;
    if (scenario == INTRO && !match_state()->minute) press = 0; /* the whole intro */
    /* 0x73: a DualShock with its sticks on. The buttons come inverted; 128 is a stick at rest. */
    *b = (struct padButtonStatus){0, 0x73, 0xffff ^ press, 128, 128, h >> 9 & 255, h >> 17 & 255};
    return 32;
}

static void every_celebration(void)
{
    for (int f = 0; f < CELEBRATIONS; f++) {
        for (float t = 0; t < gallery_length(f); t += .1f) {
            Vec3 at = {-2.5f + f * .1f, 1.4f, 3.5f};
            CALL(gallery_prepare(f, t, f % COUNTRIES, 1 + f % (TEAM_SIZE - 1), at));
            render_camera(at, (Vec3){0, 1, 0}, .6f);
            mix(showcase_bones(0), BONES * sizeof(Mat4));
            MIX(render_hands);
            MIX(render_happy);
            gallery_draw_props();
            fk_frame_end();
        }
    }
    gallery_leave();
    printf("end %016llx\n", digest);
}

int game_main(int argc, char **argv); /* main() of the game: see check.sh */

int main(int argc, char **argv)
{
    scenario  = argc > 1 ? atoi(argv[1]) : 0;
    lastFrame = argc > 2 ? atoi(argv[2]) : 100000;
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (scenario == CELEBRATIONS_ONLY) {
        every_celebration();
        return 0;
    }
    char *none[] = {"host:", NULL};
    return game_main(1, none);
}
