/* camera.c: the television camera, and the floodlights that go with it. */
#include "internal.h"
#include <math.h>

Camera camera = {.fov = .6f};
CameraMode camera_mode;

/* ---- behind the taker of a free kick or a penalty ---- */

#define TAKER_DISTANCE  7.2f
#define TAKER_SIDE      1.1f
#define TAKER_HEIGHT    2.5f
#define TAKER_LINGER    1.5f /* seconds it stays there once the ball is in play */
#define FREE_KICK_RANGE 27   /* from farther away nobody shoots: the usual camera does */

static float taker_time; /* what is left of TAKER_LINGER; 0 when the camera is somewhere else */
static Vec3 kick_direction;

static int is_shot_at_goal(int phase)
{
    return phase == PH_PENALTY || phase == PH_FREE_KICK || phase == PH_SHOOTOUT;
}

/* cut: set when the picture has to jump. */
static void aim_at_goal(const MatchState *state, Vec3 ball, int *cut)
{
    int side       = state->lead / TEAM_SIZE;
    int first_goal = state->phase == PH_SHOOTOUT || (side == 0) == (state->half != 2);
    Vec3 goal      = vec3(0, 0, first_goal ? 0 : PITCH_LENGTH);
    if (state->phase == PH_FREE_KICK && distance(goal, ball) > FREE_KICK_RANGE) return;
    float x = goal.x - ball.x, z = goal.z - ball.z, l = sqrtf(x * x + z * z) + .01f;
    if (*cut || !taker_time) kick_direction = vec3(x / l, 0, z / l);
    if (!taker_time) *cut = 1;
    taker_time = TAKER_LINGER;
}

static void stand_behind_taker(const MatchState *state, Vec3 ball)
{
    Vec3 d     = kick_direction;
    camera.eye = vec3(ball.x - d.x * TAKER_DISTANCE - d.z * TAKER_SIDE, TAKER_HEIGHT,
                      ball.z - d.z * TAKER_DISTANCE + d.x * TAKER_SIDE);
    /* in a shootout the ball flies off, and the camera waits by the spot */
    if (state->phase == PH_SHOOTOUT && state->phaseTime > .1f && distance(ball, vec3(0, 0, PENALTY_DISTANCE)) > 1)
        camera.eye = vec3(TAKER_SIDE, TAKER_HEIGHT, PENALTY_DISTANCE + TAKER_DISTANCE);
    camera.target = vec3(camera.eye.x + d.x * 16, .9f, camera.eye.z + d.z * 16);
    camera.fov    = .66f;
}

/* Returns 0 when it is the turn of the usual camera. */
static int follow_taker(const MatchState *state, Vec3 ball, int *cut, float dt)
{
    int in_play = state->phase == PH_PLAY;
    if (is_shot_at_goal(state->phase)) aim_at_goal(state, ball, cut);
    if (taker_time <= 0) return 0;
    if (in_play) taker_time -= dt;
    if (!in_play || taker_time > 0) {
        if (*cut || !in_play) stand_behind_taker(state, ball);
        match_set_camera_yaw(atan2f(kick_direction.x, kick_direction.z));
        if (in_play || is_shot_at_goal(state->phase)) return 1;
    }
    taker_time = 0;
    *cut       = 1;
    return 0;
}

/* ---- from the stand ---- */

#define EYE_X_MIN    -33.5f /* farther back it goes into the stand of the smallest stadium */
#define EYE_X_MAX    -24.5f
#define SIDE_MARGIN  3.6f /* metres of grass around whoever has to fit */
#define PIXELS_CLOSE 54   /* per metre: a player is some 85 pixels tall when dribbling */
#define PIXELS_FAR   39
#define PIXELS_STILL 46

/* The piece of pitch that has to be on screen. */
typedef struct {
    float x0, x1, z0, z1;
} Area;

/* The ball, where it is going, whoever is about to receive it and the players people control. */
static Area area_of_play(const MatchState *state, const Ball *ball)
{
    float lead = clampf(ball->v.z * .45f, -3.5f, 3.5f);
    Area area  = {ball->p.x, ball->p.x, ball->p.z + minf(lead, 0), ball->p.z + maxf(lead, 0)};
    for (int i = 0; i < PLAYERS; i++) {
        const PlayerView *player = match_player(i);
        if (!player->active) continue;
        if (i != state->receiver && (player->controller < 0 || distance(player->pos, ball->p) > 13)) continue;
        area.z0 = minf(area.z0, player->pos.z);
        area.z1 = maxf(area.z1, player->pos.z);
        area.x0 = minf(area.x0, player->pos.x);
        area.x1 = maxf(area.x1, player->pos.x);
    }
    return area;
}

/* The nearest teammate fits too, unless the camera has to open too much. */
static void include_teammate(Area *area, const MatchState *state, Vec3 ball, float screen_width)
{
    int keeper    = (state->possession & 1) * TEAM_SIZE;
    float nearest = 99, z = area->z0;
    for (int i = keeper + 1; i < keeper + TEAM_SIZE; i++) {
        const PlayerView *player = match_player(i);
        float d                  = distance(player->pos, ball);
        if (!player->active || d <= 1.6f || d >= nearest) continue;
        nearest = d;
        z       = player->pos.z;
    }
    if ((maxf(area->z1, z) - minf(area->z0, z)) / 2 + SIDE_MARGIN >= screen_width / 40) return;
    area->z0 = minf(area->z0, z);
    area->z1 = maxf(area->z1, z);
}

static Camera view_from_stand(const MatchState *state, const Ball *ball, float screen_width, float *pixels_per_metre)
{
    Vec3 b    = ball->p;
    Area area = area_of_play(state, ball);
    include_teammate(&area, state, b, screen_width);
    float middle = (area.z0 + area.z1) / 2;
    float pixels = clampf(screen_width / ((area.z1 - area.z0) / 2 + SIDE_MARGIN), PIXELS_FAR, PIXELS_CLOSE);
    if (state->phase == PH_KICK_OFF || (state->phase >= PH_FREE_KICK && state->phase <= PH_CORNER)) {
        pixels = PIXELS_STILL; /* a set piece opens up, to see who to give it to */
        middle += clampf((PITCH_LENGTH / 2 - b.z) * .3f, -4, 4);
    }
    float near_goal = clampf((fabsf(b.z - PITCH_LENGTH / 2) - 14) / 16, 0, 1);
    float from_line = lerp(3.5f, 7, clampf((b.x + PITCH_HALF_WIDTH) / 20, 0, 1));
    float slack     = screen_width / pixels - 3.5f; /* the ball never leaves the screen */
    float z         = clampf(clampf(middle, b.z - slack, b.z + slack), from_line, PITCH_LENGTH - from_line);
    float x         = clampf(b.x + clampf((area.x0 + area.x1) / 2 - b.x, -5, 5), -PITCH_HALF_WIDTH, PITCH_HALF_WIDTH);
    Camera view;
    view.eye    = vec3(clampf(-30 + x * .42f + near_goal * 1.5f, EYE_X_MIN, EYE_X_MAX), 15.6f - near_goal * 1.2f, z);
    view.target = vec3(x * .85f + .8f, minf(b.y * .4f, 3), z);
    view.fov    = 2 * atanf(403 / (pixels * distance(view.eye, view.target)));
    if (state->phase == PH_CORNER) { /* the taker and the area */
        view.target.x = b.x * .45f;
        view.fov      = .60f;
    }
    *pixels_per_metre = pixels;
    return view;
}

void camera_reset(void)
{
    taker_time  = 0;
    camera_mode = CAMERA_TV;
}

void camera_follow_play(float dt)
{
    const MatchState *state = match_state();
    const Ball *ball        = match_ball();
    int cut                 = match_has_cut();
    if (follow_taker(state, ball->p, &cut, dt)) return;
    float screen_width = 576 / fk_video_aspect(), pixels;
    Camera view        = view_from_stand(state, ball, screen_width, &pixels);
    float k            = 1;
    if (!cut && camera_mode >= CAMERA_TV) { /* faster when the ball nears the edge of the screen */
        float off_centre = fabsf(ball->p.z - camera.target.z) * pixels / screen_width;
        k                = 1 - expf(-dt * (3.4f + 14 * maxf(0, off_centre - .45f)));
    }
    camera_mode   = CAMERA_TV;
    camera.eye    = lerp3(camera.eye, view.eye, k);
    camera.target = lerp3(camera.target, view.target, k);
    camera.fov    = lerp(camera.fov, view.fov, k);
    match_set_camera_yaw(1.5707963f);
}

/* ---- light ---- */

void light_reset(void)
{
    render_light.x = LIGHT_X;
    render_light.z = LIGHT_Z;
}

void light_turn(float x, float z, float max_step)
{
    const float REACH = .6717f; /* length of (LIGHT_X, LIGHT_Z) */
    float angle       = atan2f(render_light.x, render_light.z);
    float turn        = atan2f(x, z) - angle;
    angle += clampf(atan2f(sinf(turn), cosf(turn)), -max_step, max_step);
    render_light.x = REACH * sinf(angle);
    render_light.z = REACH * cosf(angle);
}
