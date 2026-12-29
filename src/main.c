/* main.c: starts the console, keeps the memory card in step with the menus and runs the loop. */
#include "game.h"
#include "mod.h"
#include "render.h"
#include "save.h"
#include "sound.h"
#include <freak/save.h>
#include <freak/system.h>
#include <stdio.h>
#include <string.h>

#define CYCLES_PER_MS (FK_CYCLES_PER_SECOND / 1000.f)
#define BOOT_COLOR    0x80100808u

/* ---- memory card ---- */

/* Until this long after the card answers, the pads may not be ready to say L1 + R1. */
#define PADS_READY_TIME .7f
#define CARD_PATIENCE   3 /* seconds the boot waits for the card */

static int card_checked;

/* L1 + R1 while booting asks for 480i, in case the television cannot show the saved mode. */
static void apply_loaded(const PadInput *pad)
{
    SaveData loaded = *save_data();
    int both        = BTN_L1 | BTN_R1;
    if ((pad->buttons & both) == both) loaded.options.video = FK_VIDEO_480I;
    ui_apply_save(&loaded, 1);
}

static void card_state_changed(int state, const PadInput *pad)
{
    if (state == FK_SAVE_LOADED) apply_loaded(pad);
    if (state == FK_SAVE_STORED) ui_apply_save(save_data(), 0);
}

/* Between frames. Loads once after booting, and stores by itself whenever something changed in the menus. */
static void sync_card(const PadInput pads[2], int in_menus)
{
    static SaveData current, stored;
    static int last_state;
    int state = save_update(pads_real_time());
    if (!in_menus) return;
    if (!card_checked && (fk_save_is_busy() || fk_save_state_time() < PADS_READY_TIME)) return;
    if (state != last_state) {
        last_state = state;
        card_state_changed(state, &pads[0]);
    }
    if (!card_checked) {
        card_checked = 1;
        ui_fill_save(&stored);
    }
    if (!ui_fill_save(&current)) return;
    int changed   = memcmp(&current, &stored, sizeof current) != 0;
    int overwrite = state == FK_SAVE_REFUSED && (pads[0].buttons | pads[1].buttons) & BTN_R1;
    if ((changed && save_store(&current, 0)) || (overwrite && save_store(&current, 1))) stored = current;
}

/* ---- boot ---- */

enum { BOOT_VIDEO = 1, BOOT_PADS, BOOT_SOUND, BOOT_CARD, BOOT_MENUS };

/* A console that hangs while booting shows how far it got: one lit square per step done. */
static void show_boot_step(int step)
{
    printf("boot step %d\n", step);
    for (int frame = 0; frame < 3; frame++) {
        fk_frame_begin(BOOT_COLOR);
        for (int i = 0; i < TEAM_SIZE; i++)
            fk_rect(220 + i * 42, 380, 32, 14, i < step ? 0x8030c8ffu : 0x80402828u);
        fk_frame_end();
    }
}

static void show_mod_progress(float progress)
{
    fk_frame_begin(BOOT_COLOR);
    fk_depth_write(0);
    ui_text(320, 196, 18, 0x80f2fdff, 1, text(TXT_LOADING));
    fk_rect(200, 230, 240, 10, 0x80483a3a);
    fk_rect(202, 232, 236 * progress, 6, 0x801fd2ff);
    fk_depth_write(1);
    fk_frame_end();
}

static void boot(int argc, char **argv)
{
    fk_system_init(argc, argv);
    render_init();
    show_boot_step(BOOT_VIDEO);
    pads_init();
    show_boot_step(BOOT_PADS);
    sound_init();
    show_boot_step(BOOT_SOUND);
    save_init();
    fk_save_load();
    show_boot_step(BOOT_CARD);
    options.video = FK_VIDEO_480I;
    ui_3d_parts   = UI_SHOW_PLAYER | UI_SHOW_STADIUM;
    ui_load();
    show_boot_step(BOOT_MENUS);
}

static void load_mod(void)
{
    mod_read(show_mod_progress);
    if (!mod_enabled) return;
    render_free();
    ui_load();
}

/* The saved video mode, volume and language come before anything else is shown. */
static void wait_for_card(void)
{
    PadInput pads[2];
    float waited = 0;
    pads_restart_clock();
    while (!card_checked && waited < CARD_PATIENCE) {
        pads_read(pads);
        waited += pads_real_time();
        sync_card(pads, 1);
        fk_frame_begin(0x80000000u);
        fk_frame_end();
    }
}

/* ---- loop ---- */

/* Every second of play, one line with how long the frames take. */
static void report_speed(unsigned cpu_cycles)
{
    enum { FRAMES = 60 };
    static int frames;
    static float total, worst, cpu;
    float frame = pads_real_time() * 1000;
    total += frame;
    if (frame > worst) worst = frame;
    cpu += cpu_cycles / CYCLES_PER_MS;
    if (++frames < FRAMES) return;
    printf("video %d: frame %.2f ms (worst %.1f) | EE %.2f | %d triangles | quality %d | phase %d\n", options.video,
           total / FRAMES, worst, cpu / FRAMES, fk_frame_triangles(), fk_quality_level(), match_state()->phase);
    frames = 0;
    total = worst = cpu = 0;
}

/* Both return whether the next frame belongs to a match. */
static int run_menus(const PadInput pads[2], float dt)
{
    static MatchConfig config;
    int choice = ui_menu_frame(pads, dt, &config);
    sound_frame(MIX_MENU, 0, 0, dt);
    if (choice == MENU_STAY) return 0;
    session_start(&config);
    pads_restart_clock();
    return 1;
}

static int run_match(const PadInput pads[2], float dt)
{
    unsigned start      = fk_system_cycles();
    int result          = session_frame(pads, dt);
    unsigned cpu_cycles = fk_system_cycles() - start;
    fk_frame_end();
    report_speed(cpu_cycles);
    if (result == SESSION_GOES_ON) return 1;
    session_close(result == SESSION_QUIT);
    pads_restart_clock();
    return 0;
}

int main(int argc, char **argv)
{
    boot(argc, argv);
    if (fk_system_from_disc()) load_mod();
    printf("replay: %d KB\n", replay_kilobytes());
    wait_for_card();
    intro_play();
    pads_restart_clock();
    int playing = 0;
    for (;;) {
        PadInput pads[2];
        float dt = pads_read(pads);
        sound_volume(options.volume, options.volume);
        sync_card(pads, !playing);
        playing = playing ? run_match(pads, dt) : run_menus(pads, dt);
    }
}
