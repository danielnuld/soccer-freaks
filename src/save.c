/* save.c: what goes to the memory card and what is accepted from it. */
#include "save.h"
#include "assets.h"
#include "stadium.h"

#include <freak/gfx.h>
#include <stddef.h>
#include <string.h>

/* Raise it when Options, Cup or the order of TEAMS changes, and teach upgrade() the previous one. */
enum { SAVE_VERSION = 3, VERSION_WITHOUT_TROPHIES = 2 };
enum { SAVE_MAGIC = 0x4b465253, ICON_SYS_ROOM = 1024 };
enum { KNOWN_FLAGS = 127, CUP_TEAMS = 16 };

static FkSaveState state;
static unsigned known_cup; /* signature of the last cup loaded or stored here */
static int overwrites, keeps_foreign_cup;

/* ---- which cup it is ---- */

/* The same draw and the same team make the same cup. 0 when there is none. */
static unsigned cup_signature(const SaveData *data)
{
    if (!(data->flags & SAVED_CUP)) return 0;
    unsigned hash = 2166136261u; /* FNV-1a */
    for (int i = 0; i < CUP_TEAMS; i++)
        hash = (hash ^ (unsigned char)data->cup.teams[i]) * 16777619u;
    hash = (hash ^ (unsigned char)data->cup.mine[0]) * 16777619u;
    return hash | 1;
}

/* ---- checks: what will be used as an index is verified even though its CRC is right ---- */

static int in_range(int value, int low, int high)
{
    return value >= low && value <= high;
}

static int entrants_are_valid(const Cup *cup)
{
    unsigned seen = 0;
    for (int i = 0; i < CUP_TEAMS; i++) {
        int team = cup->teams[i];
        if (team < 0 || (team >= COUNTRIES && team != cup->mine[0]) || seen >> team & 1) return 0;
        seen |= 1u << team;
    }
    return 1;
}

static int result_is_valid(const Cup *cup, int node)
{
    int feeder = CUP_FEEDERS(node), winner = cup->teams[node];
    return (winner == cup->teams[feeder] || winner == cup->teams[feeder + 1]) && cup->goals[node][0] >= 0 &&
           cup->goals[node][1] >= 0 && cup->penalties[node][0] >= -1 && cup->penalties[node][1] >= -1;
}

static int cup_is_valid(const Cup *cup)
{
    if (!in_range(cup->round, 0, CUP_ROUNDS - 1) || cup->alive != 1 || !in_range(cup->mine[0], 0, TEAMS_COUNT - 1) ||
        cup->mine[1] != cup->round || !cup->seed || !entrants_are_valid(cup))
        return 0;
    int round_start = 32 - (32 >> cup->round), round_end = 32 - (16 >> cup->round);
    for (int node = CUP_TEAMS; node < CUP_NODES; node++)
        if (node < round_end ? !result_is_valid(cup, node) : cup->teams[node] != -1) return 0;
    for (int node = round_start; node < round_end; node++)
        if (cup->teams[node] == cup->mine[0]) return 1;
    return 0; /* the user is out of this cup */
}

static int options_are_valid(const Options *o)
{
    return in_range(o->video, 0, FK_VIDEO_MODES - 1) && in_range(o->language, 0, LANGUAGES - 1) &&
           in_range(o->minutes, 1, 45) && in_range(o->difficulty, 0, TXT_STADIUM - TXT_LEVEL - 1) &&
           in_range(o->stadium, 0, STADIUMS - 1) && in_range(o->rumble, 0, 1) && in_range(o->volume, 0, 10);
}

static int is_valid(const void *saved)
{
    const SaveData *data = saved;
    return options_are_valid(&data->options) && !(data->flags & ~KNOWN_FLAGS) &&
           data->flags >> SAVED_BALL_BITS < BALLS_COUNT && (!(data->flags & SAVED_CUP) || cup_is_valid(&data->cup));
}

static int upgrade(void *saved, unsigned version, int size)
{
    SaveData *data = saved;
    if (version != VERSION_WITHOUT_TROPHIES || size != offsetof(SaveData, trophies)) return 0;
    memset(&data->trophies, 0, sizeof data->trophies);
    return 1;
}

/* ---- writing over another save ---- */

/* Trophies on the card are never lost. */
static void bring_trophies(SaveData *outgoing, const SaveData *on_card)
{
    Trophies current = trophies;
    trophies         = outgoing->trophies;
    trophies_merge(&on_card->trophies);
    outgoing->trophies = trophies;
    trophies           = current;
}

static int merge(void *out, const void *card)
{
    SaveData *outgoing      = out;
    const SaveData *on_card = card;
    unsigned theirs         = cup_signature(on_card);
    keeps_foreign_cup       = theirs && theirs != known_cup && theirs != cup_signature(outgoing) && !overwrites;
    if (keeps_foreign_cup) {
        if (outgoing->flags & SAVED_CUP) return 0;
        outgoing->flags |= SAVED_CUP;
        outgoing->cup = on_card->cup;
    }
    bring_trophies(outgoing, on_card);
    return 1;
}

/* ---- interface ---- */

void save_init(void)
{
    static FkSaveConfig config = {
        .folder    = "/SOCCERFREAKS",
        .copies    = {"copa0.bin", "copa1.bin"},
        .icon_name = "icono.icn",
        .icon_sys  = asset_save_icon,
        .icon      = asset_save_icon + ICON_SYS_ROOM,
        .magic     = SAVE_MAGIC,
        .version   = SAVE_VERSION,
        .size      = sizeof(SaveData),
        .valid     = is_valid,
        .upgrade   = upgrade,
        .merge     = merge,
    };
    config.icon_size = asset_save_icon_end - asset_save_icon - ICON_SYS_ROOM;
    fk_save_init(&config);
}

int save_store(const SaveData *data, int overwrite)
{
    if (fk_save_is_busy()) return 0;
    overwrites        = overwrite;
    keeps_foreign_cup = 0;
    return fk_save_store(data);
}

FkSaveState save_update(float dt)
{
    FkSaveState before = state;
    state              = fk_save_update(dt);
    int is_ours        = state == FK_SAVE_LOADED || (state == FK_SAVE_STORED && !keeps_foreign_cup);
    if (state != before && is_ours) known_cup = cup_signature(save_data());
    return state;
}

FkSaveState save_state(void)
{
    return state;
}

const SaveData *save_data(void)
{
    return fk_save_data();
}
