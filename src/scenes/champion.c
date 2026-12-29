/* champion.c: the ceremony. It follows the acts of the match: the hug 0-10 s, the medals and then the cup. When the
   final is lost, the captain, somebody who consoles him and the crowd that applauds. */
#include "internal.h"
#include <math.h>

enum { ACT_HUG, ACT_MEDALS, ACT_CUP };

#define PODIUM_X_CENTRE 9.f
#define PODIUM_Z        32.f
#define MEDALS_START    10.f  /* seconds of ceremony */
#define MEDAL_TIME      2.05f /* seconds each one takes */

/* side: whose crowd it is. */
static void show_crowd(int shot, float u, int side)
{
    float s = side ? 1 : -1;
    show(shot, vec3(lerp(-7, 1, u), 4.2f, 32 + s * 12), vec3(lerp(-3, 4, u), 5.6f, 32 + s * 45), lerp(.62f, .54f, u),
         0);
}

static int defeat(float t, int captain)
{
    enum { ALONE, CONSOLED, CROWD };
    Vec3 p = hips(captain);
    if (t < 4.2f) {
        float u = smoothstep(0, 4.2f, t);
        if (scene.shot != ALONE) scene.heading = chest_heading(captain);
        show(ALONE, around(p, scene.heading + lerp(.9f, .3f, u), lerp(9, 3.8f, u), lerp(3.4f, 1.3f, u)),
             vec3(p.x, 1.15f, p.z), .62f, 0);
    } else if (t < 9) {
        float u = (t - 4.2f) / 4.8f;
        if (scene.shot != CONSOLED) scene.heading = clearest_heading(captain, chest_heading(captain) + .7f, 3.2f);
        show(CONSOLED, around(p, scene.heading + .25f * u, lerp(3.4f, 2.8f, u), 1.35f), vec3(p.x, 1.22f, p.z), .60f, 4);
    } else {
        show_crowd(CROWD, (t - 9) / 2.6f, captain / TEAM_SIZE);
    }
    return t < 11.5f;
}

/* ---- hug ---- */

enum { HUG_WIDE, HUG_COACH, HUG_CLOSE, HUG_CROWD };

/* The coach walks in towards the hug; the camera is beside his way. */
static void show_coach(Vec3 hug)
{
    Vec3 coach = hips(PLAYERS), way = vec3(hug.x - coach.x, 0, hug.z - coach.z);
    float l = flat_length(way) + .01f;
    way.x /= l;
    way.z /= l;
    float ahead = minf(l * .72f, 4.4f);
    show(HUG_COACH, vec3(coach.x + way.x * ahead - way.z * 1.5f, 1.15f, coach.z + way.z * ahead + way.x * 1.5f),
         vec3(coach.x, 1.25f, coach.z), .62f, 9);
}

static void hug(float t, int side)
{
    Vec3 middle = vec3(0, 1.15f, PODIUM_Z);
    if (t < 3.2f) {
        float u = smoothstep(0, 3.2f, t);
        show(HUG_WIDE, around(middle, -1.9f + .8f * u, lerp(5.4f, 3.6f, u), lerp(2.6f, 1.35f, u)), middle, .62f, 0);
    } else if (t < 6.1f) {
        show_coach(middle);
    } else if (t < 8.4f) {
        float u = (t - 6.1f) / 2.3f;
        show(HUG_CLOSE, around(middle, .4f + .8f * u, 3.7f, 1.05f), vec3(0, 1.3f, PODIUM_Z), .66f, 0);
    } else {
        show_crowd(HUG_CROWD, (t - 8.4f) / 1.6f, side);
    }
}

/* ---- medals ---- */

enum {
    MEDALS_FIRST = 4,
    MEDALS_CROWD,
    MEDALS_MIDDLE,
    MEDALS_LAST,
    CUP_CLOSE,
    CUP_BEHIND,
    CUP_CROWD,
    CUP_WIDE,
    MEDALS_WIDE
};

/* Place on the podium the camera looks at. Between the first two it slides. */
static float medal_place(float t)
{
    if (t >= 6.2f) return minf((int)(t / MEDAL_TIME), TEAM_SIZE - 1);
    if (t < 1.6f) return 0;
    return t < 2.4f ? smoothstep(1.6f, 2.4f, t) : 1;
}

/* From the side: the face of who gets the medal and the hands of the coach, without his back in the way. */
static void show_medal(float t)
{
    float z = PODIUM_Z + PODIUM_X(medal_place(t));
    int shot;
    float away;
    if (t < 4.1f) {
        shot = MEDALS_FIRST;
        away = lerp(3.05f, 2.75f, smoothstep(0, 4.1f, t));
    } else if (t < 8.2f) {
        shot = MEDALS_MIDDLE;
        away = lerp(3, 2.8f, (t - 6.2f) / 2);
    } else { /* any farther, the ones who already have theirs get in the way */
        shot = MEDALS_LAST;
        away = lerp(2.75f, 2.9f, smoothstep(8.2f, TEAM_SIZE * MEDAL_TIME, t));
    }
    show(shot, vec3(PODIUM_X_CENTRE - .33f - away * .20f, 1.50f + away * .27f, z + away * .98f),
         vec3(PODIUM_X_CENTRE - .33f, 1.45f, z), .72f, 0);
}

static void medals(float t, int side)
{
    if (t < 2.35f) { /* they are still finding their places, and from close by they cover each other */
        float u = t / 2.35f;
        show(MEDALS_WIDE,
             vec3(PODIUM_X_CENTRE - lerp(7.4f, 6.2f, u), lerp(3.1f, 2.5f, u), PODIUM_Z + lerp(-1.2f, .2f, u)),
             vec3(PODIUM_X_CENTRE, 1.25f, PODIUM_Z + lerp(1.7f, 2.3f, u)), .66f, 0);
    } else if (t >= 4.1f && t < 6.2f) {
        show_crowd(MEDALS_CROWD, (t - 4.1f) / 2.1f, side);
    } else {
        show_medal(t);
    }
}

/* ---- cup ---- */

static int cup(float t, int captain)
{
    Vec3 p = hips(captain);
    if (t < 3.4f) {
        float u = smoothstep(0, 3.4f, t);
        show(CUP_CLOSE,
             vec3(PODIUM_X_CENTRE - lerp(3.3f, 4.1f, u), lerp(1.45f, 1.05f, u), PODIUM_Z + lerp(1.3f, .5f, u)),
             vec3(p.x, lerp(1.75f, 2.0f, u), PODIUM_Z), .68f, 0);
    } else if (t < 5.8f) {
        float u = (t - 3.4f) / 2.4f;
        show(CUP_BEHIND, around(p, -1.5708f + lerp(.75f, -.35f, u), 4.8f, 2.7f), vec3(p.x, 1.95f, PODIUM_Z), .66f, 0);
    } else if (t < 7.4f) {
        show_crowd(CUP_CROWD, (t - 5.8f) / 1.6f, captain / TEAM_SIZE);
    } else {
        float u = smoothstep(7.4f, 11, t);
        show(CUP_WIDE, vec3(PODIUM_X_CENTRE - lerp(5.2f, 9, u), lerp(1.2f, 1.8f, u), PODIUM_Z + lerp(-.8f, .7f, u)),
             vec3(PODIUM_X_CENTRE, lerp(1.8f, 1.7f, u), PODIUM_Z + .7f * u), .62f, 0);
    }
    return t < 11;
}

int champion_scene(float t)
{
    const MatchState *state = match_state();
    int captain = state->lead, side = captain / TEAM_SIZE;
    t = state->phaseTime; /* skipping an act moves it */
    switch (match_champion_act()) {
    case ACT_HUG:
        hug(t, side);
        return 1;
    case ACT_MEDALS:
        medals(t - MEDALS_START, side);
        return 1;
    case ACT_CUP:
        return cup(t - (MEDALS_START + .35f + TEAM_SIZE * MEDAL_TIME), captain);
    default:
        return defeat(t, captain);
    }
}
