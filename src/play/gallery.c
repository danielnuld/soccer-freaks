/* gallery.c: the celebrations shown in the menus, with the hands, props and shirt of the match. */
#include "../showcase.h"
#include "internal.h"
#include <string.h>

Gallery gallery;

const PlayerView *celebrating_scorer(const MatchState **state)
{
    *state     = gallery.on ? &gallery.state : match_state();
    int scorer = (*state)->lead;
    if (replay.on || (*state)->phase != PH_GOAL || scorer < 0 || scorer >= PLAYERS) return NULL;
    return gallery.on ? &gallery.view : match_player(scorer);
}

float gallery_length(int celebration)
{
    return showcase_clip_length(CELEBRATION_CLIPS[celebration]);
}

int gallery_prepare(int celebration, float t, int team, int player, Vec3 eye)
{
    gallery.on                    = 1;
    gallery.team                  = team;
    gallery.player                = player;
    gallery.state.phase           = PH_GOAL;
    gallery.state.lead            = 0;
    gallery.state.celebration     = celebration;
    gallery.state.celebrationTime = t;
    gallery.view.active           = 1;
    gallery.view.bones            = showcase_bones(0);
    replay.on                     = 0;
    camera.eye                    = eye;
    showcase_pose(0, CELEBRATION_CLIPS[celebration], t, 0, 0, 0);
    showcase_center(0);
    update_shirt_celebration();
    render_happy = 1;
    set_hands_and_faces();
    int must_dress     = gallery.must_dress;
    gallery.must_dress = 0;
    return must_dress;
}

void gallery_draw_props(void)
{
    draw_loose_shirt();
    draw_bread();
    draw_fries();
}

void gallery_leave(void)
{
    if (!gallery.on) return;
    memset(&gallery, 0, sizeof gallery);
    shirtless    = -1;
    render_happy = 0;
    memset(render_hands, 0, sizeof render_hands);
}
