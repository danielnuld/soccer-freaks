/* replay.c: the replay. A goal is seen low from one side and then from behind the net; a foul, in one close shot. The
   recording is looked at beforehand, to put the camera where nobody is in the way. It slows down around the contact. */
#include "internal.h"
#include <math.h>
#include <string.h>

enum { FROM_SIDE, FROM_NET, MAX_TAKES };

/* Times are seconds of the recording. */
static struct {
    int kind;
    int take, takes;
    float begin[MAX_TAKES], end[MAX_TAKES];
    float strike, incident; /* the kick, and the ball going in or the contact of the foul */
    float now;
    float speed;   /* makes the whole last what it should */
    float heading; /* foul: where the camera is */
    int far_goal;  /* goal: the one at z = PITCH_LENGTH */
    int side;      /* goal: the camera is at that side of the ball, 1 or -1 */
    int place;     /* goal: row of PLACES */
} replay;

/* ---- where everybody was ---- */

enum { SAMPLES = 6 };
static Vec3 sampled_hips[SAMPLES][PEOPLE];
static unsigned sampled[SAMPLES]; /* one bit per body that was there */

static float sample_time(float begin, float end, int n)
{
    return begin + (end - begin) * n / (SAMPLES - 1);
}

static void sample_bodies(float begin, float end)
{
    for (int n = 0; n < SAMPLES; n++) {
        replay_seek(sample_time(begin, end, n));
        sampled[n] = 0;
        for (int i = 0; i < PEOPLE; i++) {
            const Mat4 *bones = replay_bones(i);
            if (!bones) continue;
            sampled_hips[n][i] = bone_axis_point(bones + BONE_PELVIS, HIP_HEIGHT);
            sampled[n] |= 1u << i;
        }
    }
}

/* How bad it is to look from eye to target at sample n: bodies against the lens or in between. a and b are the ones to
   be seen, and may be in between. */
static float obstruction(Vec3 eye, Vec3 target, int n, int a, int b)
{
    float cost = 0, dx = target.x - eye.x, dz = target.z - eye.z, l2 = dx * dx + dz * dz + .01f;
    for (int i = 0; i < PEOPLE; i++) {
        if (!(sampled[n] >> i & 1)) continue;
        float x = sampled_hips[n][i].x - eye.x, z = sampled_hips[n][i].z - eye.z, u = (x * dx + z * dz) / l2;
        float off_line = hypotf(x - dx * u, z - dz * u);
        if (x * x + z * z < 3.2f)
            cost += 4;
        else if (i != a && i != b && u > 0 && u < .92f && off_line < .8f)
            cost += 1.2f;
    }
    return cost;
}

/* The first sample is what the shot opens with. */
static int sample_weight(int n)
{
    return n ? 1 : 3;
}

/* ---- goal ---- */

/* How far to the side, and how high. */
static const float PLACES[][2] = {{7.6f, 1.7f}, {5.6f, 1.5f}, {9.f, 3.4f}};
enum { SIDE_VIEWS = 2 * sizeof PLACES / sizeof *PLACES };

static float goal_z(void)
{
    return replay.far_goal ? PITCH_LENGTH : 0;
}

/* From the goal towards the outside. */
static float outwards(void)
{
    return replay.far_goal ? 1 : -1;
}

/* The ball and the beaten goalkeeper in the same picture. */
static View side_view(int side, int place)
{
    Vec3 ball  = replay_ball()->p;
    float s    = outwards();
    int keeper = match_state()->rival;
    View view;
    view.eye          = vec3(clampf(ball.x + side * PLACES[place][0], -20.5f, 20.5f), PLACES[place][1],
                             clampf(ball.z - s * 3.2f, 2, PITCH_LENGTH - 2));
    view.target       = vec3(ball.x, lerp(.95f, ball.y, .5f), ball.z + s * .8f);
    view.fov          = .62f;
    const Mat4 *bones = keeper >= 0 && keeper < PLAYERS ? replay_bones(keeper) : 0;
    if (!bones) return view;
    Vec3 p      = bone_axis_point(bones + BONE_PELVIS, HIP_HEIGHT);
    view.target = lerp3(view.target, vec3(p.x, HIP_HEIGHT, p.z), .45f * smoothstep(11, 5, fabsf(ball.z - goal_z())));
    return view;
}

static View net_view(void)
{
    Vec3 ball = replay_ball()->p;
    float s = outwards(), z = goal_z();
    float ahead = fabsf(ball.z - z) < 3 ? 2.2f : 0;
    return (View){vec3(-replay.side * 2.3f + ball.x * .15f, 2.75f, z + s * 4.2f),
                  vec3(lerp(ball.x, 0, .25f), lerp(.9f, ball.y, .55f), ball.z - s * ahead), .80f};
}

static int view_side(int view)
{
    return view & 1 ? 1 : -1;
}

/* Prefers the middle of the pitch as the side to look from, and the first places of the table. */
static void choose_side_view(void)
{
    float costs[SIDE_VIEWS];
    int best = 0, inner_side = replay_ball()->p.x > 0 ? -1 : 1;
    for (int view = 0; view < (int)SIDE_VIEWS; view++)
        costs[view] = .5f * (view >> 1) + (view_side(view) != inner_side) * .8f;
    for (int n = 0; n < SAMPLES; n++) {
        replay_seek(sample_time(replay.begin[FROM_SIDE], replay.end[FROM_SIDE], n));
        for (int view = 0; view < (int)SIDE_VIEWS; view++) {
            View v = side_view(view_side(view), view >> 1);
            costs[view] += obstruction(v.eye, v.target, n, match_state()->rival, -1) * sample_weight(n);
        }
    }
    for (int view = 1; view < (int)SIDE_VIEWS; view++)
        if (costs[view] < costs[best]) best = view;
    replay.side  = view_side(best);
    replay.place = best >> 1;
}

static void prepare_goal(float begin, float end)
{
    float incident          = replay.incident;
    replay.takes            = 2;
    replay.begin[FROM_SIDE] = begin;
    replay.end[FROM_SIDE]   = minf(incident + .55f, end);
    replay.begin[FROM_NET]  = clampf(incident - .85f, begin, incident);
    replay.end[FROM_NET]    = minf(incident + 1.15f, end);
    replay_seek(incident);
    replay.far_goal = replay_ball()->p.z > PITCH_LENGTH / 2;
    replay_seek(clampf(replay.strike, begin, end));
    sample_bodies(replay.begin[FROM_SIDE], replay.end[FROM_SIDE]);
    choose_side_view();
}

/* ---- foul ---- */

/* The point between the two, and from how far both fit. */
static float pair_distance(Vec3 a, Vec3 b, Vec3 *middle)
{
    *middle = lerp3(a, b, .5f);
    return clampf(2.9f + 1.15f * hypotf(a.x - b.x, a.z - b.z), 4.1f, 11);
}

/* Besides what is in the way, it is bad to be pushed in by the line, or to see one player behind the other. */
static float heading_cost(float heading, int a, int b)
{
    float cost = 0;
    for (int n = 0; n < SAMPLES; n++) {
        if (!(sampled[n] >> a & sampled[n] >> b & 1)) continue;
        Vec3 p = sampled_hips[n][a], q = sampled_hips[n][b], middle;
        float distance = pair_distance(p, q, &middle);
        float apart    = fabsf((q.x - p.x) * cosf(heading) - (q.z - p.z) * sinf(heading));
        Vec3 eye       = around(middle, heading, distance, 1);
        cost += obstruction(eye, middle, n, a, b) * sample_weight(n) + pushed_in(eye, middle, heading, distance) * .5f +
                (apart < .55f ? 1.6f - 2 * apart : 0);
    }
    return cost;
}

static void prepare_foul(float begin, float end)
{
    enum { HEADINGS = 16 };
    const float STEP        = .3927f;
    const MatchState *state = match_state();
    float least             = 1e9f;
    replay.takes            = 1;
    replay.begin[0]         = begin;
    replay.end[0]           = end;
    sample_bodies(begin, end);
    for (int k = 0; k < HEADINGS; k++) {
        float cost = heading_cost(k * STEP, state->lead, state->rival);
        if (cost >= least) continue;
        least          = cost;
        replay.heading = k * STEP;
    }
}

/* ---- playing ---- */

/* Speed at that second of the recording, before replay.speed. */
static float pace(int take, float time)
{
    if (replay.kind == REPLAY_FOUL) return fabsf(time - replay.incident) < .30f ? .36f : .85f;
    int is_strike = take == FROM_SIDE && fabsf(time - replay.strike) < .14f;
    int is_goal   = time > replay.incident - .20f && time < replay.incident + .38f;
    return is_strike || is_goal ? .40f : 1;
}

static float natural_length(void)
{
    const float STEP = .01f;
    float length     = 0;
    for (int take = 0; take < replay.takes; take++)
        for (float time = replay.begin[take]; time < replay.end[take]; time += STEP)
            length += STEP / pace(take, time);
    return length;
}

void replay_scene_start(void)
{
    float begin, end;
    memset(&replay, 0, sizeof replay);
    replay.kind = replay_window(&begin, &replay.strike, &replay.incident, &end);
    if (replay.kind == REPLAY_NONE) return;
    if (replay.kind == REPLAY_GOAL)
        prepare_goal(begin, end);
    else
        prepare_foul(begin, end);
    float length = natural_length();
    replay.speed = length / clampf(length, 4.4f, 6.4f);
    replay.now   = replay.begin[0];
    replay_seek(replay.now);
}

static void show_foul(void)
{
    const MatchState *state = match_state();
    const Mat4 *a = replay_bones(state->lead), *b = replay_bones(state->rival);
    if (!a || !b) return;
    float u = clampf((replay.now - replay.begin[0]) / (replay.end[0] - replay.begin[0]), 0, 1);
    Vec3 middle;
    float distance = pair_distance(bone_axis_point(a + BONE_PELVIS, HIP_HEIGHT),
                                   bone_axis_point(b + BONE_PELVIS, HIP_HEIGHT), &middle);
    show(0, around(middle, replay.heading + lerp(-.12f, .12f, u), distance, 1.25f), vec3(middle.x, .80f, middle.z),
         .62f, 9);
}

int replay_scene(float t)
{
    (void)t;
    if (replay.kind == REPLAY_NONE) return 0;
    if (replay.now >= replay.end[replay.take]) {
        if (replay.take == replay.takes - 1) return 0;
        replay.take++;
        replay.now = replay.begin[replay.take];
    }
    replay_seek(replay.now);
    if (replay.kind == REPLAY_FOUL) {
        show_foul();
    } else {
        int from_side = replay.take == FROM_SIDE;
        View view     = from_side ? side_view(replay.side, replay.place) : net_view();
        show(replay.take, view.eye, view.target, view.fov, from_side ? 6 : 7);
    }
    step_away(&scene.view.eye);
    replay.now += scene.dt * replay.speed * pace(replay.take, replay.now);
    return 1;
}
