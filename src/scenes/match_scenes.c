/* match_scenes.c: the walkout, the cards and the end of the match. */
#include "internal.h"
#include <math.h>

/* ---- walkout ---- */

/* Comes down over the stadium until it is in front of the players. */
static void show_flight(float t)
{
    const float LENGTH = 3.4f;
    Vec3 middle        = vec3(0, 1, 0);
    for (int i = 0; i < PLAYERS; i++) {
        Vec3 p = hips(i);
        middle.x += p.x / PLAYERS;
        middle.z += p.z / PLAYERS;
    }
    float u = t / LENGTH, s = u * u * (3 - 2 * u);
    float heading = lerp(-2.62f, -1.75f, s), away = lerp(12.5f, 7.6f, s);
    show(0, vec3(middle.x + sinf(heading) * away, lerp(3.6f, 1.4f, s), middle.z + cosf(heading) * away),
         vec3(middle.x, lerp(.9f, 1.2f, s), middle.z), .62f, 0);
}

/* The flight, a ride along the line of players, and the captains with the referee. */
int walkout_scene(float t)
{
    enum { FLIGHT, LINE, CAPTAINS };
    if (t < 3.4f) {
        show_flight(t);
        return 1;
    }
    if (t >= 8.5f) return 0;
    Vec3 captain_a = hips(0), captain_b = hips(TEAM_SIZE);
    int has_referee = match_player(PLAYERS)->active;
    Vec3 centre     = has_referee ? hips(PLAYERS) : lerp3(captain_b, captain_a, .5f);
    float heading   = chest_heading(has_referee ? PLAYERS : 0);
    if (t < 6.5f) {
        const float HALF_LINE = TEAM_SIZE * 1.05f + .65f;
        Vec3 line             = vec3(captain_a.x - captain_b.x, 0, captain_a.z - captain_b.z);
        float l               = flat_length(line) + .001f;
        line.x /= l;
        line.z /= l;
        float x = sinf(heading), z = cosf(heading), k = lerp(HALF_LINE, -HALF_LINE, (t - 3.4f) / 3.1f);
        Vec3 p = vec3(centre.x + line.x * k, 1.42f, centre.z + line.z * k);
        show(LINE, vec3(p.x + x * 3.1f + line.x * 1.5f, 1.35f, p.z + z * 3.1f + line.z * 1.5f), p, .62f, 9);
        return 1;
    }
    float u = (t - 6.5f) / 2;
    if (scene.shot != CAPTAINS) scene.heading = heading;
    show(CAPTAINS, around(centre, scene.heading + lerp(.28f, .12f, u), lerp(4.1f, 3.3f, u), lerp(.75f, .95f, u)),
         vec3(centre.x, 1.30f, centre.z), .60f, 0);
    return 1;
}

/* ---- cards ---- */

/* From the player to the referee, and square to it on the clearer side. */
typedef struct {
    Vec3 referee, player, ahead, side;
    float face_y; /* height of the player's face */
} CardStage;

static void choose_card_side(Vec3 referee, Vec3 player)
{
    float x = referee.x - player.x, z = referee.z - player.z, l = sqrtf(x * x + z * z) + .001f;
    scene.heading = atan2f(x / l, z / l);
    Vec3 one = around(player, scene.heading + 2.3f, 2, 1), other = around(player, scene.heading - 2.3f, 2, 1);
    scene.aside = covering(other, referee, PLAYERS) + .1f < covering(one, referee, PLAYERS) ? -1 : 1;
}

/* Low, looking up at the referee with the card in the air; the face of who is sent off; and his way out. */
static int show_red_card(const CardStage *stage, float t)
{
    enum { REFEREE, FACE, WAY_OUT };
    Vec3 r = stage->referee, p = stage->player, d = stage->ahead, s = stage->side;
    if (t < 2.5f) {
        float u = smoothstep(.5f, 2.5f, t), back = lerp(2.5f, 1.7f, u);
        show(REFEREE, vec3(r.x - d.x * back + s.x * 1.35f, lerp(1.05f, .75f, u), r.z - d.z * back + s.z * 1.35f),
             vec3(r.x, lerp(1.45f, 1.75f, u), r.z), lerp(.68f, .60f, u), 0);
    } else if (t < 4.1f) {
        float u = smoothstep(2.5f, 4.1f, t), front = lerp(1.7f, 1.35f, u);
        show(FACE, vec3(p.x + d.x * front + s.x * .8f, 1.45f, p.z + d.z * front + s.z * .8f),
             vec3(p.x, stage->face_y - .12f, p.z), .60f, 8);
    } else {
        float u = smoothstep(4.1f, 7.6f, t), front = lerp(2.3f, 3.1f, u), aside = lerp(1.6f, 2.2f, u);
        Vec3 between = lerp3(r, p, .45f);
        if (scene.shot != WAY_OUT) scene.view.target = vec3(p.x, 1.2f, p.z); /* starts on the player */
        show(WAY_OUT, vec3(r.x + d.x * front + s.x * aside, lerp(1.35f, 2.3f, u), r.z + d.z * front + s.z * aside),
             vec3(between.x, 1.15f, between.z), .66f, 6);
    }
    step_away(&scene.view.eye);
    return t < 7.6f;
}

/* The referee from one side of the player, so that his arms cover nothing, and the reaction. */
static int show_yellow_card(const CardStage *stage, float t)
{
    enum { REFEREE, FACE };
    Vec3 r = stage->referee, p = stage->player, d = stage->ahead, s = stage->side;
    if (t < 2.0f) {
        float u = smoothstep(0, 2, t), k = lerp(.62f, .45f, u);
        show(REFEREE, vec3(lerp(p.x, r.x, k) + s.x * 2.35f, 1.15f, lerp(p.z, r.z, k) + s.z * 2.35f),
             vec3(r.x, 1.66f, r.z), .66f, 0);
    } else {
        float u = smoothstep(2, 3.6f, t);
        show(FACE, vec3(r.x + d.x * .1f + s.x * 1.15f, 1.52f, r.z + d.z * .1f + s.z * 1.15f),
             vec3(p.x, lerp(1.3f, stage->face_y - .1f, .7f), p.z), lerp(.62f, .52f, u), 0);
    }
    return t < 3.6f;
}

int card_scene(float t)
{
    static int is_red;
    CardStage stage = {.referee = hips(PLAYERS), .player = hips(scene.subject)};
    if (scene.shot < 0) {
        choose_card_side(stage.referee, stage.player);
        is_red = match_state()->card > 1;
    }
    stage.ahead  = vec3(sinf(scene.heading), 0, cosf(scene.heading));
    stage.side   = vec3(stage.ahead.z * scene.aside, 0, -stage.ahead.x * scene.aside);
    stage.face_y = face(scene.subject).y;
    return is_red ? show_red_card(&stage, t) : show_yellow_card(&stage, t);
}

/* ---- full time ---- */

int full_time_scene(float t)
{
    enum { ARRIVAL, PORTRAIT, FAREWELL };
    int winner = scene.subject;
    Vec3 p     = hips(winner);
    if (t < 4) {
        float u = smoothstep(0, 4, t);
        if (scene.shot != ARRIVAL) scene.heading = chest_heading(winner) + 1.5f;
        show(ARRIVAL, around(p, scene.heading - 1.2f * u, lerp(8.5f, 4.6f, u), lerp(3.8f, 1.5f, u)),
             vec3(p.x, 1.1f, p.z), .66f, 0);
    } else if (t < 8) {
        float u = (t - 4) / 4;
        if (scene.shot != PORTRAIT) scene.heading = clearest_heading(winner, chest_heading(winner), 3);
        show(PORTRAIT, around(p, scene.heading + .25f - .4f * u, lerp(3.3f, 2.7f, u), .85f),
             vec3(p.x, lerp(1.2f, face(winner).y - .25f, .7f), p.z), .60f, 6);
    } else {
        float u = smoothstep(8, 12, t);
        if (scene.shot != FAREWELL) scene.heading = chest_heading(winner) - .4f;
        show(FAREWELL, around(p, scene.heading + .9f * u, lerp(5, 9.5f, u), lerp(1.8f, 4.6f, u)),
             vec3(p.x, lerp(1.1f, 1.6f, u), p.z), lerp(.66f, .74f, u), 0);
    }
    step_away(&scene.view.eye);
    return t < 12;
}
