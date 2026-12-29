/* scenes.h: the cameras of the scenes. They only move the camera: the match moves the players.

   On entering a phase, scene_start(kind, match_state()->lead). On each frame, while scene_step returns 1, its camera is
   the one to use; when it returns 0 the scene is over. dt is real time. They last as long as their phase: walkout 8.5
   s, goal 8.2, card 3.6 (7.6 if red), full time 12.

   During SCENE_REPLAY what is drawn comes from replay_bones, replay_ball and replay_net, and the match waits. */
#ifndef SCENES_H
#define SCENES_H
#include "match.h"

enum { SCENE_WALKOUT, SCENE_GOAL, SCENE_CARD, SCENE_FULL_TIME, SCENE_REPLAY, SCENE_CHAMPION };

void scene_start(int kind, int lead);
int scene_step(float dt, Vec3 *eye, Vec3 *target, float *fov);
/* 1 when the last step changed shots: the camera must jump, not glide. */
int scene_has_cut(void);
/* The card in the referee's hand, in the order of a strip (0 1 2, 1 3 2). Returns 0 while it is not out. Its color
   depends on match_state()->card. */
int scene_card_corners(Vec3 corners[4]);
#endif
