/* stadium.h: the stadium, its pitch and its crowd. */
#ifndef STADIUM_H
#define STADIUM_H
#include "core.h"

enum { STADIUMS = 4 }; /* 0 afternoon, 1 noon, 2 sunset, 3 night */
extern const char *STADIUM_NAMES[STADIUMS];

/* Uploads six textures: call it again after render_free or render_video. Colors are 0xBBGGRR: the crowd in color_a
   fills the side of z < 32, and the one in color_b the other. */
void stadium_load(int index, unsigned color_a, unsigned color_b);
/* After fk_frame_begin, and before the players and the goals. t: seconds. mood: 0 calm, 1 tense, up to 1.5 for a goal.
 */
void stadium_draw(float t, float mood, Vec3 ball);
/* Who celebrates when the mood is above 1: 0, 1 (the other crowd laments) or -1 everybody. */
void stadium_celebrate(int side);
/* What the giant screens show. -1, as they start, is only the logo. */
void stadium_scoreboard(int score_a, int score_b);
/* The frames of both goals and their nets. NULL draws no net. */
void stadium_draw_goals(const Vec3 *net_a, const Vec3 *net_b);
#endif
