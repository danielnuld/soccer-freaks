/* Menu state, input, page changes and the frame of the menus. */
#include "../assets.h"
#include "internal.h"

MenuState menu = {.backdrop = -1};
int ui_smooth  = 1;
int ui_classic_mode;
Cup cup;
int hasCup;
MatchConfig matchSetup;
Kit kits[2];
MatchState lastMatch;
int hasLastMatch;
int pressed[2];

int cup_can_continue(void)
{
    return hasCup && cup.alive && cup.round < 4;
}

unsigned clock_seed(void)
{
    return (unsigned)(uiClock * 1000) + 1;
}

/* ---- input ---- */

#define STICK_THRESHOLD .5f
#define REPEAT_DELAY    .38f /* seconds an arrow is held before it repeats */
#define REPEAT_PERIOD   .11f

static int held_keys(const PadInput *pad)
{
    int keys = 0;
    if (pad->y > STICK_THRESHOLD) keys |= KEY_UP;
    if (pad->y < -STICK_THRESHOLD) keys |= KEY_DOWN;
    if (pad->x < -STICK_THRESHOLD) keys |= KEY_LEFT;
    if (pad->x > STICK_THRESHOLD) keys |= KEY_RIGHT;
    if (pad->buttons & BTN_PASS) keys |= KEY_ACCEPT;
    if (pad->buttons & (BTN_SHOOT | BTN_THROUGH)) keys |= KEY_BACK;
    if (pad->buttons & BTN_START) keys |= KEY_START;
    if (pad->buttons & BTN_CROSS) keys |= KEY_SQUARE;
    if (pad->buttons & BTN_L1) keys |= KEY_PREVIOUS;
    if (pad->buttons & BTN_R1) keys |= KEY_NEXT;
    return keys;
}

void read_input(const PadInput pads[2], float dt)
{
    static int previous[2];
    static float heldTime[2];
    for (int i = 0; i < 2; i++) {
        int keys   = held_keys(&pads[i]);
        int arrows = keys & KEY_ARROWS;
        pressed[i] = keys & ~previous[i];
        if (arrows && arrows == (previous[i] & KEY_ARROWS))
            heldTime[i] += dt;
        else
            heldTime[i] = 0;
        if (heldTime[i] > REPEAT_DELAY) {
            heldTime[i] -= REPEAT_PERIOD;
            pressed[i] |= arrows;
        }
        previous[i] = keys;
    }
}

void menu_sound(int keys)
{
    if (keys & (KEY_ACCEPT | KEY_START))
        sound_play(SND_ACCEPT, .6f, 0);
    else if (keys & KEY_BACK)
        sound_play(SND_BACK, .6f, 0);
    else if (keys & (KEY_ARROWS | KEY_SQUARE | KEY_PREVIOUS | KEY_NEXT))
        sound_play(SND_MOVE, .5f, 0);
}

/* ---- page changes ---- */

void go_to_page(int page)
{
    if (menu.wipe > 0) return;
    menu.nextPage = page;
    menu.wipe     = .0001f;
}

void ask_difficulty(int page)
{
    int bothSidesTaken = menu.side[0] && menu.side[1];
    if (menu.mode == ENTRY_VERSUS && bothSidesTaken) {
        go_to_page(page);
        return;
    }
    if (menu.wipe > 0) return;
    menu.asking  = page;
    menu.askTime = 0;
}

static void enter_page(int page)
{
    menu.page = page;
    if (page == PAGE_SIDE) {
        menu.side[0] = -1;
        menu.side[1] = menu.mode == ENTRY_VERSUS ? 1 : 0;
    }
    if (page == PAGE_OPTIONS) menu.wantedVideo = options.video;
}

/* The page changes halfway, while the wipe covers everything. Returns MENU_PLAY when it is time for the match. */
static int advance_page_wipe(float dt, MatchConfig *match)
{
    int result = MENU_STAY, wasCovered = menu.wipe >= .5f;
    if (menu.wipe > 0) menu.wipe += dt * 1.7f;
    if (!wasCovered && menu.wipe >= .5f) {
        if (menu.nextPage == PAGE_MATCH) {
            setup_match(match);
            ui_match_start(match);
            menu.page = PAGE_MENU;
            result    = MENU_PLAY;
        } else
            enter_page(menu.nextPage);
        menu.t         = 0;
        menu.sinceMove = 0;
    }
    if (menu.wipe >= 1) menu.wipe = 0;
    return result;
}

/* Leaning bands with a jagged edge that cross the screen one after another. */
static void draw_page_wipe(void)
{
    enum { BANDS = 5, TEETH = 4, TOOTH_HEIGHT = 117 };
    static const unsigned COLORS[BANDS] = {RED, GOLD, INK, TEAL, INK};
    if (menu.wipe <= 0) return;
    float savedAlpha = globalAlpha, savedSqueeze = squeeze;
    globalAlpha = 1;
    squeeze     = 1;
    for (int i = 0; i < BANDS; i++) {
        float enters = menu.wipe * 1.9f - i * .07f, leaves = menu.wipe * 1.9f - (4 - i) * .07f - .72f;
        float x0 = lerp(860, -240, ease_smooth(enters * 1.25f)), x1 = lerp(860, -240, ease_smooth(leaves * 1.25f));
        if (x1 - x0 < 1) continue;
        for (int j = 0; j < TEETH; j++) {
            float y = -10 + j * TOOTH_HEIGHT, jag = (j * 53 + i * 31) % 40 - 20;
            float tooth[] = {x0 + 90 - j * 23 + jag,      y,          x1 + 90 - j * 23 - jag,      y,
                             x1 + 67 - j * 23 - jag + 14, y + 117.5f, x0 + 67 - j * 23 + jag - 14, y + 117.5f};
            draw_polygon(tooth, 4, COLORS[i], 1);
        }
    }
    globalAlpha = savedAlpha;
    squeeze     = savedSqueeze;
}

/* ---- textures and video. All of this only between frames ---- */

void ui_load(void)
{
    enum { TEXTURES = 6, PALETTE_BYTES = 1024 };
    static const struct {
        int *id;
        int pixels, palette; /* offsets in the asset */
        short width, height, bits;
    } SOURCES[TEXTURES] = {
        {&texBig, UI_FONT_BIG, PAL_OUTLINED, 512, 256, 4},   {&texSmall, UI_FONT_SMALL, PAL_OUTLINED, 256, 128, 4},
        {&texPlain, UI_FONT_PLAIN, PAL_PLAIN, 256, 128, 4},  {&texSheet, UI_SHEET, PAL_SHEET, 256, 256, 8},
        {&texHalftone, UI_HALFTONE, PAL_PLAIN, 256, 256, 4}, {&texLogo, UI_LOGO, PAL_LOGO, 512, 256, 4}};
    for (int i = 0; i < TEXTURES; i++) {
        FkTexture texture = (FkTexture){.pixels  = asset_ui + SOURCES[i].pixels,
                                        .palette = asset_ui + SOURCES[i].palette,
                                        .width   = SOURCES[i].width,
                                        .height  = SOURCES[i].height,
                                        .bits    = SOURCES[i].bits};
        if (SOURCES[i].id == &texSheet && mod.sheet) {
            texture.palette = mod.sheet;
            texture.pixels  = mod.sheet + PALETTE_BYTES;
        }
        *SOURCES[i].id = fk_texture_create(&texture);
    }
    menu.backdrop = -1;
    language      = options.language;
}

void reload_textures(void)
{
    render_free();
    ui_load();
}

static void change_video(int mode)
{
    if (fk_video_is_forced()) mode = FK_VIDEO_480I;
    options.video = mode;
    render_free();
    render_video(mode);
    ui_load();
}

static void toggle_mod(void)
{
    mod_enable(!mod_enabled);
    reload_textures();
}

/* A new video mode goes back by itself: whoever sees nothing cannot say no. */
static void advance_video_trial(int keys, float dt)
{
    menu.videoTrial -= dt;
    if (keys & (KEY_ACCEPT | KEY_START)) {
        menu.videoTrial = 0;
    } else if (keys & KEY_BACK || menu.videoTrial <= 0) {
        menu.videoTrial = 0;
        change_video(menu.previousVideo);
        menu.wantedVideo = options.video;
    }
}

/* The options that change textures, which cannot wait for page_options. Returns the keys that are left for the page. */
static int apply_heavy_options(int keys, float dt)
{
    enum { TRIAL_SECONDS = 10 };
    if (menu.videoTrial > 0) {
        advance_video_trial(keys, dt);
        return 0;
    }
    if (menu.page != PAGE_OPTIONS) return keys;
    if (menu.option == OPT_VIDEO && keys & KEY_ACCEPT && menu.wantedVideo != options.video) {
        menu.previousVideo = options.video;
        menu.videoTrial    = TRIAL_SECONDS;
        change_video(menu.wantedVideo);
        return 0;
    }
    if (menu.option == OPT_MOD && mod_status > 0 && keys & (KEY_LEFT | KEY_RIGHT | KEY_ACCEPT) && menu.wipe <= 0)
        toggle_mod();
    return keys;
}

/* ---- the 3D player ---- */

static const Mat4 *modelBones[PEOPLE];
static float modelDistance[PEOPLE];
static int dressedAs = -1; /* who actor 0 looks like, -1 when it has to be dressed again */

static void dress_model(int team, int position)
{
    const PlayerInfo *player = &TEAMS[team].players[position];
    Kit kit                  = home_kit(team);
    int isKeeper             = !position;
    int id                   = team * SQUAD_SIZE + position + 1000 * (kit.shirt & 0xffff);
    if (id == dressedAs && menu.t >= .02f) return;
    dressedAs = id;
    Look look = {.shirt     = isKeeper ? kit.keeper : kit.shirt,
                 .sleeve    = isKeeper ? kit.keeper : kit.sleeve,
                 .shorts    = kit.shorts,
                 .socks     = kit.socks,
                 .trim      = kit.trim,
                 .skin      = SKIN_COLORS[player->skin],
                 .hair      = HAIR_COLORS[player->hairColor],
                 .pattern   = isKeeper ? 0 : kit.pattern,
                 .number    = player->number,
                 .keeper    = isKeeper,
                 .face      = player->face,
                 .hairstyle = player->hair};
    mod_dress(&look, team, position, &kit);
    render_dress(0, &look);
}

/* Leaves the player centred at x, with the feet at feetY and that many units tall. Returns the position of the eye. */
static Vec3 aim_model_camera(float x, float feetY, float height)
{
    const float distance = 6;
    float viewHeight     = 1.95f * 448 / height; /* metres that fit in the screen: a player takes 1.95 */
    float fov            = 2 * atanf(viewHeight / 2 / distance);
    float eyeX = -(x - 320) / 640 * viewHeight * 4 / 3, eyeY = (feetY - 224) / 448 * viewHeight;
    Vec3 eye = {eyeX, eyeY, distance};
    render_camera(eye, (Vec3){eyeX, eyeY, 0}, fov);
    return eye;
}

static void show_model(void)
{
    memset(modelBones, 0, sizeof modelBones);
    modelBones[0]    = showcase_bones(0);
    modelDistance[0] = 1;
}

/* The player of the team page. Returns 1 if there is one to draw. */
static int prepare_team_model(void)
{
    int team = menu.sel[menu.chooser];
    if (!(ui_3d_parts & UI_SHOW_PLAYER) || menu.page != PAGE_TEAM) return 0;
    if (menu.mode == ENTRY_VERSUS || !trophies_team_unlocked(team)) return 0;
    dress_model(team, menu.player);
    showcase_proud((team + menu.player) % 3, uiClock, .22f * sinf(uiClock * .5f) + .12f);
    aim_model_camera(390, 392, 268);
    show_model();
    return 1;
}

/* The player of the gallery, which also moves on in its celebration. Returns 1 if there is one to draw. */
static int prepare_gallery_model(int slowMotion, float dt)
{
    int celebration = GALLERY[galleryMenu.selected].celebration;
    int team = galleryMenu.player / TEAM_SIZE, position = galleryMenu.player % TEAM_SIZE;
    if (menu.wipe <= .5f) galleryMenu.t += dt * (slowMotion ? .3f : 1);
    if (galleryMenu.t > gallery_length(celebration) + .5f) galleryMenu.t = 0;
    if (!(ui_3d_parts & UI_SHOW_PLAYER)) return 0;
    Vec3 eye = aim_model_camera(320, 374, 226);
    if (gallery_prepare(celebration, galleryMenu.t, team, position, eye)) dressedAs = -1;
    dress_model(team, position);
    show_model();
    return 1;
}

static int prepare_model(const PadInput *pad, float dt)
{
    if (menu.page == PAGE_GALLERY) return prepare_gallery_model(pad->buttons & BTN_CROSS, dt);
    int isShown = prepare_team_model();
    gallery_leave();
    return isShown;
}

/* On top of the page. */
static void draw_model(void)
{
    fk_depth_write(1);
    render_players(modelBones, modelDistance);
    if (menu.page == PAGE_GALLERY) gallery_draw_props();
    fk_depth_write(0);
}

/* ---- the 3D stadium ---- */

/* Which stadium goes behind the page, or -1. While the player runs through the list the loaded one stays. */
static int wanted_backdrop(void)
{
    if (!(ui_3d_parts & UI_SHOW_STADIUM)) return -1;
    if (menu.page == PAGE_TITLE) return options.stadium;
    if (menu.page != PAGE_STADIUM) return -1;
    return menu.sinceMove > .25f ? options.stadium : menu.backdrop;
}

/* Returns 1 if there is a stadium to draw. */
static int prepare_backdrop(void)
{
    int stadium = wanted_backdrop();
    if (stadium < 0) return 0;
    if (menu.backdrop != stadium) {
        if (menu.backdrop >= 0) reload_textures();
        stadium_load(stadium, TEAMS[menu.sel[0]].shirt, TEAMS[menu.sel[1]].shirt);
        menu.backdrop = stadium;
    }
    float angle = uiClock * .10f;
    Vec3 eye    = {sinf(angle) * 21, 7 + 2 * sinf(uiClock * .23f), 32 + cosf(angle) * 31};
    render_camera(eye, (Vec3){0, 3.5f, 32}, .95f);
    return 1;
}

/* ---- match ---- */

void setup_match(MatchConfig *match)
{
    for (int i = 0; i < 2; i++) {
        match->team[i]      = menu.sel[i];
        match->human[i]     = -1;
        match->formation[i] = menu.sel[i] % FORMATIONS;
        match->tactic[i]    = TACTIC_BALANCED;
    }
    if (menu.mode == ENTRY_CUP || menu.mode == ENTRY_PENALTIES)
        match->human[0] = 0;
    else
        for (int pad = 0; pad < 2; pad++)
            if (menu.side[pad]) match->human[menu.side[pad] > 0] = pad;
    match->minutes    = options.minutes;
    match->difficulty = options.difficulty;
    match->classic    = ui_classic_mode;
    match->knockout   = menu.mode == ENTRY_CUP ? 1 : menu.mode == ENTRY_PENALTIES ? 2 : 0;
    match->seed       = clock_seed();
}

/* ---- memory card ---- */

static int is_good_time_to_save(void)
{
    if (menu.videoTrial > 0 || menu.asking) return 0;
    return menu.page == PAGE_TITLE || menu.page == PAGE_MENU || menu.page == PAGE_BRACKET || menu.page == PAGE_STATS;
}

int ui_fill_save(SaveData *save)
{
    memset(save, 0, sizeof *save);
    save->options = options;
    if (mod_status > 0 && !mod_enabled) save->flags |= SAVED_MOD_OFF;
    if (!ui_smooth) save->flags |= SAVED_JAGGED;
    if (ui_classic_mode) save->flags |= SAVED_CLASSIC;
    save->flags |= chosenBall << SAVED_BALL_BITS;
    if (cup_can_continue()) {
        save->flags |= SAVED_CUP;
        save->cup = cup;
    }
    save->trophies = trophies;
    return is_good_time_to_save();
}

void ui_apply_save(const SaveData *save, int everything)
{
    trophies_merge(&save->trophies);
    if (save->flags & SAVED_CUP && !hasCup) {
        cup    = save->cup;
        hasCup = 1;
    }
    if (!everything) return;
    int currentVideo = options.video;
    options          = save->options;
    ui_smooth        = !(save->flags & SAVED_JAGGED);
    ui_classic_mode  = !!(save->flags & SAVED_CLASSIC);
    chosenBall       = (save->flags >> SAVED_BALL_BITS & 7) % BALLS_COUNT;
    apply_ball();
    language       = options.language;
    int wantsNoMod = !!(save->flags & SAVED_MOD_OFF);
    if (mod_status > 0 && mod_enabled == wantsNoMod) toggle_mod();
    if (options.video != currentVideo) change_video(options.video);
}

/* Seconds that the notice lasts. While the card works, and when there is something to answer, it stays. */
static float save_notice_length(int state)
{
    if (state == FK_SAVE_LOADING || state == FK_SAVE_STORING || state == FK_SAVE_REFUSED) return 1e9f;
    return state < FK_SAVE_NO_CARD ? 1.8f : 5;
}

/* Top right; at the bottom in the statistics, whose title is up there. */
static void draw_save_notice(void)
{
    int state = save_state();
    if (state < FK_SAVE_LOADING) return;
    float t = fk_save_state_time(), length = save_notice_length(state);
    if (t > length) return;
    const char *message = text(TXT_SAVE + state - FK_SAVE_LOADING);
    float w             = minf(text_width(message, 12, FONT_PLAIN), 236) + 32;
    float y             = menu.page == PAGE_STATS ? 411 : 30;
    /* "Stored" takes the place of "storing", so it does not slide in again. */
    float entered = state == FK_SAVE_STORED || state == FK_SAVE_LOADED ? 1 : ease_smooth(t * 5);
    float x       = 632 - w + (w + 30) * (1 - entered + ease_smooth((t - length + .3f) * 4));
    draw_slanted(x - 3, y - 3, w + 40, 27, INK, 1);
    draw_slanted(x, y, w + 40, 21, state < FK_SAVE_NO_CARD ? PURPLE : RED, 1);
    draw_slanted(x, y, 9, 21, GOLD, 1);
    draw_text(message, x + 20, y + 5, 12, CREAM, 1, ALIGN_LEFT, FONT_PLAIN, 236);
}

/* ---- frame ---- */

static void draw_pads_notice(void)
{
    int missing      = pads_missing();
    int needsTwoPads = menu.mode == ENTRY_VERSUS && (menu.page == PAGE_TEAM || menu.page == PAGE_SIDE);
    /* the pads take a while to answer at the start */
    if (uiClock > 3 && (needsTwoPads || missing == 3)) ui_pad_missing(missing, 366);
}

static void draw_page(int keys, int has3dPlayer)
{
    switch (menu.page) {
    case PAGE_TITLE:
        page_title();
        break;
    case PAGE_MENU:
        page_menu(keys);
        break;
    case PAGE_TEAM:
        page_team(keys);
        break;
    case PAGE_SIDE:
        page_side();
        break;
    case PAGE_STADIUM:
        page_stadium(keys);
        break;
    case PAGE_OPTIONS:
        page_options(keys);
        break;
    case PAGE_CONTROLS:
        page_controls(keys);
        break;
    case PAGE_BRACKET:
        page_bracket(keys);
        break;
    case PAGE_STATS:
        page_stats(keys);
        break;
    case PAGE_CREDITS:
        page_credits(keys);
        break;
    case PAGE_GALLERY:
        page_gallery(keys, has3dPlayer);
        if (menu.t > .5f && galleryMenu.t > 1) trophies_celebration_seen(GALLERY[galleryMenu.selected].celebration);
        break;
    case PAGE_TROPHIES:
        page_trophies(keys);
        break;
    }
}

static void advance_clocks(float dt)
{
    uiClock += dt;
    menu.t += dt;
    menu.sinceMove += dt;
    menu.sinceAccept += dt;
    menu.askTime += dt;
    menu.flash = maxf(0, menu.flash - dt * 5);
}

int ui_menu_frame(const PadInput pads[2], float dt, MatchConfig *match)
{
    advance_clocks(dt);
    read_input(pads, dt);
    if (menu.wipe > 0) pressed[0] = pressed[1] = 0;
    int keys = pressed[0] | pressed[1], questionKeys = 0;
    menu_sound(keys);
    keys = apply_heavy_options(keys, dt);
    if (menu.asking) { /* the page behind the question gets nothing */
        questionKeys = keys;
        keys = pressed[0] = pressed[1] = 0;
    }
    int result      = advance_page_wipe(dt, match);
    int hasStadium  = prepare_backdrop();
    int has3dPlayer = prepare_model(&pads[0], dt);

    fk_frame_begin(hasStadium ? RGB(0xffb98a) : INK);
    if (hasStadium) stadium_draw(uiClock, .5f, (Vec3){0, .11f, 32});
    fk_depth_write(0); /* flat drawings leave the depth alone, so the player goes over them */
    globalAlpha = 1;
    squeeze     = fk_video_aspect();
    squeezeAxis = CENTER_AXIS;
    shakeX      = sinf(uiClock * 80) * 5 * menu.flash;
    shakeY      = 0;
    draw_page(keys, has3dPlayer);
    shakeX = 0;
    shakeY = 0;
    if (has3dPlayer) draw_model();
    if (menu.asking) draw_difficulty(questionKeys);
    draw_page_wipe();
    draw_save_notice();
    if (menu.wipe <= 0) ui_trophy_notice(dt);
    draw_pads_notice();
    fk_depth_write(1);
    fk_frame_end();
    return result;
}
