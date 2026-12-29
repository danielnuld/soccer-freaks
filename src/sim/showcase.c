/* One player posed by hand, outside any match. */
#include "../showcase.h"
#include "internal.h"

static const float RUN_SPEED = 3.5f; /* metres per second */

void showcase_pose(int i, int clip, float t, float x, float z, float yaw)
{
    Actor *actor    = &player[i];
    actor->active   = 1;
    actor->pos      = vec3(x, 0, z);
    actor->yaw      = yaw;
    actor->ikWeight = 0;
    if (clip < 0)
        run_pose(t * RUN_SPEED, RUN_SPEED, actor->pose);
    else
        clip_pose(clip, t, actor->pose);
    skeleton_build(actor);
}

void showcase_proud(int which, float t, float yaw)
{
    showcase_pose(0, CLIP_PROUD1 + which, t, 0, 0, yaw);
}

void showcase_center(int i)
{
    Actor *actor = &player[i];
    Vec3 hips    = yaw_to_world(vec3(actor->pose[P_HX], 0, actor->pose[P_HZ]), actor->yaw);
    actor->pos.x -= hips.x;
    actor->pos.z -= hips.z;
    skeleton_build(actor);
}

Mat4 *showcase_bones(int i)
{
    return player[i].bones;
}

float showcase_clip_length(int clip)
{
    return clip < 0 ? 0 : clip_length(clip);
}
