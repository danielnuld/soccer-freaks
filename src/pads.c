/* pads.c: what the buttons of the two controllers mean in this game, and the time between frames. */
#include "game.h"

#include <freak/pad.h>
#include <freak/system.h>
#include <string.h>

#define MAX_FRAME_TIME  .05f
#define RUMBLE_STRENGTH .6f

typedef struct {
    unsigned short from, to; /* FK_*, BTN_* */
} ButtonMap;

static int dpad_as_buttons;
static unsigned last_clock;
static float real_time;

void pads_init(void)
{
    fk_pad_init();
}

static float limit(float value)
{
    return value < -1 ? -1 : value > 1 ? 1 : value;
}

static int map_buttons(int held, const ButtonMap *map, int count)
{
    int buttons = 0;
    for (int i = 0; i < count; i++)
        if (held & map[i].from) buttons |= map[i].to;
    return buttons;
}

static void read_input(const FkPad *pad, PadInput *input)
{
    static const ButtonMap BUTTONS[] = {
        {FK_CROSS, BTN_PASS},   {FK_TRIANGLE, BTN_THROUGH},
        {FK_SQUARE, BTN_CROSS}, {FK_CIRCLE, BTN_SHOOT},
        {FK_L1, BTN_L1},        {FK_R1, BTN_R1},
        {FK_L2, BTN_L2},        {FK_R2, BTN_R2},
        {FK_R3, BTN_POWER},     {FK_SELECT, BTN_PICK_POWER},
        {FK_START, BTN_START},
    };
    static const ButtonMap DPAD[] = {{FK_UP, BTN_UP}, {FK_DOWN, BTN_DOWN}, {FK_LEFT, BTN_LEFT}, {FK_RIGHT, BTN_RIGHT}};
    memset(input, 0, sizeof *input);
    input->buttons = map_buttons(pad->held, BUTTONS, sizeof BUTTONS / sizeof *BUTTONS);
    if (pad->analog && dpad_as_buttons) {
        input->buttons |= map_buttons(pad->held, DPAD, sizeof DPAD / sizeof *DPAD);
    } else {
        input->x = !!(pad->held & FK_RIGHT) - !!(pad->held & FK_LEFT);
        input->y = !!(pad->held & FK_UP) - !!(pad->held & FK_DOWN);
    }
    input->x  = limit(input->x + pad->left_x);
    input->y  = limit(input->y + pad->left_y);
    input->rx = pad->right_x;
    input->ry = pad->right_y;
}

float pads_read(PadInput pads[2])
{
    unsigned now = fk_system_cycles();
    real_time    = (now - last_clock) / (float)FK_CYCLES_PER_SECOND;
    last_clock   = now;
    fk_pad_update(real_time);
    for (int port = 0; port < FK_PADS; port++)
        read_input(fk_pad(port), &pads[port]);
    dpad_as_buttons = 0;
    return real_time < MAX_FRAME_TIME ? real_time : MAX_FRAME_TIME;
}

float pads_real_time(void)
{
    return real_time;
}

void pads_restart_clock(void)
{
    last_clock = fk_system_cycles();
}

int pads_missing(void)
{
    return (!fk_pad(0)->connected) | (!fk_pad(1)->connected) << 1;
}

void pads_use_dpad_as_buttons(int enabled)
{
    dpad_as_buttons = enabled;
}

void pads_rumble(int port, float seconds)
{
    if (options.rumble) fk_pad_rumble(port, RUMBLE_STRENGTH, seconds);
}
