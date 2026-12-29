# Contributing

## Code practices

The same as in [Freak Engine](https://github.com/danielnuld/freak-engine/blob/main/CONTRIBUTING.md), and:

- Names are `module_verb` for shared functions, `PascalCase` for types and `UPPER_CASE` for constants.
- `src/sim` does not draw, read pads or include anything from the console.
- What the player reads goes in `texts.c`, in the three languages.
- Tuned numbers of animations stay in their tables. A number that a reader would ask about gets a name.

## Checks

`tools/check.sh` must end in `all checks passed`. It needs gcc and clang-format, not a console.
[tests/README.md](tests/README.md) says what each test looks at.

Many tests compare with recorded results in `tests/expected`. If a change was meant to alter the match, record them
again in the same commit and say why; if it was not, the difference is a bug.

Anything that is seen or heard is also tried in PCSX2 or on a console, in 480i and in 720p. Say in the commit which.

## Commits

In English, in the imperative, one topic each. The body explains why when the title is not enough.
