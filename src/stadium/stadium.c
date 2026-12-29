/* stadium.c: loads a stadium and puts its pieces on the screen in order. */
#include "../data/stadium_data.h"
#include "../mod.h"
#include "internal.h"

const char *STADIUM_NAMES[STADIUMS] = {"Coloso del Volc\303\241n", "Gran Arco", "Anillo da Ba\303\255a", "La Caldera"};

Stadium stadium = {.winner = -1, .score = {-1, -1}};

#define STADIUM_DATA(k)                                                                                                \
    {                                                                                                                  \
        .structure = (const FkVertex *)E##k##_STRUCTURE, .grass = (const FkVertex *)E##k##_GRASS,                      \
        .decals = (const FkVertex *)E##k##_DECALS, .goals = (const FkVertex *)E##k##_GOALS,                            \
        .lines = (const float *)E##k##_LINES, .screens = (const float *)E##k##_SCREENS,                                \
        .sectors = (const Sector *)E##k##_SECTORS, .crowd = (const CrowdRow *)E##k##_CROWD,                            \
        .flags = (const Flag *)E##k##_FLAGS, .lights = (const Floodlight *)E##k##_LIGHTS,                              \
        .grass_palette = E##k##_PGRASS, .sky = E##k##_TSKY, .sky_palette = E##k##_PSKY, .city = E##k##_TCITY,          \
        .city_palette = E##k##_PCITY, .props = E##k##_TPROPS, .props_palette = E##k##_PPROPS,                          \
        .grass_triangles = E##k##_NGRASS, .decal_triangles = E##k##_NDECALS, .goal_triangles = E##k##_NGOALS,          \
        .line_count = E##k##_NLINES, .screen_count = E##k##_NSCREENS, .sector_count = E##k##_NSECTORS,                 \
        .row_count = E##k##_NCROWD, .flag_count = E##k##_NFLAGS, .light_count = E##k##_NLIGHTS                         \
    }

static const StadiumData DATA[STADIUMS] = {STADIUM_DATA(0), STADIUM_DATA(1), STADIUM_DATA(2), STADIUM_DATA(3)};

int is_night(void)
{
    return stadium.index == 3;
}

int is_celebrating(int side, float mood)
{
    return mood > 1 && (stadium.winner < 0 || stadium.winner == side);
}

/* ---- palettes that depend on the teams ---- */

enum { RECIPE_SIZE = 256 * 8 }; /* bytes before the pixels of a drawing that a mod brings */

/* What to multiply the color by, in 1/128, and what to add: turns the crowd down towards the color of the stadium, so
   that the players stand out. */
typedef u8 Tint[6];

/* The GS wants the second and third groups of 8 in each 32 the other way round. */
static int csm1_index(int i)
{
    int in_block = i & 31;
    if (in_block >= 8 && in_block < 16) return i + 8;
    if (in_block >= 16 && in_block < 24) return i - 8;
    return i;
}

/* recipe: for each of the 256 colors, its red, green and blue, how much of colors a and b to add, and alpha. */
static void mix_palette(u32 *palette, const u8 *recipe, unsigned a, unsigned b, const Tint *tint)
{
    for (int i = 0; i < 256; i++, recipe += 8) {
        u32 color = 0;
        for (int k = 0; k < 3; k++) {
            int shift = 8 * k;
            int v = recipe[k] + ((int)recipe[3] * ((a >> shift) & 255) + (int)recipe[4] * ((b >> shift) & 255)) / 255;
            if (v > 255) v = 255;
            if (tint) v = (v * (*tint)[k] >> 7) + (*tint)[k + 3];
            color |= (u32)(v > 255 ? 255 : v) << shift;
        }
        palette[csm1_index(i)] = color | (u32)(recipe[5] + 1) / 2 << 24;
    }
}

/* The crowd wears dark shirts brighter than they are, or the stand would look empty. */
static unsigned brighten(unsigned color)
{
    enum { ENOUGH = 160 };
    int brightest = 1;
    for (int shift = 0; shift < 24; shift += 8) {
        int v = color >> shift & 255;
        if (v > brightest) brightest = v;
    }
    if (brightest >= ENOUGH) return color;
    unsigned bright = 0;
    for (int shift = 0; shift < 24; shift += 8)
        bright |= (unsigned)((color >> shift & 255) * ENOUGH / brightest) << shift;
    return bright;
}

static int upload(const void *pixels, const void *palette, int width, int height, int bits)
{
    FkTexture source = {.pixels = pixels, .palette = palette, .width = width, .height = height, .bits = bits};
    return fk_texture_create(&source);
}

/* It is seen from every angle and distance, so it brings its reduced copies. */
static int upload_grass(const void *palette)
{
    FkTexture source = {.pixels           = MT_GRASS,
                        .palette          = palette,
                        .width            = 512,
                        .height           = 512,
                        .bits             = 4,
                        .mip_levels       = 3,
                        .texels_per_metre = 512 / GRASS_TILE};
    return fk_texture_create(&source);
}

static void load_textures(unsigned color_a, unsigned color_b)
{
    static const Tint TINTS[STADIUMS] = {
        {120, 110, 100, 14, 6, 6}, {112, 114, 122, 6, 8, 18}, {120, 108, 112, 12, 5, 12}, {94, 104, 120, 5, 8, 24}};
    static u32 crowd_palette[256] __attribute__((aligned(64)));
    static u32 props_palette[256] __attribute__((aligned(64)));
    static u32 people_palette[256] __attribute__((aligned(64)));
    const StadiumData *data = stadium.data;
    const u8 *mod_props = mod.props[stadium.index], *mod_grass = mod.grass[stadium.index];
    const u8 *props = mod_props ? mod_props + RECIPE_SIZE : data->props;
    mix_palette(crowd_palette, MP_CROWD, brighten(color_a), brighten(color_b), &TINTS[stadium.index]);
    mix_palette(props_palette, mod_props ? mod_props : data->props_palette, color_a, color_b, 0);
    mix_palette(people_palette, MP_LIFE, color_a, color_b, 0);
    stadium.crowd_texture  = upload(MT_CROWD, crowd_palette, 512, 512, 8);
    stadium.props_texture  = upload(props, props_palette, 256, 256, 8);
    stadium.grass_texture  = upload_grass(mod_grass ? mod_grass : data->grass_palette);
    stadium.sky_texture    = upload(data->sky, data->sky_palette, 512, 128, 8);
    stadium.city_texture   = upload(data->city, data->city_palette, 256, 64, 4);
    stadium.people_texture = upload(MT_LIFE, people_palette, 128, 128, 8);
}

/* ---- public ---- */

void stadium_load(int index, unsigned color_a, unsigned color_b)
{
    stadium.data             = &DATA[index];
    stadium.index            = index;
    stadium.winner           = -1;
    stadium.screen_colors[0] = (color_a >> 1 & 0x7f7f7f) | 0x80000000u;
    stadium.screen_colors[1] = (color_b >> 1 & 0x7f7f7f) | 0x80000000u;
    load_textures(color_a, color_b);
    quick_sine_load();
    crowd_load();
    backdrop_load();
    boards_load();
}

void stadium_celebrate(int side)
{
    stadium.winner = side;
}

void stadium_scoreboard(int score_a, int score_b)
{
    stadium.score[0] = score_a;
    stadium.score[1] = score_b;
}

void stadium_draw(float t, float mood, Vec3 ball)
{
    enum { MAX_SECTORS = 200 };
    static u8 visible[MAX_SECTORS];
    const StadiumData *data = stadium.data;
    (void)ball;
    draw_backdrop(t);
    fk_draw_triangles(data->grass, data->grass_triangles, stadium.grass_texture, FK_OPAQUE);
    draw_structure(visible);
    draw_lines();
    draw_crowd(t, mood, visible);
    draw_decorations(t, mood);
    draw_sideline_people(t, mood);
    fk_draw_triangles(data->decals, data->decal_triangles, stadium.props_texture, FK_BLEND);
    draw_near_grass();
    draw_glows(t, mood);
}

void stadium_draw_goals(const Vec3 *net_a, const Vec3 *net_b)
{
    enum { CORNER_FLAGS = 24 }; /* triangles, after those of the two goals */
    const FkVertex *goals = stadium.data->goals;
    int triangles         = (stadium.data->goal_triangles - CORNER_FLAGS) / 2;
    const Vec3 *nets[2]   = {net_a, net_b};
    for (int i = 0; i < 2; i++) {
        float lo[3] = {-4, 0, i ? 63.8f : -2.2f}, hi[3] = {4, 2.7f, i ? 66.2f : .2f};
        if (!box_visibility(lo, hi, 2)) continue;
        fk_draw_triangles(goals + i * triangles * 3, triangles, stadium.props_texture, FK_OPAQUE);
        if (nets[i]) render_net(nets[i]);
    }
    fk_draw_triangles(goals + triangles * 6, CORNER_FLAGS, stadium.props_texture, FK_OPAQUE);
}
