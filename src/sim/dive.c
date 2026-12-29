/* Goalkeeper dive, phase by phase. It always happens at the goal at z = 0: keeper.c turns the ball and the result
   around when the keeper defends the other one. */
#include "internal.h"

DiveState keeperDive;

/* Seconds from the start of the dive to the side step and to the push with the planted foot. */
typedef struct {
    float step, push;
} DiveTimes;

static DiveTimes dive_times(float distance)
{
    float flight  = clampf(distance / 4.6f, .20f, .44f);
    float takeOff = maxf(keeperDive.arrival - flight, .15f);
    float step    = maxf(.01f, takeOff - .38f);
    return (DiveTimes){step, lerp(step, takeOff, .45f)};
}

/* Where the hands are in the captured dive when they meet the ball. */
static Vec3 captured_hands(void)
{
    enum { HAND_L = 4, HAND_R = 7 }; /* capsules */
    Vec3 left  = clip_part(CLIP_DIVE, DIVE_HAND_TIME, 0, HAND_L, .5f);
    Vec3 right = clip_part(CLIP_DIVE, DIVE_HAND_TIME, 0, HAND_R, .5f);
    return scale(add(left, right), .5f);
}

void dive_start(int mode, float error)
{
    keeperDive.on         = 1;
    keeperDive.mode       = mode;
    keeperDive.elapsed    = 0;
    keeperDive.start      = player[1].pos;
    keeperDive.crossing   = ball_predict_at(ball, keeperDive.start.z, &keeperDive.arrival);
    keeperDive.handTarget = keeperDive.crossing;
    keeperDive.side       = keeperDive.crossing.x - keeperDive.start.x >= 0 ? 1 : -1;
    if (mode == 0) {
        keeperDive.handTarget.x -= keeperDive.side * error;
        keeperDive.handTarget.y -= error * .35f;
    }
    float range             = .85f + 4.6f * maxf(0, keeperDive.arrival - .22f);
    keeperDive.handTarget.x = clampf(keeperDive.handTarget.x, keeperDive.start.x - range, keeperDive.start.x + range);
    keeperDive.handTarget.y = clampf(keeperDive.handTarget.y, .13f, 2.55f);
    float far               = absf(keeperDive.handTarget.x - keeperDive.start.x);
    keeperDive.reach        = smoothstep(.30f, 1.15f, far);
    keeperDive.lean =
        lerp(.08f * far, lerp(1.42f, .80f, smoothstep(.35f, 2.2f, keeperDive.handTarget.y)), keeperDive.reach);
    keeperDive.clipHands = captured_hands();
    if (keeperDive.side < 0) keeperDive.clipHands.x = -keeperDive.clipHands.x;
}

/* A ball near the body: short steps to get behind it, and down with the knees. shift: metres to the side. */
static void block_pose(float *p, float shift)
{
    float t = keeperDive.elapsed, moved = smoothstep(0, keeperDive.arrival, t);
    float low    = 1 - smoothstep(.35f, 1.15f, keeperDive.handTarget.y);
    float first  = smoothstep(.0f, .5f * keeperDive.arrival, t);
    float second = smoothstep(.45f * keeperDive.arrival, keeperDive.arrival, t);
    float left   = keeperDive.side > 0 ? first : second;
    float right  = keeperDive.side > 0 ? second : first;
    p[P_HX]      = shift * moved;
    p[P_HY]      = -.16f - .38f * low * moved;
    p[P_BEND]    = .42f + .5f * low * moved;
    p[P_LFX]     = .27f + shift * left;
    p[P_RFX]     = -.27f + shift * right;
    p[P_LFY]     = .09f + .06f * sine(PI * left);
    p[P_RFY]     = .09f + .06f * sine(PI * right);
}

/* The captured dive, with its pace and its length adjusted so the hands get to the ball in time. */
static void flight_pose(float *p)
{
    const float handTime = DIVE_HAND_TIME;
    float t = keeperDive.elapsed, arrival = keeperDive.arrival;
    float pace  = clampf(handTime / arrival, 1, 1.7f);
    float begin = maxf(0, arrival - handTime / pace);
    float clipTime =
        minf(t < arrival ? handTime + (t - arrival) * pace : handTime + t - arrival, clip_length(CLIP_DIVE));
    if (clipTime <= 0) return;

    float dive[POSE_FIELDS];
    clip_pose(CLIP_DIVE, clipTime, dive);
    if (keeperDive.side < 0) pose_mirror(dive);
    float stretch = clampf((keeperDive.handTarget.x - keeperDive.start.x) / keeperDive.clipHands.x, .3f, 1.35f);
    float rise    = (keeperDive.handTarget.y - keeperDive.clipHands.y) * smoothstep(.20f, handTime, clipTime) *
                 (1 - smoothstep(handTime, handTime + .42f, clipTime));
    float hipX = dive[P_HX];
    dive[P_HX] = hipX * stretch;
    dive[P_HY] = maxf(dive[P_HY] + rise, -.74f);
    for (int side = 0; side < 2; side++) {
        float *foot = dive + (side ? P_RFX : P_LFX);
        float inAir = smoothstep(.12f, .32f, foot[1]);
        foot[0]     = lerp(foot[0] * stretch, foot[0] + hipX * (stretch - 1), inAir);
        foot[1]     = maxf(foot[1] + rise * inAir, .075f);
    }
    float weight = smoothstep(begin, begin + .14f, t);
    for (int k = 0; k < POSE_FIELDS; k++)
        p[k] = lerp(p[k], dive[k], weight);
}

/* Blocking, the hands wait in front of the chest. */
static void raise_hands(float *p, float weight)
{
    for (int side = 0; side < 2; side++) {
        float *hand = p + (side ? P_RHX : P_LHX);
        hand[0]     = lerp(hand[0], (side ? -1 : 1) * .15f, weight);
        hand[1]     = lerp(hand[1], 1.35f, weight);
        hand[2]     = lerp(hand[2], .42f, weight);
    }
}

/* 1 while the hands go for the ball, then down to 0: sooner when it got past them. */
static float hands_release(void)
{
    float after = keeperDive.elapsed - keeperDive.arrival;
    if (after < 0) return 1;
    return ballCaught ? 1 - smoothstep(.10f, .55f, after) : 1 - smoothstep(.02f, .25f, after);
}

/* One hand on each side of the ball, across the line of the body. */
static void reach_for_ball(Actor *actor, float stepTime)
{
    float progress  = clampf((keeperDive.elapsed - stepTime) / maxf(keeperDive.arrival - stepTime, .05f), 0, 1);
    Vec3 middle     = keeperDive.elapsed >= keeperDive.arrival && ballCaught ? ball.p : keeperDive.handTarget;
    Vec3 across     = normalize(vec3(cosine(keeperDive.lean), -keeperDive.side * sine(keeperDive.lean), 0));
    float apart     = ballCaught ? .115f : .12f;
    Vec3 behind     = vec3(0, -.03f, ballCaught ? -.02f : -.09f);
    actor->ikLeft   = add(middle, add(scale(across, apart), behind));
    actor->ikRight  = add(middle, add(scale(across, -apart), behind));
    actor->ikWeight = smoothstep(.35f, .97f, progress) * hands_release();
}

static void hug_ball(float *p)
{
    float weight = smoothstep(.10f, .6f, keeperDive.elapsed - keeperDive.arrival);
    p[P_LHX]     = lerp(p[P_LHX], .10f, weight);
    p[P_RHX]     = lerp(p[P_RHX], -.10f, weight);
    p[P_LHY]     = lerp(p[P_LHY], 1.22f, weight);
    p[P_RHY]     = lerp(p[P_RHY], 1.16f, weight);
    p[P_LHZ] = p[P_RHZ] = lerp(.12f, .33f, weight);
    p[P_BEND]           = lerp(p[P_BEND], .35f, weight);
}

/* With the timing of real keepers: side step, push with the foot planted, flight and fall. */
void dive_step(float dt)
{
    Actor *actor = &player[1];
    float *p     = actor->pose;
    float look   = clampf((ball.p.x - actor->pos.x) * .16f, -.6f, .6f);
    if (!keeperDive.on) {
        actor->t += dt;
        clip_pose(CLIP_IDLE, actor->t, p);
        p[P_NY] = look;
        return;
    }
    keeperDive.elapsed += dt;
    actor->pos = vec3(keeperDive.start.x, 0, keeperDive.start.z);
    clip_pose(CLIP_KEEPER, 0, p);
    p[P_NY] = look;
    p[P_FA] = 0;

    float shift     = keeperDive.handTarget.x - keeperDive.side * sine(keeperDive.lean) * 1.03f - keeperDive.start.x;
    DiveTimes times = dive_times(absf(shift));
    if (keeperDive.reach > .5f) {
        flight_pose(p);
    } else {
        block_pose(p, shift);
        raise_hands(p, smoothstep(times.push, keeperDive.arrival, keeperDive.elapsed));
    }
    reach_for_ball(actor, times.step);
    if (ballCaught) hug_ball(p);
}
