/* sound.h: what is heard and when. If the console's modules do not load, every call does nothing. */
#ifndef SOUND_H
#define SOUND_H

/* The order inside assets/sounds.bin. */
enum {
    SND_LOW,
    SND_LOW2,
    SND_HARD,
    SND_HARD2,
    SND_TRAP,
    SND_TRAP2,
    SND_BOUNCE,
    SND_BOUNCE2,
    SND_POST,
    SND_NET,
    SND_SAVE,
    SND_SLIDE,
    SND_BUMP,
    SND_BUMP2,
    SND_WHISTLE,
    SND_LONG_WHISTLE,
    SND_MOVE,
    SND_ACCEPT,
    SND_BACK,
    SND_WIPE,
    SND_COMIC,
    SND_GOAL,
    SND_GROAN,
    SND_BOO,
    SND_CROWD,
    SND_CHANT,
    SND_MENU_A,
    SND_MENU_B,
    SND_CHAMPION_A,
    SND_CHAMPION_B,
    SND_INTRO,
    SOUNDS
};
/* Where the game is. MIX_REPLAY and MIX_PAUSE leave only the crowd. The champions' music comes in by itself. */
typedef enum { MIX_MENU, MIX_MATCH, MIX_REPLAY, MIX_PAUSE } MixScene;

void sound_init(void); /* after fk_pad_init */

/* Once per frame. events: match_events(), 0 outside MIX_MATCH. mood: the crowd's. */
void sound_frame(MixScene scene, int events, float mood, float dt);

/* volume 0..1, pan -1 left..1 right. */
void sound_play(int sound, float volume, float pan);
void sound_hush(void);

/* 0 silent..10. The crowd goes with the effects. */
void sound_volume(int music, int effects);
#endif
