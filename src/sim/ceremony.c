/* The end of a cup final. Won: hug with the coach, medals on the stage, and the captain lifts the trophy. Lost: the
   coach comforts the captain. People change places only between acts, where the camera cuts (scenes.c). */
#include "internal.h"

#define STAGE_X         9.f
#define STAGE_HEIGHT    .45f
#define MIDDLE          (PITCH_LENGTH * .5f)
#define HUG_RADIUS      (.13f * (TEAM_SIZE + 1)) /* shoulders touching, coach included */
#define HUG_SECONDS     10
#define SECONDS_A_MEDAL 2.05f
#define MEDAL_HUNG      1.62f /* second of each turn when the medal leaves the hands of the coach */
enum { CAPTAIN = 4, CENTER_SEAT = TEAM_SIZE / 2 };

Ceremony ceremony;

static Vec3 podium_spot(int k)
{
    return vec3(STAGE_X, 0, MIDDLE + PODIUM_X(k));
}

static void step_on_stage(Player *person)
{
    person->a.pos.y = STAGE_HEIGHT;
}

static void look_at(Player *person, Vec3 p)
{
    person->wantedSpeed = 0;
    person->strafe      = 0;
    person->target      = heading_of(sub(p, person->center));
}

/* The coach has the last place of the circle. turn: radians the whole circle has turned. */
static float hug_angle(int place, float turn)
{
    return turn + .5f + place * 2 * PI / (TEAM_SIZE + 1);
}

static Vec3 hug_spot(float angle)
{
    return add(vec3(0, 0, MIDDLE), vec3(sine(angle) * HUG_RADIUS, 0, cosine(angle) * HUG_RADIUS));
}

/* ---- where everybody starts each act ---- */

static void place_hug(Player *champions, Player *losers, Player *coach)
{
    place_ball(vec3(5, BALL_RADIUS, 40));
    for (int k = 0; k < TEAM_SIZE; k++) {
        float angle = hug_angle(k, 0);
        if (champions[k].active) player_teleport(champions + k, hug_spot(angle), angle + PI);
        if (!losers[k].active) continue;
        Vec3 offset = k ? vec3((k - TEAM_SIZE * .5f) * 3.8f, 0, 7.5f + (k & 1) * 3.5f) : vec3(-4, 0, 18);
        player_teleport(losers + k, add(vec3(0, 0, MIDDLE), offset), PI + (k - 2) * .5f);
    }
    coach->active = 1;
    player_teleport(coach, vec3(PITCH_HALF_WIDTH + 1.5f, 0, MIDDLE - 5), -PI * .5f);
}

static void place_medals(Player *champions, Player *losers, Player *coach)
{
    ceremony.medalTime = 0;
    for (int k = 0; k < TEAM_SIZE; k++) {
        ceremony.medal[k] = 0;
        if (champions[k].active) {
            player_teleport(champions + k, podium_spot(k), -PI * .5f);
            step_on_stage(champions + k);
        }
        if (losers[k].active) player_teleport(losers + k, vec3(-6 + k * 1.3f, 0, MIDDLE + 12 + (k & 1)), -PI * .75f);
    }
    player_teleport(coach, add(podium_spot(0), vec3(-.72f, 0, .45f)), PI);
    step_on_stage(coach);
}

/* The usual captain, or the next one still on the pitch. */
static int choose_captain(const Player *champions)
{
    for (int n = 0; n < TEAM_SIZE; n++) {
        int k = (CAPTAIN + n) % TEAM_SIZE;
        if (champions[k].active) return k;
    }
    return 0;
}

static void place_trophy(Player *champions, Player *coach)
{
    /* seats in an arc, open towards the camera; the captain has the one in the middle */
    static const float SEAT_X[TEAM_SIZE] = {1.0f, .7f, .35f, 0, .3f, .65f, .95f};
    static const float SEAT_Z[TEAM_SIZE] = {2.6f, 1.8f, 1.02f, 0, -1.02f, -1.8f, -2.6f};
    int captain = choose_captain(champions), next = 0;
    for (int k = 0; k < TEAM_SIZE; k++) {
        Player *champion = champions + k;
        int seat         = CENTER_SEAT;
        if (k != captain) {
            if (next == CENTER_SEAT) next++;
            seat = next++;
        }
        ceremony.medal[k] = 1;
        if (!champion->active) continue;
        player_teleport(champion, vec3(STAGE_X - .35f + SEAT_X[seat], 0, MIDDLE + SEAT_Z[seat]),
                        -PI * .5f - SEAT_Z[seat] * .10f);
        step_on_stage(champion);
        if (k == captain) {
            game.lead = champion - people;
            play_gesture(champion, CLIP_LIFT_CUP, 0, 0);
        } else
            play_gesture(champion, k & 1 ? CLIP_HOP : CLIP_REACT_APPLAUSE, .31f * k, 0);
    }
    player_teleport(coach, vec3(STAGE_X - .1f, 0, MIDDLE + 3.4f), -PI * .5f + .2f);
    step_on_stage(coach);
    play_gesture(coach, CLIP_REACT_APPLAUSE, .2f, 0);
}

void ceremony_place(int act)
{
    Player *champions = people + ceremony.team * TEAM_SIZE;
    Player *losers    = people + !ceremony.team * TEAM_SIZE;
    Player *coach     = people + PLAYERS;
    ceremony.act      = act;
    dive_clear();
    for (int i = 0; i < PEOPLE; i++) {
        people[i].state = ST_FREE;
        people[i].arms  = ARMS_NONE;
    }
    if (act == CHAMPION_HUG) place_hug(champions, losers, coach);
    if (act == CHAMPION_MEDALS) place_medals(champions, losers, coach);
    if (act == CHAMPION_TROPHY) place_trophy(champions, coach);
}

/* ---- final lost ---- */

static void beaten_step(Player *beaten, int k, int isCaptain, float t)
{
    if (!beaten->active) return;
    if (beaten->state == ST_FREE) {
        if (t > .35f + .3f * k)
            play_gesture(beaten, CLIP_REACT_REGRET, 0, .4f);
        else
            look_at(beaten, vec3(0, 0, MIDDLE));
    }
    if (isCaptain || beaten->state != ST_GESTURE) return;
    if (beaten->a.t <= clip_length(CLIP_REACT_REGRET) + 1.5f + k * .4f) return;
    player_release_clip(beaten);
    beaten->state = ST_FREE;
}

static void comfort_step(Player *coach, const Player *captain)
{
    if (coach->state != ST_FREE) return;
    Vec3 away      = normalize(flatten(sub(coach->center, captain->center)));
    Vec3 spot      = add(captain->center, scale(away, .62f));
    float distance = distance_flat(spot, coach->center);
    if (distance > .3f) {
        go_to(coach, spot, distance > 4 ? 5.4f : 2.2f, 0);
        return;
    }
    look_at(coach, captain->center);
    coach->arms = ARMS_CONSOLE;
}

static void defeat_step(float t)
{
    Player *beaten        = people + ceremony.team * TEAM_SIZE;
    Player *winners       = people + !ceremony.team * TEAM_SIZE;
    const Player *captain = beaten + CAPTAIN;
    if (!captain->active) captain = people + active_player_from(ceremony.team, 1);
    for (int k = 0; k < TEAM_SIZE; k++) {
        beaten_step(beaten + k, k, beaten + k == captain, t);
        if (winners[k].active && winners[k].state == ST_FREE && t > .2f + .13f * k)
            play_gesture(winners + k, CLIP_HOP, .27f * k, .3f);
    }
    comfort_step(people + PLAYERS, captain);
}

/* ---- final won ---- */

static void hug_step(Player *person, int place, float t, float dt)
{
    if (!person->active) return;
    Vec3 middle = vec3(0, 0, MIDDLE), spot = hug_spot(hug_angle(place, t * .22f));
    if (person->state == ST_GESTURE) { /* already hugging: turns with the circle */
        person->a.pos = add(person->a.pos, scale(sub(spot, person->center), minf(1, 3 * dt)));
        person->a.yaw += wrap_angle(heading_of(sub(middle, person->center)) - person->a.yaw) * minf(1, 6 * dt);
        return;
    }
    if (person->state != ST_FREE) return;
    if (place == TEAM_SIZE && t < 2.6f) { /* the coach waits a moment */
        look_at(person, middle);
        person->arms = ARMS_PARTY;
        return;
    }
    float distance = distance_flat(spot, person->center);
    if (distance < .34f) {
        person->target = heading_of(sub(middle, person->center));
        person->a.yaw  = person->target;
        person->arms   = ARMS_NONE;
        play_gesture(person, CLIP_HUG, .11f * place, .25f);
        return;
    }
    person->arms = distance > 1.6f ? ARMS_PARTY : ARMS_NONE;
    go_to(person, spot, 6.8f, 0);
    if (distance < 1.2f) person->wantedSpeed = maxf(person->wantedSpeed, 1.8f);
}

static void hug_act(Player *champions, Player *losers, Player *coach, float t, float dt)
{
    for (int k = 0; k < TEAM_SIZE; k++)
        hug_step(champions + k, k, t, dt);
    hug_step(coach, TEAM_SIZE, t, dt);
    for (int k = 0; k < TEAM_SIZE; k++) {
        Player *loser = losers + k;
        if (!loser->active || loser->state != ST_FREE) continue;
        look_at(loser, add(loser->center, vec3(0, 0, 9)));
        if (t > .3f + .37f * k) play_gesture(loser, CLIP_REACT_REGRET, 0, .4f);
    }
    if (t > HUG_SECONDS) ceremony_place(CHAMPION_MEDALS);
}

/* Whose turn it is to get the medal; TEAM_SIZE or more once everybody has one. */
static int medal_turn(void)
{
    return (int)(ceremony.medalTime / SECONDS_A_MEDAL);
}

static float medal_turn_time(void)
{
    return ceremony.medalTime - medal_turn() * SECONDS_A_MEDAL;
}

static void medallist_step(Player *champion, int k, const Player *coach)
{
    int turn     = medal_turn();
    float inTurn = medal_turn_time();
    if (!champion->active) return;
    if (champion->state == ST_FREE) {
        look_at(champion, k < turn ? vec3(-20, 0, 32) : coach->center);
        if (k == turn && inTurn > .5f) play_gesture(champion, CLIP_RECEIVE_MEDAL, .05f, .25f);
    } else if (champion->state == ST_GESTURE && champion->a.clip == CLIP_RECEIVE_MEDAL &&
               champion->a.t > clip_length(CLIP_RECEIVE_MEDAL))
        play_gesture(champion, k & 1 ? CLIP_REACT_APPLAUSE : CLIP_HOP, .2f * k, .35f);
    if (k == turn && inTurn > MEDAL_HUNG) ceremony.medal[k] = 1;
}

/* The coach walks from one to the next and hangs the medals. */
static void coach_step(Player *coach, float dt)
{
    int turn     = medal_turn();
    float inTurn = medal_turn_time();
    if (turn >= TEAM_SIZE) {
        if (coach->state == ST_FREE) play_gesture(coach, CLIP_REACT_APPLAUSE, 0, .3f);
        return;
    }
    Vec3 medallist = podium_spot(turn), spot = add(medallist, vec3(-.66f, 0, 0));
    if (coach->state == ST_FREE) {
        if (distance_flat(spot, coach->center) > .24f && inTurn < 1)
            go_to(coach, spot, 3, 1);
        else
            look_at(coach, medallist);
        coach->target = heading_of(sub(medallist, coach->center));
        coach->strafe = 1;
        if (inTurn > .5f && inTurn < 1) {
            coach->a.yaw = coach->target;
            play_gesture(coach, CLIP_HANG_ON, .05f, .15f);
        }
    } else if (coach->a.clip == CLIP_HANG_ON)
        coach->a.pos = add(coach->a.pos, scale(sub(spot, coach->center), minf(1, 7 * dt)));
    if (coach->state == ST_GESTURE && coach->a.clip == CLIP_HANG_ON && coach->a.t > 1.55f) {
        player_release_clip(coach);
        coach->state = ST_FREE;
    }
}

static void medals_act(Player *champions, Player *coach, float dt)
{
    ceremony.medalTime += dt;
    for (int k = 0; k < TEAM_SIZE; k++)
        medallist_step(champions + k, k, coach);
    coach_step(coach, dt);
    if (ceremony.medalTime > TEAM_SIZE * SECONDS_A_MEDAL + .35f) ceremony_place(CHAMPION_TROPHY);
}

void ceremony_step(float t, float dt)
{
    Player *champions = people + ceremony.team * TEAM_SIZE;
    Player *losers    = people + !ceremony.team * TEAM_SIZE;
    Player *coach     = people + PLAYERS;
    if (t <= dt * 1.5f) ceremony_place(CHAMPION_HUG);
    if (!ceremony.won) {
        defeat_step(t);
        return;
    }
    if (ceremony.act == CHAMPION_HUG) {
        hug_act(champions, losers, coach, t, dt);
        return;
    }
    step_on_stage(coach);
    for (int k = 0; k < TEAM_SIZE; k++)
        step_on_stage(champions + k);
    if (ceremony.act == CHAMPION_MEDALS) medals_act(champions, coach, dt);
}

/* ---- what the rest of the game asks ---- */

void match_champion_start(int team, int won)
{
    ceremony      = (Ceremony){0};
    ceremony.team = team;
    ceremony.won  = won;
    for (int i = 0; i < PEOPLE; i++) {
        people[i].penalised = 0;
        people[i].noTouch   = 0;
    }
    pending.on     = 0;
    windup.on      = 0;
    game.phase     = PH_CHAMPION;
    game.phaseTime = 0;
    game.lead      = team * TEAM_SIZE + CAPTAIN;
}

int match_champion_act(void)
{
    return game.phase == PH_CHAMPION && ceremony.won ? ceremony.act : -1;
}

int match_has_medal(int i)
{
    if (game.phase != PH_CHAMPION) return 0;
    if (i == PLAYERS)
        return ceremony.act == CHAMPION_MEDALS && people[i].a.clip == CLIP_HANG_ON && medal_turn_time() < MEDAL_HUNG;
    return i < PLAYERS && ceremony.won && i / TEAM_SIZE == ceremony.team && people[i].active &&
           ceremony.medal[i % TEAM_SIZE];
}
