/* Who is on the pitch: stats, substitutions and injuries. */
#include "internal.h"

/* A still ball that belongs to nobody. It keeps its rotation, so that the pattern does not jump. */
void place_ball(Vec3 spot)
{
    Ball placed = {.p = spot};
    memcpy(placed.rot, ball.rot, sizeof placed.rot);
    int hasRotation = length(vec3(placed.rot[0], placed.rot[1], placed.rot[2])) >= .5f;
    for (int i = 0; i < 9 && !hasRotation; i++)
        placed.rot[i] = i % 4 == 0; /* identity */
    placed.p.y    = maxf(BALL_RADIUS, spot.y);
    ball          = placed;
    owner         = -1;
    inHands       = -1;
    receiverIndex = -1;
    lastKicker    = -1;
    windup.on     = 0;
    ballInGoal    = 0;
    goalDone      = 0;
    shotLive      = 0;
    passInFlight  = 0;
}

/* The player in that slot or, if missing, the next one of the team. The keeper only when nobody else is left. */
int active_player_from(int team, int slot)
{
    for (int n = 0; n < TEAM_SIZE; n++) {
        int k = (slot + n) % TEAM_SIZE, i = team * TEAM_SIZE + k;
        if (people[i].active && (k || n == 4)) return i;
    }
    return team * TEAM_SIZE;
}

/* The outfield player with the highest stat; the keeper when there is none. */
int best_at(int team, int stat)
{
    int keeper = team * TEAM_SIZE, best = -1;
    for (int i = keeper + 1; i < keeper + TEAM_SIZE; i++)
        if (people[i].active && (best < 0 || people[i].skill[stat] > people[best].skill[stat])) best = i;
    return best < 0 ? keeper : best;
}

void dive_clear(void)
{
    keeperDive.on = 0;
    divingKeeper  = -1;
    ballCaught    = 0;
    for (int i = 0; i < PLAYERS; i += TEAM_SIZE) {
        if (people[i].state != ST_DIVE) continue;
        people[i].a.ikWeight = 0;
        player_release_clip(people + i);
    }
}

/* u: m from the own goal. The player ends up facing the ball. */
void place_player(int i, float x, float u)
{
    if (!people[i].active) return;
    Vec3 spot = pitch_point(people[i].team, x, u);
    player_teleport(people + i, spot, heading_of(sub(add(ball.p, vec3(0, 0, .001f)), spot)));
}

/* From 0..99 in the squad list to .05..1. The difficulty changes the technique, never pace or strength. */
static float skill_from_stat(int i, const PlayerInfo *info, int stat)
{
    int isPhysical = stat == STAT_PHYSICAL || (i % TEAM_SIZE && stat == STAT_PACE);
    return clampf((info->stat[stat] - 56) / 39.f + (isPhysical ? 0 : technique_of(i / TEAM_SIZE)), .05f, 1);
}

/* Gives slot i the numbers of whoever occupies it; the referee gets average ones. */
void load_player(int i)
{
    Player *self           = people + i;
    const PlayerInfo *info = i < PLAYERS ? info_of(i) : 0;
    for (int stat = 0; stat < STATS; stat++)
        self->skill[stat] = info ? skill_from_stat(i, info, stat) : .6f;
    self->trait      = info ? info->trait : TRAIT_NONE;
    self->strongFoot = info ? player_strong_foot(info) : RIGHT_FOOTED;
    float pace       = i % TEAM_SIZE ? self->skill[STAT_PACE] : .35f;
    float awareness  = info ? awareness_of(i / TEAM_SIZE) : 1;
    self->topSpeed   = (6.7f + 1.6f * pace + (self->trait == TRAIT_SPEEDSTER ? .25f : 0)) *
                     (awareness < .8f ? .90f + .1f * awareness : 1);
    self->mass      = 62 + 28 * self->skill[STAT_PHYSICAL];
    views[i].number = info ? info->number : 0;
}

/* ---- substitutions ---- */

static void substitute(int team, int slot, int s)
{
    int i                                  = team * TEAM_SIZE + slot;
    SquadSlot *squad                       = squadSlot + team;
    squad->left[(int)squad->onPitch[slot]] = 1;
    squad->onPitch[slot]                   = s;
    squad->queued[slot]                    = -1;
    load_player(i);
    people[i].yellow    = 0;
    people[i].penalised = 0;
    people[i].stamina   = 1;
}

/* s: index in the squad list. */
int can_enter(int team, int s)
{
    if (s < TEAM_SIZE || s >= SQUAD_SIZE || squadSlot[team].left[s]) return 0;
    for (int k = 0; k < TEAM_SIZE; k++)
        if (squadSlot[team].onPitch[k] == s) return 0;
    return 1;
}

/* How much a player needs to be replaced: 0 not at all, 2 injured, in between tired late in the match. */
static float need_to_leave(int i)
{
    if (!people[i].active) return 0;
    if (is_injured(i)) return 2;
    return game.minute >= 58 && stamina_max(i) < .45f ? 1 - stamina_max(i) : 0;
}

/* The available substitute whose line is nearest, or -1. The bench is a back, a midfielder and a forward. */
static int substitute_for(int team, int slot, int *lineDistance)
{
    int best      = -1;
    *lineDistance = 9;
    for (int s = TEAM_SIZE; s < SQUAD_SIZE; s++) {
        if (!can_enter(team, s)) continue;
        int d = line_of(team * TEAM_SIZE + slot) - (s - TEAM_SIZE);
        if (d < 0) d = -d;
        if (d < *lineDistance) {
            *lineDistance = d;
            best          = s;
        }
    }
    return best;
}

static void cpu_substitution(int team)
{
    int slot   = -1, lineDistance;
    float need = 0;
    for (int k = 1; k < TEAM_SIZE; k++) {
        float n = need_to_leave(team * TEAM_SIZE + k);
        if (n > need) {
            need = n;
            slot = k;
        }
    }
    if (slot < 0) return;
    int s = substitute_for(team, slot, &lineDistance);
    if (s >= 0 && (lineDistance < 2 || need > 1)) substitute(team, slot, s);
}

void apply_subs(void)
{
    for (int team = 0; team < 2; team++) {
        for (int k = 1; k < TEAM_SIZE; k++) {
            int s = squadSlot[team].queued[k];
            if (s >= 0 && people[team * TEAM_SIZE + k].active && can_enter(team, s)) substitute(team, k, s);
        }
        if (is_cpu(team)) cpu_substitution(team);
    }
}
