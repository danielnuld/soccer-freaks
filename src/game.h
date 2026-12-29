/* game.h: what the main loop, the menus and the match on screen ask of each other. */
#ifndef GAME_H
#define GAME_H
#include "ui.h"

/* ---- pads.c ---- */

void pads_init(void);
/* Reads both controllers. Returns the seconds since the previous call, at most .05: a load must not make the game jump.
 */
float pads_read(PadInput pads[2]);
/* The same seconds without the limit. */
float pads_real_time(void);
/* Forgets the time gone by since the last read. */
void pads_restart_clock(void);
/* One bit per controller that is not connected. */
int pads_missing(void);
/* On the next read the d-pad gives orders (BTN_UP...) instead of moving. It always moves on pads without sticks. */
void pads_use_dpad_as_buttons(int enabled);
void pads_rumble(int port, float seconds);

/* ---- play/ ---- */

enum { SESSION_GOES_ON, SESSION_FINISHED, SESSION_QUIT };

/* The opening film. Loads and frees its own textures. */
void intro_play(void);
/* Loads the stadium and the kits and kicks off. */
void session_start(const MatchConfig *config);
/* One frame of the match, up to but not including fk_frame_end. Returns SESSION_*. */
int session_frame(const PadInput pads[2], float dt);
/* Back to the menus. */
void session_close(int quit);
#endif
