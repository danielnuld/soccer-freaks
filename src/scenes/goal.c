/* goal.c: the celebration of a goal. The run, the scorer from the front, his portrait and an open view with his
   teammates, always from an angle they leave clear. */
#include "internal.h"
#include <math.h>

enum { RUN, FRONT, PORTRAIT, TEAM };
enum { RUNNING = -1 }; /* PlayerView.anim below 0 */

#define RUN_DISTANCE   5.2f
#define FRONT_DISTANCE 4.9f

/* Seconds of celebration when the front view and the portrait end, and how the portrait closes in. 0: the usual. */
typedef struct {
    float front_end, portrait_end, from, to;
} Timing;

static const Timing USUAL                 = {2.1f, 4.6f, 3.5f, 2.7f};
static const Timing TIMINGS[CELEBRATIONS] = {
    [CEL_PLANE]      = {3.4f},
    [CEL_CHINA]      = {7, 7},
    [CEL_KICKS]      = {11, 11},
    [CEL_LOTUS]      = {1.2f, 6.2f, 3.1f, 2.5f},
    [CEL_HUSH]       = {1.2f, 5.0f, 4.0f, 2.6f},
    [CEL_SKY]        = {.8f, 5.4f, 3.0f, 2.3f},
    [CEL_PEACE]      = {.85f, 5.1f, 2.3f, 1.75f},
    [CEL_BREAD]      = {.7f, 4.9f, 2.9f, 2.1f},
    [CEL_RING]       = {.8f, 9.6f, 3.0f, 2.7f},
    [CEL_BINOCULARS] = {.7f, 7, 2.8f, 2.2f},
    [CEL_SNIPER]     = {1.0f, 6.6f, 3.6f, 3.0f},
};

static int first_clip;          /* what the scorer was doing when the scene started */
static int has_run;             /* he has left that clip */
static float celebration_start; /* second of the scene; 0 while he runs */

void goal_scene_start(void)
{
    first_clip        = match_player(scene.subject)->clip;
    has_run           = 0;
    celebration_start = 0;
}

static Timing timing_of(int celebration)
{
    Timing timing = TIMINGS[celebration];
    if (timing.front_end <= 0) timing.front_end = USUAL.front_end;
    if (timing.portrait_end <= 0) timing.portrait_end = USUAL.portrait_end;
    if (timing.from <= 0) timing.from = USUAL.from;
    if (timing.to <= 0) timing.to = USUAL.to;
    if (timing.portrait_end < timing.front_end) timing.portrait_end = timing.front_end;
    return timing;
}

/* Seconds of celebration, or -1 while the scorer runs. */
static float celebration_time(int clip, float t)
{
    const float LONGEST_RUN = 3.2f;
    if (clip <= RUNNING) has_run = 1;
    int is_celebrating = clip > RUNNING && (has_run || clip != first_clip);
    if (!celebration_start && (is_celebrating || t > LONGEST_RUN)) celebration_start = maxf(t, .01f);
    return celebration_start ? t - celebration_start : -1;
}

static void show_run(const PlayerView *scorer, Vec3 p, float t)
{
    const float TURN_SPEED = 1.6f * scene.dt;
    int scorer_id          = scene.subject;
    if (scene.shot != RUN) {
        scene.heading = scorer->yaw;
        scene.aside   = clearest_heading(scorer_id, scorer->yaw + .3f, RUN_DISTANCE) - scorer->yaw;
    }
    float turn = scorer->yaw - scene.heading;
    scene.heading += clampf(atan2f(sinf(turn), cosf(turn)), -TURN_SPEED, TURN_SPEED);
    if (scene.shot == RUN)
        scene.aside = keep_clear(scorer_id, scene.heading + scene.aside, RUN_DISTANCE) - scene.heading;
    show(RUN, around(p, scene.heading + scene.aside, RUN_DISTANCE, lerp(6, 1.25f, smoothstep(.2f, 1.9f, t))),
         vec3(p.x, 1.12f, p.z), .60f, 7);
}

static void show_front(const PlayerView *scorer, Vec3 p)
{
    int is_new = scene.shot != FRONT;
    if (is_new) {
        scene.heading  = clearest_heading(scene.subject, scorer->yaw, 5.5f);
        scene.view.eye = around(p, scene.heading + .16f, 6.2f, .62f);
    } else {
        float heading = keep_clear(scene.subject, scene.heading, FRONT_DISTANCE);
        if (heading != scene.heading) {
            scene.heading  = heading;
            scene.view.eye = around(p, heading, 4.95f, .7f);
        }
    }
    /* the camera stays where it is, unless he comes too close */
    Vec3 eye    = scene.view.eye;
    Vec3 to_eye = vec3(eye.x - p.x, 0, eye.z - p.z);
    if (flat_length(to_eye) < 4.7f) eye = around(p, scene.heading, FRONT_DISTANCE, .7f);
    show(FRONT, eye, vec3(p.x, lerp(1.15f, p.y + .45f, .7f), p.z), .60f, is_new ? 0 : 8);
}

static void show_portrait(Vec3 p, int celebration, const Timing *timing, float q)
{
    int scorer = scene.subject;
    /* the sniper aims at something: he looks better from three quarters */
    float turned = celebration == CEL_SNIPER ? .95f : 0;
    if (scene.shot != PORTRAIT) scene.heading = clearest_heading(scorer, chest_heading(scorer) - turned, 3.2f);
    float u = smoothstep(timing->front_end, timing->portrait_end, q);
    show(PORTRAIT, around(p, scene.heading + .22f - .30f * u, lerp(timing->from, timing->to, u), lerp(.95f, 1.25f, u)),
         vec3(p.x, lerp(1.05f, face(scorer).y - .22f, .75f), p.z), .60f, 7);
}

static void show_team(Vec3 p, const Timing *timing, float q)
{
    int scorer = scene.subject;
    if (scene.shot != TEAM) scene.heading = clearest_heading(scorer, chest_heading(scorer) - .45f, 4.6f);
    float u = smoothstep(timing->portrait_end, timing->portrait_end + 2.9f, q);
    show(TEAM, around(p, scene.heading + .75f * u, lerp(4.3f, 5.6f, u), lerp(1.15f, 2.1f, u)),
         vec3(p.x, lerp(1.15f, 1.0f, u), p.z), .64f, 5);
}

int goal_scene(float t)
{
    const PlayerView *scorer = match_player(scene.subject);
    int celebration          = match_state()->celebration % CELEBRATIONS;
    Timing timing            = timing_of(celebration);
    Vec3 p                   = hips(scene.subject);
    float q                  = celebration_time(scorer->clip, t);
    if (q < .32f) /* he is still turning towards his celebration */
        show_run(scorer, p, t);
    else if (q < timing.front_end)
        show_front(scorer, p);
    else if (q < timing.portrait_end)
        show_portrait(p, celebration, &timing, q);
    else
        show_team(p, &timing, q);
    step_away(&scene.view.eye);
    return t < match_state()->goalEnd + .7f;
}

void circle_scorer(Vec3 *eye)
{
    static float turned;
    const float SPEED = 3.4f * scene.dt;
    Vec3 p            = hips(scene.subject);
    float x = eye->x - p.x, z = eye->z - p.z, d = sqrtf(x * x + z * z), heading = atan2f(x, z);
    float wanted = clearest_heading(scene.subject, heading, d) - heading;
    turned       = scene.has_cut ? wanted : turned + clampf(wanted - turned, -SPEED, SPEED);
    if (fabsf(turned) <= .01f) return;
    Vec3 moved = around(p, heading + turned, d, eye->y);
    eye->x     = moved.x;
    eye->z     = moved.z;
    step_away(eye);
}
