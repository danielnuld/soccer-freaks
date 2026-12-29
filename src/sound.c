/* sound.c: turns what happens in the match into effects, and mixes the crowd and the music. */
#include "sound.h"
#include "assets.h"
#include "match.h"

#include <freak/audio.h>
#include <freak/gfx.h>
#include <math.h>

enum { MAX_VOLUME = 10, DELAYED = 6 };

static int music_volume = 8, effects_volume = 8;

static float clamp(float x, float low, float high)
{
    return x < low ? low : x > high ? high : x;
}

/* ---- effects ---- */

static struct {
    float time_left, volume;
    int sound;
} delayed[DELAYED];

void sound_play(int sound, float volume, float pan)
{
    fk_audio_play(sound, volume * effects_volume / MAX_VOLUME, pan);
}

void sound_hush(void)
{
    fk_audio_stop_effects();
}

void sound_volume(int music, int effects)
{
    music_volume   = music;
    effects_volume = effects;
}

static void play_later(int sound, float volume, float delay)
{
    for (int i = 0; i < DELAYED; i++) {
        if (delayed[i].time_left > 0) continue;
        delayed[i].sound     = sound;
        delayed[i].volume    = volume;
        delayed[i].time_left = delay;
        return;
    }
}

static void update_delayed(int audible, float dt)
{
    for (int i = 0; i < DELAYED; i++) {
        if (delayed[i].time_left <= 0) continue;
        delayed[i].time_left -= dt;
        if (delayed[i].time_left <= 0 && audible) sound_play(delayed[i].sound, delayed[i].volume, 0);
    }
}

static void forget_delayed(void)
{
    for (int i = 0; i < DELAYED; i++)
        delayed[i].time_left = 0;
}

/* ---- the match ---- */

typedef struct {
    int events;
    int variant; /* 0 or 1: most sounds come in pairs, so that they do not repeat */
    float pan, speed;
    const Ball *ball;
    int phase; /* PH_* */
} Moment;

static void hear_ball(const Moment *m)
{
    const float hard = 19, rocket = 24;
    int is_kick = m->events & EV_KICK, is_touch = m->events & (EV_TRAP | EV_PASS) && !is_kick;
    if (is_kick && m->speed > hard) {
        sound_play(SND_HARD + m->variant, .95f, m->pan);
        if (m->speed > rocket) sound_play(SND_COMIC, .4f, m->pan);
    } else if (is_kick) {
        sound_play(SND_LOW + m->variant, clamp(.35f + m->speed * .035f, .4f, .9f), m->pan);
    } else if (is_touch) {
        sound_play(SND_TRAP + m->variant, .6f, m->pan);
    }
    if (m->events & EV_BOUNCE && !is_touch) sound_play(SND_TRAP + m->variant, .38f, m->pan);
    if (m->events & EV_NET) sound_play(SND_NET, .9f, m->pan);
}

/* The match does not report bounces on the grass: a fall that stops is one. */
static void hear_grass(const Moment *m)
{
    static float previous_fall;
    float fall  = m->ball->v.y;
    int touched = m->events & (EV_KICK | EV_BOUNCE | EV_CATCH | EV_NET);
    if (previous_fall < -1.6f && fall > -.3f && m->ball->p.y < .4f && !touched)
        sound_play(SND_BOUNCE + m->variant, clamp(-previous_fall * .11f, .15f, .8f), m->pan);
    previous_fall = fall;
}

static void hear_chances(const Moment *m)
{
    if (m->events & EV_POST) {
        sound_play(SND_POST, .9f, m->pan);
        sound_play(SND_COMIC, .5f, m->pan);
        if (!(m->events & EV_GOAL)) play_later(SND_GROAN, .75f, .22f);
    }
    if (m->events & EV_GOAL) {
        forget_delayed();
        sound_play(SND_GOAL, .85f, 0);
        play_later(SND_GOAL, .5f, 1.7f);
    }
    if (m->events & (EV_CATCH | EV_SAVE) || (m->events & EV_HAND && !(m->events & EV_PASS)))
        sound_play(SND_SAVE, m->events & EV_SAVE ? .95f : .6f, m->pan);
    if (m->events & EV_SAVE && !(m->events & EV_GOAL)) play_later(SND_GROAN, .55f, .35f);

    int near_goal_line = fabsf(m->ball->p.z - PITCH_LENGTH / 2) > PITCH_LENGTH / 2 - 1;
    if (m->events & EV_OUT && fabsf(m->ball->p.x) < 7 && near_goal_line && m->speed > 9)
        play_later(SND_GROAN, .6f, .05f);
}

static void hear_bodies(const Moment *m)
{
    if (m->events & EV_SLIDE) sound_play(SND_SLIDE, .75f, m->pan);
    if (m->events & EV_FOUL) {
        sound_play(SND_BUMP + m->variant, 1, m->pan);
        sound_play(SND_COMIC, .45f, m->pan);
        play_later(SND_BOO, .45f, .3f);
    } else if (m->events & EV_BODY) {
        sound_play(SND_BUMP + m->variant, .5f, m->pan);
    }
}

static void hear_referee(const Moment *m)
{
    static int previous;
    if (m->events & EV_WHISTLE && m->phase == PH_FULL_TIME) {
        sound_play(SND_WHISTLE, .6f, 0);
        play_later(SND_WHISTLE, .6f, .42f);
        play_later(SND_LONG_WHISTLE, .65f, .84f);
    } else if (m->events & EV_WHISTLE) {
        sound_play(m->phase == PH_HALF_TIME ? SND_LONG_WHISTLE : SND_WHISTLE, .6f, 0);
    }
    if (m->phase != previous && m->phase == PH_CARD) {
        sound_play(SND_WHISTLE, .6f, 0);
        play_later(SND_BOO, .9f, .5f);
    }
    previous = m->phase;
}

static void hear_match(int events)
{
    static int variant;
    float x, y;
    const Ball *ball = match_ball();
    variant ^= 1;
    Moment moment = {
        .events  = events,
        .variant = variant,
        .ball    = ball,
        .phase   = match_state()->phase,
        .pan     = fk_project(ball->p, &x, &y) ? clamp((x - FK_SCREEN_WIDTH / 2) / 400, -.7f, .7f) : 0,
        .speed   = sqrtf(ball->v.x * ball->v.x + ball->v.y * ball->v.y + ball->v.z * ball->v.z),
    };
    hear_ball(&moment);
    hear_chances(&moment);
    hear_bodies(&moment);
    hear_referee(&moment);
    hear_grass(&moment);
}

/* The crowd sings 17 of every 46 seconds and while the teams come out. It goes quiet for goals and penalties. */
static int crowd_sings(float mood, float dt)
{
    static float song_time;
    const float song = 17, cycle = 46;
    int phase = match_state()->phase;
    song_time += dt;
    if (phase == PH_WALKOUT || song_time > cycle) song_time = 0;
    if (phase == PH_PENALTY || phase == PH_SHOOTOUT || phase == PH_GOAL) return 0;
    return song_time < song || mood > 1.2f;
}

/* ---- loops ---- */

typedef enum { GROUP_CROWD, GROUP_CHANT, GROUP_MENU, GROUP_CHAMPION } LoopGroup;

/* The murmur plays twice, out of step, one per side. So do the guitars, one frame apart. */
static const struct {
    int sound;
    LoopGroup group;
    float pan, share, delay;
} tracks[FK_LOOPS] = {
    {SND_CROWD, GROUP_CROWD, -.8f, 1, 0},
    {SND_CROWD, GROUP_CROWD, .8f, 1, 2.9f},
    {SND_CHANT, GROUP_CHANT, 0, 1, 0},
    {SND_MENU_A, GROUP_MENU, 0, .62f, 0},
    {SND_MENU_B, GROUP_MENU, -.75f, .40f, 0},
    {SND_MENU_B, GROUP_MENU, .75f, .40f, .016f},
    {SND_CHAMPION_A, GROUP_CHAMPION, 0, .66f, 0},
    {SND_CHAMPION_B, GROUP_CHAMPION, -.75f, .42f, 0},
    {SND_CHAMPION_B, GROUP_CHAMPION, .75f, .42f, .016f},
};

static void mix(const float *levels, float dt)
{
    static const float fade[] = {[GROUP_CROWD] = .5f, [GROUP_CHANT] = .2f, [GROUP_MENU] = .8f, [GROUP_CHAMPION] = .8f};
    static float waited[FK_LOOPS];
    static int has_played[FK_LOOPS];
    const float at_once = 1000;
    for (int i = 0; i < FK_LOOPS; i++) {
        LoopGroup group = tracks[i].group;
        float volume    = levels[group] * tracks[i].share;
        if (volume > 0) waited[i] += dt;
        if (waited[i] < tracks[i].delay) volume = 0;
        int opens = !has_played[i] && volume > 0;
        int music = group == GROUP_MENU || group == GROUP_CHAMPION;
        fk_audio_loop_volume(i, volume, opens && music ? at_once : fade[group]);
        has_played[i] |= opens;
    }
}

void sound_init(void)
{
    fk_audio_init(asset_sounds);
    for (int i = 0; i < FK_LOOPS; i++)
        fk_audio_loop_set(i, tracks[i].sound, tracks[i].pan);
}

void sound_frame(MixScene scene, int events, float mood, float dt)
{
    static int sings;
    update_delayed(scene != MIX_MENU, dt);
    if (scene == MIX_MATCH) {
        hear_match(events);
        sings = crowd_sings(mood, dt);
    }
    int in_match  = scene != MIX_MENU;
    int champions = in_match && match_state()->phase == PH_CHAMPION && match_champion_act() >= 0;
    float duck    = scene == MIX_PAUSE && !champions ? .35f : 1;
    float effects = (float)effects_volume / MAX_VOLUME, music = (float)music_volume / MAX_VOLUME;
    float levels[] = {
        [GROUP_CROWD]    = in_match * clamp(.16f + .36f * mood, .16f, .62f) * (champions ? .7f : 1) * duck * effects,
        [GROUP_CHANT]    = (in_match && sings && !champions) * clamp(.12f + .28f * mood, 0, .42f) * duck * effects,
        [GROUP_MENU]     = !in_match * music,
        [GROUP_CHAMPION] = champions * music,
    };
    mix(levels, dt);
    fk_audio_update(dt);
}
