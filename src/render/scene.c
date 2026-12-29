/* scene.c: camera and video mode. */
#include "internal.h"

#include <math.h>

Vec3 render_light = {.4556f, .7404f, .4936f};
static float focal; /* virtual pixels one metre takes at one metre */

void render_init(void)
{
    fk_gfx_init();
    render_free();
}

void render_free(void)
{
    fk_texture_free_all();
    wardrobe_forget();
    ball_forget();
}

void render_video(FkVideoMode mode)
{
    fk_video_set_mode(mode);
    wardrobe_forget();
    ball_forget();
}

void render_camera(Vec3 eye, Vec3 target, float fov)
{
    /* Nobody is taller than this, so from above nothing gets close to the lens. */
    const float tallest = 2.6f, margin = .8f;
    FkCamera camera = {.eye = eye, .target = target, .fov = fov, .nearest = (eye.y - tallest) * margin};
    fk_light_set(render_light);
    fk_camera_set(&camera);
    focal = FK_SCREEN_HEIGHT / 2 / tanf(fov / 2);
}

float render_pixels_per_metre(float distance)
{
    return focal / (distance > .5f ? distance : .5f);
}
