/* The last seconds of play, stored small and played back smoothly. Keeps poses instead of matrices, the ball and the
   net, and interpolates between frames. It never changes anything in the match. */
#include "internal.h"

#define REPLAY_RATE     30.f   /* frames recorded per second */
#define PACK_SCALE      2048.f /* a packed value counts 1/2048 of a metre or radian */
#define SAME_PLACE      1.2f   /* metres; moving further in one frame means the person was relocated */
#define SECONDS_TO_NEXT (1 / REPLAY_RATE)
enum {
    REPLAY_FRAMES = 180,         /* 6 s */
    IK_WEIGHT     = POSE_FIELDS, /* after the pose: how much the hands reach */
    IK_LEFT,                     /* and both targets, relative to the person */
    IK_RIGHT      = IK_LEFT + 3,
    REPLAY_VALUES = IK_RIGHT + 3
};

typedef struct {
    Vec3 p;
    float yaw;
} ReplaySpot;

typedef struct {
    short pose[PEOPLE][REPLAY_VALUES];
    ReplaySpot spot[PEOPLE];
    Ball ball;
    short net[NET_POINTS][3];
    unsigned short present;              /* one bit per person */
    signed char netSide, cut, ballPower; /* netSide: -1 when both nets are still */
} ReplayFrame;

static ReplayFrame frames[REPLAY_FRAMES];
static float unrecorded; /* seconds since the last frame recorded */
static Vec3 lastSpot[PEOPLE];

/* What replay_seek leaves ready to be drawn. */
static Actor shownActors[PEOPLE];
static Ball shownBall;
static Vec3 shownNet[NET_POINTS];
static int shownNetSide = -1, shownPower;
static unsigned short shownPresent;

/* ---- recording ---- */

static short pack(float x)
{
    return (short)clampf(x * PACK_SCALE, -32700, 32700);
}

static void pack_point(short out[3], Vec3 p)
{
    out[0] = pack(p.x);
    out[1] = pack(p.y);
    out[2] = pack(p.z);
}

static ReplayFrame *frame_at(int number)
{
    return frames + number % REPLAY_FRAMES;
}

int replay_kilobytes(void)
{
    return (int)(sizeof frames / 1024);
}

void replay_clear(void)
{
    framesRecorded = 0;
    incidentStrike = 0;
    incidentClock  = 0;
    incidentKind   = 0;
    unrecorded     = 0;
}

/* Play and set pieces, plus a little of what follows a goal or a foul. */
static int is_worth_recording(void)
{
    int since = framesRecorded - incidentClock;
    if (game.phase == PH_GOAL) return since < 42;
    if (game.phase == PH_FOUL) return since < 36;
    return game.phase == PH_PLAY || game.phase == PH_KICK_OFF ||
           (game.phase >= PH_FREE_KICK && game.phase <= PH_CORNER);
}

/* Returns 1 if the person was relocated since the previous frame. */
static int record_person(ReplayFrame *frame, int i)
{
    static Actor copy; /* static because of its size; only the pose and the place matter */
    const Actor *actor = &people[i].a;
    copy.pos           = actor->pos;
    copy.yaw           = actor->yaw;
    for (int k = 0; k < POSE_FIELDS; k++)
        copy.pose[k] = actor->pose[k];
    actor_reanchor(&copy);
    frame->present |= 1 << i;
    frame->spot[i].p   = copy.pos;
    frame->spot[i].yaw = copy.yaw;
    short *pose        = frame->pose[i];
    for (int k = 0; k < POSE_FIELDS; k++)
        pose[k] = pack(copy.pose[k]);
    pose[IK_WEIGHT] = pack(actor->ikWeight);
    pack_point(pose + IK_LEFT, sub(actor->ikLeft, copy.pos));
    pack_point(pose + IK_RIGHT, sub(actor->ikRight, copy.pos));
    int relocated = distance_flat(copy.pos, lastSpot[i]) > SAME_PLACE;
    lastSpot[i]   = copy.pos;
    return relocated;
}

static void record_net(ReplayFrame *frame)
{
    frame->netSide = -1;
    if (!netAlive) return;
    frame->netSide = netSide;
    float goalLine = netSide ? PITCH_LENGTH : 0;
    for (int k = 0; k < NET_POINTS; k++) {
        Vec3 p = pitchNet[netSide][k];
        p.z -= goalLine;
        pack_point(frame->net[k], p);
    }
}

void replay_record(float dt)
{
    if (!is_worth_recording()) return;
    unrecorded += dt;
    if (unrecorded < SECONDS_TO_NEXT) return;
    unrecorded         = minf(unrecorded - SECONDS_TO_NEXT, SECONDS_TO_NEXT);
    ReplayFrame *frame = frame_at(framesRecorded);
    int relocated      = 0;
    frame->present     = 0;
    for (int i = 0; i < PEOPLE; i++) {
        if (people[i].active) relocated += record_person(frame, i);
    }
    frame->cut       = relocated > 3;
    frame->ballPower = powers.countered ? 0 : powers.ballPower;
    frame->ball      = ball;
    record_net(frame);
    framesRecorded++;
}

/* ---- playing back ---- */

/* Goals start a moment before the shot, if it was recent; fouls a moment before the contact. */
static int first_frame_wanted(void)
{
    if (incidentKind == REPLAY_FOUL) return incidentClock - 34;
    int isShotRecent = incidentClock - incidentStrike < 100 && incidentStrike > 0;
    return isShotRecent ? incidentStrike - 33 : incidentClock - 80;
}

int replay_window(float *begin, float *strike, float *incident, float *end)
{
    if (!incidentKind || framesRecorded < 20) return 0;
    int first  = first_frame_wanted();
    int last   = framesRecorded - 1;
    int oldest = framesRecorded - REPLAY_FRAMES + 2;
    if (first < oldest) first = oldest;
    if (first < 0) first = 0;
    for (int k = last; k > first; k--) {
        if (frame_at(k)->cut) {
            first = k;
            break;
        }
    }
    *begin    = first / REPLAY_RATE;
    *strike   = incidentStrike / REPLAY_RATE;
    *incident = incidentClock / REPLAY_RATE;
    *end      = last / REPLAY_RATE;
    return incidentKind;
}

static float unpack_between(short a, short b, float u)
{
    return lerp(a, b, u) / PACK_SCALE;
}

static Vec3 unpack_point(const short a[3], const short b[3], float u)
{
    return vec3(unpack_between(a[0], b[0], u), unpack_between(a[1], b[1], u), unpack_between(a[2], b[2], u));
}

static void show_person(int i, const ReplayFrame *a, const ReplayFrame *b, float u)
{
    if (!(a->present >> i & 1)) return;
    if (!(b->present >> i & 1) || distance_flat(a->spot[i].p, b->spot[i].p) >= SAME_PLACE) b = a;
    Actor *actor      = shownActors + i;
    const short *from = a->pose[i], *to = b->pose[i];
    actor->pos = lerp3(a->spot[i].p, b->spot[i].p, u);
    actor->yaw = a->spot[i].yaw + wrap_angle(b->spot[i].yaw - a->spot[i].yaw) * u;
    for (int k = 0; k < POSE_FIELDS; k++) {
        float value  = from[k] / PACK_SCALE;
        float change = to[k] / PACK_SCALE - value;
        if (change > PI) change -= 2 * PI; /* many of them are angles: the short way round */
        if (change < -PI) change += 2 * PI;
        actor->pose[k] = value + change * u;
    }
    actor->ikWeight = unpack_between(from[IK_WEIGHT], to[IK_WEIGHT], u);
    actor->ikLeft   = add(actor->pos, unpack_point(from + IK_LEFT, to + IK_LEFT, u));
    actor->ikRight  = add(actor->pos, unpack_point(from + IK_RIGHT, to + IK_RIGHT, u));
    skeleton_build(actor);
}

static void show_ball(const Ball *a, const Ball *b, float u)
{
    shownBall = *a;
    if (length(sub(b->p, a->p)) >= 3) return; /* placed somewhere else */
    shownBall.p = lerp3(a->p, b->p, u);
    float *rot  = shownBall.rot;
    for (int k = 0; k < 9; k++)
        rot[k] = lerp(a->rot[k], b->rot[k], u);
    for (int k = 0; k < 9; k += 3) {
        Vec3 axis  = normalize(vec3(rot[k], rot[k + 1], rot[k + 2]));
        rot[k]     = axis.x;
        rot[k + 1] = axis.y;
        rot[k + 2] = axis.z;
    }
}

static void show_net(const ReplayFrame *a, const ReplayFrame *b, float u)
{
    shownNetSide = a->netSide;
    if (shownNetSide < 0) return;
    if (b->netSide != shownNetSide) b = a;
    float goalLine = shownNetSide ? PITCH_LENGTH : 0;
    for (int k = 0; k < NET_POINTS; k++) {
        shownNet[k] = unpack_point(a->net[k], b->net[k], u);
        shownNet[k].z += goalLine;
    }
}

void replay_seek(float seconds)
{
    float position       = clampf(seconds * REPLAY_RATE, 0, framesRecorded - 1.001f);
    int number           = (int)position;
    float u              = position - number;
    const ReplayFrame *a = frame_at(number), *b = frame_at(number + 1);
    if (b->cut) u = 0;
    shownPresent = a->present;
    shownPower   = a->ballPower;
    for (int i = 0; i < PEOPLE; i++)
        show_person(i, a, b, u);
    show_ball(&a->ball, &b->ball, u);
    show_net(a, b, u);
}

const Mat4 *replay_bones(int i)
{
    return shownPresent >> i & 1 ? shownActors[i].bones : 0;
}

const Ball *replay_ball(void)
{
    return &shownBall;
}

int replay_power(void)
{
    return shownPower;
}

const Vec3 *replay_net(int side)
{
    static Vec3 still[2][NET_POINTS];
    static int ready;
    if (!ready) {
        ready = 1;
        for (int s = 0; s < 2; s++)
            for (int k = 0; k < NET_POINTS; k++)
                still[s][k] = to_goal_space(netRest[k], s);
    }
    return side == shownNetSide ? shownNet : still[side];
}

/* ---- digest ---- */

/* FNV-1a */
static unsigned hash_bytes(unsigned hash, const void *data, int count)
{
    const unsigned char *bytes = data;
    while (count--)
        hash = (hash ^ *bytes++) * 16777619u;
    return hash;
}

unsigned match_digest(void)
{
    unsigned hash = 2166136261u;
    hash          = hash_bytes(hash, &game, sizeof game);
    hash          = hash_bytes(hash, people, sizeof people);
    hash          = hash_bytes(hash, &ball, sizeof ball);
    hash          = hash_bytes(hash, net, sizeof net);
    hash          = hash_bytes(hash, &seed, sizeof seed);
    hash          = hash_bytes(hash, &keeperDive, sizeof keeperDive);
    hash          = hash_bytes(hash, &windup, sizeof windup);
    hash          = hash_bytes(hash, &pending, sizeof pending);
    hash          = hash_bytes(hash, &matchClock, sizeof matchClock);
    return hash;
}
