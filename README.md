# Missile Command (Neo6502, C)

The Neo6502 version of Atari's Missile Command, written in C with
[cc65](https://cc65.github.io/). The game lives in [`c/`](c/README.md) —
that build is the project's source of truth.

The project began as a NeoBasic recreation of the Atari 2600 version and
was ported to C phase-by-phase (each phase verified against the BASIC
build with scripted emulator checks). When the port completed, the
NeoBasic original was retired; it remains recoverable from git history
(`missile_command.bsc`, present through commit `be5ca2f`), and the port
record in [`port-to-c-plan.md`](port-to-c-plan.md) documents every phase
and every deliberate deviation — including the parts that now follow the
original *arcade* ROM rather than the BASIC game.

## Gameplay highlights

- Six cities flank one central ABM base: up to 10 ABMs loaded, 30 per
  wave, 8 in flight at once (the arcade's own slot count), with the
  arcade's 16/20 fire budget and a `tweet tweet` chirp on refused presses.
- Incoming missiles spread across the untargeted alive cities (arcade
  `SetIcbmTarget`); the launcher is attacked once no untargeted city is
  left, or once a wave has destroyed/targeted 3 cities.
- Smart bombs dodge like the arcade ROM (16-direction turn table), wear
  the arcade's half-diamond marker, and paint no trail.
- A jet and a flying saucer cross the sky from wave 2 and drop MIRVs;
  jet, saucer and city/battery art are traced from an arcade capture.
- Atari-style four-channel sound, including the fall siren and launch
  whoosh.
- Game over asks `PLAY AGAIN (Y/N)?` — clicks cannot restart by accident.

See [`c/README.md`](c/README.md) for the complete gameplay rules,
controls, build/run instructions, the verification harnesses, and the
differences from the original BASIC build.

## Build and run

```sh
cd c
./build.sh          # Linux/WSL   (.\build.ps1 on Windows)
```

then, from the project root:

```sh
neo c/mc.neo keys
```

`keys` lets the program receive `ESC`. The emulator's storage maps to the
repository `storage/` directory (that is where `graphics.gfx` and the
high score live). Full prerequisites, paths, and troubleshooting are in
[`c/README.md`](c/README.md).

## Files

- `c/` — the game: sources, build scripts, verification harnesses
  (see `c/README.md`)
- `gfx_src/` — sprite bank generator (`make_sprites.py` + `makeimg`)
  and the arcade capture (`atari000.avi`, untracked) the art was
  measured from
- `storage/` — emulator storage: the sprite bank, the high score
  (`HIGS`), and the `BLIT.ENABLE` marker for the cached-scenery path
- `port-to-c-plan.md` — the phase-by-phase port record and measurements
- `optimize-plan.md` — the BASIC-era optimisation history (background)
- `AGENTS.md` — agent workflow instructions
