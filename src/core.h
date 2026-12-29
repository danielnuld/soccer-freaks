/* Types and dimensions shared by the simulation and everything that draws it: vectors, bones, ball, animated body. */
#ifndef CORE_H
#define CORE_H

#include <freak/types.h>

typedef FkVec3 Vec3;
typedef FkMat4 Mat4;

enum {
    BONE_PELVIS,
    BONE_CHEST,
    BONE_HEAD,
    BONE_UPPER_ARM_L,
    BONE_FOREARM_L,
    BONE_HAND_L,
    BONE_UPPER_ARM_R,
    BONE_FOREARM_R,
    BONE_HAND_R,
    BONE_THIGH_L,
    BONE_SHIN_L,
    BONE_FOOT_L,
    BONE_THIGH_R,
    BONE_SHIN_R,
    BONE_FOOT_R,
    BONES
};

enum { MAX_ACTORS = 6 };

/* Metres. The goal is measured between the inner faces of the posts. */
#define BALL_RADIUS     .11f
#define GOAL_HALF_WIDTH 3.66f
#define GOAL_HEIGHT     2.44f
#define POST_RADIUS     .06f

/* The net is one panel for the roof and the back, and two for the sides. */
enum {
    NET_COLUMNS      = 26,
    NET_ROWS         = 15,
    NET_SIDE_COLUMNS = 7,
    NET_SIDE_ROWS    = 9,
    NET_POINTS       = NET_COLUMNS * NET_ROWS + 2 * NET_SIDE_COLUMNS * NET_SIDE_ROWS
};

typedef struct {
    Vec3 p, v, w; /* position, velocity and spin (rad/s) */
    float rot[9]; /* by columns */
    float phase;  /* how far along the wobble of a shot without spin is */
} Ball;

/* match_digest() reads whole actors byte by byte: changing this layout changes every recorded digest. */
typedef struct {
    int active, kind, clip, noCollide;
    float t, speed; /* seconds in the clip, metres per second */
    Vec3 pos;
    float yaw, stride; /* stride: metres into the running cycle */
    Mat4 bones[BONES];
    Vec3 capsules[BONES][2], capsulesPrev[BONES][2]; /* ends of the collision capsules, now and one frame ago */
    float pose[52], from[52], blend, gesture, tilt;  /* from: pose the clip started in; blend: seconds to leave it */
    int which;
    int ik;
    Vec3 ikLeft, ikRight; /* where the hands go, in the world */
    float ikWeight;
} Actor;

enum { SHOT_POWER, SHOT_PLACED, SHOT_DIPPING, SHOT_KNUCKLE, SHOT_CHIP, SHOT_OUTSIDE, SHOT_LOW, SHOT_KINDS };

/* Events for effects and sound, one bit each. match.h has the rest. */
enum {
    EV_KICK   = 1,
    EV_POST   = 2,
    EV_NET    = 4,
    EV_HAND   = 8,
    EV_BODY   = 16,
    EV_CATCH  = 32,
    EV_GOAL   = 64,
    EV_OUT    = 256,
    EV_BOUNCE = 512
};
#endif
