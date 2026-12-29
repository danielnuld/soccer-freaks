/* session.c: one frame of a match. The pause, the wipe into the replay and out of it, what each phase sets off, the
   mood of the crowd and what goes on top of the picture. */
#include "../scenes.h"
#include "../sound.h"
#include "../stadium.h"
#include "../trophies.h"
#include "internal.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define WIPE_LENGTH     .56f  /* seconds */
#define CARD_REPLAY     1.45f /* seconds of foul before the replay of one that ends in a card */
#define FINAL_PICTURE   31.5f /* second of the ceremony when the cup picture freezes */
#define NEAR_GOAL       18    /* metres from the halfway line where the crowd wakes up */
#define HARD_KICK_SPEED 19    /* m/s: from here on a kick gets its comic word */

MatchConfig match_config;
float view_time;
float crowd_mood = .3f;
Replay replay;

static int last_phase;
static int paused;
static int champion_frozen; /* the last picture of the ceremony is on the screen */
static int held[2];         /* buttons down on the previous frame, by port */

/* What the steps of one frame tell each other. */
typedef struct {
    const PadInput *pads;
    float dt;
    int start, accept; /* pressed on this frame by someone who plays */
    int has_people;    /* against two CPUs nobody can skip a replay */
    int phase;
    int in_scene;   /* the frame began in a phase with a camera of its own */
    int scene_over; /* the last scene of the match has ended, or was skipped */
    int events;     /* EV_* */
    int result;     /* SESSION_* */
} Frame;

/* ---- controllers ---- */

static int just_pressed(const PadInput pads[2], int button)
{
    int pressed = 0;
    for (int port = 0; port < 2; port++)
        if (match_config.human[0] == port || match_config.human[1] == port)
            pressed |= pads[port].buttons & ~held[port] & button;
    return pressed;
}

static void hold_until_released(int buttons)
{
    held[0] = held[1] = buttons;
}

/* side: -1 both. */
static void rumble(int side, float seconds)
{
    for (int i = 0; i < 2; i++)
        if (match_config.human[i] >= 0 && (side < 0 || side == i)) pads_rumble(match_config.human[i], seconds);
}

static int is_scene(int phase)
{
    return phase == PH_WALKOUT || phase == PH_GOAL || phase == PH_FOUL || phase == PH_CARD || phase == PH_HALF_TIME ||
           phase == PH_FULL_TIME || phase == PH_CHAMPION;
}

static Frame begin_frame(const PadInput pads[2], float dt)
{
    int phase   = match_state()->phase;
    Frame frame = {.pads       = pads,
                   .dt         = dt,
                   .start      = just_pressed(pads, BTN_START),
                   .accept     = just_pressed(pads, BTN_PASS),
                   .has_people = match_config.human[0] >= 0 || match_config.human[1] >= 0,
                   .phase      = phase,
                   .in_scene   = is_scene(phase),
                   .result     = SESSION_GOES_ON};
    held[0]     = pads[0].buttons;
    held[1]     = pads[1].buttons;
    return frame;
}

/* START skips at once. The pass button, which may still be down from the play, only after a while. */
static int wants_to_skip(const Frame *frame)
{
    float wait = frame->phase == PH_GOAL ? 2.6f : frame->phase == PH_HALF_TIME ? 1.8f : 0;
    return frame->start || (frame->accept && match_state()->phaseTime > wait);
}

static void skip_scene(Frame *frame)
{
    const MatchState *state = match_state();
    if (frame->phase == PH_FULL_TIME) {
        frame->scene_over = state->phaseTime > 1;
        return;
    }
    if (frame->phase == PH_GOAL || (frame->phase == PH_FOUL && state->card)) {
        replay.request = REPLAY_ASKED;
        return;
    }
    if (frame->phase == PH_FOUL || paused) return;
    match_skip_scene();
    if (frame->phase != PH_CHAMPION) camera_mode = CAMERA_CUT; /* the ceremony freezes on its own camera */
}

static void pause_or_skip(Frame *frame)
{
    if (replay.on) return;
    if (frame->in_scene) {
        if (replay.wipe <= 0 && wants_to_skip(frame)) skip_scene(frame);
    } else if (frame->start) {
        paused = 1;
    }
}

/* ---- match ---- */

static TrophyContext trophy_context(void)
{
    int first = match_config.human[0] >= 0, second = match_config.human[1] >= 0;
    return (TrophyContext){.user       = first    ? 0
                                         : second ? 1
                                                  : -1,
                           .cpu        = !(first && second),
                           .level      = match_config.difficulty,
                           .team       = match_config.team[first ? 0 : 1],
                           .stadium    = options.stadium,
                           .shootout   = match_config.knockout == 2,
                           .isCupFinal = ui_is_cup_final()};
}

static void play_power_sound(void)
{
    static int last_power;
    int power = match_powers()->kind;
    if (power && power != last_power) sound_play(SND_COMIC, 1, 0);
    last_power = power;
}

static void react_to_events(int events)
{
    const Ball *ball = match_ball();
    int hard_kick    = events & EV_KICK && length(ball->v) > HARD_KICK_SPEED;
    int just_wide    = events & EV_OUT && fabsf(ball->p.x) < 7;
    if (hard_kick || events & (EV_POST | EV_CATCH | EV_HAND | EV_SAVE | EV_FOUL)) ui_comic_word(events, ball->p);
    if (events & (EV_POST | EV_SAVE) || just_wide) crowd_mood = maxf(crowd_mood, 1);
    if (events & EV_POST) rumble(-1, .2f);
    if (events & EV_FOUL) rumble(match_state()->lead / TEAM_SIZE, .25f);
    if (events & EV_GOAL) rumble(-1, .5f);
}

static void play(Frame *frame)
{
    const MatchState *state = match_state();
    match_step(frame->pads, frame->dt);
    replay_record(frame->dt);
    play_power_sound();
    frame->events         = match_events();
    TrophyContext context = trophy_context();
    trophies_match_step(state, frame->events, match_ball()->p.z, frame->dt, &context);
    if (state->phase == PH_FULL_TIME && frame->phase != PH_FULL_TIME) trophies_match_end(state, &context);
    react_to_events(frame->events);
    frame->phase = state->phase;
}

/* ---- replay ---- */

static void start_wipe(WipeGoal goal)
{
    sound_play(SND_WIPE, .8f, 0);
    replay.wipe_goal = goal;
    replay.wipe      = .001f;
}

static void start_replay_when_due(const Frame *frame)
{
    const MatchState *state = match_state();
    if (replay.on || replay.wipe > 0) return;
    int asked   = replay.request == REPLAY_ASKED;
    int is_goal = frame->phase == PH_GOAL && (state->phaseTime > state->goalEnd || asked);
    int is_card = frame->phase == PH_FOUL && state->card && (state->phaseTime > CARD_REPLAY || asked);
    float unused;
    if (!is_goal && !is_card) return;
    if (replay.request == REPLAY_SHOWN || !replay_window(&unused, &unused, &unused, &unused)) return;
    if (is_goal)
        replay.color = ui_team_color(state->lastGoal);
    else
        replay.color = state->card == 1 ? 0x10d0ff : 0x2020e8;
    replay.request = REPLAY_SHOWN;
    start_wipe(WIPE_INTO_REPLAY);
}

static void enter_replay(void)
{
    replay.on     = 1;
    replay.digest = match_digest();
    scene_start(SCENE_REPLAY, -1);
}

static void leave_replay(Frame *frame)
{
    replay.on = 0;
    if (match_digest() != replay.digest) printf("ERROR: the replay changed the match\n");
    match_skip_scene();
    match_step(frame->pads, 1 / 60.f);
    frame->phase = match_state()->phase;
    camera_mode  = CAMERA_CUT;
}

static void advance_wipe(Frame *frame)
{
    if (replay.wipe <= 0) return;
    float before = replay.wipe;
    replay.wipe += frame->dt / WIPE_LENGTH;
    if (before < .5f && replay.wipe >= .5f) {
        if (replay.wipe_goal == WIPE_INTO_REPLAY)
            enter_replay();
        else
            leave_replay(frame);
    }
    if (replay.wipe >= 1) replay.wipe = 0;
}

/* ---- phases ---- */

/* The scene of a phase, or -1 when the television camera covers it. */
static int scene_of(int phase)
{
    switch (phase) {
    case PH_WALKOUT:
        return SCENE_WALKOUT;
    case PH_GOAL:
        return SCENE_GOAL;
    case PH_CARD:
        return SCENE_CARD;
    case PH_FULL_TIME:
        return SCENE_FULL_TIME;
    case PH_CHAMPION:
        return SCENE_CHAMPION;
    default:
        return -1;
    }
}

static void enter_phase(int phase)
{
    const MatchState *state = match_state();
    int scene               = scene_of(phase);
    printf("phase %d  %d'%02d  %d-%d\n", phase, state->minute, state->second, state->score[0], state->score[1]);
    if (phase != PH_GOAL && phase != PH_FOUL) replay.request = REPLAY_NOT_ASKED;
    if (scene >= 0) {
        camera_mode = CAMERA_SCENE;
        scene_start(scene, state->lead);
    } else if (camera_mode == CAMERA_SCENE) {
        camera_mode = CAMERA_CUT;
    }
    if (phase == PH_GOAL) stadium_celebrate(state->lastGoal);
    if (phase == PH_KICK_OFF) {
        stadium_celebrate(-1);
        if (!state->minute) fk_quality_reset();
    }
}

static float mood_for(int phase)
{
    switch (phase) {
    case PH_GOAL:
        return 1.45f;
    case PH_CHAMPION:
        return match_champion_act() >= 0 ? 1.5f : .85f;
    case PH_FULL_TIME:
        return 1.3f;
    case PH_WALKOUT:
        return .9f;
    case PH_PENALTY:
    case PH_SHOOTOUT:
        return .85f;
    default:
        return fabsf(match_ball()->p.z - PITCH_LENGTH / 2) > NEAR_GOAL ? .85f : .38f;
    }
}

static void update_crowd(int phase, float dt)
{
    float speed = phase == PH_GOAL ? 6 : 1.2f;
    crowd_mood += (mood_for(phase) - crowd_mood) * minf(1, dt * speed);
}

/* ---- camera ---- */

static void film_replay(const Frame *frame)
{
    int goes_on = scene_step(frame->dt, &camera.eye, &camera.target, &camera.fov);
    int skipped = (frame->start || frame->accept) && frame->has_people;
    if (replay.wipe <= 0 && (!goes_on || skipped)) start_wipe(WIPE_OUT_OF_REPLAY);
}

static void film_scene(Frame *frame)
{
    if (!scene_step(frame->dt, &camera.eye, &camera.target, &camera.fov)) {
        if (frame->phase == PH_FULL_TIME || frame->phase == PH_CHAMPION) {
            frame->scene_over = 1;
        } else {
            camera_mode = CAMERA_CUT;
            camera_follow_play(frame->dt);
        }
    }
    match_has_cut(); /* the scene cuts by itself: this one is spent */
}

static void film(Frame *frame)
{
    if (replay.on)
        film_replay(frame);
    else if (camera_mode == CAMERA_SCENE)
        film_scene(frame);
    else
        camera_follow_play(frame->dt);
}

/* ---- on top of the picture ---- */

static void show_champion(Frame *frame)
{
    if (match_champion_act() < 0) { /* the final was lost: there is no cup to wait for */
        if (frame->scene_over || frame->start || frame->accept)
            frame->result = SESSION_FINISHED;
        else
            ui_skip_hint();
        return;
    }
    if (match_state()->phaseTime >= FINAL_PICTURE || frame->scene_over) champion_frozen = paused = 1;
    if (!champion_frozen) {
        ui_skip_hint();
        return;
    }
    if (!ui_champion_frame(frame->pads, frame->dt)) return;
    champion_frozen = paused = 0;
    frame->result            = SESSION_FINISHED;
}

static void finish_match(Frame *frame)
{
    const MatchState *state = match_state();
    int user                = match_config.human[0] >= 0 ? 0 : 1;
    int winner = state->score[0] != state->score[1] ? state->score[1] > state->score[0] : state->possession;
    if (!ui_is_cup_final() || !frame->has_people) {
        frame->result = SESSION_FINISHED;
        return;
    }
    match_champion_start(user, winner == user);
    dress_coach(user, champion_colors);
    stadium_celebrate(winner);
}

static void show_pause(Frame *frame)
{
    enum { PAUSE_CONTINUE = 1, PAUSE_QUIT };
    int choice = ui_pause_frame(frame->pads, frame->dt);
    if (choice == PAUSE_CONTINUE) {
        paused = 0;
        hold_until_released(BTN_START | BTN_PASS | BTN_SHOOT);
    }
    if (choice == PAUSE_QUIT) frame->result = SESSION_QUIT;
}

static void show_match(Frame *frame)
{
    if (!paused) ui_match_hud(frame->dt);
    if (frame->phase == PH_FULL_TIME && frame->scene_over) finish_match(frame);
    if (paused) show_pause(frame);
}

/* Unplugging a controller in use pauses the match. */
static void check_pads(const Frame *frame)
{
    int used = 0;
    for (int i = 0; i < 2; i++)
        if (match_config.human[i] >= 0) used |= 1 << match_config.human[i];
    int missing = pads_missing() & used;
    ui_pad_missing(missing, paused ? 352 : 60);
    if (missing && !frame->in_scene && view_time > 3) paused = 1;
}

static void draw_overlays(Frame *frame)
{
    if (replay.on)
        ui_replay_label(frame->dt, frame->has_people);
    else if (frame->phase == PH_CHAMPION)
        show_champion(frame);
    else
        show_match(frame);
    if (replay.wipe > 0) ui_wipe(replay.wipe, replay.color);
    check_pads(frame);
    ui_trophy_notice(frame->dt);
}

/* ---- what the main loop calls ---- */

void session_start(const MatchConfig *config)
{
    Kit kits[2];
    match_config = *config;
    render_free();
    ui_load();
    kits_choose(match_config.team[0], match_config.team[1], kits);
    stadium_load(options.stadium, crowd_color(&kits[0]), crowd_color(&kits[1]));
    match_start(&match_config);
    replay_clear();
    dress_everyone();
    camera_reset();
    memset(&replay, 0, sizeof replay);
    last_phase = -1;
    paused     = 0;
    crowd_mood = .5f;
    hold_until_released(BTN_START | BTN_PASS);
}

int session_frame(const PadInput pads[2], float dt)
{
    Frame frame = begin_frame(pads, dt);
    pause_or_skip(&frame);
    pads_use_dpad_as_buttons(!paused && !replay.on && frame.phase != PH_PENALTY && frame.phase != PH_SHOOTOUT);
    if (!paused) {
        view_time += dt;
        if (!replay.on) play(&frame);
        start_replay_when_due(&frame);
        advance_wipe(&frame);
    }
    if (frame.phase != last_phase) enter_phase(frame.phase);
    last_phase = frame.phase;
    update_crowd(frame.phase, dt);
    if (!replay.on) dress_after_substitution();
    if (!paused) film(&frame);
    draw_world();
    if (ui_smooth) fk_antialias();
    fk_depth_write(0);
    sound_frame(paused ? MIX_PAUSE : replay.on ? MIX_REPLAY : MIX_MATCH, frame.events, crowd_mood, dt);
    draw_overlays(&frame);
    fk_depth_write(1);
    return frame.result;
}

void session_close(int quit)
{
    light_reset();
    ui_match_over(quit);
    render_free();
    ui_load();
}
