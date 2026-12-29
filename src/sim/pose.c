/* Animation clips, limb solving and collision capsules. */
#include "internal.h"

/* ---- clips ---- */

/* Keeps a curve from going past its keys: a tangent has the sign of the rise and at most 2.6 times its size. */
static float limit_tangent(float tangent, float rise)
{
    return rise == 0 ? 0 : clampf(tangent / rise, 0, 2.6f) * rise;
}

/* Cubic through the keys around t. The first and last keys of a loop take their neighbours from the other end. */
void clip_pose(int c, float t, float *pose)
{
    const Clip *clip    = &CLIPS[c];
    const PoseKey *keys = clip->k;
    const int count     = clip->n;
    const float end     = keys[count - 1].t;
    if (clip->loops)
        t -= end * (int)(t / end);
    else
        t = clampf(t, 0, end);

    int i = 0;
    while (i < count - 2 && t >= keys[i + 1].t)
        i++;
    const PoseKey *from = &keys[i], *to = &keys[i + 1];
    const PoseKey *before = from, *after = to;
    float beforeTime = from->t, afterTime = to->t;
    if (i > 0) {
        before     = from - 1;
        beforeTime = before->t;
    } else if (clip->loops) {
        before     = &keys[count - 2];
        beforeTime = before->t - end;
    }
    if (i < count - 2) {
        after     = to + 1;
        afterTime = after->t;
    } else if (clip->loops) {
        after     = &keys[1];
        afterTime = after->t + end;
    }

    float span = to->t - from->t, u = (t - from->t) / span;
    float u2 = u * u, u3 = u2 * u;
    for (int k = 0; k < POSE_FIELDS; k++) {
        float p = from->p[k], q = to->p[k], rise = q - p;
        float leaving  = (q - before->p[k]) / maxf(to->t - beforeTime, .01f) * span;
        float arriving = (after->p[k] - p) / maxf(afterTime - from->t, .01f) * span;
        leaving        = limit_tangent(leaving, rise);
        arriving       = limit_tangent(arriving, rise);
        pose[k] =
            (2 * u3 - 3 * u2 + 1) * p + (u3 - 2 * u2 + u) * leaving + (3 * u2 - 2 * u3) * q + (u3 - u2) * arriving;
    }
}

float clip_length(int c)
{
    return CLIPS[c].k[CLIPS[c].n - 1].t;
}

/* The cycle advances with the distance covered, so the foot on the ground does not slide. */
void run_pose(float distance, float speed, float *pose)
{
    float cycle   = distance / STRIDE_LENGTH;
    float running = clampf(speed / 3.f, 0, 1);
    cycle -= (int)cycle;
    if (cycle < 0) cycle += 1;
    clip_pose(CLIP_RUN, cycle * clip_length(CLIP_RUN), pose);
    if (running >= 1) return;
    float idle[POSE_FIELDS];
    clip_pose(CLIP_IDLE, distance, idle);
    for (int i = 0; i < POSE_FIELDS; i++)
        pose[i] = lerp(idle[i], pose[i], running);
}

static void swap_scaled(float *a, float *b, float sign)
{
    float old = *a;
    *a        = sign * *b;
    *b        = sign * old;
}

/* Swaps left and right. */
void pose_mirror(float *pose)
{
    /* Points: the right one follows the left one, and x changes sign. */
    static const int POINTS[] = {P_LHX, P_LFX, P_LKX, P_LEX};
    static const struct {
        int left, right, sign;
    } ANGLES[]                 = {{P_LFP, P_RFP, 1}, {P_LFW, P_RFW, -1}, {P_LFR, P_RFR, -1}};
    static const int CENTRAL[] = {P_X, P_ROLL, P_YAW, P_HX, P_PTW, P_TW, P_LEAN, P_NY, P_NR, P_HR};
    for (int i = 0; i < 4; i++)
        for (int axis = 0; axis < 3; axis++) {
            float *left = pose + POINTS[i] + axis;
            swap_scaled(left, left + 3, axis ? 1 : -1);
        }
    for (int i = 0; i < 3; i++)
        swap_scaled(pose + ANGLES[i].left, pose + ANGLES[i].right, ANGLES[i].sign);
    for (int i = 0; i < 10; i++)
        pose[CENTRAL[i]] = -pose[CENTRAL[i]];
}

/* ---- skeleton ---- */

/* Measured on the model standing with its arms at 40 degrees. */
const Capsule CAPSULES[CAPSULE_COUNT] = {{{0, .95f, 0}, {0, 1.36f, 0}, .155f, .32f, BONE_CHEST},
                                         {{0, 1.68f, .01f}, {0, 1.72f, .01f}, .135f, .62f, BONE_HEAD},
                                         {{.20f, 1.43f, 0}, {.38f, 1.2155f, 0}, .052f, .35f, BONE_UPPER_ARM_L},
                                         {{.38f, 1.2155f, 0}, {.5407f, 1.024f, 0}, .046f, .35f, BONE_FOREARM_L},
                                         {{.55f, 1.012f, .01f}, {.60f, .953f, .02f}, .062f, .30f, BONE_HAND_L},
                                         {{-.20f, 1.43f, 0}, {-.38f, 1.2155f, 0}, .052f, .35f, BONE_UPPER_ARM_R},
                                         {{-.38f, 1.2155f, 0}, {-.5407f, 1.024f, 0}, .046f, .35f, BONE_FOREARM_R},
                                         {{-.55f, 1.012f, .01f}, {-.60f, .953f, .02f}, .062f, .30f, BONE_HAND_R},
                                         {{.10f, .90f, 0}, {.10f, .48f, 0}, .080f, .42f, BONE_THIGH_L},
                                         {{.10f, .48f, 0}, {.10f, .08f, 0}, .058f, .46f, BONE_SHIN_L},
                                         {{.10f, .055f, -.02f}, {.10f, .05f, .15f}, .052f, .5f, BONE_FOOT_L},
                                         {{-.10f, .90f, 0}, {-.10f, .48f, 0}, .080f, .42f, BONE_THIGH_R},
                                         {{-.10f, .48f, 0}, {-.10f, .08f, 0}, .058f, .46f, BONE_SHIN_R},
                                         {{-.10f, .055f, -.02f}, {-.10f, .05f, .15f}, .052f, .5f, BONE_FOOT_R}};

/* An arm or a leg of the model as it was built: where it starts, where it points and which way it bends. */
typedef struct {
    Vec3 joint, along, bend;
    float upper, lower; /* lengths */
    int bone;           /* the upper one; the lower one and the hand or foot follow it */
} Limb;

static const Limb ARMS[2] = {{{.20f, 1.43f, 0}, {.6428f, -.7660f, 0}, {0, 0, -1}, .28f, .25f, BONE_UPPER_ARM_L},
                             {{-.20f, 1.43f, 0}, {-.6428f, -.7660f, 0}, {0, 0, -1}, .28f, .25f, BONE_UPPER_ARM_R}};
static const Limb LEGS[2] = {{{.10f, .90f, 0}, {0, -1, 0}, {0, 0, 1}, .42f, .40f, BONE_THIGH_L},
                             {{-.10f, .90f, 0}, {0, -1, 0}, {0, 0, 1}, .42f, .40f, BONE_THIGH_R}};

/* Where the pose keeps the numbers of each side. Hand, elbow, foot and knee are three in a row. */
static const struct {
    int hand, elbow, foot, knee, footPitch, footYaw, footRoll;
} FIELDS[2] = {{P_LHX, P_LEX, P_LFX, P_LKX, P_LFP, P_LFW, P_LFR}, {P_RHX, P_REX, P_RFX, P_RKX, P_RFP, P_RFW, P_RFR}};

static Vec3 vec3_from(const float *p)
{
    return vec3(p[0], p[1], p[2]);
}

/* Takes a bone from where the model has it (joint, along, bend) to where the frame wants it. */
static Mat4 bone_matrix(Vec3 joint0, Vec3 along0, Vec3 bend0, Vec3 joint, Vec3 along, Vec3 bend)
{
    Vec3 side0 = cross(along0, bend0), side = cross(along, bend);
    Vec3 x = add(add(scale(along, along0.x), scale(bend, bend0.x)), scale(side, side0.x));
    Vec3 y = add(add(scale(along, along0.y), scale(bend, bend0.y)), scale(side, side0.y));
    Vec3 z = add(add(scale(along, along0.z), scale(bend, bend0.z)), scale(side, side0.z));
    Mat4 m = mat_axes(x, y, z, vec3(0, 0, 0));
    mat_pin(&m, joint0, joint);
    return m;
}

/* The part of v that is square to the unit vector n, with length 1. */
static Vec3 square_to(Vec3 v, Vec3 n)
{
    return normalize(sub(v, scale(n, dot(v, n))));
}

/* Two bones from start to end that bend towards pole. An end out of reach is brought closer. */
static void limb_solve(Mat4 *bones, const Limb *limb, Vec3 start, Vec3 *end, Vec3 pole)
{
    const float upper = limb->upper, lower = limb->lower;
    const float longest = upper + lower - .004f;
    Vec3 reach          = sub(*end, start);
    Vec3 n              = normalize(reach);
    float distance      = length(reach);
    if (distance > longest) {
        distance = longest;
        *end     = add(start, scale(n, distance));
    }
    distance    = maxf(distance, .12f);
    Vec3 bend   = square_to(pole, n);
    float x     = (upper * upper - lower * lower + distance * distance) / (2 * distance);
    float y     = root(maxf(0, upper * upper - x * x));
    Vec3 middle = add(start, add(scale(n, x), scale(bend, y)));

    Vec3 upperAlong = normalize(sub(middle, start));
    Vec3 lowerAlong = normalize(sub(*end, middle));
    Vec3 lowerJoint = add(limb->joint, scale(limb->along, upper));
    bones[limb->bone] =
        bone_matrix(limb->joint, limb->along, limb->bend, start, upperAlong, square_to(bend, upperAlong));
    bones[limb->bone + 1] =
        bone_matrix(lowerJoint, limb->along, limb->bend, middle, lowerAlong, square_to(bend, lowerAlong));
}

static void arm_build(Actor *actor, int side)
{
    const Limb *arm    = &ARMS[side];
    const Mat4 *chest  = &actor->bones[BONE_CHEST];
    const float *hand  = actor->pose + FIELDS[side].hand;
    const float *elbow = actor->pose + FIELDS[side].elbow;
    const float sign   = side ? -1 : 1;
    Vec3 target        = mat_point(chest, vec3_from(hand));
    if (actor->ikWeight > 0) target = lerp3(target, side ? actor->ikRight : actor->ikLeft, actor->ikWeight);

    /* Without a captured elbow it points down and out, and less down with the hand up. */
    float raised = smoothstep(1.3f, 1.65f, hand[1]);
    Vec3 pole    = mat_dir(chest, vec3(sign * .75f, -.55f + .5f * raised, -.75f));
    pole         = lerp3(pole, mat_dir(chest, vec3_from(elbow)), actor->pose[P_FA]);
    limb_solve(actor->bones, arm, mat_point(chest, arm->joint), &target, pole);
    actor->bones[arm->bone + 2] = actor->bones[arm->bone + 1];
}

/* The foot looks ahead with the sole on the grass, and hangs from the shin as it goes up. */
static Mat4 foot_axes(const Actor *actor, int side, const Mat4 *body, const Mat4 *shin)
{
    const float *pose    = actor->pose;
    const float captured = pose[P_FA];
    const float yaw = pose[FIELDS[side].footYaw], pitch = pose[FIELDS[side].footPitch];
    const Vec3 up = vec3(0, 1, 0), ahead = vec3(sine(yaw), 0, cosine(yaw));
    float hanging = smoothstep(.14f, .42f, pose[FIELDS[side].foot + 1]);
    Vec3 y        = normalize(lerp3(mat_dir(body, up), mat_dir(shin, up), hanging));
    Vec3 z        = square_to(lerp3(mat_dir(body, ahead), mat_dir(shin, ahead), hanging), y);
    float c = cosine(pitch), s = sine(pitch);
    Vec3 toe = sub(scale(z, c), scale(y, s)), instep = add(scale(y, c), scale(z, s));
    if (captured > 0) {
        const Vec3 origin = vec3(0, 0, 0);
        Mat4 turn         = mat_turn(origin, pitch, yaw, pose[FIELDS[side].footRoll], origin);
        toe               = normalize(lerp3(toe, mat_dir(shin, mat_dir(&turn, vec3(0, 0, 1))), captured));
        instep            = square_to(lerp3(instep, mat_dir(shin, mat_dir(&turn, up)), captured), toe);
    }
    return mat_axes(cross(instep, toe), instep, toe, vec3(0, 0, 0));
}

static void leg_build(Actor *actor, int side, const Mat4 *body)
{
    const Limb *leg    = &LEGS[side];
    const Mat4 *pelvis = &actor->bones[BONE_PELVIS];
    const float *pose  = actor->pose;
    const float sign   = side ? -1 : 1;
    Vec3 ankle         = mat_point(body, vec3_from(pose + FIELDS[side].foot));
    Vec3 pole          = lerp3(mat_dir(pelvis, vec3(sign * .18f + .5f * sine(pose[FIELDS[side].footYaw]), 0, 1)),
                               mat_dir(pelvis, vec3_from(pose + FIELDS[side].knee)), pose[P_FA]);
    limb_solve(actor->bones, leg, mat_point(pelvis, leg->joint), &ankle, pole);

    Mat4 foot = foot_axes(actor, side, body, &actor->bones[leg->bone + 1]);
    mat_pin(&foot, vec3(sign * .10f, .08f, 0), ankle);
    actor->bones[leg->bone + 2] = foot;
}

/* Fills the bone matrices and the capsules from the pose. */
void skeleton_build(Actor *actor)
{
    const float *p    = actor->pose;
    const Vec3 origin = vec3(0, 0, 0), pivot = vec3(0, PIVOT_HEIGHT, 0);
    Mat4 *h   = actor->bones;
    Mat4 body = mat_turn(origin, 0, actor->yaw + p[P_YAW], 0, actor->pos);
    Mat4 turn = mat_turn(pivot, p[P_PITCH], 0, p[P_ROLL], vec3(p[P_X], p[P_Y], p[P_Z]));
    body      = mat_mul(&body, &turn);

    turn           = mat_turn(pivot, p[P_HP], p[P_PTW], p[P_HR], vec3(p[P_HX], p[P_HY], p[P_HZ]));
    h[BONE_PELVIS] = mat_mul(&body, &turn);
    turn           = mat_turn(vec3(0, 1.05f, 0), p[P_BEND], p[P_TW], p[P_LEAN], origin);
    h[BONE_CHEST]  = mat_mul(&h[BONE_PELVIS], &turn);
    turn           = mat_turn(vec3(0, 1.52f, 0), p[P_NP], p[P_NY], p[P_NR], origin);
    h[BONE_HEAD]   = mat_mul(&h[BONE_CHEST], &turn);
    for (int side = 0; side < 2; side++) {
        arm_build(actor, side);
        leg_build(actor, side, &body);
    }
    for (int i = 0; i < CAPSULE_COUNT; i++) {
        actor->capsules[i][0] = mat_point(&h[CAPSULES[i].bone], CAPSULES[i].a);
        actor->capsules[i][1] = mat_point(&h[CAPSULES[i].bone], CAPSULES[i].b);
    }
}

/* ---- placing ---- */

Vec3 actor_ground_point(const Actor *actor, float x, float z)
{
    float c = cosine(actor->yaw), s = sine(actor->yaw);
    return vec3(actor->pos.x + c * x + s * z, 0, actor->pos.z - s * x + c * z);
}

void actor_rebase(Actor *actor, Vec3 pos, float yaw)
{
    static const int GROUND_POINTS[] = {P_HX, P_LFX, P_RFX};
    for (int i = 0; i < 3; i++) {
        float *p   = actor->pose + GROUND_POINTS[i];
        Vec3 point = actor_ground_point(actor, p[0], p[2]);
        Vec3 local = yaw_to_local(vec3(point.x - pos.x, 0, point.z - pos.z), yaw);
        p[0]       = local.x;
        p[2]       = local.z;
    }
    float twist = actor->pose[P_PTW] + actor->yaw - yaw;
    while (twist > PI)
        twist -= 2 * PI;
    while (twist < -PI)
        twist += 2 * PI;
    actor->pose[P_PTW] = twist;
    actor->pos         = pos;
    actor->yaw         = yaw;
}

void actor_reanchor(Actor *actor)
{
    Vec3 hips = actor_ground_point(actor, actor->pose[P_HX], actor->pose[P_HZ]);
    actor_rebase(actor, hips, actor->yaw + actor->pose[P_PTW]);
}

Vec3 clip_part(int clip, float t, float yaw, int capsule, float blend)
{
    static Actor probe;
    probe     = (Actor){0};
    probe.yaw = yaw;
    clip_pose(clip, t, probe.pose);
    skeleton_build(&probe);
    return lerp3(probe.capsules[capsule][0], probe.capsules[capsule][1], blend);
}
