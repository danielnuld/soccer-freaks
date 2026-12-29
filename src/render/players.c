/* players.c: bodies and shadows. Each person is a set of skinned meshes over one skeleton: body, number patch, face,
   hands, hair and beard, in three levels of detail. */
#include "internal.h"

#include "../data/models.h"

enum { PIECE_BODY, PIECE_NUMBER, PIECE_FACE, BODY_PIECES };

static const FkSkinMesh bodies[2][DETAIL_LEVELS][BODY_PIECES] = {MESH_OUTFIELD_, MESH_KEEPER_};
static const FkSkinMesh hands[DETAIL_LEVELS][2][HAND_SHAPES]  = MESH_HAND_;
static const FkSkinMesh beard[DETAIL_LEVELS]                  = MESH_BEARD_;
static const FkSkinMesh hair[HAIRSTYLES][DETAIL_LEVELS]       = {
    [HAIR_QUIFF] = MESH_QUIFF_,         [HAIR_BUZZ] = MESH_BUZZ_,     [HAIR_LONG] = MESH_LONG_,
    [HAIR_CURLS] = MESH_CURLS_,         [HAIR_AFRO] = MESH_AFRO_,     [HAIR_MOHAWK] = MESH_MOHAWK_,
    [HAIR_PONYTAIL] = MESH_PONYTAIL_,   [HAIR_BRAIDS] = MESH_BRAIDS_, [HAIR_WAVY] = MESH_WAVY_,
    [HAIR_POMPADOUR] = MESH_POMPADOUR_, [HAIR_FRINGE] = MESH_FRINGE_};

unsigned char render_hands[PEOPLE][2];

/* A bit above the hips. */
static Vec3 body_centre(const Mat4 *bones)
{
    const float *hips = bones[0].m;
    return (Vec3){hips[12] + hips[4], hips[13] + hips[5], hips[14] + hips[6]};
}

/* Pixels a metre takes. At most three people get the full mesh, and the governor asks for less when frames run late. */
static int choose_detail(float distance, int *full_ones)
{
    static const int light_from[] = {32, 64, 64, 160}; /* by quality level */
    const float full_from         = 130;
    int quality                   = fk_quality_level();
    float size                    = render_pixels_per_metre(distance);
    if (size > full_from && *full_ones < (quality ? 1 : 3)) {
        ++*full_ones;
        return 0;
    }
    return size > light_from[quality] ? 1 : 2;
}

static void draw_hands(int person, int detail, int texture)
{
    for (int side = 0; side < 2; side++)
        fk_skin_draw(&hands[detail][side][render_hands[person][side] % HAND_SHAPES], texture);
}

static void draw_shadow(int person, const Mat4 *bones)
{
    const int detail = DETAIL_LEVELS - 1;
    const Look *look = wardrobe_look(person);
    fk_skin_shadow_begin(bones, BONES);
    for (int piece = 0; piece < BODY_PIECES; piece++)
        fk_skin_draw(&bodies[look->keeper][detail][piece], FK_NO_TEXTURE);
    if (!look->keeper) draw_hands(person, detail, FK_NO_TEXTURE);
    fk_skin_draw(&hair[look->hairstyle][detail], FK_NO_TEXTURE);
    fk_skin_end();
}

static void draw_body(int person, const Mat4 *bones, int detail)
{
    const Look *look         = wardrobe_look(person);
    const FkSkinMesh *pieces = bodies[look->keeper][detail];
    int cloth = wardrobe_body(person, detail), face = wardrobe_face(person, detail),
        number = wardrobe_number(person, detail);

    fk_skin_begin(bones, BONES, 0);
    fk_skin_draw(&pieces[PIECE_BODY], cloth);
    if (!look->keeper) draw_hands(person, detail, cloth);
    fk_skin_draw(&pieces[PIECE_NUMBER], number);
    fk_skin_draw(&pieces[PIECE_FACE], face);

    /* Hair sits millimetres over the skin: with 16 bits of depth, or lighter meshes, the head would show through. */
    fk_skin_pull(detail ? .024f : .012f, body_centre(bones));
    fk_skin_draw(&hair[look->hairstyle][detail], cloth);
    if (BEARDED_FACES >> look->face & 1) fk_skin_draw(&beard[detail], cloth);
    fk_skin_end();
}

typedef struct {
    int in_view, casts_shadow;
    int detail;
} Presence;

static Presence find_presence(const Mat4 *bones, float distance, int *full_ones)
{
    const float body_radius = 1.5f, shadow_radius = 3.4f; /* a shadow lies up to 1.9 m away */
    Vec3 centre       = body_centre(bones);
    Presence presence = {fk_sphere_is_visible(centre, body_radius), fk_sphere_is_visible(centre, shadow_radius), 0};
    if (presence.casts_shadow) presence.detail = choose_detail(distance, full_ones);
    return presence;
}

/* Whoever is bare takes the full texture, so the rest must do without it. */
static void share_full_texture(Presence *presences)
{
    int bare = 0;
    for (int i = 0; i < PEOPLE; i++)
        bare |= presences[i].casts_shadow && wardrobe_look(i)->straight;
    wardrobe_reserve_bare(bare);
    for (int i = 0; bare && i < PEOPLE; i++) {
        int *detail = &presences[i].detail;
        *detail     = wardrobe_look(i)->straight ? 0 : *detail ? *detail : 1;
    }
}

void render_players(const Mat4 *const bones[PEOPLE], const float distance[PEOPLE])
{
    Presence presences[PEOPLE] = {0};
    int full_ones              = 0;
    for (int i = 0; i < PEOPLE; i++)
        if (bones[i] && wardrobe_is_dressed(i)) presences[i] = find_presence(bones[i], distance[i], &full_ones);
    share_full_texture(presences);

    for (int i = 0; i < PEOPLE; i++)
        if (presences[i].casts_shadow) draw_shadow(i, bones[i]);
    for (int i = 0; i < PEOPLE; i++)
        if (presences[i].in_view) draw_body(i, bones[i], presences[i].detail);
}

void render_loose_shirt(const FkVertex *vertices, int cloth_triangles, int number_triangles)
{
    if (!wardrobe_is_dressed(LOOSE_SHIRT)) return;
    fk_draw_triangles(vertices, cloth_triangles, wardrobe_body(LOOSE_SHIRT, 1), FK_OPAQUE);
    fk_draw_triangles(vertices + cloth_triangles * 3, number_triangles, wardrobe_number(LOOSE_SHIRT, 0), FK_OPAQUE);
}
