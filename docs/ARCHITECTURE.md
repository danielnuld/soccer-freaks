# Architecture

Three layers. Each one only knows about those below it.

```
main.c, pads.c                      boot, memory card and the loop
play/  scenes/  stadium/  ui/       a match on the screen, its cameras, the ground and the menus
render.h  sound.h  save.h  mod.h    players, sound, saved game and mods, on top of Freak Engine
sim/                                the match itself: no drawing, no console, plain C
Freak Engine                        graphics, sound, pads, memory card and start-up
```

## sim: the match

`match.h` is all that the rest of the game sees. `match_start` takes the teams and options, `match_step` takes the two
pads and the time, and the state is read back through `match_state`, `match_player` and `match_ball`. Nothing in here
includes the engine beyond its vector type, so it compiles on a PC and whole matches can be played in a test.

- `ball.c`, `net.c`: flight with drag and swerve, bounces, posts, and a cloth net.
- `pose.c`, `body.c`, `dive.c`: animation clips, limbs that reach for a point, and the capsules the ball hits.
- `strike.c`, `contact.c`, `skills.c`, `ball_play.c`, `bumps.c`: what bodies do to the ball and to each other.
- `ai.c`, `keeper.c`, `human.c`: who decides. A person's players borrow parts of the CPU.
- `rules.c`, `set_piece.c`, `ceremony.c`, `gestures.c`: the phases of a match.
- `powers.c`, `squad.c`, `replay.c`: powers, substitutions and injuries, and the recording of the last seconds.

The simulation runs in fixed steps and its random numbers come from one seed, so the same inputs always give the same
match. `match_digest` sums up the whole state in one number: that is how the tests notice any change.

Units are metres, seconds and radians. The pitch goes along z, with one goal at z = 0; y points up.

## play, scenes, stadium: a match on the screen

`play/session.c` runs one frame: it steps the match, moves the camera, draws the world (`play/world.c`) and then the
display on top. `scenes/` only places cameras: the players are always moved by the match. `stadium/` draws what does not
play: stands by sectors, crowd, boards, lines and grass.

Before a frame is late, the engine's governor raises the quality level and the game answers with simpler models, less
grass and fewer flags. On the console most of the time goes to drawing, not to the simulation.

## ui: menus and match display

Pages draw on a virtual screen of 640x448, whatever the video mode. `ui/internal.h` lists the pieces every page shares.
All the texts are in `texts.c`, in three languages, and are asked for with `text(TXT_...)`.

## Saved games and mods

`save.c` says what is stored, checks everything that comes back, and upgrades older versions. The engine keeps two
copies. `mod.c` reads `MOD.BIN` from the disc and trusts nothing in it; [MODS.md](MODS.md) has the format.

## Data

`assets/*.bin` hold the models, textures, stadiums and sounds, and `src/data/*.h` say where each thing is inside them.
They are **generated files**. The programs that made them are not in the repository yet: they grew with the game and
need the same tidying the game had. Until then, what can be changed without them is what a mod can change.

`tools/modkit` is the program that makes mods.
