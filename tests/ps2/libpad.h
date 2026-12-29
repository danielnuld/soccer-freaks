/* A pad that test_drawing.c presses. */
#ifndef FAKE_LIBPAD_H
#define FAKE_LIBPAD_H
enum {
    PAD_SELECT   = 1,
    PAD_L3       = 2,
    PAD_R3       = 4,
    PAD_START    = 8,
    PAD_UP       = 16,
    PAD_RIGHT    = 32,
    PAD_DOWN     = 64,
    PAD_LEFT     = 128,
    PAD_L2       = 256,
    PAD_R2       = 512,
    PAD_L1       = 1024,
    PAD_R1       = 2048,
    PAD_TRIANGLE = 4096,
    PAD_CIRCLE   = 8192,
    PAD_CROSS    = 16384,
    PAD_SQUARE   = 32768
};
enum { PAD_STATE_DISCONN, PAD_STATE_FINDCTP1 = 2, PAD_STATE_STABLE = 6 };
enum { PAD_MODETABLE = 4, PAD_MMODE_DUALSHOCK = 1, PAD_MMODE_LOCK = 3 };
struct padButtonStatus {
    unsigned char ok, mode;
    unsigned short btns;
    unsigned char rjoy_h, rjoy_v, ljoy_h, ljoy_v;
};
#define padInit(mode)                       1
#define padPortOpen(port, slot, area)       1
#define padGetState(port, slot)             PAD_STATE_STABLE
#define padInfoMode(port, slot, term, i)    1
#define padSetMainMode(port, slot, m, lock) 1
#define padInfoAct(port, slot, act, term)   1
#define padSetActAlign(port, slot, data)    1
#define padSetActDirect(port, slot, data)   1
int padRead(int port, int slot, struct padButtonStatus *b);
#endif
