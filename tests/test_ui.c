/* Goes through every screen of the menus and the match overlay on a PC. The renderer is replaced by one that fills
   polygons and images in memory; the screens are written as .ppm files, and check.sh compares their checksums.
   Usage: test_ui <folder> [language 0..2] [ui_3d_parts] [aspect] */
#include "save.h"
#include "ui/internal.h"
#include <assert.h>

enum { WIDTH = 640, HEIGHT = 448, MAX_TEXTURES = 16, TEXTURE_MEMORY = 320 * 1024 };
static const float FRAME = 1 / 60.f, PAUSE_FRAME = .016f;

/* ---- renderer ---- */

int render_ball_skin;
static float aspect = 1;

static float screen[HEIGHT][WIDTH][3];
static int isPainting; /* only the frames that are saved: painting is slow */
static int polygons, images, mostPolygons, mostImages;
static FkTexture textures[MAX_TEXTURES];
static int textureCount, textureBytes;

static void blend_pixel(int x, int y, const float *color, float alpha)
{
    for (int i = 0; i < 3; i++)
        screen[y][x][i] += (color[i] - screen[y][x][i]) * alpha;
}

/* Where the horizontal line y enters and leaves a convex polygon. Returns 0 if it does not touch it. */
static int cross_polygon(const float *xy, int n, float y, float *left, float *right)
{
    *left  = 1e9;
    *right = -1e9;
    for (int i = 0; i < n; i++) {
        const float *a = &xy[i * 2], *b = &xy[(i + 1) % n * 2];
        if ((a[1] <= y) == (b[1] <= y)) continue;
        float x = a[0] + (y - a[1]) / (b[1] - a[1]) * (b[0] - a[0]);
        *left   = minf(*left, x);
        *right  = maxf(*right, x);
    }
    return *left <= *right;
}

/* Two samples down and exact coverage across give edges that are smooth enough. */
static void paint_row(const float *xy, int n, int y, const float *color, float alpha)
{
    float coverage[WIDTH] = {0};
    int first = WIDTH, last = -1;
    for (int sample = 0; sample < 2; sample++) {
        float left, right;
        if (!cross_polygon(xy, n, y + .25f + sample * .5f, &left, &right)) continue;
        int from = maxf(0, floorf(left)), to = minf(WIDTH - 1, floorf(right));
        for (int x = from; x <= to; x++)
            coverage[x] += .5f * maxf(0, minf(x + 1, right) - maxf(x, left));
        if (from < first) first = from;
        if (to > last) last = to;
    }
    for (int x = first; x <= last; x++)
        blend_pixel(x, y, color, alpha * coverage[x]);
}

void fk_polygon(const float *xy, int n, unsigned c)
{
    polygons++;
    assert(n >= 3 && n <= 24);
    if (!isPainting) return;
    float color[3] = {c & 255, c >> 8 & 255, c >> 16 & 255}, alpha = (c >> 24) / 128.f;
    float top = 1e9, bottom = -1e9;
    for (int i = 0; i < n; i++) {
        top    = minf(top, xy[i * 2 + 1]);
        bottom = maxf(bottom, xy[i * 2 + 1]);
    }
    for (int y = maxf(0, floorf(top)); y < HEIGHT && y <= bottom; y++)
        paint_row(xy, n, y, color, alpha);
}

static void read_texel(const FkTexture *texture, int x, int y, float *rgba)
{
    x = x < 0 ? 0 : x >= texture->width ? texture->width - 1 : x;
    y = y < 0 ? 0 : y >= texture->height ? texture->height - 1 : y;

    const unsigned char *pixels = texture->pixels, *palette = texture->palette;
    int at = y * texture->width + x, index;
    if (texture->bits == 8) {
        index = pixels[at];
        index = (index & ~24) | (index & 8) << 1 | (index & 16) >> 1; /* the console swaps these two bits */
    } else {
        index = pixels[at / 2] >> (x & 1) * 4 & 15;
    }
    for (int k = 0; k < 4; k++)
        rgba[k] = palette[index * 4 + k];
}

/* u and v in texels. */
static void read_smooth(const FkTexture *texture, float u, float v, float *rgba)
{
    int x = floorf(u), y = floorf(v);
    u -= x;
    v -= y;
    float corners[4][4];
    for (int k = 0; k < 4; k++)
        read_texel(texture, x + (k & 1), y + (k >> 1), corners[k]);
    for (int k = 0; k < 4; k++)
        rgba[k] = lerp(lerp(corners[0][k], corners[1][k], u), lerp(corners[2][k], corners[3][k], u), v);
}

void fk_image(int id, float x, float y, float w, float h, float u0, float v0, float u1, float v1, unsigned c)
{
    images++;
    assert(id >= 0 && id < textureCount);
    assert(u0 >= 0 && u1 >= 0 && u0 <= 1 && u1 <= 1 && v0 >= 0 && v1 <= 1);
    if (!isPainting || w <= 0 || h <= 0) return;
    const FkTexture *texture = &textures[id];
    for (int j = maxf(0, ceilf(y - .5f)); j < HEIGHT && j + .5f < y + h; j++) {
        for (int i = maxf(0, ceilf(x - .5f)); i < WIDTH && i + .5f < x + w; i++) {
            float u = (u0 + (u1 - u0) * (i + .5f - x) / w) * texture->width - .5f;
            float v = (v0 + (v1 - v0) * (j + .5f - y) / h) * texture->height - .5f;
            float rgba[4];
            read_smooth(texture, u, v, rgba);
            float alpha = minf(1, rgba[3] * (c >> 24) / 16384.f);
            for (int k = 0; k < 3; k++)
                rgba[k] = minf(255, rgba[k] * (c >> k * 8 & 255) / 128);
            blend_pixel(i, j, rgba, alpha);
        }
    }
}

int fk_texture_create(const FkTexture *texture)
{
    assert(((size_t)texture->pixels & 63) == 0 && ((size_t)texture->palette & 63) == 0);
    assert(textureCount < MAX_TEXTURES);
    textureBytes += texture->width * texture->height * texture->bits / 8 + (texture->bits == 8 ? 1024 : 64);
    assert(textureBytes <= TEXTURE_MEMORY);
    textures[textureCount] = *texture;
    return textureCount++;
}

void render_free(void)
{
    textureCount = textureBytes = 0;
}

void fk_frame_begin(u32 background)
{
    polygons = images = 0;
    if (!isPainting) return;
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            for (int k = 0; k < 3; k++)
                screen[y][x][k] = background >> k * 8 & 255;
        }
    }
}

void fk_frame_end(void)
{
    if (polygons > mostPolygons) mostPolygons = polygons;
    if (images > mostImages) mostImages = images;
}

void fk_depth_write(int z) {}
void render_video(FkVideoMode mode) {}
void render_dress(int i, const Look *look) {}

int fk_quality_smoothness(void)
{
    return 98;
}

int fk_quality_level(void)
{
    return 0;
}

float fk_quality_worst(void)
{
    return 0;
}

int fk_video_is_forced(void)
{
    return 0;
}

float fk_video_aspect(void)
{
    return aspect;
}

static const char *folder;

static void save_screen(const char *name)
{
    static unsigned char bytes[HEIGHT][WIDTH][3];
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            for (int k = 0; k < 3; k++)
                bytes[y][x][k] = clampf(screen[y][x][k] + .5f, 0, 255);
        }
    }
    char path[256];
    snprintf(path, sizeof path, "%s/%s.ppm", folder, name);
    FILE *file = fopen(path, "wb");
    if (!file) {
        perror(path);
        exit(2);
    }
    fprintf(file, "P6 %d %d 255\n", WIDTH, HEIGHT);
    fwrite(bytes, 1, sizeof bytes, file);
    fclose(file);
    printf("%-14s %4d polygons %4d images\n", name, polygons, images);
}

/* ---- camera ---- */

static Vec3 eye, right, up, back;
static float zoom;

void render_camera(Vec3 from, Vec3 target, float fov)
{
    eye   = from;
    back  = normalize(vec3(from.x - target.x, from.y - target.y, from.z - target.z));
    right = normalize(cross(vec3(0, 1, 0), back));
    up    = cross(back, right);
    zoom  = 1 / tanf(fov / 2);
}

int fk_project(Vec3 p, float *x, float *y)
{
    p           = vec3(p.x - eye.x, p.y - eye.y, p.z - eye.z);
    float depth = -dot(p, back);
    if (depth < .25f) return 0;
    *x = 320 + dot(p, right) * zoom * 240 / depth;
    *y = 224 - dot(p, up) * zoom * 224 / depth;
    return 1;
}

/* ---- the rest of the game: just enough for the screens to have something to show ---- */

const char *STADIUM_NAMES[STADIUMS] = {"Coloso del Sol", "Catedral del Norte", "Nido de Truenos", "La Caldera"};

static MatchState match;
static PlayerView players[PEOPLE];
static Ball ball;
static PowerState powers = {{.4f, 1}, {0, POWER_ICE}};
static float charge      = -1, hurry;
static int plan; /* formation and tactic of both */
static int squad[PLAYERS], requested[2][TEAM_SIZE] /* 0 none */, injured = -1;
static int missingPads, cardState;
static float cardStateTime;

const MatchState *match_state(void)
{
    return &match;
}

const PlayerView *match_player(int i)
{
    return &players[i];
}

const Ball *match_ball(void)
{
    return &ball;
}

const PowerState *match_powers(void)
{
    return &powers;
}

int match_aim(int padIndex, Vec3 *p, int *who)
{
    return 0;
}

float match_charge(int padIndex)
{
    return padIndex ? -1 : charge;
}

int match_penalty_aim(int padIndex, Vec3 *p)
{
    *p = vec3(2, 1.4f, 0);
    return 1;
}

float match_hurry(int padIndex)
{
    return padIndex ? 0 : hurry;
}

int match_champion_act(void)
{
    return -1;
}

int match_formation(int side)
{
    return plan;
}

int match_tactic(int side)
{
    return plan;
}

int match_squad_index(int i)
{
    return squad[i];
}

float match_condition(int side, int s)
{
    return .22f + .085f * s;
}

int match_is_injured(int side, int s)
{
    return !side && s == injured;
}

int match_can_enter(int side, int s)
{
    for (int k = 0; k < TEAM_SIZE; k++) {
        if (squad[side * TEAM_SIZE + k] == s) return 0;
    }
    return s != 9;
}

int match_requested_sub(int side, int k)
{
    return requested[side][k] - 1;
}

int match_request_sub(int side, int k, int s)
{
    requested[side][k] = s + 1;
    return 1;
}

int pads_missing(void)
{
    return missingPads;
}

FkSaveState save_state(void)
{
    return cardState;
}

float fk_save_state_time(void)
{
    return cardStateTime;
}

void sound_play(int s, float volume, float side)
{
    assert(s >= 0 && s < SOUNDS);
}

float gallery_length(int celebration)
{
    return 5;
}

int gallery_prepare(int celebration, float t, int team, int player, Vec3 eyePos)
{
    assert(celebration >= 0 && celebration < CELEBRATIONS && team < COUNTRIES && player > 0 && player < TEAM_SIZE);
    return 0;
}

void gallery_draw_props(void) {}
void gallery_leave(void) {}
void showcase_proud(int which, float t, float yaw) {}
void showcase_center(int i) {}

Mat4 *showcase_bones(int i)
{
    static Mat4 bones[BONES];
    return bones;
}

void stadium_load(int stadium, unsigned colorA, unsigned colorB) {}

void stadium_draw(float t, float mood, Vec3 at)
{
    draw_box(0, 0, 640, 200, RGB(0x4a3a7a), 1);
    draw_box(0, 200, 640, 250, RGB(0x2f9e48), 1);
}

/* A grey box where the player of the menus stands. */
void render_players(const Mat4 *const bones[PEOPLE], const float distance[PEOPLE])
{
    float x, y, topX, topY;
    fk_project(vec3(0, 0, 0), &x, &y);
    fk_project(vec3(0, 1.85f, 0), &topX, &topY);
    draw_box(x - 45, topY, 90, y - topY, RGB(0x888888), .8f);
}

static void draw_pitch_lines(void)
{
    enum { PIECES = 30 }; /* so that a line partly behind the camera still shows */
    static const float LINES[][4] = {{-PITCH_HALF_WIDTH, 0, PITCH_HALF_WIDTH, 0},
                                     {-PITCH_HALF_WIDTH, PITCH_LENGTH, PITCH_HALF_WIDTH, PITCH_LENGTH},
                                     {-PITCH_HALF_WIDTH, 0, -PITCH_HALF_WIDTH, PITCH_LENGTH},
                                     {PITCH_HALF_WIDTH, 0, PITCH_HALF_WIDTH, PITCH_LENGTH},
                                     {-PITCH_HALF_WIDTH, 32, PITCH_HALF_WIDTH, 32}};
    for (int i = 0; i < 5; i++) {
        const float *line = LINES[i];
        for (int k = 0; k < PIECES; k++) {
            float t0 = k / 30.f, t1 = (k + 1) / 30.f, x0, y0, x1, y1;
            Vec3 a = vec3(lerp(line[0], line[2], t0), 0, lerp(line[1], line[3], t0));
            Vec3 b = vec3(lerp(line[0], line[2], t1), 0, lerp(line[1], line[3], t1));
            if (fk_project(a, &x0, &y0) && fk_project(b, &x1, &y1)) draw_line(x0, y0, x1, y1, 3, 0xffffff, .8f);
        }
    }
}

static void draw_goal_frames(void)
{
    static const float POSTS[4][2] = {
        {-GOAL_HALF_WIDTH, 0}, {-GOAL_HALF_WIDTH, GOAL_HEIGHT}, {GOAL_HALF_WIDTH, GOAL_HEIGHT}, {GOAL_HALF_WIDTH, 0}};
    for (int side = 0; side < 2; side++) {
        float xy[8];
        int isVisible = 1;
        for (int i = 0; i < 4; i++)
            isVisible &= fk_project(vec3(POSTS[i][0], POSTS[i][1], side * PITCH_LENGTH), &xy[i * 2], &xy[i * 2 + 1]);
        for (int i = 0; isVisible && i < 3; i++)
            draw_line(xy[i * 2], xy[i * 2 + 1], xy[i * 2 + 2], xy[i * 2 + 3], 5, 0xffffff, 1);
    }
}

/* The match under the overlay, with a stick for every player. */
static void draw_match(void)
{
    fk_frame_begin(RGB(0x2f9e48));
    draw_pitch_lines();
    draw_goal_frames();
    float x, y, topX, topY;
    for (int i = 0; i < PLAYERS; i++) {
        Vec3 at        = players[i].pos;
        const Kit *kit = &kits[i / TEAM_SIZE];
        if (!fk_project(at, &x, &y)) continue;
        at.y = 1.8f;
        fk_project(at, &topX, &topY);
        draw_line(x, y, topX, topY, (y - topY) * .3f, INK, 1);
        draw_line(x, y, topX, topY, (y - topY) * .22f, i % TEAM_SIZE ? kit->shirt : kit->keeper, 1);
    }
    if (fk_project(ball.p, &x, &y)) draw_disc(x, y, 5, 0xffffff, 1);
    polygons = images = 0; /* only the overlay counts */
}

/* ---- using the menus ---- */

static PadInput input[2];
static MatchConfig chosen; /* what the menu asked to play */
static int lastAnswer;

static void run(int frames)
{
    while (frames--) {
        int answer = ui_menu_frame(input, FRAME, &chosen);
        if (answer) lastAnswer = answer;
    }
}

static void press(int pad, float x, float y, int buttons)
{
    input[pad] = (PadInput){x, y, 0, 0, buttons};
    run(2);
    input[pad] = (PadInput){0};
    run(2);
}

static void tap(int buttons)
{
    press(0, 0, 0, buttons);
}

static void go_down(void)
{
    press(0, 0, -1, 0);
}

static void go_up(void)
{
    press(0, 0, 1, 0);
}

static void go_right(void)
{
    press(0, 1, 0, 0);
}

static void go_left(void)
{
    press(0, -1, 0, 0);
}

static void accept(int framesAfter)
{
    tap(BTN_PASS);
    run(framesAfter);
}

static void cancel(int framesAfter)
{
    tap(BTN_SHOOT);
    run(framesAfter);
}

static void shoot_menu(const char *name)
{
    isPainting = 1;
    run(1);
    isPainting = 0;
    save_screen(name);
}

/* Opens an entry of the main menu from wherever the menus are. */
static void open_entry(int entry)
{
    menu.page  = PAGE_MENU;
    menu.entry = entry;
    run(40);
    accept(90);
}

static void run_hud(int frames)
{
    while (frames--) {
        globalAlpha = 1;
        draw_match();
        ui_match_hud(FRAME);
        fk_frame_end();
    }
}

static void shoot_hud(const char *name)
{
    isPainting = 1;
    run_hud(1);
    isPainting = 0;
    save_screen(name);
}

static void run_pause(int frames)
{
    while (frames--)
        ui_pause_frame(input, PAUSE_FRAME);
}

static void press_in_pause(float y, int buttons)
{
    input[0].y       = y;
    input[0].buttons = buttons;
    run_pause(1);
    input[0] = (PadInput){0};
    run_pause(1);
}

/* ---- menus ---- */

static void test_glyphs(void)
{
    for (language = 0; language < LANGUAGES; language++) {
        for (int i = 0; i < TEXTS_COUNT; i++) {
            draw_text(text(i), 0, 0, 25, 0, 0, 0, FONT_AUTO, 0);
            draw_text(text(i), 0, 0, 12, 0, 0, 0, FONT_PLAIN, 0);
            draw_text(text(i), 0, 0, 12, 0, 0, 0, FONT_OUTLINED, 0);
            if (missingGlyphs) printf("a letter is missing for: %s\n", text(i));
            assert(!missingGlyphs);
        }
        for (int i = 0; i < COUNTRIES; i++) {
            draw_text(TEAMS[i].name[language], 0, 0, 25, 0, 0, 0, FONT_AUTO, 0);
            for (int j = 0; j < SQUAD_SIZE; j++)
                draw_text(TEAMS[i].players[j].name, 0, 0, 12, 0, 0, 0, FONT_PLAIN, 0);
            if (missingGlyphs) printf("a letter is missing for team %d\n", i);
            assert(!missingGlyphs);
        }
    }
}

static void test_title(void)
{
    run(33);
    shoot_menu("01a_titulo");
    run(110);
    shoot_menu("01_titulo");
    tap(BTN_START);
    run(1);
    shoot_menu("02a_barrido");
    run(14);
    shoot_menu("02b_barrido");
    run(4);
    shoot_menu("02c_barrido");
}

static void test_main_menu(void)
{
    run(70);
    shoot_menu("03_menu_copa");
    go_down();
    run(30);
    shoot_menu("03_menu_rapido");
    go_down();
    run(30);
    shoot_menu("03_menu_dos");
    go_down();
    run(40);
    shoot_menu("03_menu_penales");
    go_down();
    run(30);
    shoot_menu("03_menu_festejos");
}

static void test_gallery(void)
{
    accept(90);
    assert(menu.page == PAGE_GALLERY);
    for (int i = 0; i < CELEBRATIONS; i++) {
        char name[24];
        run(i == 0 ? 20 : 100 + i * 7);
        snprintf(name, sizeof name, "04_festejo_%02d", i);
        shoot_menu(name);
        go_right();
    }
    assert(galleryMenu.selected == 0);
    go_up();
    assert(galleryMenu.player % TEAM_SIZE); /* never the keeper */
    go_down();
    go_down();
    assert(galleryMenu.player % TEAM_SIZE);
    cancel(90);
    assert(menu.page == PAGE_MENU && menu.entry == ENTRY_CELEBRATIONS);
}

static void test_trophies(void)
{
    go_down();
    run(30);
    shoot_menu("03_menu_logros");
    accept(90);
    assert(menu.page == PAGE_TROPHIES);
    shoot_menu("05_logros");
    trophies.done         = 0x04215a37;
    trophies.goals        = 37;
    trophies.teams        = 0x3f;
    trophies.celebrations = 0x1ff;
    go_down();
    run(30);
    shoot_menu("05_logros_b");
    for (int i = 0; i < 28; i++)
        go_down();
    run(30);
    shoot_menu("05_logros_c");
    for (int i = 0; i < 3; i++)
        go_down();
    assert(trophyList.selected == 0);
    cancel(90);
    assert(menu.page == PAGE_MENU && menu.entry == ENTRY_TROPHIES);

    memset(&trophies, 0, sizeof trophies);
    trophies_award(TR_BICYCLE_KICK);
    run(60);
    shoot_menu("05_logro_aviso");
    run(200);
}

/* flags of the save as the menus would write it now. */
static int flags_to_save(void)
{
    SaveData data;
    int page  = menu.page;
    menu.page = PAGE_MENU;
    ui_fill_save(&data);
    menu.page = page;
    return data.flags;
}

/* A new video mode goes back by itself unless it is accepted. */
static void test_video_mode(void)
{
    go_down();
    go_right();
    go_right();
    tap(BTN_PASS);
    assert(options.video == 2);
    run(60);
    shoot_menu("05_video");
    run(600);
    assert(options.video == 0);
    go_right();
    accept(20);
    accept(700);
    assert(options.video == 1);
}

static void test_volume(void)
{
    for (int i = 0; i < 11; i++) {
        int volume = options.volume;
        go_right();
        assert(options.volume == (volume + 1) % 11);
    }
    go_left();
    assert(options.volume == 7);
    shoot_menu("05_volumen");
}

static void test_ball_option(void)
{
    go_right();
    assert(chosenBall == BALL_FIRE && render_ball_skin == 0); /* chosen, but still locked */
    shoot_menu("05_balon_cerrado");
    trophies.done = 31;
    go_right();
    go_left();
    assert(render_ball_skin == BALL_FIRE);
    assert(flags_to_save() >> 4 == BALL_FIRE);
    shoot_menu("05_balon");
    go_left();
    assert(!render_ball_skin);
    trophies.done = 0;
}

static void test_controls(void)
{
    accept(90);
    assert(menu.page == PAGE_CONTROLS);
    shoot_menu("06_controles");
    for (int i = 0; i < 3; i++)
        go_right();
    run(20);
    shoot_menu("06_poderes");
    go_right();
    go_right();
    run(20);
    shoot_menu("06_regates");
    go_right();
    run(20);
    shoot_menu("06_festejos");
    int chosenLanguage = language;
    language           = LANG_PT;
    shoot_menu("06_festejos_pt");
    language = chosenLanguage;
}

static void test_options(void)
{
    go_down();
    run(30);
    shoot_menu("03_menu_opc");
    accept(90);
    assert(menu.page == PAGE_OPTIONS);
    shoot_menu("04_opciones");
    test_video_mode();

    for (int i = 0; i < 3; i++)
        go_down();
    go_right();
    assert(ui_classic_mode && flags_to_save() & SAVED_CLASSIC);
    go_right();
    assert(!ui_classic_mode);

    go_down();
    test_volume();

    go_down();
    go_down();
    go_right();
    assert(!ui_smooth && flags_to_save() & SAVED_JAGGED);
    go_right();
    assert(ui_smooth);
    shoot_menu("05_suave");

    go_down();
    test_ball_option();

    go_down();
    test_controls();
    cancel(50);
    cancel(60);
}

static void test_quick_match(void)
{
    menu.entry = ENTRY_QUICK;
    accept(90);
    assert(menu.page == PAGE_TEAM);
    shoot_menu("07_equipo");
    go_right();
    go_right();
    tap(BTN_L1);
    tap(BTN_L1);
    run(40);
    shoot_menu("07_equipo2");
    tap(BTN_PASS);
    go_down();
    go_down();
    run(50);
    shoot_menu("07_rival");
    tap(BTN_R1);
    tap(BTN_R1);
    accept(90);
    assert(menu.page == PAGE_SIDE);
    shoot_menu("08_lado");
    accept(90);
    assert(menu.page == PAGE_STADIUM);
    shoot_menu("09_estadio");
    tap(BTN_PASS);
    go_right();
    run(50);
    assert(options.difficulty == 2);
    shoot_menu("09_dificultad");
    accept(60);
    assert(lastAnswer == MENU_PLAY && chosen.human[0] == 0 && chosen.human[1] == -1 && chosen.team[0] == 2);
}

/* The two special teams: closed at first, then playable, but the rival is not one of them unless asked for. */
static void test_special_teams(void)
{
    Trophies before   = trophies;
    int selections[2] = {menu.sel[0], menu.sel[1]};
    memset(&trophies, 0, sizeof trophies);
    open_entry(ENTRY_QUICK);
    assert(menu.page == PAGE_TEAM);
    menu.sel[0] = 12;
    go_down();
    assert(menu.sel[0] == TEAM_LEGENDS);
    run(60);
    shoot_menu("07_leyendas_cerrado");
    tap(BTN_PASS);
    assert(!menu.chooser && !menu.ready[0]);
    go_right();
    assert(menu.sel[0] == TEAM_STARS);
    tap(BTN_PASS);
    assert(!menu.chooser);

    trophies.teams = 15;
    trophies.done  = 1u << TR_CUP;
    run(60);
    shoot_menu("07_hoy_abierto");
    tap(BTN_PASS);
    assert(menu.chooser == 1 && menu.sel[1] < COUNTRIES);
    go_up();
    go_right();
    for (int k = 0; k < 200; k++) {
        int to = grid_move(k % TEAMS_COUNT, 1 << k % 4);
        assert(to >= 0 && to < TEAMS_COUNT);
    }
    menu.sel[1] = TEAM_LEGENDS;
    run(60);
    shoot_menu("07_leyendas_abierto");
    accept(140);
    assert(menu.page == PAGE_SIDE);
    shoot_menu("07_especiales_lado");

    open_entry(ENTRY_VERSUS);
    menu.sel[0]   = TEAM_STARS;
    menu.sel[1]   = TEAM_LEGENDS;
    trophies.done = 0;
    run(50);
    shoot_menu("10_dos_especiales");
    menu.sel[0] = selections[0];
    menu.sel[1] = selections[1];
    trophies    = before;
}

static void test_versus(void)
{
    open_entry(ENTRY_VERSUS);
    press(1, 0, -1, 0);
    press(1, 1, 0, 0);
    accept(40);
    shoot_menu("10_dos");
    press(1, 0, 0, BTN_PASS);
    run(140);
    assert(menu.page == PAGE_SIDE);
    shoot_menu("11_lado2");
    missingPads = 2;
    uiClock += 3;
    shoot_menu("11_lado_sin_mando");
    missingPads = 0;
    accept(80);
    accept(60);
    assert(chosen.human[0] == 0 && chosen.human[1] == 1);
}

/* ---- match overlay ---- */

static void set_up_match(void)
{
    static const float POSITIONS[PLAYERS][2] = {{0, 63}, {-6, 44}, {9, 38},  {-9, 30}, {2, 22},  {7, 48},  {0, 36},
                                                {0, 1},  {3, 14},  {-8, 20}, {10, 26}, {-2, 34}, {-5, 12}, {5, 28}};
    enum { FIRST_PERSON = 3, SECOND_PERSON = 9 };
    ui_match_start(&chosen);
    render_camera(vec3(-31, 15, 30), vec3(0, 0, 30), .62f);
    for (int i = 0; i < PEOPLE; i++) {
        players[i] = (PlayerView){
            .team       = i / TEAM_SIZE,
            .active     = 1,
            .keeper     = i % TEAM_SIZE == 0,
            .controller = i == FIRST_PERSON    ? 0
                          : i == SECOND_PERSON ? 1
                                               : -1,
            .pos        = i < PLAYERS ? vec3(POSITIONS[i][0], 0, POSITIONS[i][1]) : vec3(5, 0, 32),
            .stamina    = i == FIRST_PERSON ? .72f : .3f,
        };
    }
    ball.p = vec3(-9.5f, .11f, 29);
    match  = (MatchState){.phase = PH_WALKOUT, .phaseTime = 2, .half = 1, .lastGoal = -1, .lead = -1};
}

static void test_play(void)
{
    run_hud(5);
    shoot_hud("20_entrada");
    match.phase = PH_KICK_OFF;
    run_hud(40);
    match.phase    = PH_PLAY;
    match.minute   = 37;
    match.second   = 12;
    match.score[0] = 1;
    charge         = .6f;
    run_hud(70);
    plan = 1;
    run_hud(20);
    shoot_hud("21_juego");
    match.minute    = 45;
    match.addedTime = 2;
    ui_comic_word(EV_POST, ball.p);
    run_hud(14);
    shoot_hud("22_comic");
    charge = -1;
}

static void test_goal_and_cards(void)
{
    match.phase     = PH_GOAL;
    match.lead      = 4;
    match.lastGoal  = 0;
    match.score[0]  = 2;
    match.minute    = 38;
    match.addedTime = 0;
    run_hud(40);
    shoot_hud("23_gol");
    match.phase = PH_CARD;
    match.card  = 1;
    match.lead  = 7;
    run_hud(40);
    shoot_hud("24_amarilla");
    match.card  = 3;
    match.phase = PH_FOUL;
    run_hud(1);
    match.phase        = PH_CARD;
    match.reds[1]      = 1;
    players[7].sentOff = 1;
    run_hud(40);
    shoot_hud("25_roja");
}

/* The arrow to a player out of sight, and the radar that fades when it covers the play. */
static void test_cameras(void)
{
    match.phase = PH_PLAY;
    run_hud(300);
    render_camera(vec3(-31, 13, 8), vec3(0, 0, 8), .62f);
    ball.p = vec3(3, .11f, 8);
    run_hud(60);
    shoot_hud("26_fuera_cuadro");
    render_camera(vec3(-24, 11, 16), vec3(-6, 0, 16), .7f);
    ball.p = vec3(-15, .1f, 15.5f);
    run_hud(60);
    shoot_hud("27_radar_cede");
    render_camera(vec3(-31, 15, 30), vec3(0, 0, 30), .62f);
    ball.p = vec3(-9.5f, .1f, 29);
}

static void test_half_time(void)
{
    match.passes[0]          = 48;
    match.passes[1]          = 39;
    match.goodPasses[0]      = 40;
    match.goodPasses[1]      = 25;
    match.shots[0]           = 7;
    match.shots[1]           = 5;
    match.onTarget[0]        = 4;
    match.onTarget[1]        = 2;
    match.fouls[0]           = 2;
    match.fouls[1]           = 3;
    match.yellows[1]         = 1;
    match.possessionShare[0] = .57f;
    match.possessionShare[1] = .43f;
    match.phase              = PH_HALF_TIME;
    match.phaseTime          = 4;
    run_hud(3);
    shoot_hud("28_medio");
}

static void test_shootout(void)
{
    match.phase             = PH_SHOOTOUT;
    match.half              = 3;
    match.penaltiesTaken[0] = 3;
    match.penaltiesTaken[1] = 2;
    match.shootout[0][0] = match.shootout[0][2] = match.shootout[1][0] = 1;
    run_hud(50);
    shoot_hud("29_penales");
    hurry = 2.4f;
    shoot_hud("29_apura");
    hurry                   = 0;
    match.penaltiesTaken[0] = match.penaltiesTaken[1] = 0;
}

static void test_substitution_and_powers(void)
{
    static const struct {
        const char *shot;
        float meter;
        int ready;
    } POWERS[]  = {{"40_carga", .62f, PWR_CHARGING},
                   {"41_listo", 1, PWR_READY},
                   {"42_conbalon", 1, PWR_NEEDS_BALL},
                   {"43_sinbalon", 1, PWR_NEEDS_NO_BALL}};
    match.phase = PH_PLAY;
    match.half  = 2;
    run_hud(4);
    injured  = 2;
    squad[4] = 8;
    run_hud(20);
    shoot_hud("23_cambio");
    powers.kind     = POWER_FIRE;
    powers.caster   = TEAM_SIZE + 3;
    powers.timeLeft = .1f;
    run_hud(16);
    shoot_hud("24_poder");
    powers.kind = POWER_NONE;
    for (int k = 0; k < 4; k++) {
        powers.power[0]       = k + 1;
        powers.meter[0]       = POWERS[k].meter;
        powers.ready[0]       = POWERS[k].ready;
        powers.refusedTime[0] = 9;
        run_hud(30);
        shoot_hud(POWERS[k].shot);
    }
    run_hud(4);
    squad[4] = 4;
}

/* ---- pause ---- */

static void test_pause_substitutions(void)
{
    enum { OUT = 2, IN = 8 };
    run_pause(40);
    for (int i = 0; i < 3; i++) {
        press_in_pause(-1, 0);
        press_in_pause(0, BTN_PASS);
    }
    assert(match_requested_sub(0, OUT) == IN);
    press_in_pause(-1, 0);
    press_in_pause(-1, 0);
    press_in_pause(0, BTN_PASS);
    run_pause(40);
    isPainting = 1;
    draw_match();
    run_pause(1);
    isPainting = 0;
    save_screen("32_cambios");
    press_in_pause(0, BTN_SHOOT);
    press_in_pause(1, 0);
    press_in_pause(1, 0);
    press_in_pause(0, BTN_CROSS);
    assert(match_requested_sub(0, OUT) == -1);
    press_in_pause(0, BTN_SHOOT);
    input[0].buttons = BTN_START;
    assert(ui_pause_frame(input, PAUSE_FRAME) == 1);
    input[0].buttons = 0;
}

static void test_leaving(void)
{
    for (int i = 0; i < 3; i++) {
        globalAlpha = 1;
        draw_match();
        ui_match_hud(PAUSE_FRAME);
        assert(!ui_pause_frame(input, PAUSE_FRAME));
    }
    run_pause(40);
    isPainting = 1;
    draw_match();
    ui_match_hud(PAUSE_FRAME);
    run_pause(1);
    isPainting = 0;
    ui_pad_missing(2, 352);
    save_screen("30_pausa");

    for (int i = 0; i < 3; i++)
        press_in_pause(-1, 0);
    press_in_pause(0, BTN_PASS);
    run_pause(39);
    isPainting = 1;
    draw_match();
    ui_match_hud(PAUSE_FRAME);
    run_pause(1);
    isPainting = 0;
    save_screen("31_salir");
    press_in_pause(-1, 0);
    input[0].buttons = BTN_PASS;
    assert(ui_pause_frame(input, PAUSE_FRAME) == 2);
    input[0].buttons = 0;
}

/* ---- results and cup ---- */

static void test_results(void)
{
    ui_match_over(0);
    run(120);
    assert(menu.page == PAGE_STATS);
    shoot_menu("32_final");
    lastMatch.score[0] = lastMatch.score[1] = 1;
    lastMatch.penaltiesTaken[0] = lastMatch.penaltiesTaken[1] = 5;
    for (int k = 0; k < 5; k++) {
        lastMatch.shootout[0][k] = k != 3;
        lastMatch.shootout[1][k] = k & 1;
    }
    menu.t = 0;
    run(120);
    shoot_menu("33_tanda");
    lastMatch.penaltiesTaken[0] = lastMatch.penaltiesTaken[1] = 0;
    accept(80);
    assert(menu.page == PAGE_MENU);
}

static void start_cup(void)
{
    accept(80);
    accept(20);
    accept(130);
}

/* Every message about the memory card, in the three languages and over two pages. */
static void test_card_messages(void)
{
    int chosenLanguage = language;
    for (language = 0; language < LANGUAGES; language++) {
        for (cardState = FK_SAVE_LOADING; cardState <= FK_SAVE_REFUSED; cardState++) {
            char name[24];
            cardStateTime = 1;
            menu.page     = cardState & 1 ? PAGE_STATS : PAGE_BRACKET;
            snprintf(name, sizeof name, "6%d_aviso_%02d", language, cardState);
            shoot_menu(name);
        }
    }
    cardState = FK_SAVE_IDLE;
    language  = chosenLanguage;
}

/* The menu offers a cup that is half way; starting another and changing one's mind does not lose it, and it survives
   a trip to the memory card. */
static void test_unfinished_cup(void)
{
    Cup before = cup;
    SaveData data;
    assert(ui_fill_save(&data) && data.flags && !memcmp(&data.cup, &cup, sizeof cup));
    tap(BTN_CROSS);
    run(80);
    assert(menu.page == PAGE_TEAM);
    accept(20);
    assert(menu.asking);
    cancel(20);
    cancel(80);
    assert(menu.page == PAGE_MENU && hasCup && !memcmp(&before, &cup, sizeof cup));
    shoot_menu("46_seguir_copa");
    test_card_messages();
    hasCup         = 0;
    options.volume = 3;
    ui_apply_save(&data, 1);
    assert(hasCup && options.volume == 7 && !memcmp(&before, &cup, sizeof cup));
    menu.page = PAGE_MENU;
    menu.t    = 1;
    accept(130);
    assert(menu.page == PAGE_BRACKET);
}

/* Four wins, the second one on penalties. */
static void test_winning_the_cup(void)
{
    static const char *const SHOTS[] = {"41_llave_4tos", "42_llave_semi", "43_llave_final", "44_campeon"};
    for (int round = 0; round < 4; round++) {
        int isShootout = round == 1;
        lastAnswer     = MENU_STAY;
        accept(60);
        assert(lastAnswer == MENU_PLAY && chosen.knockout && chosen.human[0] == 0 && chosen.human[1] == -1);
        match.phase             = PH_FULL_TIME;
        match.score[0]          = isShootout ? 2 : 3;
        match.score[1]          = isShootout ? 2 : 1;
        match.penaltiesTaken[0] = match.penaltiesTaken[1] = isShootout ? 3 : 0;
        for (int k = 0; k < 3; k++) {
            match.shootout[0][k] = 1;
            match.shootout[1][k] = k == 1;
        }
        ui_match_over(0);
        run(120);
        accept(150);
        assert(menu.page == (round < 3 ? PAGE_BRACKET : PAGE_MENU));
        shoot_menu(SHOTS[round]);
    }
    assert(!hasCup);
}

/* Leaving a cup match is losing it, even when winning. */
static void test_leaving_the_cup(void)
{
    start_cup();
    accept(60);
    match.score[0] = 2;
    match.score[1] = 1;
    ui_match_over(1);
    assert(lastMatch.score[0] == 0 && lastMatch.score[1] == 3);
    run(100);
    accept(130);
    assert(menu.page == PAGE_BRACKET && cup.round == 4 && !cup.alive);
    shoot_menu("45_eliminado");
}

static void test_cup(void)
{
    menu.entry = ENTRY_CUP;
    start_cup();
    assert(menu.page == PAGE_BRACKET);
    shoot_menu("40_llave");
    test_unfinished_cup();
    test_winning_the_cup();
    test_leaving_the_cup();
}

static void test_credits(void)
{
    language  = LANG_EN;
    menu.page = PAGE_CREDITS;
    menu.t    = 0;
    menu.wipe = 0;
    run(120);
    shoot_menu("50_creditos_en");
}

static void test_match_setup(void)
{
    menu.mode = ENTRY_PENALTIES;
    setup_match(&chosen);
    assert(chosen.knockout == 2 && chosen.human[0] == 0 && chosen.human[1] == -1);
    menu.mode = ENTRY_QUICK;
    setup_match(&chosen);
    assert(!chosen.knockout);
}

/* In order: each part goes on from the page and the match where the one before stopped. */
int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: test_ui <folder> [language] [ui_3d_parts] [aspect]\n");
        return 2;
    }
    folder             = argv[1];
    int chosenLanguage = argc > 2 ? atoi(argv[2]) : LANG_ES;
    ui_3d_parts        = argc > 3 ? atoi(argv[3]) : 0;
    if (argc > 4) aspect = atof(argv[4]);
    for (int i = 0; i < PLAYERS; i++)
        squad[i] = i % TEAM_SIZE;
    ui_load();
    menu.sel[1] = 1;
    test_glyphs();
    language = options.language = chosenLanguage;

    test_title();
    test_main_menu();
    test_gallery();
    test_trophies();
    test_options();
    test_quick_match();
    test_special_teams();
    test_versus();

    set_up_match();
    test_play();
    test_goal_and_cards();
    test_cameras();
    test_half_time();
    test_shootout();
    test_substitution_and_powers();
    test_pause_substitutions();
    test_leaving();

    test_results();
    test_cup();
    test_credits();
    test_match_setup();
    printf("ui: ok; busiest frame: %d polygons, %d images\n", mostPolygons, mostImages);
    return 0;
}
