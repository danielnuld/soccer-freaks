/* save.h: the cup being played, the options and the trophies, on the memory card. freak/save.h does the work; this
   says what is saved, checks it and decides what may be written over. */
#ifndef SAVE_H
#define SAVE_H
#include "trophies.h"
#include "ui.h"

#include <freak/save.h>

enum {
    SAVED_CUP       = 1, /* cup holds one half way */
    SAVED_MOD_OFF   = 2,
    SAVED_JAGGED    = 4, /* antialiasing off */
    SAVED_CLASSIC   = 8, /* no powers */
    SAVED_BALL_BITS = 4  /* the chosen ball, from this bit on */
};

/* Fill it with zeros first: it is compared byte by byte. */
typedef struct {
    Options options;
    int flags; /* SAVED_* */
    Cup cup;
    Trophies trophies;
} SaveData;

void save_init(void);

/* Copies data. Returns 0 when busy. If the card holds somebody's unfinished cup that this game has not loaded, the
   state becomes FK_SAVE_REFUSED and nothing is written, unless overwrite. */
int save_store(const SaveData *data, int overwrite);

/* Once per frame. */
FkSaveState save_update(float dt);
FkSaveState save_state(void);

/* What the card holds after loading or storing. */
const SaveData *save_data(void);

/* These two belong to the menus. ui_fill_save returns 1 when it is a good moment to save. ui_apply_save with
   everything = 0 only brings the cup, and only if none is being played. */
int ui_fill_save(SaveData *data);
void ui_apply_save(const SaveData *data, int everything);
#endif
