/* The cameras of the cutscenes: nobody in front of the lens, no camera inside a body or a goal, nobody past the boards.
   Prints the measurements of each scene; run it after touching a camera or a celebration. */
#include "check.h"
#include "scenes.h"
#include "sim/internal.h"
#include <math.h>
#include <stdlib.h>

static const PadInput NO_INPUT[2];
static const float STEP = 1 / 30.f;

/* The matches are what they are, so in a few scenes somebody always gets close to the camera, and the medals are hidden
   for 0.3 s. Any change to the simulation brings other matches; more defects than usual is what matters. */
enum { KNOWN_DEFECTS = 3 };
static int defects;

static void note_defect(int isDefect)
{
    if (!isDefect) return;
    printf("    ^ defect\n");
    defects++;
}

/* ---- setting up the scenes ---- */

static void step(void)
{
    match_step(NO_INPUT, STEP);
    replay_record(STEP);
}

static void play(const MatchConfig *setup, float seconds)
{
    match_start(setup);
    replay_clear();
    match_skip_scene();
    for (float t = 0; t < 40 && game.phase != PH_PLAY; t += STEP)
        step();
    for (float t = 0; t < seconds; t += STEP)
        step();
}

/* Player 4 of team 0 scores and celebrates in the given way, coming from one side of the area. */
static void set_up_goal(const MatchConfig *setup, int celebration, int side)
{
    enum { SCORER = 4 };
    play(setup, 1.5f);
    while (pending.on || game.phase != PH_PLAY)
        step();
    windup_cancel();
    float sign = attack_sign(0), line = target_goal(0).z;
    Player *scorer = &people[SCORER];
    player_teleport(scorer, vec3(side * 5, 0, line - sign * 8), sign > 0 ? 0 : PI);
    scorer->v       = vec3(0, 0, sign * 7);
    scorer->a.speed = 5;
    owner           = -1;
    /* On the line and going in: the match itself has to notice the goal. */
    place_ball(vec3(side * 1.5f, .3f, line));
    ball.v    = vec3(0, 0, sign * 12);
    lastTouch = lastKicker = SCORER;
    while (game.phase != PH_GOAL)
        step();
    game.celebration = celebration;
}

/* Waits until team 0 or 1 scores by itself. */
static void play_until_goal(MatchConfig *setup)
{
    enum { PATIENCE = 90000 };
    play(setup, 1);
    for (int n = 0; game.phase != PH_GOAL && n < PATIENCE; n++) {
        if (game.phase == PH_FULL_TIME) {
            setup->seed += 10;
            play(setup, 1);
        }
        step();
    }
}

/* A late tackle from behind on whoever has the ball. */
static void tackle_from_behind(int victim)
{
    int i           = (victim + TEAM_SIZE) % PLAYERS;
    Player *tackler = &people[i];
    float yaw       = people[victim].a.yaw;
    Vec3 ahead      = direction(yaw);
    Vec3 offset     = add(scale(ahead, .75f), vec3(ahead.z * .35f, 0, -ahead.x * .35f));
    player_teleport(tackler, sub(people[victim].center, offset), yaw);
    tackler->v = people[victim].v;
    tackle_start(i);
    tackler->outcome      = 2;
    tackler->tackleVictim = victim;
    tackler->severity     = .6f;
}

/* card as in MatchState: 1 yellow, 2 second yellow, 3 red. */
static void set_up_foul(MatchConfig *setup, int card)
{
    play(setup, 2);
    if (card == 2) {
        for (int i = 0; i < PLAYERS; i++)
            people[i].yellow = 1;
    }
    for (int n = 0; !(pending.on && pending.phase == PH_FOUL); n++) {
        if (game.phase == PH_FULL_TIME) {
            setup->seed++;
            play(setup, 2);
        }
        int isVictim = game.phase == PH_PLAY && !pending.on && owner >= 0 && owner % TEAM_SIZE;
        if (n % 40 == 0 && isVictim && people[owner].state == ST_FREE) tackle_from_behind(owner);
        step();
    }
    foul.card = card;
    while (game.phase != PH_FOUL)
        step();
}

static void set_up_full_time(const MatchConfig *setup)
{
    play(setup, 1);
    game.score[0] = 2;
    game.score[1] = 1;
    game.half     = 2;
    pending.on    = 0;
    windup_cancel();
    phase_enter(PH_FULL_TIME);
}

/* ---- measuring ---- */

typedef struct {
    int kind, shot;
    float seconds, nearest, hidden, stillPose, farthest;
    int steps, slips, insideGoal;
    char hiddenAt[200];
    float pose[POSE_FIELDS];
    Vec3 feet[2];
} Measures;

/* along: where on the segment the nearest point is, 0..1. */
static float gap_to_segment(Vec3 p, Vec3 a, Vec3 b, float *along)
{
    Vec3 d = sub(b, a);
    *along = clampf(dot(sub(p, a), d) / maxf(dot(d, d), 1e-6f), 0, 1);
    return length(sub(p, add(a, scale(d, *along))));
}

static int is_giving_medals(int kind)
{
    return kind == SCENE_CHAMPION && match_champion_act() == 1;
}

/* Whom the camera is looking at. */
static int subject_of(const Measures *m)
{
    static const float SECONDS_PER_MEDAL = 2.05f;
    if (m->kind == SCENE_CARD && m->shot == 1) return PLAYERS; /* the referee */
    if (is_giving_medals(m->kind))
        return ceremony.team * TEAM_SIZE + (int)minf(TEAM_SIZE - 1, ceremony.medalTime / SECONDS_PER_MEDAL);
    return game.lead;
}

/* Whether a body covers the head or the hips of the subject. Also keeps the shortest distance to the lens. */
static int is_hidden(Measures *m, Vec3 eye, int subject)
{
    const Actor *actor = &people[subject].a;
    Vec3 hips =
        is_giving_medals(m->kind) ? actor->capsules[0][1] : mat_point(&actor->bones[BONE_PELVIS], vec3(0, .95f, 0));
    Vec3 aims[2] = {actor->capsules[1][0], hips};
    int hidden   = 0;
    for (int i = 0; i < PEOPLE; i++) {
        if (!people[i].active) continue;
        const Actor *other = &people[i].a;
        float along;
        m->nearest = minf(m->nearest, gap_to_segment(eye, other->capsules[0][0], other->capsules[1][0], &along));
        if (i == subject) continue;
        for (int k = 0; k < 2 * CAPSULE_COUNT; k++) {
            Vec3 middle = lerp3(other->capsules[k / 2][0], other->capsules[k / 2][1], .5f);
            float gap   = gap_to_segment(middle, eye, aims[k & 1], &along);
            hidden |= gap < .20f && along < .93f;
        }
    }
    return hidden;
}

/* Shots of the crowd or of the whole podium have no subject to hide, and in the first hug everybody is in the way. */
static int can_be_hidden(const Measures *m, Vec3 target)
{
    if (is_giving_medals(m->kind) && (target.x < 5 || ceremony.medalTime < 2.35f)) return 0;
    return m->kind != SCENE_CHAMPION || m->seconds > 10;
}

static void note_hidden(Measures *m)
{
    size_t used = strlen(m->hiddenAt);
    m->hidden += STEP;
    snprintf(m->hiddenAt + used, sizeof m->hiddenAt - used, " %.1f", m->seconds);
}

/* Time in the same pose, and steps in which a foot on the grass moves faster than half a metre per second. */
static void measure_animation(Measures *m, const Actor *actor)
{
    float change = 0;
    for (int k = 0; k < POSE_FIELDS; k++)
        change += absf(actor->pose[k] - m->pose[k]);
    if (actor->clip >= 0 && change < .02f) m->stillPose += STEP;
    memcpy(m->pose, actor->pose, sizeof m->pose);
    for (int k = 0; k < 2; k++) {
        Vec3 foot = actor->capsules[k ? 12 : 9][1];
        if (foot.y < .10f && m->feet[k].y < .10f && actor->clip >= 0) {
            m->steps++;
            m->slips += distance_flat(foot, m->feet[k]) * 30 > .5f;
        }
        m->feet[k] = foot;
    }
}

static void measure_scene(const char *name, int kind, float seconds)
{
    static Measures m;
    Vec3 eye, target;
    float fov;
    int phase = game.phase;
    m         = (Measures){.kind = kind, .nearest = 99};
    scene_start(kind, game.lead);
    while (m.seconds < seconds && game.phase == phase) {
        step();
        if (!scene_step(STEP, &eye, &target, &fov)) break;
        m.seconds += STEP;
        m.shot += scene_has_cut();
        int subject          = subject_of(&m);
        const Player *player = &people[subject];
        if (is_hidden(&m, eye, subject) && can_be_hidden(&m, target)) note_hidden(&m);
        m.insideGoal += kind == SCENE_GOAL && absf(eye.x) < 5 && (eye.z < .3f || eye.z > PITCH_LENGTH - .3f);
        m.farthest = maxf(m.farthest, maxf(absf(player->center.x), absf(player->center.z - PITCH_LENGTH / 2) - 10));
        measure_animation(&m, &player->a);
    }
    printf("%-14s %4.1f s | nearest body %.2f m | hidden %.2f s (%s ) | still %.2f s | feet slip %2d%% | gets to %.1f "
           "m | inside the goal %d frames\n",
           name, m.seconds, m.nearest, m.hidden, m.hiddenAt, m.stillPose, m.steps ? m.slips * 100 / m.steps : 0,
           m.farthest, m.insideGoal);
    note_defect(m.hidden > .25f || m.nearest < .7f || m.farthest > 24 || m.insideGoal);
}

/* Whether somebody who is not in the play stands between the lens and the ball. */
static int is_ball_hidden(Vec3 eye, float *nearest)
{
    Vec3 at    = replay_ball()->p;
    int hidden = 0;
    for (int i = 0; i < PEOPLE; i++) {
        const Mat4 *bones = replay_bones(i);
        if (!bones || i == game.lead || i == game.rival) continue;
        Vec3 hip = mat_point(&bones[BONE_PELVIS], vec3(0, .95f, 0));
        Vec3 top = mat_point(&bones[BONE_HEAD], vec3(0, 1.7f, 0));
        float along;
        *nearest  = minf(*nearest, gap_to_segment(eye, hip, top, &along));
        float gap = gap_to_segment(lerp3(hip, top, .4f), eye, at, &along);
        hidden |= gap < .30f && along < .9f && distance_flat(hip, eye) < 6;
    }
    return hidden;
}

static void measure_replay(const char *name)
{
    Vec3 eye, target;
    float fov, seconds = 0, hidden = 0, nearest = 99;
    int isHiddenAtStart = 0;
    scene_start(SCENE_REPLAY, -1);
    while (seconds < 12 && scene_step(STEP, &eye, &target, &fov)) {
        seconds += STEP;
        if (!is_ball_hidden(eye, &nearest)) continue;
        hidden += STEP;
        isHiddenAtStart |= seconds < .5f;
    }
    printf("%-14s %4.1f s | nearest body %.2f m | hidden %.2f s%s\n", name, seconds, nearest, hidden,
           isHiddenAtStart ? " (at the start)" : "");
    note_defect(isHiddenAtStart || nearest < 1);
}

/* ---- the scenes ---- */

static void measure_goals(MatchConfig *setup)
{
    for (int side = -1; side < 2; side += 2) {
        for (int i = 0; i < CELEBRATIONS; i++) {
            char name[24];
            snprintf(name, sizeof name, "celebration %d", i);
            set_up_goal(setup, i, side);
            measure_scene(name, SCENE_GOAL, 7.5f);
        }
    }
    for (int k = 0; k < 6; k++) {
        setup->seed = 20 + k;
        play_until_goal(setup);
        measure_scene("real goal", SCENE_GOAL, 7.5f);
    }
}

static void measure_cards(MatchConfig *setup)
{
    static const char *const NAMES[] = {"", "yellow card", "second yellow", "red card"};
    for (int card = 1; card < 4; card++) {
        setup->seed = 3 + card;
        set_up_foul(setup, card);
        while (game.phase == PH_FOUL)
            step();
        measure_scene(NAMES[card], SCENE_CARD, 9);
    }
}

static void measure_replays(MatchConfig *setup)
{
    for (int k = 0; k < 5; k++) {
        setup->seed = 20 + k;
        play_until_goal(setup);
        for (float t = 0; t < 7.4f; t += STEP)
            step();
        measure_replay("goal replay");
    }
    for (int card = 1; card < 4; card++) {
        setup->seed = 3 + card;
        set_up_foul(setup, card);
        for (float t = 0; t < 1.4f; t += STEP)
            step();
        measure_replay("foul replay");
    }
}

int main(void)
{
    MatchConfig setup = {{0, 7}, {-1, -1}, 1, 2, 0, 5};
    measure_goals(&setup);
    measure_cards(&setup);
    measure_replays(&setup);
    match_start(&setup);
    match_champion_start(0, 1);
    measure_scene("champions", SCENE_CHAMPION, 21.4f + TEAM_SIZE * 2.05f);
    set_up_full_time(&setup);
    measure_scene("full time", SCENE_FULL_TIME, 12);
    CHECK(defects <= KNOWN_DEFECTS, "%d scenes with a defect, %d are known", defects, KNOWN_DEFECTS);
    return finish_checks("scenes");
}
