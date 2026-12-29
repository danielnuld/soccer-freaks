/* dressing.c: who wears what, including the scorer who takes his shirt off. */
#include "../mod.h"
#include "internal.h"

int shirtless = -1;

static signed char worn_by[PLAYERS]; /* place in the squad of whoever each shirt was made for */

Look player_look(int team, int player, const Kit *kit, int keeper)
{
    const PlayerInfo *info = &TEAMS[team].players[player];
    return (Look){.shirt     = keeper ? kit->keeper : kit->shirt,
                  .sleeve    = keeper ? kit->keeper : kit->sleeve,
                  .shorts    = kit->shorts,
                  .socks     = kit->socks,
                  .trim      = kit->trim,
                  .skin      = SKIN_COLORS[info->skin],
                  .hair      = HAIR_COLORS[info->hairColor],
                  .pattern   = keeper ? 0 : kit->pattern,
                  .number    = info->number,
                  .keeper    = keeper,
                  .face      = info->face,
                  .hairstyle = info->hair};
}

void dress_everyone(void)
{
    Kit kits[2];
    kits_choose(match_config.team[0], match_config.team[1], kits);
    for (int i = 0; i < PLAYERS; i++) {
        int side = i / TEAM_SIZE, team = match_config.team[side], player = match_squad_index(i);
        Look look = player_look(team, player, &kits[side], i % TEAM_SIZE == 0);
        mod_dress(&look, team, player, &kits[side]);
        render_dress(i, &look);
        worn_by[i] = player;
    }
    unsigned shirt = kits_referee_color(kits);
    Look referee   = {.shirt     = shirt,
                      .sleeve    = shirt,
                      .shorts    = 0x201818,
                      .socks     = 0x201818,
                      .trim      = 0xf0f0f0,
                      .skin      = SKIN_COLORS[2],
                      .hair      = HAIR_COLORS[0],
                      .face      = 5,
                      .hairstyle = HAIR_BUZZ};
    render_dress(PLAYERS, &referee);
}

void dress_after_substitution(void)
{
    for (int i = 0; i < PLAYERS; i++) {
        if (worn_by[i] == match_squad_index(i)) continue;
        dress_everyone();
        return;
    }
}

/* The coach takes the referee's place in the ceremony. */
void dress_coach(int side, unsigned colors[3])
{
    const TeamInfo *team = &TEAMS[match_config.team[side]];
    Look coach           = {.shirt       = 0x744c3a,
                            .sleeve      = 0x744c3a,
                            .shorts      = 0x5c3a2c,
                            .socks       = 0x5c3a2c,
                            .trim        = team->shirt,
                            .skin        = SKIN_COLORS[3],
                            .hair        = 0xd0c8c4,
                            .keeper      = 1,
                            .face        = 4,
                            .hairstyle   = HAIR_QUIFF,
                            .longClothes = 1};
    render_dress(PLAYERS, &coach);
    colors[0] = team->shirt;
    colors[1] = team->shorts;
    colors[2] = team->trim;
}

static int every_channel_above(unsigned color, unsigned level)
{
    return (color & 255) > level && (color >> 8 & 255) > level && (color >> 16 & 255) > level;
}

static int any_channel_above(unsigned color, unsigned level)
{
    return (color & 255) > level || (color >> 8 & 255) > level || (color >> 16 & 255) > level;
}

/* When the shirt is white, the crowd wears the color of the trim. */
unsigned crowd_color(const Kit *kit)
{
    int is_white = every_channel_above(kit->shirt, 220);
    return is_white && any_channel_above(kit->trim, 110) ? kit->trim : kit->shirt;
}

/* ---- taking the shirt off ---- */

#define SHIRT_OFF_TIME .86f /* second of the celebration when the shirt starts to move */

/* The torso takes the color of the skin, and the shirt becomes a piece of cloth of its own (loose_shirt.c). */
static void take_shirt_off(int scorer)
{
    int side   = scorer / TEAM_SIZE;
    int team   = gallery.on ? gallery.team : match_config.team[side];
    int player = gallery.on ? gallery.player : match_squad_index(scorer);
    Kit kits[2];
    if (gallery.on)
        kits_choose(team, (team + 1) % COUNTRIES, kits);
    else
        kits_choose(match_config.team[0], match_config.team[1], kits);
    const Kit *kit = &kits[side];
    Look cloth     = player_look(team, player, kit, 0);
    Look torso     = cloth;
    cloth.hair     = 0;
    torso.shirt    = shade(torso.skin, .74f) & 0xffffff;
    torso.sleeve   = torso.skin;
    torso.pattern  = 0;
    torso.straight = 1;
    mod_dress(&torso, team, player, kit);
    mod_dress(&cloth, team, player, kit);
    render_dress(scorer, &torso);
    render_dress(PEOPLE, &cloth);
}

void update_shirt_celebration(void)
{
    const MatchState *state;
    int is_off =
        celebrating_scorer(&state) && state->celebration == CEL_SHIRT && state->celebrationTime > SHIRT_OFF_TIME;
    if (is_off) {
        if (shirtless >= 0) return;
        shirtless = state->lead;
        take_shirt_off(shirtless);
        return;
    }
    if (shirtless < 0) return;
    shirtless = -1;
    if (gallery.on)
        gallery.must_dress = 1;
    else
        dress_everyone();
}
