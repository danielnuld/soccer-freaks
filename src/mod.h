/* mod.h: MOD.BIN, an optional file on the disc that changes faces, kits, names, ball, stadiums and trophy without
   building the game again. Everything in it is optional too: what a mod does not bring stays 0 and the game uses its
   own. */
#ifndef MOD_H
#define MOD_H
#include "render.h"
#include "stadium.h"
#include "teams.h"

/* Faces and kits: a palette of 32 bit colours and then the pixels, one byte each, in three sizes. */
enum {
    MOD_VERSION       = 2,
    MOD_MAX_SIZE      = 16 << 20,
    MOD_FACE_PALETTE  = 96 * 4,  /* entries 160..255 of the player's palette */
    MOD_KIT_PALETTE   = 160 * 4, /* the entries before those; alpha 0 leaves the colour of the game */
    MOD_FACE_SIZE     = MOD_FACE_PALETTE + 128 * 128 + 64 * 64 + 32 * 32,
    MOD_KIT_SIZE      = MOD_KIT_PALETTE + 512 * 256 + 256 * 128 + 128 * 64,
    MOD_TROPHY_POINTS = 24
};

/* A profile turned around its axis. Colours are 0xBBGGRR. */
typedef struct {
    int n, handles, ball; /* points in use; whether it has handles, and a ball on top */
    unsigned metal, baseColor, handleColor, ballColor, patchColor;
    float p[MOD_TROPHY_POINTS][3]; /* radius and height in metres, and 1 metal or 0 base */
} ModTrophy;

typedef struct {
    const unsigned char *faces[COUNTRIES * SQUAD_SIZE];
    int happy[COUNTRIES * SQUAD_SIZE];        /* the face comes again after the first one, shouting */
    const unsigned char *kits[COUNTRIES * 3]; /* of each country: home, away and goalkeeper */
    /* A palette and then the picture. */
    const unsigned char *ball, *props[STADIUMS], *grass[STADIUMS], *sheet;
    const ModTrophy *trophy;
} Mod;

extern Mod mod;         /* all 0 when there is no mod or it is off */
extern int mod_status;  /* 0 the disc has none, 1 good, -1 damaged or of another version, and not used */
extern int mod_enabled; /* 0 or 1 */
extern char mod_name[32];

/* Checks a whole MOD.BIN and gets it ready. The data must be aligned to 64 bytes and stay in memory while the mod is
   in use. Returns 0 when it is good, and otherwise the reason (see mod.c). */
int mod_open(void *data, unsigned size);

void mod_enable(int enable);            /* the textures have to be uploaded again afterwards */
void mod_read(void (*progress)(float)); /* looks for it on the disc: only when the game was started from one */

/* Gives a look the face and kit that the mod brings for a player. */
void mod_dress(Look *look, int team, int player, const Kit *kit);
#endif
