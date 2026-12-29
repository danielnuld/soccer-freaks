# Soccer Freaks

[Español](README.es.md) · [Português](README.pt-BR.md)

A seven-a-side football game for a real PlayStation 2, written in C from scratch: modern ball physics, cartoon players
and superpowers you can switch off. It runs at 60 frames per second in 480i, 480p and 720p.

![Kick-off](docs/match.png)

## What is in it

- **A ball that behaves.** Drag, swerve from spin, bounces, posts, a cloth net and contact with every part of the body.
- **Matches** against the CPU at five levels or against a friend, with fouls, cards, injuries, substitutions, three
  formations, corners, free kicks and penalty shoot-outs.
- **A sixteen-team cup** with a last sixteen, a final and a trophy.
- **Freak powers**: fire shot, phantom ball, teleport and ice wall. *Options > Powers > Classic* turns them off.
- **Broadcast**: intro, line-ups, replays, crowd reactions and seventeen goal celebrations with a gallery.
- **32 trophies**, five extra balls and two secret teams, saved on the memory card.
- **English, Spanish and Portuguese.**
- **Mods**: change players, faces, kits, flags, ball, stadiums and cup without compiling. See [docs/MODS.md](docs/MODS.md).

## Controls

| Button | With the ball | Without the ball |
|---|---|---|
| Left stick | Move and aim | Move |
| Cross | Pass | Press |
| Triangle | Through ball | Rush the goalkeeper |
| Square | Cross | Slide tackle |
| Circle | Shoot | Standing tackle |
| R2 | Sprint | Sprint |
| R1 | with circle, finesse shot | Team press |
| L1 | with circle, chip shot | Switch player |
| L1 + R1 | with circle, power shot | |
| L2 | Shield; with circle, outside of the foot | |
| Right stick | Skill moves | |
| Select / R3 | Choose a power / use it | Ice wall, or stop a rival's power as the ring closes |
| D-pad | Up and down: attack or hold. Left and right: formation | Same |

## Build

You need [ps2dev](https://github.com/ps2dev/ps2dev), `mkisofs` and [Freak Engine](https://github.com/danielnuld/freak-engine)
in a folder next to this one:

```sh
git clone https://github.com/danielnuld/freak-engine
git clone https://github.com/danielnuld/soccer-freaks
cd soccer-freaks
make iso
```

The disc image is left in `out/`. It runs from any loader that takes ISO files and in PCSX2.
[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) explains how the code is organised and
[CONTRIBUTING.md](CONTRIBUTING.md) how to check a change.

## Author

Daniel Noé. Videos of this and other PS2 projects on [youtube.com/@danielnuld](https://www.youtube.com/@danielnuld).

## Legal

A free fan project. It is not sold, and it is not affiliated with or endorsed by Sony, FIFA, any federation, club or
player. "PlayStation" and "PS2" are trademarks of Sony Interactive Entertainment. Players' names are used only to
identify them, their looks are caricatures and their ratings are the author's opinion. If you are one of them, or
represent them, and want a name out, open an issue and it will be removed.

The code is under the [MIT licence](LICENSE). Fonts, motion and reference footage have their own authors:
see [CREDITS.md](CREDITS.md).
