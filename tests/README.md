# Tests

    tools/check.sh

builds and runs everything here on a PC with Linux (or WSL), gcc and clang-format. No console and no PS2 toolchain are
needed, but a checkout of Freak Engine is: `FREAK=folder` says where, `../freak-engine` by default. It ends with `all checks passed`, or says what failed and exits with an error.

To run one test, build it with the files of the game that it uses:

    gcc -std=gnu11 -O2 -ffp-contract=off -Itests/ps2 -Isrc -I../freak-engine/include tests/test_powers.c src/sim/*.c src/teams.c src/texts.c -lm

Each file says at the top what it checks and which arguments it takes.

| Test | What it looks after |
| --- | --- |
| `test_match` | Whole matches look like football and nothing breaks; the levels of difficulty; replays |
| `test_rules` | Offences and restarts, the keeper coming out, shoot-outs, two people, skills |
| `test_powers` | The powers: they work, can be countered, and nobody passes the ice wall |
| `test_bench`, `test_teams` | Substitutions, injuries and stamina; the data of the teams and the cup |
| `test_keeper`, `test_pace` | Measurements of the keepers and of the pace of the match, against `expected/` |
| `test_rebounds`, `test_feet` | The ball does not jolt; the right foot strikes it |
| `test_scenes` | The cameras of the cutscenes: nobody in front, nothing inside a body or a goal |
| `test_trophies`, `test_save`, `test_mod`, `test_sound` | Trophies, memory card, mod files, sound bank |
| `test_ui` | Goes through every menu; its screenshots, against `expected/` |
| `test_drawing` | Digest of every call to the renderer in five situations, against `expected/` |
| `digest` | Digest of 24 matches with invented input, against `expected/` |

`ps2/` has just enough of the headers of the PS2 toolchain to build the game on a PC, and `check.h` and `crc32.h` are
shared by the tests.

## Did a change alter the game?

`expected/` has what the game did the last time somebody accepted it:

- `digest.txt`: the simulation. One line per minute of each match: match, second, two digests, events, phase, score.
- `drawing.txt`: what is sent to the renderer. One line every 120 frames: frame, digest.
- `ui.txt`: checksum, size and name of each screenshot of the menus.
- `keeper.txt`, `pace.txt`: the measurements of those two tests.

Tidying up code must not change any of them, not even in the last bit. The first line that differs says when it began:
run `digest <match> <match + 1>` before and after the change to find the exact second. A menu that differs can be seen by
running `test_ui <folder> 0 0` with both versions and comparing the `.ppm` files.

When the game is meant to change:

1. Run `tools/check.sh` and see that only the expected files differ: a new colour in a menu has no business in
   `digest.txt`.
2. Run `tools/check.sh --update`, which writes `expected/` again.
3. Look at `git diff tests/expected` and commit it together with the change that caused it.

The digests depend on the floating point of the compiler and the C library (they are from gcc and glibc on x86-64). If they
differ without having touched anything, that is why: update them on the untouched version first, without committing them.
