/* One player posed by hand, outside any match: menus, gallery and intro. */
#ifndef SHOWCASE_H
#define SHOWCASE_H
#include "core.h"

/* Puts actor i in a clip at second t. A negative clip is the run. */
void showcase_pose(int i, int clip, float t, float x, float z, float yaw);
/* Actor 0 standing tall. which: 0..2, one stance per player. */
void showcase_proud(int which, float t, float yaw);
/* Moves the actor so its hips are over its own position: some clips travel. */
void showcase_center(int i);
Mat4 *showcase_bones(int i);
float showcase_clip_length(int clip);
#endif
