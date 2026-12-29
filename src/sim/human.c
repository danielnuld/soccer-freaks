/* Turns the pads into player actions. */
#include "internal.h"

enum { ACTION_BUTTONS = BTN_PASS | BTN_THROUGH | BTN_CROSS | BTN_SHOOT };
enum { SHOT_MODIFIERS = BTN_L1 | BTN_R1 | BTN_L2 };
#define DEAD_ZONE      .2f  /* of the left stick, 0..1 */
#define JOG            .74f /* of the top speed, without the run button */
#define FULL_CHARGE    .85f /* s holding the button */
#define LONGEST_CHARGE .95f /* s, then it goes on its own */
#define EARLY_PRESS    .35f /* s that a button pressed too early is remembered */
#define EXPECTED_PRESS 1.1f /* s, the same with the ball at the feet or on its way */

/* What one person is asking for in this step. */
typedef struct {
    const PadInput *pad;
    int padIndex, team;
    int pressed;    /* buttons that were up in the previous step */
    Vec3 stick;     /* on the pitch */
    float tilt;     /* length of stick, 0..1 */
    float runSpeed; /* m/s */
    float dt;
} Control;

/* ---- actions ---- */

/* The mate nearest to spacePoint, or `other`. */
static int nearest_to_space(int i, int other)
{
    int team = people[i].team, nearest = other;
    float distance = 99;
    for (int k = team * TEAM_SIZE + 1; k < team * TEAM_SIZE + TEAM_SIZE; k++) {
        if (k == i || !people[k].active) continue;
        float d = distance_flat(people[k].center, spacePoint);
        if (d < distance) {
            distance = d;
            nearest  = k;
        }
    }
    return nearest;
}

/* The mate in the direction of the aim. With nobody there the pass goes into space, exactly where it was aimed. */
int choose_receiver(int i, Vec3 aim, float charge)
{
    int team = people[i].team, best = -1;
    float bestValue = -99, bestAngle = 0, tilt = length(aim), wantedDistance = 7 + 24 * charge;
    if (tilt < .25f) aim = direction(people[i].a.yaw);
    float heading = heading_of(aim);
    for (int k = team * TEAM_SIZE; k < team * TEAM_SIZE + TEAM_SIZE; k++) {
        if (k == i || !people[k].active) continue;
        Vec3 r      = sub(people[k].center, people[i].center);
        float angle = absf(wrap_angle(heading_of(r) - heading));
        float value = -angle * 2.4f - absf(length(r) - wantedDistance) * .035f - (k % TEAM_SIZE == 0 ? .5f : 0);
        if (value > bestValue) {
            bestValue = value;
            best      = k;
            bestAngle = angle;
        }
    }
    hasSpace = tilt > .5f && bestAngle > .85f;
    if (!hasSpace) return best;
    spacePoint = inside_pitch(add(people[i].center, scale(normalize(aim), clampf(wantedDistance, 7, 16))), 2);
    return nearest_to_space(i, best);
}

int shot_kind_for(int buttons)
{
    if (buttons & BTN_L1 && buttons & BTN_R1) return SHOT_KNUCKLE;
    if (buttons & BTN_R1) return SHOT_PLACED;
    if (buttons & BTN_L1) return SHOT_CHIP;
    return buttons & BTN_L2 ? SHOT_OUTSIDE : SHOT_POWER;
}

static void shoot(int i, int buttons, float charge, Vec3 aim, int isDeadBall)
{
    int rivalKeeper = !people[i].team * TEAM_SIZE, kind = shot_kind_for(buttons);
    float x = length(aim) > DEAD_ZONE ? clampf(aim.x * 1.35f, -1, 1) * 3.15f : 0;
    if (absf(x) < .5f && !isDeadBall) x = (people[rivalKeeper].center.x > 0 ? -1 : 1) * 2.2f;
    shoot_at(i, kind, x, kind == SHOT_CHIP ? 1.3f : .25f + 1.75f * minf(charge, .86f), charge, 1, isDeadBall);
}

void perform_action(int i, int buttons, float charge, Vec3 aim, int isDeadBall)
{
    people[i].queued.t = 0;
    hurry              = buttons & BTN_SHOOT ? minf(.14f, .4f * charge) : .05f;
    if (buttons & BTN_SHOOT) {
        shoot(i, buttons, charge, aim, isDeadBall);
    } else {
        int m = choose_receiver(i, aim, charge);
        if (m >= 0) pass_to(i, m, buttons & BTN_THROUGH ? BTN_THROUGH : buttons & BTN_CROSS ? BTN_CROSS : BTN_PASS);
    }
    hurry = 0;
}

/* With an action already asked for and the ball on its way, kicks it first time instead of stopping it. */
static int first_time(int i)
{
    const Player *self = people + i;
    int k              = self->queued.b & BTN_SHOOT ? 6 : 4; /* steps of the predicted path until the foot arrives */
    Vec3 meeting       = path[k];
    if (meeting.y > .35f || length(ball.v) < 2) return 0;
    if (distance_flat(add(self->center, scale(self->v, k * PATH_STEP * .6f)), meeting) > .85f) return 0;
    Vec3 now = ball.p;
    ball.p   = meeting; /* the strike is aimed from there */
    perform_action(i, self->queued.b, self->queued.charge, self->queued.d, 0);
    ball.p = now;
    if (windup.on && windup.kicker == i) windup.released = 1;
    return 1;
}

/* ---- pad ---- */

Vec3 lastStick[2];

/* From stick axes to a direction on the pitch as the camera sees it, 0..1 long. */
Vec3 stick_direction(const PadInput *pad)
{
    Vec3 forward = direction(cameraYaw), right = vec3(-forward.z, 0, forward.x);
    Vec3 d  = add(scale(forward, pad->y), scale(right, pad->x));
    float l = length(d);
    if (l < DEAD_ZONE) return vec3(0, 0, 0);
    return l > 1 ? scale(d, 1 / l) : d;
}

/* Returns the buttons of the action, with its modifiers, when it is released, and 0 until then. */
int charge_update(int padIndex, const PadInput *pad, float dt, float *charge)
{
    lastStick[padIndex] = stick_direction(pad);
    int pressed         = pad->buttons & ACTION_BUTTONS & ~prevButtons[padIndex];
    if (pressed) {
        chargeButton[padIndex] = pressed & -pressed; /* only one of them */
        chargeTime[padIndex]   = 0;
    }
    if (!chargeButton[padIndex]) return 0;
    chargeTime[padIndex] += dt;
    chargeButton[padIndex] |= pad->buttons & SHOT_MODIFIERS;
    int isHeld = pad->buttons & chargeButton[padIndex] & ACTION_BUTTONS;
    if (isHeld && chargeTime[padIndex] < LONGEST_CHARGE) return 0;
    *charge                = clampf(chargeTime[padIndex] / FULL_CHARGE, 0, 1.1f);
    int action             = chargeButton[padIndex];
    chargeButton[padIndex] = 0;
    return action;
}

/* ---- who is controlled ---- */

/* Whoever of the team has the ball, is striking it or is going to receive it, or -1. */
static int player_on_ball(int team)
{
    if (owner >= 0 && people[owner].team == team) return owner;
    if (windup.on && people[windup.kicker].team == team) return windup.kicker;
    return owner < 0 && receiverIndex >= 0 && people[receiverIndex].team == team ? receiverIndex : -1;
}

/* Losing the ball gives control to the best placed player. After that it only changes by itself with the stick
   released: while someone is being chased, changing would let them go. */
static int controlled_defender(const Control *control)
{
    int team = control->team, i = controlled[team], best = presser[team];
    if (best < 0) return i;
    if (i < 0 || !people[i].active || i % TEAM_SIZE == 0) return best;
    float delay  = time_to_ball(i) - time_to_ball(best);
    int justLost = possessionMemory[team] == 2 || (possessionMemory[team] && owner >= 0);
    if ((delay > 1.1f && control->tilt < .3f) || (delay > .35f && justLost)) return best;
    return i;
}

static int next_defender(int team, int current)
{
    int best       = current;
    float bestTime = 99;
    for (int k = team * TEAM_SIZE + 1; k < team * TEAM_SIZE + TEAM_SIZE; k++) {
        if (k == current || !people[k].active) continue;
        float t = time_to_ball(k);
        if (t < bestTime) {
            bestTime = t;
            best     = k;
        }
    }
    return best;
}

static int choose_controlled(const Control *control, int onBall)
{
    int team = control->team, i = onBall >= 0 ? onBall : controlled_defender(control);
    if (onBall >= 0)
        possessionMemory[team] = 2;
    else
        possessionMemory[team] = owner < 0 && possessionMemory[team]; /* 1: lost, and nobody has it yet */
    keeperRush[team] = onBall < 0 && control->pad->buttons & BTN_THROUGH;
    if (onBall < 0 && control->pressed & BTN_L1) i = next_defender(team, i);
    return i;
}

/* ---- buttons ---- */

/* Returns 1 when a power has been cast. */
static int power_button(const Control *control, int i, int onBall)
{
    int team = control->team;
    if (!(control->pressed & BTN_POWER)) return 0;
    int canCounter = powers.kind && people[cast.i].team != team;
    if (powers.ready[team] != PWR_READY && !canCounter) powers.refusedTime[team] = 0;
    if (owner == i) return power_cast(i, control->stick);
    if (onBall < 0) power_defend(team);
    return 0;
}

static int is_ball_arriving(int i)
{
    const Player *self = people + i;
    if (receiverIndex == i) return 1;
    return ball_is_loose() && distance_flat(self->center, ball.p) < 9 && self->interceptTime < 1.2f;
}

/* A kick asked for before the ball arrives is remembered, for the player or for whoever is about to receive. */
static void queue_action(const Control *control, int i, int isArriving)
{
    Player *self   = people + i;
    int isExpected = owner == i || inHands == i || isArriving, action = 0;
    float charge = 0;
    PadInput pad = *control->pad;
    if (!isExpected) pad.buttons &= ~(BTN_THROUGH | BTN_CROSS); /* there they are the keeper's rush and the slide */
    if (isExpected || ball_is_loose())
        action = charge_update(control->padIndex, &pad, control->dt, &charge);
    else
        chargeButton[control->padIndex] = 0;
    if (action) {
        Player *kicker        = windup.on && windup.kicker == i && receiverIndex >= 0 ? people + receiverIndex : self;
        kicker->queued.b      = action;
        kicker->queued.charge = charge;
        kicker->queued.d      = control->stick;
        kicker->queued.t      = isExpected ? EXPECTED_PRESS : EARLY_PRESS;
    }
    if (receiverIndex == i && self->queued.t > 0) self->queued.t = maxf(self->queued.t, EARLY_PRESS);
}

/* ---- with the ball ---- */

static void release_from_hands(const Control *control, int i)
{
    const Player *self = people + i;
    if (self->queued.t <= 0 || holdTime <= .5f) return;
    int buttons = self->queued.b & BTN_SHOOT ? BTN_CROSS : self->queued.b;
    Vec3 aim    = length(self->queued.d) > DEAD_ZONE ? self->queued.d : control->stick;
    perform_action(i, buttons, self->queued.charge, aim, 0);
}

/* For a moment after a skill the stick is drawn towards its way out. */
static Vec3 steer_out_of_skill(Player *self, const Control *control)
{
    Vec3 stick = control->stick;
    self->skillExitTime -= control->dt;
    if (self->skillExitTime <= 0 || control->tilt <= DEAD_ZONE) return stick;
    Vec3 exit = normalize(flatten(sub(self->routePoint, self->center)));
    if (dot(stick, exit) <= .2f * control->tilt) return stick;
    return scale(normalize(add(stick, scale(exit, 2 * control->tilt))), control->tilt);
}

/* Back to the rival, with the body between them and the ball. */
static void shield_ball(Player *self, float runSpeed)
{
    int rivals = !self->team * TEAM_SIZE, nearest = -1;
    float distance = 4.5f;
    for (int k = rivals; k < rivals + TEAM_SIZE; k++) {
        if (!people[k].active) continue;
        float d = distance_flat(people[k].center, self->center);
        if (d < distance) {
            distance = d;
            nearest  = k;
        }
    }
    if (nearest < 0) return;
    self->shielding   = 1;
    self->strafe      = 1;
    self->wantedSpeed = minf(runSpeed, 2.5f);
    self->target      = heading_of(sub(self->center, people[nearest].center)) + .5f;
}

/* The skill depends on where the right stick points, from where the player looks. */
static void read_skill_stick(const Player *self, const Control *control)
{
    PadInput rightStick = {control->pad->rx, control->pad->ry, 0, 0, 0};
    float angle = wrap_angle(heading_of(stick_direction(&rightStick)) - self->a.yaw), turn = absf(angle);
    SkillInput *skill = skillInput + control->padIndex;
    if (turn < .4f) {
        angle       = control->tilt > DEAD_ZONE ? wrap_angle(heading_of(control->stick) - self->a.yaw) : 0;
        skill->kind = control->pad->buttons & BTN_L2 ? SKILL_NUTMEG : SKILL_STEPOVER;
    } else {
        skill->kind = turn < 1.15f ? SKILL_ELASTICO : turn < 2.2f ? SKILL_CUT : SKILL_ROULETTE;
    }
    skill->side = angle >= 0 ? 1 : -1;
    skill->t    = .4f;
}

static float right_stick_tilt(const PadInput *pad)
{
    return root(pad->rx * pad->rx + pad->ry * pad->ry);
}

static void control_on_ball(Control *control, int i)
{
    Player *self      = people + i;
    float tilt        = control->tilt;
    control->stick    = steer_out_of_skill(self, control);
    self->wantX       = tilt > DEAD_ZONE ? control->stick.x / tilt : sine(self->a.yaw);
    self->wantZ       = tilt > DEAD_ZONE ? control->stick.z / tilt : cosine(self->a.yaw);
    self->wantedSpeed = control->runSpeed;
    self->target      = self->a.yaw;
    if (self->queued.t > 0 && distance_flat(self->center, ball.p) < 1.35f && ball.p.y < .6f && !windup.on) {
        perform_action(i, self->queued.b, self->queued.charge, self->queued.d, 0);
        return;
    }
    if (control->pad->buttons & BTN_L2 && !windup.on) shield_ball(self, control->runSpeed);
    SkillInput *skill = skillInput + control->padIndex;
    float *lastTilt = aimStickX + control->padIndex, rightTilt = right_stick_tilt(control->pad);
    if (rightTilt > .6f && *lastTilt <= .6f) read_skill_stick(self, control);
    *lastTilt = rightTilt;
    if (skill->t <= 0) return;
    skill_start(i, skill->kind, skill->side);
    if (self->state == ST_SKILL) skill->t = 0;
}

/* ---- without the ball ---- */

static int strike_high_ball(const Control *control, int i)
{
    Player *self    = people + i;
    int isShot      = self->queued.b & BTN_SHOOT;
    int isClearance = isShot && upfield(control->team, self->center) < 20;
    int passTarget  = -1;
    Vec3 aim        = isClearance ? control->stick : self->queued.d;
    if (!isShot) {
        passTarget = choose_receiver(i, aim, self->queued.charge);
        if (passTarget >= 0) aim = sub(people[passTarget].center, self->center);
    }
    int mode = !isShot ? VOLLEY_PASS : isClearance ? VOLLEY_CLEARANCE : VOLLEY_SHOT;
    if (!strike_volley(i, mode, aim)) return 0;
    if (!isShot) receiverIndex = passTarget;
    self->queued.t = 0;
    return 1;
}

/* The receiver goes to the ball by itself, unless the stick insists on another direction. */
static int control_receiver(const Control *control, int i)
{
    static float insisting[2]; /* s */
    Player *self  = people + i;
    int canStrike = self->queued.t > 0 && self->noTouch <= 0;
    if (canStrike && self->penalised <= 0 && owner < 0 && !windup.on && first_time(i)) return 1;
    if (canStrike && ball.p.y > .3f && strike_high_ball(control, i)) return 1;
    Vec3 toMeeting = normalize(flatten(sub(self->interceptPoint, self->center)));
    int turnsAway  = receiverIndex == i && control->tilt > .5f && dot(control->stick, toMeeting) < .3f * control->tilt;
    float *time    = insisting + control->padIndex;
    *time          = turnsAway ? *time + control->dt : 0;
    if (receiverIndex != i || *time >= .45f) return 0;
    outfield_ai(i);
    return 1;
}

/* The press button: the player follows the carrier alone and sometimes puts the foot in. */
static void hold_press(const Control *control, int i)
{
    Player *self    = people + i;
    self->thinkTime = 9; /* no tackles of its own */
    press_ball(i, owner);
    self->thinkTime = 0;
    if (self->state == ST_FREE && distance_flat(self->center, ball.p) < 1.15f && random01() < control->dt * 3.2f)
        tackle_start(i);
}

/* Being closer to the ball than its carrier may be enough to keep it. */
static int try_to_step_in(const Control *control, int i)
{
    const Player *self = people + i;
    Player *carrier    = people + owner;
    float distance     = distance_flat(self->center, ball.p);
    if (distance >= .85f || distance >= distance_flat(ball.p, carrier->center) + .12f) return 0;
    if (carrier->state != ST_FREE || carrier->shielding || self->noTouch > 0 || self->penalised > 0) return 0;
    if (random01() >= control->dt * 5) return 0;
    carrier->noTouch   = .4f;
    carrier->penalised = .2f;
    owner              = -1;
    coreEvents |= EV_BODY;
    hitForce = 3;
    hitPoint = ball.p;
    take_ball(i);
    return 1;
}

/* Running more or less at the carrier is corrected to cut off the way to the goal, so as not to be left behind. */
static int cut_off_carrier(const Control *control, int i)
{
    Player *self          = people + i;
    const Player *carrier = people + owner;
    Vec3 toOwnGoal        = normalize(flatten(sub(pitch_point(control->team, 0, 0), carrier->center)));
    Vec3 spot             = add(add(flatten(ball.p), scale(carrier->v, .22f)), scale(toOwnGoal, .35f));
    Vec3 toSpot           = sub(spot, self->center);
    float l = length(toSpot), tilt = control->tilt;
    if (distance_flat(self->center, carrier->center) >= 5.5f || l <= .05f) return 0;
    if (dot(control->stick, toSpot) <= .45f * tilt * l) return 0;
    Vec3 asked = add(self->center, scale(control->stick, l / tilt));
    go_to(self, lerp3(asked, spot, .65f), maxf(control->runSpeed, minf(self->topSpeed, length(carrier->v) + 1.2f)), 0);
    return 1;
}

static int control_defender(const Control *control, int i)
{
    int buttons           = control->pad->buttons;
    helper[control->team] = buttons & BTN_R1 || upfield(control->team, people[owner].center) < 15;
    if (control->pressed & BTN_SHOOT) {
        tackle_start(i);
        return 1;
    }
    if (control->pressed & BTN_CROSS) {
        slide_start(i);
        return 1;
    }
    if (buttons & BTN_PASS) {
        hold_press(control, i);
        return 1;
    }
    if (inHands >= 0 || windup.on || control->tilt <= DEAD_ZONE) return 0;
    return try_to_step_in(control, i) || cut_off_carrier(control, i);
}

/* Running more or less towards a loose ball nearby goes to the ball, not around it. */
static int run_to_loose_ball(const Control *control, int i)
{
    Player *self = people + i;
    if (!ball_is_loose() || ball.p.y >= 1.1f || control->tilt <= DEAD_ZONE) return 0;
    Vec3 spot = add(flatten(ball.p), scale(flatten(ball.v), .3f)), toSpot = sub(spot, self->center);
    float l = length(toSpot);
    if (l >= 4.5f || dot(control->stick, toSpot) <= .3f * control->tilt * l) return 0;
    go_to(self, spot, maxf(control->runSpeed, minf(self->topSpeed, length(ball.v) + 1.6f)), 0);
    return 1;
}

static void run_freely(const Control *control, Player *self)
{
    int isMoving      = control->tilt > DEAD_ZONE;
    self->target      = heading_of(sub(ball.p, self->center));
    self->wantX       = isMoving ? control->stick.x / control->tilt : 0;
    self->wantZ       = isMoving ? control->stick.z / control->tilt : 0;
    self->wantedSpeed = isMoving ? control->runSpeed : 0;
    self->strafe      = isMoving && control->runSpeed < 3.4f;
}

static void control_off_ball(const Control *control, int i, int isArriving)
{
    int team                     = control->team;
    aimStickX[control->padIndex] = right_stick_tilt(control->pad);
    if (isArriving && control_receiver(control, i)) return;
    if (owner >= 0 && people[owner].team != team) {
        if (control_defender(control, i)) return;
    } else if (owner < 0 && control->pressed & BTN_CROSS && !isArriving) {
        slide_start(i);
        return;
    }
    if (control->tilt < DEAD_ZONE && owner < 0 && presser[team] == i) {
        outfield_ai(i);
        return;
    }
    if (!run_to_loose_ball(control, i)) run_freely(control, people + i);
}

void human_control(int team, const PadInput *pad, float dt)
{
    Control control = {.pad = pad, .padIndex = config.human[team], .team = team, .dt = dt};
    control.pressed = pad->buttons & ~prevButtons[control.padIndex];
    control.stick   = stick_direction(pad);
    control.tilt    = length(control.stick);
    helper[team]    = 0;
    int onBall      = player_on_ball(team);
    int i           = choose_controlled(&control, onBall);
    if (i < 0) return;
    controlled[team] = i;
    if (power_button(&control, i, onBall)) return;
    int isArriving = is_ball_arriving(i);
    queue_action(&control, i, isArriving);
    skillInput[control.padIndex].t -= dt;

    Player *self    = people + i;
    self->shielding = 0;
    if (self->state != ST_FREE) return;
    control.runSpeed = control.tilt * (pad->buttons & BTN_R2 ? self->topSpeed : self->topSpeed * JOG);
    self->strafe     = 0;
    if (inHands == i)
        release_from_hands(&control, i);
    else if (owner == i)
        control_on_ball(&control, i);
    else
        control_off_ball(&control, i, isArriving);
}
