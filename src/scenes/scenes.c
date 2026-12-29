/* scenes.c: starts and steps the scenes, and the tools they place the camera with. */
#include "internal.h"
#include <math.h>
#include <string.h>

Scene scene;

/* ---- bodies ---- */

Vec3 bone_axis_point(const Mat4 *bone, float height)
{
    const float *m = bone->m;
    return vec3(m[4] * height + m[12], m[5] * height + m[13], m[6] * height + m[14]);
}

static Vec3 body_point(int i, int bone, float height)
{
    const PlayerView *player = match_player(i);
    if (!player->bones) return vec3(player->pos.x, height, player->pos.z);
    return bone_axis_point(player->bones + bone, height);
}

Vec3 hips(int i)
{
    return body_point(i, BONE_PELVIS, HIP_HEIGHT);
}

Vec3 face(int i)
{
    return body_point(i, BONE_HEAD, 1.66f);
}

float chest_heading(int i)
{
    const PlayerView *player = match_player(i);
    if (!player->bones) return player->yaw;
    const float *m = player->bones[BONE_CHEST].m;
    float x = m[8], z = m[10];
    return x * x + z * z > .09f ? atan2f(x, z) : player->yaw; /* lying down it points nowhere */
}

float flat_length(Vec3 a)
{
    return sqrtf(a.x * a.x + a.z * a.z);
}

float covering(Vec3 eye, Vec3 target, int subject)
{
    float covered = 0;
    float dx = target.x - eye.x, dz = target.z - eye.z, l2 = dx * dx + dz * dz + .01f;
    for (int i = 0; i < PEOPLE; i++) {
        if (i == subject || !match_player(i)->active) continue;
        Vec3 p  = hips(i);
        float u = clampf(((p.x - eye.x) * dx + (p.z - eye.z) * dz) / l2, 0, .85f);
        float x = p.x - eye.x - dx * u, z = p.z - eye.z - dz * u, d = sqrtf(x * x + z * z);
        if (d < 1.2f) covered += 1.3f - d / 1.2f;
    }
    return covered;
}

/* ---- placing the camera ---- */

Vec3 around(Vec3 subject, float heading, float distance, float height)
{
    float x = clampf(subject.x + sinf(heading) * distance, -24, 24);
    /* a celebration is never seen from behind the net */
    float margin = scene.kind == SCENE_GOAL ? 1.2f - 3.2f * smoothstep(4.4f, 7, fabsf(x)) : -2;
    return vec3(x, height, clampf(subject.z + cosf(heading) * distance, margin, PITCH_LENGTH - margin));
}

float pushed_in(Vec3 eye, Vec3 subject, float heading, float distance)
{
    return fabsf(eye.x - subject.x - sinf(heading) * distance) + fabsf(eye.z - subject.z - cosf(heading) * distance);
}

float clearest_heading(int subject, float wanted, float distance)
{
    static const float TURNS[] = {0, .3f, -.3f, .6f, -.6f, .95f, -.95f, 1.35f, -1.35f};
    float least = 99, best = wanted;
    Vec3 centre = hips(subject);
    for (unsigned i = 0; i < sizeof TURNS / sizeof *TURNS; i++) {
        float heading = wanted + TURNS[i];
        Vec3 eye      = around(centre, heading, distance, 1);
        float cost =
            covering(eye, centre, subject) + fabsf(TURNS[i]) * .25f + pushed_in(eye, centre, heading, distance) * .3f;
        if (cost >= least) continue;
        least = cost;
        best  = heading;
    }
    return best;
}

float keep_clear(int subject, float heading, float distance)
{
    const float SPEED = 1.5f; /* radians per second */
    if (covering(scene.view.eye, hips(subject), subject) < .25f) return heading;
    float turn = clearest_heading(subject, heading, distance) - heading;
    return heading + clampf(turn, -SPEED * scene.dt, SPEED * scene.dt);
}

static int is_on_screen(int i, Vec3 *where)
{
    if (scene.kind != SCENE_REPLAY) {
        *where = hips(i);
        return match_player(i)->active;
    }
    const Mat4 *bones = replay_bones(i);
    if (bones) *where = bone_axis_point(bones + BONE_PELVIS, HIP_HEIGHT);
    return bones != 0;
}

void step_away(Vec3 *eye)
{
    const float RADIUS = scene.kind == SCENE_GOAL ? 1.6f : 1.05f;
    for (int n = 0; n < 2 * PEOPLE; n++) { /* twice around: leaving one body may lead into another */
        Vec3 p;
        if (!is_on_screen(n % PEOPLE, &p)) continue;
        float x = eye->x - p.x, z = eye->z - p.z, d = sqrtf(x * x + z * z) + .001f;
        if (d >= RADIUS || eye->y >= 3.4f) continue;
        float k = (RADIUS - d) / d;
        eye->x += x * k;
        eye->z += z * k;
    }
}

void show(int shot, Vec3 eye, Vec3 target, float fov, float follow)
{
    if (shot != scene.shot) {
        scene.shot    = shot;
        scene.has_cut = 1;
    }
    float k           = scene.has_cut || follow <= 0 ? 1 : 1 - expf(-follow * scene.dt);
    scene.view.eye    = lerp3(scene.view.eye, eye, k);
    scene.view.target = lerp3(scene.view.target, target, k);
    scene.view.fov    = lerp(scene.view.fov, fov, k);
}

/* ---- public ---- */

/* The winner with the most room around him, and not too far from the middle of the pitch. */
static int most_visible_winner(void)
{
    const MatchState *state = match_state();
    int side  = state->score[0] == state->score[1] ? state->possession : state->score[1] > state->score[0];
    int first = side * TEAM_SIZE + 1, best = first;
    float most = -1e9f;
    for (int i = first; i < side * TEAM_SIZE + TEAM_SIZE; i++) {
        if (!match_player(i)->active) continue;
        Vec3 p     = hips(i);
        float room = 4;
        for (int k = 0; k < PEOPLE; k++) {
            if (k == i || !match_player(k)->active) continue;
            Vec3 q = hips(k);
            room   = fminf(room, hypotf(q.x - p.x, q.z - p.z));
        }
        room -= .04f * hypotf(p.x, p.z - PITCH_LENGTH / 2);
        if (room <= most) continue;
        most = room;
        best = i;
    }
    return best;
}

void scene_start(int kind, int lead)
{
    int has_lead = lead >= 0 && lead < PLAYERS && match_player(lead)->active;
    memset(&scene, 0, sizeof scene);
    scene.kind    = kind;
    scene.subject = has_lead ? lead : 1;
    scene.shot    = -1;
    if (kind == SCENE_GOAL) goal_scene_start();
    if (kind == SCENE_FULL_TIME) scene.subject = most_visible_winner();
    if (kind == SCENE_REPLAY) replay_scene_start();
}

int scene_step(float dt, Vec3 *eye, Vec3 *target, float *fov)
{
    static int (*const SCENES[])(float) = {
        [SCENE_WALKOUT] = walkout_scene,     [SCENE_GOAL] = goal_scene,     [SCENE_CARD] = card_scene,
        [SCENE_FULL_TIME] = full_time_scene, [SCENE_REPLAY] = replay_scene, [SCENE_CHAMPION] = champion_scene};
    scene.t += dt;
    scene.dt      = dt;
    scene.has_cut = 0;
    int goes_on   = SCENES[scene.kind](scene.t);
    *eye          = scene.view.eye;
    if (scene.kind == SCENE_GOAL) circle_scorer(eye);
    *target = scene.view.target;
    *fov    = scene.view.fov;
    return goes_on;
}

int scene_has_cut(void)
{
    return scene.has_cut;
}

int scene_card_corners(Vec3 corners[4])
{
    const MatchState *state = match_state();
    const Mat4 *bones       = match_player(PLAYERS)->bones;
    int is_red              = state->card > 1;
    if (state->phase != PH_CARD || !bones) return 0;
    if (state->phaseTime < (is_red ? .72f : .50f) || state->phaseTime > (is_red ? 2.95f : 2.3f)) return 0;
    for (int i = 0; i < 4; i++) { /* it sticks out of the fingertips, in line with the forearm */
        float out  = i & 1 ? .19f : .05f;
        Vec3 p     = vec3(-.60f - .6428f * out, .953f - .766f * out, .02f + (i & 2 ? .05f : -.05f));
        corners[i] = mat_point(bones + BONE_HAND_R, p);
    }
    return 1;
}
