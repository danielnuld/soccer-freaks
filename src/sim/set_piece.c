/* Kick-offs, free kicks, corners, throw-ins, penalties and the shoot-out. */
#include "internal.h"

#define THROW_SECONDS  .42f /* from the start of the throw to letting go of the ball */
#define THROW_REACH    15   /* metres */
#define THROWER_OFFSET .32f /* metres outside the line */
#define SHOOT_RANGE    27   /* metres: the CPU usually shoots its free kicks from here */
#define DEFAULT_CHARGE .45f /* when the time to take a penalty runs out */
enum { PENALTIES_EACH = 5, PENALTY_BOXES = 10 };

enum { SLOT_BACK = 1, SLOT_STRIKER = 4 };

/* ---- taking it ---- */

static void throw_release(void)
{
    int i = setPiece.taker, receiver = setPiece.receiver;
    Player *thrower = people + i;
    Vec3 target     = add(people[receiver].center, scale(people[receiver].v, .5f));
    float distance  = distance_flat(target, ball.p);
    if (distance > THROW_REACH) {
        target   = add(ball.p, scale(normalize(flatten(sub(target, ball.p))), THROW_REACH));
        distance = THROW_REACH;
    }
    target   = inside_pitch(target, 1);
    target.y = .7f;
    ball.w   = vec3(0, 0, 0);
    ball.v   = ball_solve_launch(ball, target, .38f + distance / 15);
    inHands  = -1;
    owner    = -1;
    if (thrower->state != ST_STRIKE) thrower->arms = ARMS_THROW;
    thrower->noTouch            = .6f;
    lastTouch                   = i;
    lastKicker                  = i;
    receiverIndex               = receiver;
    people[receiver].routePoint = target;
    passInFlight                = 1;
    flightTime                  = 0;
    game.passes[thrower->team]++;
    coreEvents |= EV_HAND;
    emit(EV_PASS);
    game.phase     = PH_PLAY;
    game.phaseTime = 0;
    setPiece.stage = SET_PIECE_WAITING;
}

static void start_throw(int receiver)
{
    Player *thrower   = people + setPiece.taker;
    setPiece.receiver = receiver;
    setPiece.stage    = SET_PIECE_THROWING;
    setPiece.t        = THROW_SECONDS;
    if (thrower->a.clip >= 0) return;
    thrower->arms = ARMS_NONE;
    player_play(thrower, CLIP_THROW_IN, CLIP_CONTACT_TIME[CLIP_THROW_IN] - THROW_SECONDS,
                heading_of(sub(people[receiver].center, thrower->center)), .15f);
    thrower->state     = ST_STRIKE;
    thrower->clipTime  = 0;
    thrower->stateTime = .8f;
}

/* The strongest one waiting in the area, with some luck. */
static int corner_target(int team, int taker)
{
    int found  = -1;
    float best = -9;
    for (int k = team * TEAM_SIZE + 1; k < team * TEAM_SIZE + TEAM_SIZE; k++) {
        if (k == taker || !people[k].active || upfield(team, people[k].center) <= 47) continue;
        float value = people[k].skill[STAT_PHYSICAL] + random01() * .8f;
        if (value <= best) continue;
        best  = value;
        found = k;
    }
    return found < 0 ? active_player_from(team, SLOT_STRIKER) : found;
}

static void cross_corner(int taker)
{
    int team     = people[taker].team;
    int side     = ball.p.x > 0 ? 1 : -1;
    float luck   = random01();
    int receiver = corner_target(team, taker);
    Vec3 center  = people[receiver].center;
    Vec3 target =
        pitch_point(team, center.x + (luck - .5f) * 1.6f * side, clampf(upfield(team, center) + 1.2f, 50, 58.5f));
    float error = 2.2f * (1.1f - people[taker].skill[STAT_PASS]);
    target.y    = 1.95f;
    target.x += bell_noise() * error;
    target.z += bell_noise() * error;
    windup.isShot               = 0;
    windup.isPass               = 1;
    windup.launch               = LAUNCH_AIR;
    windup.side                 = 30 * side * attack_sign(team);
    windup.lift                 = -10;
    windup.arrival              = .55f + distance_flat(target, ball.p) / 19;
    receiverIndex               = receiver;
    people[receiver].routePoint = flatten(target);
    people[receiver].routeTime  = windup.arrival + 1.25f;
    windup_start(taker, CLIP_PLACED, .9f, target, ball.p, CAP_FOOT_R, 1);
}

static void take_penalty(int i, int buttons, float charge, Vec3 stick)
{
    if (!buttons) {
        cpu_shoot(i, 1);
        return;
    }
    int kind = shot_kind_for(buttons);
    if (kind == SHOT_CHIP) kind = SHOT_PLACED;
    float x = clampf(stick.x * 1.05f, -1, 1) * 3.24f;
    shoot_at(i, kind, x, .25f + 1.8f * minf(charge, .86f), charge, .6f, 1);
}

static int pass_kind_for(int buttons)
{
    if (buttons & BTN_CROSS) return BTN_CROSS;
    return buttons & BTN_THROUGH ? BTN_THROUGH : BTN_PASS;
}

static int wants_to_shoot(int team, int buttons)
{
    if (game.phase != PH_FREE_KICK) return 0;
    if (buttons) return (buttons & BTN_SHOOT) != 0;
    return distance_flat(target_goal(team), ball.p) < SHOOT_RANGE && random01() < .85f;
}

/* buttons: what a person released, with its charge and stick; 0 when the CPU decides. */
static void take_set_piece(int buttons, float charge, Vec3 stick)
{
    int i = setPiece.taker, team = people[i].team, phase = game.phase;
    int kind       = BTN_PASS, receiver;
    setPiece.stage = SET_PIECE_TAKEN;
    if (phase == PH_KICK_OFF) {
        receiver = choose_receiver(i, length(stick) > .3f ? stick : vec3(0, 0, -attack_sign(team)), .35f);
        pass_to(i, receiver, BTN_PASS);
        return;
    }
    if (phase == PH_PENALTY || phase == PH_SHOOTOUT) {
        take_penalty(i, buttons, charge, stick);
        return;
    }
    if (wants_to_shoot(team, buttons)) {
        if (buttons)
            perform_action(i, buttons, charge, stick, 1);
        else
            cpu_shoot(i, 1);
        return;
    }
    if (buttons) {
        receiver = choose_receiver(i, stick, charge);
        kind     = pass_kind_for(buttons);
    } else {
        float value;
        receiver = best_pass(i, &value, &kind);
    }
    if (receiver < 0) {
        receiver = active_player_from(team, SLOT_STRIKER);
        if (receiver == i) receiver = active_player_from(team, SLOT_BACK);
    }
    if (phase == PH_THROW_IN)
        start_throw(receiver);
    else if (phase == PH_CORNER && !(buttons & BTN_PASS))
        cross_corner(i);
    else
        pass_to(i, receiver, kind);
}

/* ---- the keeper against a penalty ---- */

/* The person holds the stick to one side; without it the keeper stays in the middle.
   x: where the shot goes, seen from the goal. */
static void dive_by_stick(int i, float stick, float x)
{
    if (absf(stick) < .3f) {
        if (absf(x) < 1.3f)
            dive_at_shot(i, .1f);
        else
            dive_wrong(i, .3f);
    } else if (stick * x > 0)
        dive_at_shot(i, .25f * random01());
    else
        dive_wrong(i, (stick > 0 ? 1 : -1) * 2.2f);
}

static void dive_by_guess(int i, float x)
{
    float reflexes = people[i].skill[KEEPER_REFLEXES];
    if (random01() < .46f + .22f * reflexes)
        dive_at_shot(i, random01() * (.55f - .3f * reflexes));
    else if (x > .4f)
        dive_wrong(i, -2.2f);
    else if (x < -.4f)
        dive_wrong(i, 2.2f);
    else
        dive_wrong(i, random01() < .5f ? 2.f : -2.f);
}

void keeper_guess_penalty(int i)
{
    const Player *keeper = people + i;
    int side             = own_side(keeper->team);
    float x              = side ? -windup.target.x : windup.target.x;
    flightTime           = 0;
    canCatch = random01() < .42f + .4f * keeper->skill[KEEPER_HANDLING] + .3f * smoothstep(2.2f, .8f, absf(x));
    if (is_cpu(keeper->team))
        dive_by_guess(i, x);
    else {
        float stick = aimStickX[config.human[keeper->team]];
        dive_by_stick(i, side ? -stick : stick, x);
    }
    if (!keeperDive.on) dive_late(i, x, 1); /* going wide: the keeper dives all the same */
}

/* ---- end of the half ---- */

void go_to_shootout(void)
{
    game.half = 3;
    phase_enter(PH_SHOOTOUT);
    shootoutTurn = (ShootoutTurn){0};
}

void end_half(void)
{
    pending.on = 0;
    pending.p  = vec3(0, BALL_RADIUS, PITCH_LENGTH * .5f);
    if (game.half == 1)
        phase_enter(PH_HALF_TIME);
    else if (config.knockout && game.score[0] == game.score[1]) {
        emit(EV_WHISTLE);
        go_to_shootout();
    } else
        phase_enter(PH_FULL_TIME);
}

int is_time_up(void)
{
    return game.addedTime && matchClock > (45 + game.addedTime) * 60;
}

/* ---- waiting for the taker ---- */

/* 1 on the frame when a person starts running out of time. */
static int is_warning_time(float waited, float dt)
{
    const float limit = HURRY_LIMIT - HURRY_WARNING;
    return waited > limit && waited - dt <= limit;
}

/* Throw-ins and goal kicks: play goes on around the taker. */
static void move_around(int k)
{
    Player *person = people + k;
    int taker = setPiece.taker, team = people[taker].team;
    float inward = ball.p.x > 0 ? -1 : 1;
    presser[0]   = -1;
    presser[1]   = -1;
    if (person->team == team) {
        support_attack(k);
        if (game.phase == PH_THROW_IN && k == active_player_from(team, taker % TEAM_SIZE + 1)) {
            Vec3 offer = add(ball.p, vec3(5.5f * inward, 0, attack_sign(team) * 2));
            go_to(person, inside_pitch(offer, 1), 4.8f, distance_flat(ball.p, person->center) < 7);
        }
        return;
    }
    defend_zone(k);
    if (distance_flat(person->goalPos, ball.p) >= 4) return;
    Vec3 pitchSide = add(ball.p, vec3(-2 * inward, 0, 0));
    Vec3 away      = normalize(flatten(sub(person->goalPos, pitchSide)));
    go_to(person, add(ball.p, scale(away, 4.5f)), 4, 1);
}

static void wait_for_taker(int k)
{
    Player *person = people + k;
    int phase = game.phase, team = people[setPiece.taker].team;
    person->target = heading_of(sub(ball.p, person->center));
    if (k % TEAM_SIZE == 0) {
        if (phase != PH_PENALTY || person->team == team) {
            keeper_ai(k);
            return;
        }
        person->wantedSpeed = 0;
        person->strafe      = 1;
    } else if (phase == PH_THROW_IN || phase == PH_GOAL_KICK)
        move_around(k);
    else if (phase == PH_CORNER && person->team == team && game.phaseTime > setPiece.t * .6f)
        go_to(person, person->goalPos, 2, 1);
    else
        person->wantedSpeed = 0;
}

/* Sends the thrower to the line and gives them the ball. Returns 0 while they are still on the way. */
static int ready_to_throw(void)
{
    int i           = setPiece.taker;
    Player *thrower = people + i;
    float line      = PITCH_HALF_WIDTH + THROWER_OFFSET;
    float infield   = ball.p.x > 0 ? -PI * .5f : PI * .5f;
    Vec3 spot       = vec3(ball.p.x > 0 ? line : -line, 0, pending.p.z);
    float distance  = distance_flat(thrower->center, spot);
    if (inHands != i) {
        if (distance >= .45f && game.phaseTime <= 3.2f) {
            go_to(thrower, spot, 5.6f, 0);
            return 0;
        }
        if (distance > 1) player_teleport(thrower, spot, 0);
        inHands       = i;
        thrower->arms = ARMS_UP;
        setPiece.t    = game.phaseTime + .7f + .7f * random01();
        if (thrower->state != ST_FREE) player_release_clip(thrower);
    }
    thrower->wantedSpeed = 0;
    thrower->strafe      = 0;
    thrower->target      = infield;
    return 1;
}

/* Returns 0 when the person let the time run out and somebody else has to decide. */
static int person_takes(const PadInput *in, float dt)
{
    int i = setPiece.taker, team = people[i].team, pad = config.human[team];
    float charge     = 0;
    float waited     = game.phaseTime;
    Vec3 stick       = stick_direction(in + pad);
    controlled[team] = i;
    if (game.phase == PH_THROW_IN && length(stick) > .3f) people[i].target = heading_of(stick);
    int buttons = charge_update(pad, in + pad, dt, &charge);
    if (buttons && waited > .35f) {
        take_set_piece(buttons, charge, stick);
        return 1;
    }
    if (waited < HURRY_LIMIT) {
        if (is_warning_time(waited, dt)) emit(EV_WHISTLE);
        return 1;
    }
    if (game.phase != PH_PENALTY) return 0;
    take_set_piece(BTN_SHOOT, DEFAULT_CHARGE, stick);
    return 1;
}

void set_piece_step(const PadInput *in, float dt)
{
    Player *taker = people + setPiece.taker;
    int phase     = game.phase;
    for (int k = 0; k < PLAYERS; k++) {
        if (people[k].active && k != setPiece.taker && people[k].state == ST_FREE) wait_for_taker(k);
    }
    if (setPiece.stage == SET_PIECE_THROWING) {
        setPiece.t -= dt;
        if (setPiece.t <= 0) throw_release();
        return;
    }
    if (setPiece.stage == SET_PIECE_TAKEN) return;
    taker->target = heading_of(sub(ball.p, taker->center));
    if (phase == PH_THROW_IN) {
        if (!ready_to_throw()) return;
    } else if (phase != PH_CORNER)
        taker->wantedSpeed = 0;
    if (!is_cpu(taker->team) && person_takes(in, dt)) return;
    if (is_time_up() && phase != PH_PENALTY && phase != PH_FREE_KICK)
        end_half();
    else if (game.phaseTime > setPiece.t)
        take_set_piece(0, 0, vec3(0, 0, 0));
}

/* ---- shoot-out ---- */

static int next_taker(int team)
{
    static const int order[TEAM_SIZE] = {4, 3, 2, 6, 5, 1, 0};
    int i                             = -1;
    for (int n = 0; n < PLAYERS; n++) {
        i = team * TEAM_SIZE + order[(game.penaltiesTaken[team] + n) % TEAM_SIZE];
        if (people[i].active) break;
    }
    return i;
}

static void shootout_place(void)
{
    int team = shootoutTurn.turn, taker = next_taker(team);
    int ownKeeper = team * TEAM_SIZE, rivalKeeper = !team * TEAM_SIZE;
    dive_clear();
    for (int k = 0; k < PLAYERS; k++)
        people[k].state = ST_FREE;
    place_ball(vec3(0, BALL_RADIUS, PENALTY_DISTANCE));
    net_init();
    netSide = 0;
    for (int k = 0; k < PLAYERS; k++) {
        if (!people[k].active) continue;
        float x = (k % TEAM_SIZE - TEAM_SIZE / 2) * 1.1f + (k < TEAM_SIZE ? -5 : 5);
        player_teleport(people + k, vec3(x, 0, 32), PI);
    }
    player_teleport(people + rivalKeeper, vec3(0, 0, .15f), 0);
    if (taker != ownKeeper) player_teleport(people + ownKeeper, vec3(12, 0, 5), -PI * .5f);
    player_teleport(people + taker, vec3(-.6f, 0, PENALTY_DISTANCE + 2.1f), PI);
    player_teleport(people + PLAYERS, vec3(7, 0, 8), -PI * .7f);
    setPiece.taker     = taker;
    setPiece.stage     = SET_PIECE_WAITING;
    setPiece.t         = 1.7f + random01();
    shootoutTurn.t     = 0;
    shootoutTurn.stage = SHOOTOUT_AIMING;
    game.lead          = taker;
    game.rival         = rivalKeeper;
    game.possession    = team;
}

static void shootout_aim(const PadInput *in, float dt)
{
    int team = shootoutTurn.turn, isCpu = is_cpu(team);
    float limit = isCpu ? setPiece.t : HURRY_LIMIT;
    Vec3 stick  = vec3(0, 0, 0);
    if (!isCpu) {
        int pad = config.human[team];
        float charge;
        stick            = stick_direction(in + pad);
        controlled[team] = setPiece.taker;
        int buttons      = charge_update(pad, in + pad, dt, &charge);
        if (buttons && shootoutTurn.t > .5f && !setPiece.stage) take_set_piece(buttons | BTN_SHOOT, charge, stick);
    }
    if (!setPiece.stage && shootoutTurn.t > limit)
        take_set_piece(isCpu ? 0 : BTN_SHOOT, DEFAULT_CHARGE, stick);
    else if (!isCpu && is_warning_time(shootoutTurn.t, dt))
        emit(EV_WHISTLE);
    if (setPiece.stage && !windup.on) {
        shootoutTurn.stage = SHOOTOUT_IN_FLIGHT;
        shootoutTurn.t     = 0;
    }
}

static void shootout_watch(void)
{
    int team = shootoutTurn.turn, isGoal = goalDone;
    int isOver = isGoal || inHands >= 0 || shootoutTurn.t > 2.4f || (ball.v.z > .4f && shootoutTurn.t > .15f) ||
                 (ball.p.z < -.3f && !ballInGoal);
    if (!isOver) return;
    int box = game.penaltiesTaken[team];
    if (box < PENALTY_BOXES)
        game.penaltiesTaken[team]++;
    else
        box = PENALTY_BOXES - 1;
    game.shootout[team][box] = isGoal;
    emit(EV_WHISTLE);
    shootoutTurn.stage = SHOOTOUT_REACTION;
    shootoutTurn.t     = 0;
    Player *taker      = people + setPiece.taker;
    if (taker->state != ST_FREE && taker->state != ST_STRIKE) return;
    if (taker->state == ST_STRIKE) player_release_clip(taker);
    player_clip(taker, isGoal ? CLIP_CHEER : CLIP_REACT_REGRET, .3f);
    taker->state = ST_GESTURE;
}

/* The team that can no longer be caught, or -1. */
static int shootout_winner(void)
{
    const int *taken = game.penaltiesTaken;
    int goals[2]     = {0, 0}, left[2];
    if (taken[0] != taken[1] && taken[0] > PENALTIES_EACH) return -1; /* sudden death: the second one still answers */
    for (int team = 0; team < 2; team++) {
        left[team] = taken[team] < PENALTIES_EACH ? PENALTIES_EACH - taken[team] : 0;
        for (int k = 0; k < taken[team]; k++)
            goals[team] += game.shootout[team][k];
    }
    if (goals[0] > goals[1] + left[1]) return 0;
    return goals[1] > goals[0] + left[0] ? 1 : -1;
}

static void shootout_next(void)
{
    int winner = shootout_winner(), *taken = game.penaltiesTaken;
    if (winner >= 0) {
        dive_clear();
        phase_enter(PH_FULL_TIME);
        game.possession = winner;
        return;
    }
    /* ponytail: only ten boxes are kept; from the tenth round on the last one is reused until somebody wins */
    if (taken[0] == PENALTY_BOXES && taken[1] == PENALTY_BOXES && shootoutTurn.turn == 1) {
        taken[0] = PENALTY_BOXES - 1;
        taken[1] = PENALTY_BOXES - 1;
    }
    shootoutTurn.turn ^= 1;
    shootout_place();
}

void shootout_step(const PadInput *in, float dt)
{
    if (game.phaseTime <= dt * 1.5f) shootout_place();
    shootoutTurn.t += dt;
    idle_walk();
    int rivalKeeper               = !shootoutTurn.turn * TEAM_SIZE;
    Player *keeper                = people + rivalKeeper;
    people[setPiece.taker].target = PI;
    if (keeper->state == ST_DIVE)
        keeper_ai(rivalKeeper);
    else {
        keeper->target = 0;
        keeper->strafe = 1;
    }
    if (shootoutTurn.stage == SHOOTOUT_AIMING)
        shootout_aim(in, dt);
    else if (shootoutTurn.stage == SHOOTOUT_IN_FLIGHT)
        shootout_watch();
    else if (shootoutTurn.t >= 2.1f)
        shootout_next();
}
