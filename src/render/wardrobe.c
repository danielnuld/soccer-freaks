/* wardrobe.c: how each person looks. All bodies share one 8-bit texture and all heads another; what changes is the
   palette, mixed here from a recipe, and a patch with the back of the shirt where the number is painted. Mods replace
   whole images, so in video memory both textures are filled again between one player and the next when they differ. */
#include "internal.h"

#include "../data/models.h"
#include "../mod.h"

#include <math.h>
#include <string.h>

/* Palette: 0..155 clothes and skin, 156..159 the number, from its fill to its edge, 160..255 the face. */
enum { CLOTH_COLORS = 156, NUMBER_COLORS = 4, MOD_CLOTH_COLORS = 160, FACE_FIRST = 160, FACE_COLORS = 96 };
enum { GLOVE_COLOR = 8, SKIN_COLOR = 3, LEG_COLORS = 154 };

enum { BODY_WIDTH = 512, BODY_HEIGHT = 256, FACE_SIDE = 128, PATCH_SIDE = 64 };
enum { PATCH_BYTES = 64 * 64 + 32 * 32 + 16 * 16 };
enum { DIGIT_WIDTH = 32, DIGIT_HEIGHT = 44, DIGIT_SPREAD = 13 };

#define OPAQUE 0x80000000u
#define DARK   0x2a1420u
#define WHITE  0xffffffu

typedef struct {
    Look look;
    int dressed, uploaded;
    int palette, number[DETAIL_LEVELS];
    u32 colors[256] __attribute__((aligned(64)));
    u8 patch[PATCH_BYTES] __attribute__((aligned(64)));
} Person;

/* A texture whose image changes during the frame. */
typedef struct {
    int texture;
    const u8 *showing;
} SharedTexture;

static Person people[LOOKS];
static SharedTexture bodies[DETAIL_LEVELS], faces[DETAIL_LEVELS];
static int bare_reserved;
unsigned render_happy;

_Static_assert(FACES == MODEL_FACES, "teams.h and models.h do not agree on the faces");

/* ---- images ---- */

static const u8 *mod_face(const Look *look)
{
    return look->faces ? mod.faces[look->faces - 1] : 0;
}

static const u8 *mod_kit(const Look *look)
{
    return look->kits && !look->straight ? mod.kits[look->kits - 1] : 0;
}

/* Bytes before the image of this level, after a palette and the larger images. */
static int level_offset(int palette_colors, int width, int height, int detail)
{
    int offset = palette_colors * 4;
    for (int level = 0; level < detail; level++)
        offset += (width >> level) * (height >> level);
    return offset;
}

static const u8 *cloth_image(const Look *look, int detail)
{
    static const u8 *const own[DETAIL_LEVELS] = {T_BODY0, T_BODY1, T_BODY2};
    const u8 *kit                             = mod_kit(look);
    return kit ? kit + level_offset(MOD_CLOTH_COLORS, BODY_WIDTH, BODY_HEIGHT, detail) : own[detail];
}

static const u8 *face_image(int person, int detail)
{
    static const u8 *const own[2 * FACES][DETAIL_LEVELS] = FACE_IMAGES; /* calm, then happy */
    const Look *look                                     = &people[person].look;
    int happy                                            = render_happy >> person & 1;
    const u8 *face                                       = mod_face(look);
    if (!face) return own[look->face + FACES * happy][detail];
    int first_happy = happy && mod.happy[look->faces - 1] ? level_offset(0, FACE_SIDE, FACE_SIDE, DETAIL_LEVELS) : 0;
    return face + first_happy + level_offset(FACE_COLORS, FACE_SIDE, FACE_SIDE, detail);
}

/* ---- palette ---- */

static int to_byte(float x)
{
    return x < 0 ? 0 : x > 255 ? 255 : (int)(x + .5f);
}

static u32 pack(const float rgb[3])
{
    return to_byte(rgb[0]) | to_byte(rgb[1]) << 8 | to_byte(rgb[2]) << 16 | OPAQUE;
}

static int channel(u32 color, int i)
{
    return color >> (8 * i) & 255;
}

static float brightness(u32 color)
{
    return (channel(color, 0) * .3f + channel(color, 1) * .59f + channel(color, 2) * .11f) / 255;
}

/* A recipe is a fixed colour plus how much each garment adds. The shirt and its trim have one amount per pattern. */
static void mix_clothes(u32 *colors, const Look *look, int pattern)
{
    enum { RECIPE_BYTES = 19, GARMENTS = 8, SHIRT = 6, SHIRT_AMOUNTS = 9, TRIM_AMOUNTS = 14, BOOTS = 5 };
    static const u32 boots[BOOTS] = {0x7a3dff, 0xc5d322, 0xd62b7a, 0x1ad2f7, 0x1f8aff};
    const u32 referee_boots       = 0x2a1c1e;
    const u32 garment[GARMENTS]   = {look->sleeve,
                                     look->shorts,
                                     look->socks,
                                     look->skin,
                                   look->number ? boots[(look->number + look->face) % BOOTS] : referee_boots,
                                     look->hair,
                                     look->shirt,
                                     look->trim};
    for (int i = 0; i < CLOTH_COLORS; i++) {
        const u8 *recipe = CLOTH_RECIPES + i * RECIPE_BYTES;
        float rgb[3]     = {recipe[0], recipe[1], recipe[2]};
        for (int g = 0; g < GARMENTS; g++) {
            int amount = g < SHIRT ? recipe[3 + g] : recipe[(g == SHIRT ? SHIRT_AMOUNTS : TRIM_AMOUNTS) + pattern];
            for (int c = 0; c < 3; c++)
                rgb[c] += amount * channel(garment[g], c) * (1 / 255.f);
        }
        colors[i] = pack(rgb);
    }
    if (look->longClothes) {
        colors[LEG_COLORS] = colors[LEG_COLORS + 1] = look->shorts | OPAQUE;
        colors[GLOVE_COLOR]                         = colors[SKIN_COLOR];
    }
}

/* Three signed amounts per channel: white, skin and hair, over 127. */
static void mix_face(u32 *colors, const Look *look)
{
    static const u8 *const recipes[FACES] = FACE_RECIPES;
    const signed char *recipe             = (const signed char *)recipes[look->face];
    for (int i = 0; i < FACE_COLORS; i++, recipe += 9) {
        float rgb[3];
        for (int c = 0; c < 3; c++) {
            int sum = recipe[c] * 255 + recipe[3 + c] * channel(look->skin, c) + recipe[6 + c] * channel(look->hair, c);
            rgb[c]  = sum * (1 / 127.f);
        }
        colors[i] = pack(rgb);
    }
}

/* The trim if it stands out against the shirt; if not, white or dark. The edge always contrasts with the fill. */
static void mix_number(u32 *colors, const Look *look, int pattern)
{
    float shirt = brightness(look->shirt);
    int legible = pattern == 0 && fabsf(brightness(look->trim) - shirt) > .35f;
    u32 fill    = legible ? look->trim : shirt > .55f ? DARK : WHITE;
    u32 edge    = brightness(fill) > .5f ? 0x2a1018 : WHITE;
    for (int i = 0; i < NUMBER_COLORS; i++) {
        float rgb[3];
        for (int c = 0; c < 3; c++)
            rgb[c] = channel(fill, c) + (channel(edge, c) - channel(fill, c)) * i / 3.f;
        colors[i] = pack(rgb);
    }
}

/* In a mod's kit a transparent colour means the game's own. */
static void apply_mod(u32 *colors, const Look *look)
{
    const u32 *kit = (const u32 *)mod_kit(look), *face = (const u32 *)mod_face(look);
    for (int i = 0; kit && i < CLOTH_COLORS; i++)
        if (kit[i] >> 24) colors[i] = kit[i];
    if (face) memcpy(colors + FACE_FIRST, face, FACE_COLORS * 4);
}

static void build_palette(Person *person)
{
    const Look *look = &person->look;
    int pattern      = look->pattern < 0 || look->pattern > 4 ? 0 : look->pattern;
    u32 colors[256];
    mix_clothes(colors, look, pattern);
    mix_number(colors + CLOTH_COLORS, look, pattern);
    mix_face(colors + FACE_FIRST, look);
    apply_mod(colors, look);
    for (int i = 0; i < 256; i++) {
        int swizzled             = (i & 0xe7) | (i & 8) << 1 | (i & 16) >> 1; /* the order the GS reads palettes in */
        person->colors[swizzled] = colors[i];
    }
}

/* ---- the back of the shirt ---- */

/* Mirrored, because it is seen from behind. Where the digits touch, the colour nearer to the fill wins. */
static void paint_digit(u8 *patch, int side, int left, int digit, int detail)
{
    static const u8 *const images[DETAIL_LEVELS] = {DIGITS0, DIGITS1, DIGITS2};
    int width = DIGIT_WIDTH >> detail, height = DIGIT_HEIGHT >> detail, top = (side - height) / 2;
    const u8 *image = images[detail] + digit * width * height;
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            int color = image[y * width + x], column = side - 1 - (left + x);
            if (!color || column < 0 || column >= side) continue;
            u8 *pixel = &patch[(top + y) * side + column];
            if (*pixel < CLOTH_COLORS || color < *pixel) *pixel = color;
        }
    }
}

static void paint_number(u8 *patch, int side, int number, int detail)
{
    int middle = side / 2 - (DIGIT_WIDTH >> detail) / 2;
    if (number < 10) {
        paint_digit(patch, side, middle, number, detail);
        return;
    }
    int spread = DIGIT_SPREAD / (1 << detail);
    paint_digit(patch, side, middle - spread, number / 10, detail);
    paint_digit(patch, side, middle + spread, number % 10, detail);
}

static void build_patches(Person *person)
{
    const Look *look = &person->look;
    u8 *patch        = person->patch;
    for (int detail = 0; detail < DETAIL_LEVELS; detail++) {
        int side = PATCH_SIDE >> detail, pitch = BODY_WIDTH >> detail;
        int left = PATCH_ORIGIN[look->keeper][0] >> detail, top = PATCH_ORIGIN[look->keeper][1] >> detail;
        const u8 *cloth = look->straight && !detail ? T_BARE : cloth_image(look, detail);
        for (int y = 0; y < side; y++)
            memcpy(patch + y * side, cloth + (top + y) * pitch + left, side);
        if (look->number > 0 && !look->straight) paint_number(patch, side, look->number % 100, detail);
        patch += side * side;
    }
}

void render_dress(int i, const Look *look)
{
    Person *person         = &people[i];
    person->look           = *look;
    person->look.face      = (unsigned)look->face % FACES;
    person->look.hairstyle = (unsigned)look->hairstyle % HAIRSTYLES;
    person->look.keeper    = look->keeper != 0;
    person->dressed        = 1;
    person->uploaded       = 0;
    build_palette(person);
    build_patches(person);
}

/* ---- video memory ---- */

void wardrobe_forget(void)
{
    for (int i = 0; i < LOOKS; i++) {
        people[i].uploaded = 0;
        people[i].palette  = FK_NO_TEXTURE;
    }
    for (int detail = 0; detail < DETAIL_LEVELS; detail++)
        bodies[detail] = faces[detail] = (SharedTexture){FK_NO_TEXTURE, 0};
}

static int create_empty(int width, int height)
{
    FkTexture texture = {.width = width, .height = height, .bits = 8};
    return fk_texture_create(&texture);
}

static int show(SharedTexture *shared, const u8 *image, int width, int height)
{
    if (shared->texture == FK_NO_TEXTURE) shared->texture = create_empty(width, height);
    if (shared->texture != FK_NO_TEXTURE && shared->showing != image) {
        shared->showing = image;
        fk_texture_set_pixels(shared->texture, image, 0);
    }
    return shared->texture;
}

/* Copies: the match may dress this person again before the frame is drawn. */
static void upload(Person *person)
{
    if (person->uploaded) return;
    person->uploaded = 1;
    if (person->palette == FK_NO_TEXTURE) {
        person->palette = fk_palette_create(person->colors);
        for (int detail = 0; detail < DETAIL_LEVELS; detail++)
            person->number[detail] = create_empty(PATCH_SIDE >> detail, PATCH_SIDE >> detail);
    } else {
        fk_palette_set(person->palette, person->colors);
    }
    const u8 *patch = person->patch;
    for (int detail = 0; detail < DETAIL_LEVELS; detail++) {
        int side = PATCH_SIDE >> detail;
        fk_texture_set_pixels(person->number[detail], patch, 1);
        patch += side * side;
    }
}

int wardrobe_is_dressed(int person)
{
    return people[person].dressed;
}

const Look *wardrobe_look(int person)
{
    return &people[person].look;
}

void wardrobe_reserve_bare(int somebody_is_bare)
{
    bare_reserved = somebody_is_bare;
}

int wardrobe_body(int person, int detail)
{
    upload(&people[person]);
    const u8 *image = !detail && bare_reserved ? T_BARE : cloth_image(&people[person].look, detail);
    int texture     = show(&bodies[detail], image, BODY_WIDTH >> detail, BODY_HEIGHT >> detail);
    fk_texture_use_palette(texture, people[person].palette);
    return texture;
}

int wardrobe_face(int person, int detail)
{
    upload(&people[person]);
    int side    = FACE_SIDE >> detail;
    int texture = show(&faces[detail], face_image(person, detail), side, side);
    fk_texture_use_palette(texture, people[person].palette);
    return texture;
}

int wardrobe_number(int person, int detail)
{
    upload(&people[person]);
    int texture = people[person].number[detail];
    fk_texture_use_palette(texture, people[person].palette);
    return texture;
}
