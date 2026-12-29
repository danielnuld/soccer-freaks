/* The few PS2 SDK calls main.c makes, so that it also runs on a PC. */
#ifndef FAKE_PS2_H
#define FAKE_PS2_H
#include <tamtypes.h>
#define SifInitRpc(mode)               ((void)0)
#define SifIopReset(module, mode)      1
#define SifIopSync()                   1
#define SifLoadModule(path, size, arg) 0
#endif
