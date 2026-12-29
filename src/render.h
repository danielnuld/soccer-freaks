/* render.h: what the game draws on top of Freak Engine: its camera, the players with their clothes, the ball and the
   net. Everything else (menus, stadium, effects) calls the engine directly. */
#ifndef RENDER_H
#define RENDER_H
#include "core.h"
#include "teams.h"

#include <freak/gfx.h>

void render_init(void);

/* Both drop every texture: whoever uses one has to create it again. */
void render_free(void);
void render_video(FkVideoMode mode);

/* Points towards the light. The camera takes it from here. */
extern Vec3 render_light;
void render_camera(Vec3 eye, Vec3 target, float fov);

/* ---- players ---- */

/* The referee, or whoever has no shirt number of a player, uses the last place. LOOSE_SHIRT is one more, for the shirt
   somebody took off. */
enum { LOOSE_SHIRT = PEOPLE, LOOKS };

typedef struct {
    unsigned shirt, sleeve, shorts, socks, trim, skin, hair;
    int pattern, number, keeper, face, hairstyle;
    int longClothes; /* long trousers and bare hands: the coach, who wears the keeper's body */
    int straight;    /* no shirt on */
    int faces, kits; /* 1 + place in mod.h, 0 for the game's own */
} Look;

/* Builds the palette and the back of the shirt. Colours are 0xBBGGRR. */
void render_dress(int i, const Look *look);

enum { HAND_OPEN, HAND_FIST, HAND_POINT, HAND_PALM, HAND_UP, HAND_SHAPES };
extern unsigned char render_hands[PEOPLE][2]; /* left and right */
extern unsigned render_happy;                 /* bit i: that player celebrates */

/* Shadows and bodies. A person without bones is not drawn. distance: metres to the camera. */
void render_players(const Mat4 *const bones[PEOPLE], const float distance[PEOPLE]);

/* First the cloth, then the patch with the number, both in the clothes of LOOSE_SHIRT. */
void render_loose_shirt(const FkVertex *vertices, int cloth_triangles, int number_triangles);

/* ---- ball and net ---- */

extern int render_ball_skin; /* BALL_*. Call render_free after changing it */
void render_ball(const Ball *ball, int shadow);
void render_net(const Vec3 *points);
#endif
