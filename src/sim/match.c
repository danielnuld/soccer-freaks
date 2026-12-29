/* The match, frame by frame, and what the rest of the game asks it. */
#include "internal.h"

#define BALL_STEPS   240    /* ball steps per second */
#define LONGEST_STEP .0345f /* seconds: a bit over 1/30, so that a frame at 30 per second is a single step */
#define SLOW_MOTION  .38f   /* while a power is being cast, to give time to answer it */
#define FULL_CHARGE  .85f   /* seconds holding the button; the same as in human.c */
#define CHAMPION_END 31.6f  /* seconds: when the camera has nothing left to show */

/* ---- one step ---- */

static void tick_person(Player *person, float dt)
{
    person->clipTime += dt;
    person->penalised     = maxf(0, person->penalised - dt);
    person->noTouch       = maxf(0, person->noTouch - dt);
    person->touchCooldown = maxf(0, person->touchCooldown - dt);
    person->thinkTime -= dt;
    person->routeTime = maxf(0, person->routeTime - dt);
    person->queued.t  = maxf(0, person->queued.t - dt);
    if ((person->arms == ARMS_THROW || person->arms == ARMS_ROLL) && person->noTouch <= 0 && !windup.on)
        person->arms = ARMS_NONE;
    if (person->teleported) return;
    person->centerPrev = person->center;
    for (int k = 0; k < CAPSULE_COUNT; k++) {
        person->a.capsulesPrev[k][0] = person->a.capsules[k][0];
        person->a.capsulesPrev[k][1] = person->a.capsules[k][1];
    }
}

static void tick_clocks(float dt)
{
    int isLoose = owner < 0 && inHands < 0 && receiverIndex < 0 && !windup.on;
    game.phaseTime += dt;
    flightTime += dt;
    holdTime += dt;
    goalTime += dt;
    looseTime = isLoose ? looseTime + dt : 0;
    for (int i = 0; i < PEOPLE; i++)
        tick_person(people + i, dt);
}

static void tackle_step(int i, float dt)
{
    Player *tackler = people + i;
    if (tackler->clipTime >= .17f && !tackler->outcome) tackle_resolve(i);
    if (tackler->state != ST_TACKLE) return;
    if (tackler->outcome == 2) late_tackle(i, dt);
    if (tackler->a.clip < 0) {
        if (tackler->clipTime < .3f) {
            tackler->footTarget = ball.p;
            tackler->footWeight = 1;
        } else
            tackler->wantedSpeed = 1.5f;
        player_move(tackler, dt);
    }
    if (tackler->clipTime < tackler->stateTime) return;
    if (tackler->a.clip >= 0) player_release_clip(tackler);
    tackler->state = ST_FREE;
}

static void strike_step(int i)
{
    Player *kicker  = people + i;
    int isWindingUp = windup.on && windup.kicker == i;
    int isVolley    = isWindingUp && !windup.isDeadBall && !windup.released && windup.contactPoint.y > .3f &&
                   windup.launch == LAUNCH_AIR && kicker->a.clip != CLIP_HEADER && kicker->a.clip != CLIP_BICYCLE_KICK;
    if (isVolley) {
        kicker->footTarget = windup.contactPoint;
        kicker->footWeight = 1 - clampf(windup.timeLeft / .2f, 0, 1);
    }
    if (kicker->clipTime >= kicker->stateTime && !isWindingUp) player_release_clip(kicker);
}

static void dribble_step(int i, float dt)
{
    Player *dribbler = people + i;
    if (owner == i && !pending.on) {
        skill_step(i, dt);
        return;
    }
    if (dribbler->a.clip >= 0) player_release_clip(dribbler);
    dribbler->state = ST_FREE;
}

static void act(int i, float dt)
{
    Player *person = people + i;
    switch (person->state) {
    case ST_FREE:
        player_move(person, dt);
        break;
    case ST_TACKLE:
        tackle_step(i, dt);
        break;
    case ST_SLIDE:
        slide_step(i);
        if (person->clipTime >= person->stateTime) player_release_clip(person);
        break;
    case ST_FALL:
        if (person->clipTime >= person->stateTime) player_release_clip(person);
        break;
    case ST_STRIKE:
        strike_step(i);
        break;
    case ST_SKILL:
        dribble_step(i, dt);
        break;
    }
    if (i < PLAYERS && person->state != ST_DIVE && game.phase != PH_CHAMPION) windup_adjust(person, dt);
}

/* Until the contact, the foot that commits the foul goes to the ankle: it has to be seen. */
static void aim_foul(float dt)
{
    if (foul.contactTime <= 0) return;
    Player *offender = people + foul.offender;
    foul.contactTime -= dt;
    offender->footTarget = ankle_of(people + foul.victim, offender->center);
    offender->footWeight = 1;
}

static void pose_person(int i, float dt)
{
    Player *person = people + i;
    if (person->state == ST_DIVE)
        dive_pose(person, dt);
    else {
        player_pose(person, dt, i == owner ? add(person->a.pos, scale(direction(person->a.yaw), 5)) : ball.p);
        if (i < PLAYERS) keeper_pose_hands(person, dt);
    }
    int wasTeleported = person->teleported;
    Vec3 before       = person->centerPrev;
    player_finish_pose(person);
    if (person->a.clip < 0 || wasTeleported) return;
    /* a clip moves the body on its own: the speed comes from where it went */
    Vec3 velocity = scale(sub(person->center, before), 1 / dt);
    float speed   = length(velocity);
    if (speed > 8) velocity = scale(velocity, 8 / speed);
    person->v = add(person->v, scale(sub(velocity, person->v), .4f));
}

/* Called right after a dead ball was struck. */
static int was_penalty(void)
{
    if (game.phase == PH_SHOOTOUT) return 1;
    return game.phase == PH_PLAY && game.phaseTime == 0 &&
           absf(absf(ball.p.z - PITCH_LENGTH * .5f) - (PITCH_LENGTH * .5f - PENALTY_DISTANCE)) < 1.f &&
           absf(hitPoint.x) < .1f;
}

static void ball_frame(float dt)
{
    static float remainder; /* of a ball step, left for the next frame */
    remainder += dt * BALL_STEPS;
    int steps = (int)(remainder + .001f);
    remainder -= steps;
    int wasWindingUp = windup.on, wasShot = windup.isShot;
    ballCaught = inHands >= 0;
    for (int k = 0; k < steps; k++) {
        ball_step((k + 1.f) / steps, 1 / dt);
        ballCaught = inHands >= 0;
    }
    if (!wasWindingUp || windup.on) return;
    if (wasShot && setPiece.stage == SET_PIECE_TAKEN && was_penalty())
        keeper_guess_penalty(people[setPiece.taker].team ? 0 : TEAM_SIZE);
    setPiece.stage = game.phase == PH_SHOOTOUT ? SET_PIECE_TAKEN : SET_PIECE_WAITING;
}

static void publish_person(int i)
{
    const Player *person = people + i;
    PlayerView *view     = views + i;
    int isControlled     = i < PLAYERS && !is_cpu(person->team) && controlled[person->team] == i;
    int clipTurns        = person->a.clip >= 0 && person->state != ST_DIVE;
    view->active         = person->active;
    view->pos            = person->center;
    view->yaw            = clipTurns ? person->a.yaw + person->a.pose[P_PTW] : person->a.yaw;
    view->speed          = length(person->v);
    view->stamina        = person->stamina;
    view->clip           = person->a.clip;
    view->yellows        = person->yellow;
    view->sentOff        = person->sentOff;
    view->controller     = isControlled ? config.human[person->team] : -1;
    view->bones          = person->a.bones;
}

static void publish(float dt)
{
    if (owner >= 0 && game.phase == PH_PLAY) possessionTime[people[owner].team] += dt;
    float owned             = possessionTime[0] + possessionTime[1];
    game.possessionShare[0] = owned > 0 ? possessionTime[0] / owned : .5f;
    game.possessionShare[1] = 1 - game.possessionShare[0];
    if (game.half < 3) {
        int seconds = (game.half > 1 ? 45 : 0) * 60 + (int)matchClock;
        game.minute = seconds / 60;
        game.second = seconds % 60;
    }
    game.receiver = receiverIndex;
    events |= coreEvents;
    coreEvents = 0;
    if (netAlive) {
        for (int k = 0; k < NET_POINTS; k++)
            pitchNet[netSide][k] = to_goal_space(net[k], netSide);
    }
    for (int i = 0; i < PEOPLE; i++)
        publish_person(i);
}

static int is_ball_dead_for_long(void)
{
    return game.phase == PH_GOAL || game.phase == PH_CARD || game.phase == PH_FULL_TIME || game.phase == PH_CHAMPION;
}

static void frame_step(const PadInput *in, float dt)
{
    static int frame;
    frame++;
    coreEvents = 0;
    tick_clocks(dt);
    if (!is_ball_dead_for_long()) path_predict();
    if (frame % 6 == 0) assign_marks(frame / 6 & 1);
    powers_step(dt);
    phase_step(in, dt);
    prevButtons[0] = in[0].buttons;
    prevButtons[1] = in[1].buttons;
    for (int i = 0; i < PEOPLE; i++) {
        if (people[i].active) act(i, dt);
    }
    aim_foul(dt);
    if (game.phase != PH_CHAMPION) resolve_bumps(dt);
    for (int i = 0; i < PEOPLE; i++) {
        if (people[i].active) pose_person(i, dt);
    }
    ball_frame(dt);
    publish(dt);
}

/* ---- tactics and squad ---- */

static int prevPad[2]; /* buttons of each team in the last frame, for the d-pad */

static void choose_tactics(int team, int buttons)
{
    int pressed   = buttons & ~prevPad[team];
    prevPad[team] = buttons;
    if (pressed & BTN_PICK_POWER) chosenPower[team] = chosenPower[team] % POWER_ICE + 1;
    if (pressed & (BTN_LEFT | BTN_RIGHT))
        formation[team] = (formation[team] + (pressed & BTN_RIGHT ? 1 : FORMATIONS - 1)) % FORMATIONS;
    if (pressed & BTN_UP) tactic[team] = tactic[team] == TACTIC_HOLD ? TACTIC_BALANCED : TACTIC_ATTACK;
    if (pressed & BTN_DOWN) tactic[team] = tactic[team] == TACTIC_ATTACK ? TACTIC_BALANCED : TACTIC_HOLD;
}

/* Near the end the CPU goes all out when losing and protects a short lead. */
static int cpu_tactic(int team)
{
    int lead = game.score[team] - game.score[!team];
    if (game.half != 2 || game.minute < 70 || lead == 0) return config.tactic[team];
    if (lead < 0) return TACTIC_ATTACK;
    return lead == 1 || game.minute > 80 ? TACTIC_HOLD : TACTIC_BALANCED;
}

static void tactics_step(const PadInput *in)
{
    for (int team = 0; team < 2; team++) {
        if (is_cpu(team))
            tactic[team] = cpu_tactic(team);
        else
            choose_tactics(team, in[config.human[team]].buttons);
    }
}

int match_formation(int team)
{
    return formation[team & 1];
}

int match_tactic(int team)
{
    return tactic[team & 1];
}

int match_squad_index(int i)
{
    return i >= 0 && i < PLAYERS ? squadSlot[i / TEAM_SIZE].onPitch[i % TEAM_SIZE] : 0;
}

float match_condition(int team, int s)
{
    return squadSlot[team & 1].stamina[s];
}

int match_is_injured(int team, int s)
{
    return squadSlot[team & 1].injured[s];
}

int match_can_enter(int team, int s)
{
    return can_enter(team & 1, s);
}

int match_requested_sub(int team, int k)
{
    return squadSlot[team & 1].queued[k];
}

int match_request_sub(int team, int k, int s)
{
    team &= 1;
    if (k < 1 || k >= TEAM_SIZE || !people[team * TEAM_SIZE + k].active) return 0;
    signed char *queued = squadSlot[team].queued;
    if (s >= 0) {
        if (!can_enter(team, s)) return 0;
        for (int other = 0; other < TEAM_SIZE; other++) {
            if (queued[other] == s) queued[other] = -1;
        }
    }
    queued[k] = s;
    return 1;
}

/* ---- starting and stepping ---- */

static void reset_powers(void)
{
    const float longAgo = 9;
    memset(&powers, 0, sizeof powers);
    powers.teleportTime   = longAgo;
    powers.counterTime    = longAgo;
    powers.iceBrokenTime  = longAgo;
    powers.refusedTime[0] = longAgo;
    powers.refusedTime[1] = longAgo;
}

static void reset_team(int team)
{
    SquadSlot *squad = squadSlot + team;
    memset(squad, 0, sizeof *squad);
    for (int k = 0; k < TEAM_SIZE; k++) {
        squad->onPitch[k] = k;
        squad->queued[k]  = -1;
    }
    for (int s = 0; s < SQUAD_SIZE; s++)
        squad->stamina[s] = 1;
    formation[team]        = (unsigned)config.formation[team] % FORMATIONS;
    tactic[team]           = (unsigned)config.tactic[team] % TACTICS;
    prevPad[team]          = 0;
    prevButtons[team]      = 0;
    controlled[team]       = -1;
    presser[team]          = -1;
    possessionTime[team]   = 0;
    keeperRush[team]       = 0;
    possessionMemory[team] = 0;
    skillInput[team].t     = 0;
}

static void reset_match(void)
{
    game                    = (MatchState){0};
    game.phase              = PH_WALKOUT;
    game.half               = 1;
    game.lastGoal           = -1;
    game.possessionShare[0] = .5f;
    game.possessionShare[1] = .5f;
    owner                   = -1;
    lastTouch               = -1;
    inHands                 = -1;
    receiverIndex           = -1;
    lastKicker              = -1;
    divingKeeper            = -1;
    pending.on              = 0;
    windup.on               = 0;
    hasSpace                = 0;
    events                  = 0;
    matchClock              = 0;
    bonusTime               = 0;
    looseTime               = 0;
    hurry                   = 0;
    foul.contactTime        = 0;
    cameraYaw               = PI * .5f;
    netSide                 = 0;
    for (int k = 0; k < NET_POINTS; k++) {
        pitchNet[0][k] = to_goal_space(net[k], 0);
        pitchNet[1][k] = to_goal_space(net[k], 1);
    }
}

/* Where the walk-out starts: 13 m behind the centre spot as the camera sees it, a team on each side of the referee. */
static void line_up(int i)
{
    float sideways = 0;
    if (i < TEAM_SIZE)
        sideways = (i + 1) * 1.05f;
    else if (i < PLAYERS)
        sideways = -(i - TEAM_SIZE + 1) * 1.05f;
    Vec3 depth = direction(cameraYaw), side = vec3(-depth.z, 0, depth.x);
    Vec3 offset = add(scale(depth, 13 + (i % TEAM_SIZE) * .9f), scale(side, sideways));
    player_teleport(people + i, add(vec3(0, 0, PITCH_LENGTH * .5f), offset), cameraYaw + PI);
}

static void reset_person(int i)
{
    Player *person   = people + i;
    *person          = (Player){0};
    person->team     = i / TEAM_SIZE;
    person->slot     = i % TEAM_SIZE;
    person->active   = 1;
    person->stamina  = 1;
    person->idleTime = random01();
    load_player(i);
    if (i == PLAYERS) person->slot = 1;
    views[i].team   = i < PLAYERS ? config.team[i / TEAM_SIZE] : -1;
    views[i].keeper = i < PLAYERS && i % TEAM_SIZE == 0;
    line_up(i);
}

void match_start(const MatchConfig *c)
{
    static const PadInput nothing[2];
    config = *c;
    if (config.minutes < 1) config.minutes = 1;
    seed = config.seed * 7919u + 13u;
    for (int k = 0; k < 6; k++)
        random01(); /* nearby seeds start alike */
    core_reset();
    reset_powers();
    reset_match();
    reset_team(0);
    reset_team(1);
    for (int i = 0; i < PEOPLE; i++)
        reset_person(i);
    ball.p = vec3(0, BALL_RADIUS, PITCH_LENGTH * .5f);
    if (config.knockout == 2) go_to_shootout();
    frame_step(nothing, 1 / 60.f);
}

void match_step(const PadInput in[2], float dt)
{
    tactics_step(in);
    if (powers.kind) dt *= SLOW_MOTION;
    if (dt <= 0) return;
    if (dt > .1f) dt = .1f;
    int isPenalty = game.phase == PH_PENALTY || game.phase == PH_SHOOTOUT;
    if (isPenalty && !(is_cpu(0) && is_cpu(1))) {
        aimStickX[0] = stick_direction(in).x;
        aimStickX[1] = stick_direction(in + 1).x;
    }
    int steps = (int)(dt / LONGEST_STEP) + 1;
    for (int k = 0; k < steps; k++)
        frame_step(in, dt / steps);
}

void match_skip_scene(void)
{
    static const PadInput nothing[2];
    int phase = game.phase;
    if (phase == PH_CHAMPION && ceremony.won) {
        if (ceremony.act < CHAMPION_TROPHY) {
            ceremony_place(CHAMPION_TROPHY);
            for (int k = 0; k < 75; k++)
                frame_step(nothing, 1 / 30.f);
        }
        game.phaseTime = CHAMPION_END;
    }
    if (phase == PH_WALKOUT || phase == PH_GOAL || phase == PH_FOUL || phase == PH_CARD || phase == PH_HALF_TIME)
        game.phaseTime = 99;
}

/* ---- actors placed by hand ---- */

void match_clear_stage(void)
{
    for (int i = 0; i < PEOPLE; i++) {
        people[i].active = 0;
        views[i].active  = 0;
    }
}

void match_place_actor(int i, int clip, float t, Vec3 p, float yaw)
{
    int isMirrored = clip & CLIP_MIRRORED;
    clip &= CLIP_MIRRORED - 1;
    Actor *actor  = &people[i].a;
    *actor        = (Actor){0};
    actor->active = 1;
    actor->pos    = p;
    actor->yaw    = yaw;
    actor->clip   = clip;
    clip_pose(clip, t, actor->pose);
    if (isMirrored) pose_mirror(actor->pose);
    skeleton_build(actor);
    people[i].center = p;
    people[i].active = 1;
    PlayerView *view = views + i;
    view->active     = 1;
    view->pos        = p;
    view->yaw        = yaw;
    view->speed      = 0;
    view->clip       = clip;
    view->controller = -1;
    view->bones      = actor->bones;
}

void match_place_ball(Vec3 p)
{
    ball.p = p;
    ball.v = vec3(0, 0, 0);
    ball.w = vec3(0, 0, 0);
}

/* ---- questions ---- */

const MatchState *match_state(void)
{
    return &game;
}

const PlayerView *match_player(int i)
{
    return views + i;
}

const Ball *match_ball(void)
{
    return &ball;
}

const PowerState *match_powers(void)
{
    return &powers;
}

const Vec3 *match_net(int side)
{
    return pitchNet[side];
}

int match_events(void)
{
    int happened = events;
    events       = 0;
    return happened;
}

int match_has_cut(void)
{
    int hasCut = cameraCut;
    cameraCut  = 0;
    return hasCut;
}

void match_set_camera_yaw(float yaw)
{
    cameraYaw = yaw;
}

float match_charge(int pad)
{
    return chargeButton[pad & 1] ? clampf(chargeTime[pad & 1] / FULL_CHARGE, 0, 1) : -1;
}

int match_penalty_aim(int pad, Vec3 *p)
{
    if (game.phase != PH_PENALTY && game.phase != PH_SHOOTOUT) return 0;
    if (setPiece.taker < 0 || setPiece.stage) return 0;
    int team = people[setPiece.taker].team;
    if (is_cpu(team) || config.human[team] != pad) return 0;
    float charge = chargeButton[pad] ? clampf(chargeTime[pad] / FULL_CHARGE, 0, 1) : 0;
    *p = vec3(clampf(aimStickX[pad] * 1.35f, -1, 1) * 3.25f, .25f + 1.8f * minf(charge, .86f), target_goal(team).z);
    return 1;
}

float match_hurry(int pad)
{
    if (setPiece.taker < 0 || setPiece.stage || config.human[people[setPiece.taker].team] != pad) return 0;
    float waited;
    if (game.phase == PH_SHOOTOUT)
        waited = shootoutTurn.stage ? 0 : shootoutTurn.t;
    else if (game.phase == PH_KICK_OFF || (game.phase >= PH_FREE_KICK && game.phase <= PH_CORNER))
        waited = game.phaseTime;
    else
        return 0;
    return waited > HURRY_LIMIT - HURRY_WARNING && waited < HURRY_LIMIT ? HURRY_LIMIT - waited : 0;
}

static int team_of_pad(int pad)
{
    if (config.human[1] == pad) return 1;
    return config.human[0] == pad ? 0 : -1;
}

/* Where perform_action would send the shot, without errors. */
static Vec3 shot_target(int team, int buttons, float charge, Vec3 stick)
{
    float x = length(stick) > .2f ? clampf(stick.x * 1.35f, -1, 1) * 3.15f : 0;
    float y = shot_kind_for(buttons) == SHOT_CHIP ? 1.3f : .25f + 1.75f * minf(charge, .86f);
    if (absf(x) < .5f && game.phase == PH_PLAY)
        x = (people[team ? 0 : TEAM_SIZE].center.x > 0 ? -1 : 1) * 2.2f; /* away from the keeper */
    return vec3(x, y, target_goal(team).z);
}

int match_aim(int pad, Vec3 *p, int *who)
{
    pad &= 1;
    int team = team_of_pad(pad), buttons = chargeButton[pad];
    if (team < 0 || !buttons || controlled[team] < 0) return AIM_NONE;
    int i = controlled[team];
    if (setPiece.taker >= 0 && people[setPiece.taker].team == team && game.phase != PH_PLAY) i = setPiece.taker;
    if (windup.on && receiverIndex >= 0 && people[receiverIndex].team == team) i = receiverIndex;
    float charge = clampf(chargeTime[pad] / FULL_CHARGE, 0, 1.1f);
    if (buttons & BTN_SHOOT && inHands != i) {
        *p = shot_target(team, buttons, charge, lastStick[pad]);
        return AIM_SHOT;
    }
    int receiver = choose_receiver(i, lastStick[pad], charge);
    if (receiver < 0) return AIM_NONE;
    *who = receiver;
    *p   = flatten(people[receiver].center);
    return AIM_PASS;
}
