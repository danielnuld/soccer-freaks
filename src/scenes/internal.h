/* internal.h: what the scenes share. The public part is ../scenes.h. */
#ifndef SCENES_INTERNAL_H
#define SCENES_INTERNAL_H
#include "../scenes.h"
#include "../sim/vec.h"
#include "../teams.h"

#define HIP_HEIGHT .95f

typedef struct {
    Vec3 eye, target;
    float fov;
} View;

typedef struct {
    int kind;
    int subject; /* player the scene is about */
    float t, dt; /* seconds since the scene started; length of this frame */
    int shot;    /* the one on screen, -1 before the first */
    int has_cut;
    View view;
    float heading; /* from the subject to the camera, radians; each shot keeps its own */
    float aside;   /* added to it, or which side to stand on: 1 or -1 */
} Scene;
extern Scene scene;

/* ---- bodies ---- */

/* On the axis of a bone, at that height of the resting body. */
Vec3 bone_axis_point(const Mat4 *bone, float height);
Vec3 hips(int i);
Vec3 face(int i);
float chest_heading(int i);
float flat_length(Vec3 a);
/* How much the other bodies cover the line from eye to target: 0 nothing. */
float covering(Vec3 eye, Vec3 target, int subject);

/* ---- placing the camera ---- */

/* At that distance from the subject and height above the grass, without leaving the pitch or going into a goal. */
Vec3 around(Vec3 subject, float heading, float distance, float height);
/* How far the edges of the pitch pushed the result of around(). */
float pushed_in(Vec3 eye, Vec3 subject, float heading, float distance);
/* The heading with the fewest bodies in between, near the wanted one. */
float clearest_heading(int subject, float wanted, float distance);
/* With the shot under way: if somebody gets in between, turns little by little until the view is clear. */
float keep_clear(int subject, float heading, float distance);
/* Steps aside from whoever is right in front of the lens. */
void step_away(Vec3 *eye);
/* Puts the camera there. follow: how fast it gets to the place, 0 at once. A new shot always cuts. */
void show(int shot, Vec3 eye, Vec3 target, float fov, float follow);

/* ---- one function per scene: t in seconds; return 0 when it is over ---- */

int walkout_scene(float t);
int goal_scene(float t);
int card_scene(float t);
int full_time_scene(float t);
int replay_scene(float t);
int champion_scene(float t);

void goal_scene_start(void);
void replay_scene_start(void);
/* Another turn around the scorer when somebody crosses, on top of what goal_scene decides. */
void circle_scorer(Vec3 *eye);
#endif
