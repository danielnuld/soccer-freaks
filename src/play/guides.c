/* guides.c: help on the grass. A ring under the player each person controls, with a tip where he faces, and while a
   kick is being charged, arrows towards where it will go. */
#include "internal.h"
#include <math.h>

#define SHADOW_COLOR 0x50180814u
#define ARROW_HEIGHT .03f /* clear of the rings */
#define ARROW_GAP    1.1f
#define SHOT_ARROWS  7 /* metres: a shot shows only its direction, since the goal may be off the screen */

enum { MAX_VERTICES = 1400 };

static FkVertex vertices[MAX_VERTICES];

static Vec3 on_grass(float x, float z)
{
    return vec3(x, ARROW_HEIGHT, z);
}

static FkVertex *add_tip(FkVertex *o, const PlayerView *player, unsigned color)
{
    Vec3 p  = player->pos;
    float s = sinf(player->yaw), c = cosf(player->yaw);
    return shape_triangle(o, on_grass(p.x + s * 1.28f, p.z + c * 1.28f),
                          on_grass(p.x + s * .84f + c * .30f, p.z + c * .84f - s * .30f),
                          on_grass(p.x + s * .84f - c * .30f, p.z + c * .84f + s * .30f), color);
}

static FkVertex *add_aim(FkVertex *o, Vec3 from, int port, unsigned color)
{
    Vec3 to;
    int receiver = -1, aim = match_aim(port, &to, &receiver);
    if (aim != AIM_SHOT && (aim != AIM_PASS || receiver < 0)) return o;
    if (aim == AIM_PASS) o = shape_ring(o, to, .62f, .92f, color, view_time * 3, 1);
    float dx = to.x - from.x, dz = to.z - from.z, l = sqrtf(dx * dx + dz * dz) + .01f;
    dx /= l;
    dz /= l;
    if (aim == AIM_SHOT) l = minf(l, SHOT_ARROWS);
    for (float a = 1.5f + fmodf(view_time * 3, ARROW_GAP); a < l - 1.3f; a += ARROW_GAP) {
        if (o >= vertices + MAX_VERTICES - 10) break;
        float x = from.x + dx * a, z = from.z + dz * a;
        o = shape_triangle(o, on_grass(x + dx * .32f, z + dz * .32f),
                           on_grass(x - dx * .22f + dz * .26f, z - dz * .22f - dx * .26f),
                           on_grass(x - dx * .22f - dz * .26f, z - dz * .22f + dx * .26f), color);
    }
    return o;
}

static int is_visible(void)
{
    int phase = match_state()->phase;
    if (replay.on || camera_mode == CAMERA_SCENE || phase == PH_PENALTY) return 0;
    return phase == PH_PLAY || phase == PH_KICK_OFF || (phase >= PH_FREE_KICK && phase <= PH_CORNER);
}

void draw_guides(void)
{
    static const unsigned PORT_COLORS[2] = {0x701fd2ff, 0x70ffc83c};
    if (!is_visible()) return;
    FkVertex *o = vertices;
    for (int i = 0; i < PLAYERS; i++) {
        const PlayerView *player = match_player(i);
        if (!player->active || player->controller < 0) continue;
        int port       = player->controller & 1;
        unsigned color = PORT_COLORS[port];
        o              = shape_ring(o, player->pos, .50f, .86f, SHADOW_COLOR, 0, 0);
        o              = shape_ring(o, player->pos, .56f, .80f, color, 0, 0);
        o              = add_tip(o, player, color);
        o              = add_aim(o, player->pos, port, color);
    }
    if (o > vertices) fk_draw_triangles(vertices, (o - vertices) / 3, NO_TEXTURE, FK_BLEND);
}
