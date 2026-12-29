/* intro_shots.c: what happens in the opening film. A quiet prologue, nobody believes in them, and then one play where
   each star brings out his power, cut to the bars of the music. Every shot is a function of its time: w in seconds. */
#include "../data/clips.h"
#include "../mod.h"
#include "../stadium.h"
#include "internal.h"
#include <math.h>
#include <string.h>

/* One star per country. The first of each side is a goalkeeper. */
enum {
    STAR_MEXICO,
    STAR_ARGENTINA,
    STAR_BRAZIL,
    STAR_FRANCE,
    STAR_SPAIN,
    STAR_ENGLAND,
    STAR_PORTUGAL,
    STAR_ITALY,
    STAR_NETHERLANDS,
    STAR_CROATIA,
    STAR_JAPAN,
    STAR_NIGERIA,
    STAR_COLOMBIA,
    STAR_USA,
    STARS
};
_Static_assert((int)STARS == (int)PLAYERS, "one star for each place on the pitch");

/* Team, and place in its squad. */
static const signed char CAST[STARS][2] = {{0, 0}, {1, 4}, {2, 2},  {3, 4},  {5, 3},  {7, 4},  {6, 4},
                                           {8, 0}, {9, 1}, {10, 6}, {11, 2}, {12, 4}, {14, 2}, {13, 5}};
static const signed char HEROES[4]      = {STAR_MEXICO, STAR_FRANCE, STAR_ARGENTINA, STAR_PORTUGAL};

#define MIDDLE_Z    (PITCH_LENGTH / 2)
#define TOWARDS_X   (PI * .5f) /* yaw of who looks at the camera on the sideline */
#define NO_IMPACT   9          /* seconds: any flash is long gone */
#define MIRRORED    256        /* added to a clip: left-footed */
#define HEAD_HEIGHT 1.62f

/* The film poses the match by hand: its powers, its ball and its net. */
static PowerState *powers;
static IntroShot shot;
static float bar_progress; /* 0..1 */

void dress_stars(void)
{
    for (int i = 0; i < STARS; i++) {
        int team = CAST[i][0], player = CAST[i][1];
        Kit kits[2];
        kits_choose(team, (team + 1) % COUNTRIES, kits);
        Look look = player_look(team, player, kits, player == 0);
        mod_dress(&look, team, player, kits);
        render_dress(i, &look);
    }
}

const char *star_name(int star)
{
    return TEAMS[CAST[star][0]].players[CAST[star][1]].name;
}

/* ---- stage hands ---- */

static Vec3 bone_point(int star, int bone, float x, float y, float z)
{
    return mat_point(match_player(star)->bones + bone, vec3(x, y, z));
}

static void run_star(int star, float x, float z, float yaw, float speed, float w)
{
    const float RUN_CLIP_LENGTH = .63f;
    float stride                = fmodf((w * speed + star * .7f) / STRIDE_LENGTH, 1);
    match_place_actor(star, CLIP_RUN, stride * RUN_CLIP_LENGTH,
                      vec3(x + sinf(yaw) * speed * w, 0, z + cosf(yaw) * speed * w), yaw);
}

static void place_ball(Vec3 p, Vec3 velocity)
{
    match_place_ball(p);
    ((Ball *)match_ball())->v = velocity;
}

static void film_from(Vec3 eye, Vec3 target, float fov)
{
    camera = (Camera){eye, target, fov};
}

/* The light on the faces of who looks towards the sideline. z: from which side. */
static void light_faces(float z)
{
    light_turn(.62f, z, LIGHT_AT_ONCE);
}

/* The net at z = 0 bulges where the ball hits it. depth 0 leaves it as it was. */
static void bulge_net(Vec3 hit, float depth)
{
    static Vec3 at_rest[NET_POINTS];
    static int is_bulging;
    Vec3 *net = (Vec3 *)match_net(0);
    if (!is_bulging) {
        if (!depth) return;
        memcpy(at_rest, net, sizeof at_rest);
        is_bulging = 1;
    }
    for (int i = 0; i < NET_POINTS; i++) {
        Vec3 p  = at_rest[i];
        float x = p.x - hit.x, y = p.y - hit.y;
        if (p.z < -.3f) p.z -= depth * expf(-(x * x + y * y) * .9f);
        net[i] = p;
    }
    if (!depth) is_bulging = 0;
}

/* ---- prologue ---- */

static void exhausted_team(float t)
{
    match_place_actor(STAR_PORTUGAL, CLIP_REACT_EXHAUSTED, 1 + t * .7f, vec3(0, 0, MIDDLE_Z), TOWARDS_X);
    match_place_actor(STAR_ARGENTINA, CLIP_REACT_REGRET, .8f + t * .25f, vec3(-2.2f, 0, MIDDLE_Z - 2.3f), 1.2f);
    match_place_actor(STAR_FRANCE, CLIP_REACT_HANDS_ON_HIPS, 1 + t * .6f, vec3(-1.6f, 0, MIDDLE_Z + 2.5f), 1.9f);
}

static void shot_exhausted(float t)
{
    shot.caption = 0;
    film_from(vec3(8.5f - t * .9f, .45f + t * .12f, MIDDLE_Z + 2.2f - t * .5f), vec3(0, 1.15f, MIDDLE_Z), .62f);
}

static void shot_tired_face(float w)
{
    float u      = w / 2.3f;
    Vec3 head    = bone_point(STAR_PORTUGAL, BONE_HEAD, 0, HEAD_HEIGHT, 0);
    shot.caption = 1;
    film_from(vec3(head.x + 1.9f - .3f * u, head.y - .35f, head.z + .7f - .3f * u), vec3(head.x, head.y - .06f, head.z),
              .56f);
    light_faces(.2f);
}

/* He raises his face, and the fire begins to gather. */
static void shot_awakening(float w)
{
    match_place_actor(STAR_PORTUGAL, CLIP_PROUD1, .4f + w * .5f, vec3(0, 0, MIDDLE_Z), TOWARDS_X);
    Vec3 head        = bone_point(STAR_PORTUGAL, BONE_HEAD, 0, HEAD_HEIGHT, 0);
    powers->kind     = POWER_FIRE;
    powers->caster   = STAR_PORTUGAL;
    powers->timeLeft = 2.2f - w;
    shot.caption     = 2;
    shot.speed_lines = w > 1.2f ? w - 1.2f : 0;
    film_from(vec3(head.x + 3.4f - .95f * w, head.y - .5f + .15f * w, head.z - .5f + .2f * w),
              vec3(head.x, head.y - .28f + .1f * w, head.z), .60f);
    light_faces(-.2f);
}

static void prologue(float t)
{
    crowd_mood = .3f;
    if (t < 5) exhausted_team(t);
    if (t < 2.7f)
        shot_exhausted(t);
    else if (t < 5)
        shot_tired_face(t - 2.7f);
    else
        shot_awakening(t - 5);
}

/* ---- the play, one shot per bar ---- */

/* Shoulder to shoulder, each in his own stance. The powers go round the four of them. */
static void shot_four_heroes(float w)
{
    int turn          = (int)(bar_progress * 3.99f);
    shot.caption      = 3;
    shot.since_impact = w;
    for (int i = 0; i < 4; i++)
        match_place_actor(HEROES[i], CLIP_PROUD1 + i % 3, 1 + w * .6f + i, vec3(0, 0, MIDDLE_Z + 1.65f - i * 1.1f),
                          TOWARDS_X);
    powers->kind     = POWER_ICE - turn;
    powers->caster   = HEROES[turn];
    powers->timeLeft = .02f;
    film_from(vec3(5.4f - .5f * w, .55f + .1f * w, MIDDLE_Z + 1.7f - 1.4f * w),
              vec3(0, 1.12f, MIDDLE_Z + .4f - .3f * w), .74f);
    light_faces(.2f);
}

/* The wall comes up when it already looked like a goal. */
static void shot_ice(float w)
{
    const float WALL_Z = PITCH_LENGTH - .5f, HIT = 1.0f, WALL_UP = .55f;
    match_place_actor(STAR_MEXICO, CLIP_KEEPER, w, vec3(-.9f, 0, PITCH_LENGTH - 1.5f), PI);
    match_place_actor(STAR_ENGLAND, CLIP_LACES, 1.375f + w * .8f, vec3(-1.6f, 0, PITCH_LENGTH - 13), 0);
    shot.hero = STAR_MEXICO;
    if (w > WALL_UP) {
        shot.power      = POWER_ICE;
        powers->iceTime = 2.4f - (w - WALL_UP);
        powers->iceZ    = WALL_Z;
    }
    if (w < HIT) {
        float left       = (HIT - w) / HIT;
        shot.speed_lines = .5f;
        place_ball(vec3(-1.3f * left + .6f * (1 - left), .5f + .8f * (1 - left), WALL_Z - .15f - 11.5f * left),
                   vec3(1, 0, 11));
    } else {
        float q               = w - HIT;
        shot.since_impact     = q;
        powers->iceBrokenTime = q;
        place_ball(vec3(.6f + q * 1.6f, maxf(BALL_RADIUS, 1.3f + q * 2.2f - 4.9f * q * q), WALL_Z - .15f - q * 5.5f),
                   vec3(1.6f, 0, -5.5f));
    }
    film_from(vec3(1.9f - .4f * w, .7f + .15f * w, PITCH_LENGTH - 5.6f + .3f * w),
              vec3(-.25f, 1.15f, PITCH_LENGTH - 1.2f), .74f);
}

/* They go for his legs and he is not there any more. */
static void shot_teleport(float w)
{
    const float SPEED = 7, JUMP = 1.05f, JUMP_LENGTH = 5.5f, START_Z = 44, HIDDEN = .07f;
    const float JUMP_Z = START_Z - JUMP * SPEED;
    int jumped         = w >= JUMP;
    float z            = START_Z - w * SPEED - jumped * JUMP_LENGTH;
    float follow       = jumped ? 1 - expf(-(w - JUMP) * 7) : 0;
    float camera_z     = START_Z - w * SPEED - JUMP_LENGTH * follow;
    if (!jumped || w > JUMP + HIDDEN) run_star(STAR_FRANCE, 0, START_Z - jumped * JUMP_LENGTH, PI, SPEED, w);
    place_ball(vec3(.12f, BALL_RADIUS, z - .62f - .18f * sinf(w * 9)), vec3(0, 0, -SPEED));
    match_place_actor(STAR_NETHERLANDS, CLIP_SLIDE, .15f + w * .72f, vec3(-1.1f, 0, JUMP_Z - 2.6f), .32f);
    match_place_actor(STAR_JAPAN, CLIP_STANDING_TACKLE, .1f + w * .5f, vec3(1.0f, 0, JUMP_Z - 3.2f), -.3f);
    powers->begin    = vec3(0, 0, JUMP_Z);
    powers->end      = vec3(0, 0, JUMP_Z - JUMP_LENGTH);
    shot.hero        = STAR_FRANCE;
    shot.speed_lines = jumped ? .9f : .35f;
    if (jumped) {
        shot.power           = POWER_TELEPORT;
        shot.since_impact    = w - JUMP;
        powers->teleportTime = (w - JUMP) * .6f;
    }
    film_from(vec3(3.6f - .2f * follow, .75f, camera_z - 7.2f + 2.6f * follow),
              vec3(0, .95f, camera_z - 2.2f + 1.3f * follow), .76f);
}

/* Poses the star at the instant of the kick and returns where the ball has to be: behind_foot metres before the foot.
 */
static Vec3 ball_at_foot(int star, int clip, float kick_time, Vec3 p, int foot, float foot_x, float behind_foot)
{
    match_place_actor(star, clip, kick_time, p, PI);
    Vec3 ball = bone_point(star, foot, foot_x, .06f, .10f);
    ball.y    = BALL_RADIUS;
    ball.z -= behind_foot;
    return ball;
}

/* Three balls, and only one is real. */
static void shot_ghosts(float w)
{
    const float KICK = .62f, KICK_TIME = 1.25f, Z = 25;
    const int CLIP = CLIP_PLACED | MIRRORED;
    Vec3 p         = vec3(0, 0, Z);
    Vec3 ball      = ball_at_foot(STAR_ARGENTINA, CLIP, KICK_TIME, p, BONE_FOOT_L, .1f, .22f);
    match_place_actor(STAR_ARGENTINA, CLIP, w < KICK ? KICK_TIME - (KICK - w) : KICK_TIME + (w - KICK) * .7f, p, PI);
    shot.hero = STAR_ARGENTINA;
    if (w < KICK) {
        place_ball(ball, vec3(0, 0, 0));
    } else {
        float q           = w - KICK;
        shot.since_impact = q;
        shot.speed_lines  = .4f;
        shot.power        = POWER_GHOST;
        powers->ballPower = POWER_GHOST;
        powers->side      = 0;
        place_ball(vec3(ball.x, BALL_RADIUS + .25f * q, ball.z - q * 3.2f), vec3(0, 0, -3.2f));
    }
    match_place_actor(STAR_USA, CLIP_SLIDE, clampf(w * .75f - .25f, 0, 1.7f), vec3(ball.x - 2.9f, 0, Z - 3.2f), .8f);
    match_place_actor(STAR_CROATIA, CLIP_SLIDE, clampf(w * .75f - .35f, 0, 1.7f), vec3(ball.x + 3.0f, 0, Z - 3.4f),
                      -.8f);
    film_from(vec3(ball.x + 1.3f - .4f * w, .55f, Z - 6.6f - .5f * w), vec3(ball.x, 1.0f, Z - 1), .74f);
}

/* Everything stops. The foot reaches the ball as the bar ends. */
static void shot_charge(float w)
{
    const float KICK_TIME = 1.375f;
    Vec3 p                = vec3(0, 0, 17);
    Vec3 ball             = ball_at_foot(STAR_PORTUGAL, CLIP_LACES, KICK_TIME, p, BONE_FOOT_R, -.1f, .20f);
    match_place_actor(STAR_PORTUGAL, CLIP_LACES, KICK_TIME - (BAR_LENGTH - w) * .42f, p, PI);
    place_ball(ball, vec3(0, 0, 0));
    powers->kind     = POWER_FIRE;
    powers->caster   = STAR_PORTUGAL;
    powers->timeLeft = (BAR_LENGTH - w) * .5f;
    shot.hero        = STAR_PORTUGAL;
    shot.speed_lines = .3f + .3f * w;
    if (w > .5f) shot.power = POWER_FIRE;
    Vec3 chest = bone_point(STAR_PORTUGAL, BONE_CHEST, 0, 0, 0);
    film_from(vec3(ball.x + 2.7f - .3f * w, .28f + .06f * w, ball.z - 3.2f + .3f * w),
              vec3((ball.x + chest.x) * .5f + .75f, .55f, ball.z + .8f), .76f);
}

/* Stands in the way of the ball until it knocks him down. */
static void knocked_down(int star, float w, float hit, float x, float z)
{
    int is_down = w >= hit;
    match_place_actor(star, is_down ? CLIP_STUMBLE : CLIP_KEEPER, is_down ? (w - hit) * .8f : w, vec3(x, 0, z), 0);
}

static void ball_in_net(float q)
{
    shot.since_impact = q;
    powers->ballPower = POWER_NONE;
    bulge_net(vec3(-1.4f, 1.5f, -1.2f), .55f * expf(-q * 2.2f) * cosf(q * 7) + .12f * minf(1, q * 6));
    place_ball(vec3(-1.4f, maxf(BALL_RADIUS, 1.9f - 4.9f * q * q), -1.35f), vec3(0, 0, 0));
    crowd_mood = 2;
    stadium_celebrate(0);
}

/* It goes through two players and beats the goalkeeper. */
static void shot_fire(float w)
{
    const float START_Z = 16.6f, FLIGHT = 1.65f, LENGTH = START_Z + .9f;
    float s           = clampf(w / FLIGHT, 0, 1);
    Vec3 ball         = vec3(-1.4f * s, .15f + 1.75f * s, START_Z - LENGTH * s);
    powers->ballPower = POWER_FIRE;
    if (s < 1) {
        shot.speed_lines = 1;
        place_ball(ball, vec3(-1, 1, -10));
    } else {
        ball_in_net(w - FLIGHT);
    }
    knocked_down(STAR_NETHERLANDS, w, (START_Z - 12) / LENGTH * FLIGHT, -.75f, 12);
    knocked_down(STAR_USA, w, (START_Z - 8) / LENGTH * FLIGHT, -.2f, 8);
    match_place_actor(STAR_ITALY, CLIP_DIVE, clampf(.15f + (w - .85f) * .75f, .0f, 1.5f), vec3(.5f, 0, .5f), 0);
    if (w < 1.05f)
        film_from(vec3(ball.x + 1.5f, ball.y + .55f, ball.z + 3.0f), vec3(ball.x - .3f, ball.y + .35f, ball.z - 4),
                  .72f);
    else
        film_from(vec3(3.0f - .2f * w, .75f, 6.2f), vec3(-.5f, 1.25f, 0), .74f);
}

static void shot_celebration(float w)
{
    float x         = 2.8f + .72f * w; /* he runs towards the camera */
    crowd_mood      = 2;
    smiling_players = (1u << PLAYERS) - 1;
    stadium_celebrate(0);
    match_place_actor(STAR_PORTUGAL, CLIP_CEL_SIU, .8f + w * .72f, vec3(0, 0, 10), TOWARDS_X);
    match_place_actor(STAR_ARGENTINA, CLIP_HOP, w, vec3(-3.0f, 0, 8.2f), TOWARDS_X);
    match_place_actor(STAR_FRANCE, CLIP_HOP, w + .5f, vec3(-2.8f, 0, 11.9f), TOWARDS_X);
    film_from(vec3(x + 5.0f - .5f * w, .55f, 10.6f), vec3(x - .3f, 1.45f, 10), .72f);
    light_faces(.2f);
}

static void shot_title(float w)
{
    crowd_mood        = 2;
    shot.caption      = 4;
    shot.since_impact = w;
    for (int i = 0; i < 4; i++)
        match_place_actor(HEROES[i], CLIP_PROUD1 + (i + 1) % 3, 2 + w * .5f + i,
                          vec3(i == 3 ? .7f : 0, 0, MIDDLE_Z + 1.65f - i * 1.1f), TOWARDS_X);
    place_ball(vec3(1.3f, BALL_RADIUS, MIDDLE_Z - .2f), vec3(0, 0, 0));
    film_from(vec3(5.7f - .35f * w, .5f, MIDDLE_Z - .1f), vec3(0, 1.1f, MIDDLE_Z - .1f), .76f);
    light_faces(.2f);
}

/* ---- the film ---- */

static void clear_stage(void)
{
    powers = (PowerState *)match_powers();
    memset(powers, 0, sizeof *powers);
    powers->teleportTime = powers->counterTime = powers->iceBrokenTime = NO_IMPACT;
    shot            = (IntroShot){.caption = -1, .since_impact = NO_IMPACT};
    smiling_players = 0;
    match_clear_stage();
    match_place_ball(vec3(0, -5, MIDDLE_Z)); /* under the grass */
    light_turn(-LIGHT_X, -LIGHT_Z, LIGHT_AT_ONCE);
}

IntroShot intro_stage(float t)
{
    static void (*const BARS[])(float) = {shot_four_heroes, shot_ice,  shot_teleport,    shot_ghosts,
                                          shot_charge,      shot_fire, shot_celebration, shot_title};
    clear_stage();
    if (t < PROLOGUE_LENGTH) {
        prologue(t);
        return shot;
    }
    float bars   = (t - PROLOGUE_LENGTH) / BAR_LENGTH;
    int bar      = (int)bars;
    crowd_mood   = bar < 5 ? .85f : 1.5f;
    bar_progress = bars - bar;
    BARS[bar](bar_progress * BAR_LENGTH);
    return shot;
}

void intro_strike_set(void)
{
    bulge_net(vec3(0, 0, 0), 0);
    memset((PowerState *)match_powers(), 0, sizeof(PowerState));
    smiling_players = 0;
    stadium_celebrate(-1);
}
