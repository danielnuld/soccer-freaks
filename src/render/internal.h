/* internal.h: what the files of this folder share. */
#ifndef RENDER_INTERNAL_H
#define RENDER_INTERNAL_H
#include "../render.h"

/* 0 is the full mesh and texture; each level halves both. */
enum { DETAIL_LEVELS = 3 };

/* scene.c */
float render_pixels_per_metre(float distance);

/* wardrobe.c: textures of the players. Person: 0..LOOKS - 1 */
int wardrobe_is_dressed(int person);
const Look *wardrobe_look(int person);

/* Each leaves its texture in the colours of that person, or answers FK_NO_TEXTURE. Uploads happen here, so call them
   before fk_skin_begin. */
int wardrobe_body(int person, int detail);
int wardrobe_face(int person, int detail);
int wardrobe_number(int person, int detail);
void wardrobe_forget(void);

/* While somebody has no shirt on, the full texture holds a bare torso and is only for them. */
void wardrobe_reserve_bare(int somebody_is_bare);

/* ball.c */
void ball_forget(void);
#endif
