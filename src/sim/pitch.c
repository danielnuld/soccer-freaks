/* Distances, directions, sides of the pitch, and what is known of each player and team. */
#include "internal.h"

SquadSlot squadSlot[2];
int match_side_level[2] = {-1, -1};

/* ---- geometry ---- */

float wrap_angle(float angle)
{
    return arctan2(sine(angle), cosine(angle));
}

float distance_flat(Vec3 a, Vec3 b)
{
    float x = a.x - b.x, z = a.z - b.z;
    return root(x * x + z * z);
}

Vec3 flatten(Vec3 v)
{
    v.y = 0;
    return v;
}

Vec3 direction(float yaw)
{
    return vec3(sine(yaw), 0, cosine(yaw));
}

float heading_of(Vec3 v)
{
    return arctan2(v.x, v.z);
}

float bell_noise(void)
{
    return (random01() + random01() + random01() - 1.5f) * 1.15f;
}

/* ---- sides ---- */

float attack_sign(int team)
{
    int isFirstTeam = team == 0, isFirstLayout = game.half != 2;
    return isFirstTeam == isFirstLayout ? -1 : 1;
}

float upfield(int team, Vec3 p)
{
    return attack_sign(team) > 0 ? p.z : PITCH_LENGTH - p.z;
}

Vec3 pitch_point(int team, float x, float distance)
{
    return vec3(x, 0, attack_sign(team) > 0 ? distance : PITCH_LENGTH - distance);
}

Vec3 target_goal(int team)
{
    int isAtOrigin = game.phase == PH_SHOOTOUT || attack_sign(team) < 0;
    return vec3(0, 0, isAtOrigin ? 0 : PITCH_LENGTH);
}

int in_own_area(Vec3 p, int team)
{
    return absf(p.x) < AREA_HALF_WIDTH && upfield(team, p) < AREA_DEPTH;
}

Vec3 inside_pitch(Vec3 p, float margin)
{
    p.x = clampf(p.x, -PITCH_HALF_WIDTH + margin, PITCH_HALF_WIDTH - margin);
    p.z = clampf(p.z, margin, PITCH_LENGTH - margin);
    return p;
}

void ball_flip(Ball *b)
{
    b->p.x = -b->p.x;
    b->p.z = PITCH_LENGTH - b->p.z;
    b->v.x = -b->v.x;
    b->v.z = -b->v.z;
    b->w.x = -b->w.x;
    b->w.z = -b->w.z;
    for (int i = 0; i < 9; i += 3) {
        b->rot[i]     = -b->rot[i];
        b->rot[i + 2] = -b->rot[i + 2];
    }
}

Vec3 to_goal_space(Vec3 p, int isFarGoal)
{
    return isFarGoal ? vec3(-p.x, p.y, PITCH_LENGTH - p.z) : p;
}

/* ---- players ---- */

/* Which of the squad is in place i, which is not the referee's. */
static int squad_index(int i)
{
    return squadSlot[i / TEAM_SIZE].onPitch[i % TEAM_SIZE];
}

const PlayerInfo *info_of(int i)
{
    return &TEAMS[config.team[i / TEAM_SIZE]].players[squad_index(i)];
}

float stamina_max(int i)
{
    return i < PLAYERS ? squadSlot[i / TEAM_SIZE].stamina[squad_index(i)] : 1;
}

float stamina_cap(int i)
{
    return .35f + .65f * stamina_max(i);
}

int is_injured(int i)
{
    return i < PLAYERS && squadSlot[i / TEAM_SIZE].injured[squad_index(i)];
}

/* ---- people and CPU ---- */

enum { DIFFICULTIES = 5 };

int is_cpu(int team)
{
    return config.human[team] < 0;
}

int is_assisted(int i)
{
    return i >= 0 && i < PLAYERS && !is_cpu(people[i].team);
}

int difficulty_of(int team)
{
    if (!is_cpu(team)) return -1;
    if (match_side_level[team] >= 0) return match_side_level[team];
    if (is_cpu(0) && is_cpu(1)) return -1;
    if (config.difficulty < 0) return 0;
    if (config.difficulty >= DIFFICULTIES) return DIFFICULTIES - 1;
    return config.difficulty;
}

float technique_of(int team)
{
    static const float BONUS[DIFFICULTIES] = {-.62f, -.38f, -.17f, 0, .15f};
    int difficulty                         = difficulty_of(team);
    return difficulty < 0 ? 0 : BONUS[difficulty];
}

float awareness_of(int team)
{
    static const float AWARENESS[DIFFICULTIES] = {.30f, .48f, .66f, .84f, 1};
    int difficulty                             = difficulty_of(team);
    return difficulty < 0 ? .8f : AWARENESS[difficulty];
}

void emit(int event)
{
    events |= event;
}
