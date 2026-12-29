/* Match phases: how each one starts, what everybody does in it and what comes next. */
#include "internal.h"

enum { REFEREE = PLAYERS }; /* index in people */
#define HALF_LENGTH 2700    /* s of match clock */

static void place_facing(int i, Vec3 spot, Vec3 target)
{
    player_teleport(people + i, spot, heading_of(sub(target, spot)));
}

static Vec3 center_spot(void)
{
    return vec3(0, BALL_RADIUS, PITCH_LENGTH * .5f);
}

static void kick_off(int team)
{
    pending.team = team;
    pending.p    = center_spot();
    phase_enter(PH_KICK_OFF);
}

/* ---- cards ---- */

static void count_card(Player *offender)
{
    if (foul.card != CARD_RED) {
        game.yellows[offender->team]++;
        offender->yellow++;
    }
    if (foul.card >= CARD_SECOND_YELLOW) game.reds[offender->team]++;
}

/* Offender and referee face to face across the picture, the victim behind and everybody else away. */
static void enter_card(void)
{
    Player *offender = people + foul.offender, *referee = people + REFEREE, *victim = people + foul.victim;
    bonusTime += 25;
    count_card(offender);
    Vec3 spot = inside_pitch(foul.spot, 2);
    dive_clear();
    place_ball(foul.spot);
    Vec3 ahead = direction(cameraYaw), side = vec3(-ahead.z, 0, ahead.x);
    /* whoever is sent off leaves towards the centre, not into the boards */
    if (side.x * -spot.x + side.z * (PITCH_LENGTH * .5f - spot.z) < 0) side = scale(side, -1);
    player_teleport(offender, add(spot, scale(side, .95f)), 0);
    player_teleport(referee, add(spot, scale(side, -.95f)), 0);
    offender->target = heading_of(sub(referee->center, offender->center));
    offender->a.yaw  = offender->target;
    referee->target  = heading_of(sub(offender->center, referee->center));
    referee->a.yaw   = referee->target;
    if (victim->state == ST_FALL || distance_flat(victim->center, spot) < 2.5f)
        player_teleport(victim, add(spot, add(scale(ahead, 2.6f), scale(side, 1.2f))), cameraYaw + PI);
    for (int i = 0; i < PLAYERS; i++) {
        Player *other = people + i;
        if (i == foul.offender || i == foul.victim || !other->active || distance_flat(other->center, spot) >= 4)
            continue;
        Vec3 away = normalize(add(flatten(sub(other->center, spot)), vec3(.01f, 0, 0)));
        player_teleport(other, inside_pitch(add(spot, scale(away, 5 + .3f * i)), 0), other->a.yaw);
    }
    player_clip(referee, foul.card > CARD_YELLOW ? CLIP_REF_SEND_OFF : CLIP_REF_CARD, 0);
    referee->state = ST_GESTURE;
}

/* ---- placing everybody for a restart: `team` takes it, with the ball at `spot` ---- */

static void place_kick_off(int team)
{
    for (int t = 0; t < 2; t++) {
        int keeper = t * TEAM_SIZE, isKicking = t == team;
        place_player(keeper, 0, 1.2f);
        for (int i = keeper + 1; i < keeper + TEAM_SIZE; i++) {
            int line = line_of(i), x = slot_of(i)->x;
            float u = isKicking ? 29.5f : 25.2f + (x != 0);
            if (line == LINE_BACK) u = 16 + isKicking * 2;
            if (line == LINE_MIDDLE) u = 24.5f;
            place_player(i, line == LINE_FRONT && !x && isKicking ? 3 : x * .85f, u);
        }
    }
    setPiece.taker = active_player_from(team, 4);
    place_player(setPiece.taker, .5f, 31.1f);
}

/* Nobody moves for a throw-in: the nearest player walks to it. */
static void choose_thrower(int team, Vec3 spot)
{
    float nearest  = 99;
    setPiece.taker = team * TEAM_SIZE;
    for (int i = team * TEAM_SIZE + 1; i < team * TEAM_SIZE + TEAM_SIZE; i++) {
        float d = distance_flat(people[i].center, spot);
        if (!people[i].active || d >= nearest) continue;
        nearest        = d;
        setPiece.taker = i;
    }
}

static void place_goal_kick(int team, Vec3 spot)
{
    static const float UPFIELD[2][3] = {{15, 23, 37}, {20, 36, 44}}; /* m, by line: who kicks and the rivals */
    for (int t = 0; t < 2; t++) {
        for (int i = t * TEAM_SIZE + 1; i < t * TEAM_SIZE + TEAM_SIZE; i++) {
            int line = line_of(i);
            place_player(i, slot_of(i)->x * (line == LINE_BACK ? 1.2f : 1), UPFIELD[t != team][line] + 3 * random01());
        }
    }
    place_player(!team * TEAM_SIZE, 0, 3.5f);
    setPiece.taker = team * TEAM_SIZE;
    Vec3 course    = normalize(sub(vec3(0, 0, PITCH_LENGTH * .5f), flatten(spot)));
    player_teleport(people + setPiece.taker, sub(spot, scale(course, 1.7f)), heading_of(course));
}

/* Attackers take the places of the table in that order of slots, each one with a marker on the goal side. */
static void place_corner_box(int team, Vec3 corner, int side)
{
    static const float X[6] = {2.8f, -2.5f, 1, -8, 7.5f, 0}, UPFIELD[6] = {57.5f, 55.5f, 50, 43, 49, 30};
    static const int ATTACKERS[6] = {4, 1, 3, 2, 6, 5}, MARKERS[6] = {1, 4, 2, 6, 3, 5};
    int placed = 0, rivals = !team * TEAM_SIZE;
    for (int n = 0; n < 6; n++) {
        int i = team * TEAM_SIZE + ATTACKERS[n];
        if (i == setPiece.taker || !people[i].active) continue;
        place_player(i, X[placed] * side + random01(), UPFIELD[placed] + random01());
        int marker = rivals + MARKERS[placed];
        if (people[marker].active)
            place_facing(marker, pitch_point(team, X[placed] * side, UPFIELD[placed] + 1.3f), corner);
        placed++;
    }
    if (placed == 6) return;
    int spare = rivals + MARKERS[placed];
    if (people[spare].active) place_facing(spare, pitch_point(team, side * 9, 58), corner);
}

static void place_corner(int team, Vec3 spot)
{
    int side       = spot.x > 0 ? 1 : -1;
    setPiece.taker = team * TEAM_SIZE + (side > 0 ? 3 : 2);
    if (!people[setPiece.taker].active) setPiece.taker = best_at(team, STAT_PASS);
    place_corner_box(team, spot, side);
    place_player(!team * TEAM_SIZE, 0, .8f);
    place_player(team * TEAM_SIZE, 0, 7);
    Player *taker = people + setPiece.taker;
    Vec3 course   = normalize(flatten(sub(pitch_point(team, 0, 57), spot)));
    player_teleport(taker, sub(spot, scale(course, .1f)), heading_of(course));
    taker->center = flatten(add(spot, vec3(side * 1.1f, 0, attack_sign(team) > 0 ? .5f : -.5f)));
    taker->a.pos  = taker->center;
}

/* The first defenders make the wall, 7 m from the ball and covering the near side; the others stand behind. */
static void place_free_kick_defence(int team, Vec3 spot, Vec3 goal)
{
    float distance = distance_flat(goal, spot);
    int wallSize = distance < 20 ? 3 : distance < 29 ? 2 : 0, inWall = 0;
    Vec3 course = normalize(flatten(sub(goal, spot))), side = vec3(-course.z, 0, course.x);
    Vec3 toPost = normalize(flatten(sub(add(goal, vec3(spot.x > 0 ? 1.3f : -1.3f, 0, 0)), spot)));
    Vec3 along  = vec3(-toPost.z, 0, toPost.x);
    for (int k = 1; k < TEAM_SIZE; k++) {
        int i = team * TEAM_SIZE + k;
        if (!people[i].active) continue;
        if (inWall < wallSize) {
            float aside = (inWall - (wallSize - 1) * .5f) * .52f;
            place_facing(i, add(spot, add(scale(toPost, 7), scale(along, aside))), spot);
            player_clip(people + i, CLIP_WALL, 0);
            people[i].state = ST_GESTURE;
            inWall++;
            continue;
        }
        Vec3 offset = add(scale(course, 8 + 1.6f * k), scale(side, (k & 1 ? 1 : -1) * (4.5f + .8f * k)));
        place_facing(i, inside_pitch(add(spot, offset), 2), spot);
    }
}

static void place_free_kick(int team, Vec3 spot)
{
    static const float AHEAD[6] = {7, 6, 12, -5, 2, -14}, ASIDE[6] = {8, -9, 0, 3, -14, -4}; /* m from the ball */
    Vec3 goal      = target_goal(team);
    float distance = distance_flat(goal, spot);
    Vec3 course = normalize(flatten(sub(goal, spot))), side = vec3(-course.z, 0, course.x);
    setPiece.taker = best_at(team, distance < 27 ? STAT_SHOT : STAT_PASS);
    player_teleport(people + setPiece.taker, add(spot, add(scale(course, -2.1f), scale(side, -.5f))),
                    heading_of(course));
    place_free_kick_defence(!team, spot, goal);
    int placed = 0;
    for (int i = team * TEAM_SIZE + 1; i < team * TEAM_SIZE + TEAM_SIZE; i++) {
        if (i == setPiece.taker || !people[i].active) continue;
        Vec3 offset = add(scale(course, minf(AHEAD[placed], distance - 3)), scale(side, ASIDE[placed]));
        place_facing(i, inside_pitch(add(spot, offset), 2), spot);
        placed++;
    }
    place_player(!team * TEAM_SIZE, spot.x > 0 ? -.8f : .8f, .7f);
    place_player(team * TEAM_SIZE, 0, 5);
}

static void place_penalty(int team, Vec3 spot)
{
    Vec3 goal      = target_goal(team);
    setPiece.taker = best_at(team, STAT_SHOT);
    for (int i = 0; i < PLAYERS; i++) {
        int k = i % TEAM_SIZE;
        if (k == 0 || i == setPiece.taker || !people[i].active) continue;
        float x = (k - TEAM_SIZE * .5f) * 3 + (i > TEAM_SIZE ? 1.1f : -1.1f);
        float u = PITCH_LENGTH - AREA_DEPTH - 2.2f - .6f * (k & 1);
        place_facing(i, pitch_point(team, x, u), goal);
    }
    place_player(!team * TEAM_SIZE, 0, .15f);
    place_player(team * TEAM_SIZE, 0, 5);
    Vec3 course = normalize(flatten(sub(goal, spot)));
    player_teleport(people + setPiece.taker, add(spot, add(scale(course, -2.1f), vec3(.6f, 0, 0))), heading_of(course));
}

static void enter_restart(int phase, int team, Vec3 spot)
{
    game.possession = team;
    dive_clear();
    for (int i = 0; i < PLAYERS && phase != PH_THROW_IN; i++)
        people[i].state = ST_FREE;
    place_ball(spot);
    /* only where everybody is placed again, so that nobody turns into someone else in plain sight */
    if (phase == PH_KICK_OFF || phase == PH_FREE_KICK || phase == PH_GOAL_KICK || phase == PH_CORNER) apply_subs();
    if (phase == PH_KICK_OFF) place_kick_off(team);
    if (phase == PH_THROW_IN) choose_thrower(team, spot);
    if (phase == PH_GOAL_KICK) place_goal_kick(team, spot);
    if (phase == PH_CORNER) place_corner(team, spot);
    if (phase == PH_FREE_KICK) place_free_kick(team, spot);
    if (phase == PH_PENALTY) place_penalty(team, spot);
    int inwards = spot.x > 0 ? -1 : 1;
    player_teleport(people + REFEREE, inside_pitch(add(spot, vec3(inwards * 8, 0, attack_sign(team) * 3)), 1),
                    heading_of(vec3(-inwards, 0, 0)));
    if (phase == PH_THROW_IN) cameraCut = 0;
    game.lead = setPiece.taker;
}

static void clear_plans(int phase)
{
    if (powers.kind) power_fail(.6f);
    powers.ballPower = 0;
    powers.iceTime   = 0;
    pending.on       = 0;
    chargeButton[0]  = 0;
    chargeButton[1]  = 0;
    setPiece.taker   = -1;
    setPiece.stage   = 0;
    setPiece.t       = 1.0f + 1.1f * random01();
    for (int i = 0; i < PLAYERS; i++) {
        people[i].queued.t  = 0;
        people[i].routeTime = 0;
        if (phase != PH_FOUL && phase != PH_GOAL && people[i].arms != ARMS_HOLD) people[i].arms = ARMS_NONE;
    }
}

/* Restarts read from `pending` who takes them and where. */
void phase_enter(int phase)
{
    clear_plans(phase);
    game.phase     = phase;
    game.phaseTime = 0;
    game.card      = phase == PH_CARD || phase == PH_FOUL ? foul.card : CARD_NONE;
    switch (phase) {
    case PH_GOAL:
        bonusTime += 25;
        break;
    case PH_FOUL:
        bonusTime += 15;
        break;
    case PH_CARD:
        enter_card();
        break;
    case PH_FULL_TIME:
        game.possession = game.score[1] > game.score[0];
        /* fall through */
    case PH_HALF_TIME:
        emit(EV_WHISTLE);
        windup_cancel();
        break;
    default:
        enter_restart(phase, pending.team, pending.p);
    }
}

/* ---- each phase, step by step ---- */

static int just_reached(float t, float moment, float dt)
{
    return t > moment && t < moment + dt;
}

/* The two teams and the referee line up in front of the camera. */
static void walkout_step(float t)
{
    Vec3 ahead = direction(cameraYaw), side = vec3(-ahead.z, 0, ahead.x);
    for (int i = 0; i < PEOPLE; i++) {
        Player *self = people + i;
        float place  = i == REFEREE ? 0 : i < TEAM_SIZE ? (i + 1) * 1.05f : -(i - TEAM_SIZE + 1) * 1.05f;
        Vec3 spot    = add(vec3(0, 0, PITCH_LENGTH * .5f), add(scale(ahead, 1.5f), scale(side, place)));
        self->target = cameraYaw + PI;
        if (self->state == ST_FREE) go_to(self, spot, 2.1f, 0);
    }
    if (t <= 8.5f) return;
    kick_off(config.seed & 1);
    emit(EV_WHISTLE);
}

static void goal_step(const PadInput *in, float t, float dt)
{
    celebrate_step(in, dt);
    if (t <= game.goalEnd + .7f) return;
    if (is_time_up())
        end_half();
    else
        kick_off(!game.lastGoal);
}

static void restart_after_foul(void)
{
    pending.team = !people[foul.offender].team;
    pending.p    = foul.spot;
    pending.p.y  = BALL_RADIUS;
    if (foul.isPenalty) {
        int isFarGoal = target_goal(pending.team).z > 1;
        pending.p     = vec3(0, BALL_RADIUS, isFarGoal ? PITCH_LENGTH - PENALTY_DISTANCE : PENALTY_DISTANCE);
    }
    phase_enter(foul.isPenalty ? PH_PENALTY : PH_FREE_KICK);
}

static void foul_step(float t, float dt)
{
    Player *offender = people + foul.offender, *referee = people + REFEREE;
    idle_walk();
    for (int i = 0; i < PLAYERS && just_reached(t, .6f, dt); i++) { /* the tired ones get their breath back */
        Player *self = people + i;
        if (i % TEAM_SIZE == 0 || i == foul.offender || i == foul.victim || !self->active || self->state != ST_FREE)
            continue;
        if (stamina_max(i) < .42f && self->wantedSpeed < .1f)
            play_gesture(self, CLIP_REACT_EXHAUSTED, .21f * (i % 3), .35f);
    }
    if (referee->state == ST_FREE) go_to(referee, add(foul.spot, vec3(0, 0, 1.5f)), 6, 0);
    if (just_reached(t, .5f, dt) && offender->state == ST_FREE) {
        player_clip(offender, CLIP_REACT_PROTEST, .3f);
        offender->state = ST_GESTURE;
    }
    if (t <= 2.0f) return;
    if (foul.card) {
        phase_enter(PH_CARD);
        return;
    }
    dive_clear();
    restart_after_foul();
}

static int reaction_to_red_card(int i, int isTeamMate)
{
    if (isTeamMate) return i & 1 ? CLIP_REACT_COMPLAIN : CLIP_REACT_REGRET;
    return i & 1 ? CLIP_REACT_HANDS_ON_HIPS : CLIP_REACT_APPLAUSE;
}

static void card_step(float t)
{
    Player *offender = people + foul.offender, *referee = people + REFEREE;
    int isSentOff = foul.card > CARD_YELLOW;
    idle_walk();
    if (t > .9f && offender->state == ST_FREE)
        play_gesture(offender, isSentOff ? CLIP_SENT_OFF : CLIP_REACT_PROTEST, 0, .3f);
    for (int i = 0; i < PLAYERS; i++) {
        Player *self = people + i;
        if (i % TEAM_SIZE == 0 || i == foul.offender || i == foul.victim || !self->active || self->state != ST_FREE)
            continue;
        self->target = heading_of(sub(referee->center, self->center));
        if (isSentOff && t > 1.1f + .37f * ((i * 3) % TEAM_SIZE)) /* not all at once */
            play_gesture(self, reaction_to_red_card(i, self->team == offender->team), 0, .4f);
    }
    if (t <= (isSentOff ? 7.6f : 3.6f)) return;
    idle_gestures();
    if (isSentOff) {
        offender->active  = 0;
        offender->sentOff = 1;
    }
    referee->state = ST_FREE;
    restart_after_foul();
}

static void rest_players(void)
{
    for (int i = 0; i < PLAYERS; i++) {
        SquadSlot *squad  = squadSlot + i / TEAM_SIZE;
        float *stamina    = squad->stamina + squad->onPitch[i % TEAM_SIZE];
        *stamina          = minf(1, *stamina + .10f);
        people[i].stamina = minf(stamina_cap(i), people[i].stamina + .35f);
    }
}

static void half_time_step(float t)
{
    for (int i = 0; i < PEOPLE; i++) {
        Vec3 exit = vec3(PITCH_HALF_WIDTH - 2, 0, PITCH_LENGTH * .5f + (i - TEAM_SIZE) * .8f);
        if (people[i].state == ST_FREE) go_to(people + i, exit, 1.7f, 0);
    }
    if (t <= 6) return;
    game.half      = 2;
    game.addedTime = 0;
    matchClock     = 0;
    bonusTime      = 0;
    rest_players();
    kick_off(!(config.seed & 1));
    emit(EV_WHISTLE);
}

/* goalDifference: from the side of this player's team. */
static void react_to_result(int i, int goalDifference)
{
    static const signed char WINNERS[TEAM_SIZE] = {
        CLIP_REACT_FIST, CLIP_REACT_FIST, CLIP_HOP, CLIP_REACT_APPLAUSE, CLIP_CHEER, CLIP_HOP, CLIP_REACT_APPLAUSE};
    static const signed char LOSERS[TEAM_SIZE] = {CLIP_KEEPER_BEATEN,       CLIP_REACT_EXHAUSTED, CLIP_REACT_REGRET,
                                                  CLIP_REACT_HANDS_ON_HIPS, CLIP_KEEPER_BEATEN,   CLIP_REACT_EXHAUSTED,
                                                  CLIP_REACT_REGRET};
    if (goalDifference > 0)
        play_gesture(people + i, WINNERS[i % TEAM_SIZE], .19f * i, .4f);
    else if (goalDifference < 0)
        play_gesture(people + i, LOSERS[i % TEAM_SIZE], 0, .4f);
    else
        play_gesture(people + i, i & 1 ? CLIP_REACT_EXHAUSTED : CLIP_REACT_APPLAUSE, 0, .4f);
}

static void full_time_step(float t)
{
    int difference = game.score[0] - game.score[1];
    if (game.half == 3) difference = game.possession ? -1 : 1; /* decided on penalties */
    for (int i = 0; i < PLAYERS; i++) {
        Player *self = people + i;
        if (!self->active || self->state != ST_FREE) continue;
        self->wantedSpeed = 0;
        if (t > .4f + .33f * ((i * 3) % TEAM_SIZE)) react_to_result(i, i < TEAM_SIZE ? difference : -difference);
    }
    people[REFEREE].wantedSpeed = 0;
}

/* ---- in play ---- */

/* Whoever has just missed a shot regrets it; those nearby look, and some rivals celebrate. */
static void regret_miss(void)
{
    if (regretBy < 0 || !people[regretBy].active || people[regretBy].state != ST_FREE) return;
    int k          = regretBy;
    Player *missed = people + k;
    regretBy       = -1;
    play_gesture(missed, k & 1 ? CLIP_REACT_REGRET : CLIP_REACT_HANDS_ON_HIPS, 0, .25f);
    for (int i = 0; i < PLAYERS; i++) {
        Player *self = people + i;
        if (i % TEAM_SIZE == 0 || i == k || !self->active || self->state != ST_FREE) continue;
        if (distance_flat(self->center, missed->center) >= 14) continue;
        int isTeamMate = self->team == missed->team;
        self->target   = heading_of(sub(isTeamMate ? missed->center : ball.p, self->center));
        if (!isTeamMate && !(i & 1)) play_gesture(self, CLIP_REACT_FIST, .1f * (i % 3), .3f);
    }
}

/* The ball is dead but the next phase has not started: everybody slows down. */
static void dead_ball_step(float dt)
{
    pending.t -= dt;
    regret_miss();
    for (int i = 0; i < PLAYERS; i++)
        if (people[i].state == ST_FREE) people[i].wantedSpeed *= 1 - 2.5f * dt;
    if (people[0].state == ST_DIVE) keeper_ai(0);
    if (people[TEAM_SIZE].state == ST_DIVE) keeper_ai(TEAM_SIZE);
    if (pending.t > 0) return;
    if (is_time_up() && pending.phase != PH_GOAL && pending.phase != PH_FOUL)
        end_half();
    else
        phase_enter(pending.phase);
}

/* With the time up, the referee waits until the attack is over, but not for ever. */
static int should_whistle_end(void)
{
    if (!is_time_up()) return 0;
    int isInMidfield = ball.p.z > 20 && ball.p.z < 44;
    return isInMidfield || matchClock > (45 + game.addedTime) * 60 + 80 || inHands >= 0;
}

static void keeper_step(int i)
{
    int hasBallAtFeet = owner == i && inHands != i && people[i].state == ST_FREE;
    if (!hasBallAtFeet)
        keeper_ai(i);
    else if (is_cpu(people[i].team))
        cpu_on_ball(i);
}

static void play_step(const PadInput *in, float dt)
{
    if (pending.on) {
        dead_ball_step(dt);
        return;
    }
    if (should_whistle_end()) {
        end_half();
        return;
    }
    for (int team = 0; team < 2; team++) {
        if (is_cpu(team))
            helper[team] = upfield(team, ball.p) < 18 && awareness_of(team) > .6f;
        else
            human_control(team, in + config.human[team], dt);
    }
    for (int i = 0; i < PLAYERS; i++) {
        const Player *self = people + i;
        int isControlled   = !is_cpu(self->team) && controlled[self->team] == i;
        if (!self->active) continue;
        if (i % TEAM_SIZE == 0)
            keeper_step(i);
        else if (self->state == ST_FREE && !isControlled)
            outfield_ai(i);
    }
    owner_chase();
    referee_step();
}

static void clock_step(float dt)
{
    matchClock += dt * 45 / config.minutes;
    if (matchClock >= HALF_LENGTH && !game.addedTime) game.addedTime = 1 + (int)minf(4, bonusTime / 35);
}

void phase_step(const PadInput *in, float dt)
{
    float t       = game.phaseTime;
    int isRestart = game.phase == PH_KICK_OFF || (game.phase >= PH_FREE_KICK && game.phase <= PH_CORNER);
    if (isRestart || game.phase == PH_PLAY) clock_step(dt);
    if (isRestart) {
        set_piece_step(in, dt);
        referee_step();
        return;
    }
    switch (game.phase) {
    case PH_WALKOUT:
        walkout_step(t);
        break;
    case PH_GOAL:
        goal_step(in, t, dt);
        break;
    case PH_FOUL:
        foul_step(t, dt);
        break;
    case PH_CARD:
        card_step(t);
        break;
    case PH_HALF_TIME:
        half_time_step(t);
        break;
    case PH_FULL_TIME:
        full_time_step(t);
        break;
    case PH_SHOOTOUT:
        shootout_step(in, dt);
        break;
    case PH_CHAMPION:
        ceremony_step(t, dt);
        break;
    default:
        play_step(in, dt);
    }
}
