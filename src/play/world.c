/* world.c: everything in 3D on one frame of the match, the replay or the intro. */
#include "../scenes.h"
#include "../stadium.h"
#include "internal.h"
#include <stddef.h>

#define SKY_COLOR 0xbd9916

unsigned smiling_players;
unsigned champion_colors[3];

/* In the scenes the light comes from the side of the camera; during the run of the scorer it follows little by little.
 */
static void update_light(void)
{
    const float RUN_STEP = .035f; /* radians per frame */
    if (camera_mode != CAMERA_SCENE && !replay.on) {
        light_reset();
        return;
    }
    int has_cut = scene_has_cut();
    if (!has_cut && (match_state()->phase != PH_GOAL || replay.on)) return;
    light_turn(camera.eye.x < camera.target.x ? -LIGHT_X : LIGHT_X, camera.eye.z < camera.target.z ? -LIGHT_Z : LIGHT_Z,
               has_cut ? LIGHT_AT_ONCE : RUN_STEP);
}

/* The side that has something to celebrate, or -1. */
static int happy_side(const MatchState *state)
{
    if (replay.on) return -1;
    if (state->phase == PH_GOAL) return state->lastGoal;
    if (state->phase == PH_CHAMPION) return (match_champion_act() < 0) ^ (state->lead / TEAM_SIZE);
    if (state->phase != PH_FULL_TIME) return -1;
    if (state->score[0] != state->score[1]) return state->score[1] > state->score[0];
    return state->half == 3 ? state->possession : -1;
}

static unsigned happy_players(const MatchState *state, int ceremony)
{
    const unsigned TEAM = (1u << TEAM_SIZE) - 1, COACH = 1u << PLAYERS;
    int side = happy_side(state);
    if (side < 0) return smiling_players;
    return TEAM << side * TEAM_SIZE | (ceremony ? COACH : 0);
}

static const Mat4 *visible_bones(const MatchState *state, int i)
{
    if (replay.on) return replay_bones(i);
    if (i == PLAYERS && state->phase == PH_SHOOTOUT && state->half == 3) return NULL; /* the referee is in the way */
    const PlayerView *player = match_player(i);
    return player->active ? player->bones : NULL;
}

static void draw_people(const MatchState *state, const Ball *ball, int with_ball)
{
    const float FAR_AWAY = 99;
    const Mat4 *bones[PEOPLE];
    float distances[PEOPLE];
    for (int i = 0; i < PEOPLE; i++) {
        bones[i]     = visible_bones(state, i);
        distances[i] = FAR_AWAY;
        if (!bones[i]) continue;
        const float *m = bones[i]->m;
        distances[i]   = distance(vec3(m[4] + m[12], m[5] + m[13], m[6] + m[14]), camera.eye);
    }
    draw_guides();
    if (with_ball) render_ball(ball, 1);
    render_players(bones, distances);
    if (with_ball) render_ball(ball, 0);
}

void draw_world(void)
{
    const MatchState *state = match_state();
    const Ball *ball        = replay.on ? replay_ball() : match_ball();
    int act                 = match_champion_act();
    update_light();
    update_shirt_celebration();
    render_camera(camera.eye, camera.target, camera.fov);
    fk_frame_begin(SKY_COLOR);
    stadium_scoreboard(state->score[0], state->score[1]);
    stadium_draw(view_time, crowd_mood, ball->p);
    render_happy = happy_players(state, act >= 0);
    set_hands_and_faces();
    if (act > 0) draw_podium(champion_colors);
    stadium_draw_goals(replay.on ? replay_net(0) : match_net(0), replay.on ? replay_net(1) : match_net(1));
    draw_people(state, ball, act <= 0);
    if (act < 0) draw_powers(ball);
    if (act >= 0) draw_awards(view_time, champion_colors);
    Vec3 card[4];
    if (!replay.on && scene_card_corners(card)) draw_card(card, state->card > 1);
    draw_loose_shirt();
    draw_bread();
    draw_fries();
}
