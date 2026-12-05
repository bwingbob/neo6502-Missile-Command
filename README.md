# Missile Command (Neo6502, C)

The Neo6502 version of Atari's Missile Command, written in C with
[cc65](https://cc65.github.io/). Sources in `src/`, headers in
`include/`, verification harnesses in `tests/`; that build is the
project's source of truth.

> **Just want to play?** Download
> [`dist/msl-cmd.zip`](dist/msl-cmd.zip) and extract the contents of the
> zip file into the root of your storage drive — or into your storage
> folder if you're using the emulator. The zip unpacks into its own
> `msl-cmd/` subdirectory on purpose: that way the bundled `graphics.gfx`
> stays in its own folder and cannot overwrite (or be overwritten by)
> another game's `graphics.gfx` already installed on the drive. The game
> finds `graphics.gfx` inside its own folder — on real hardware, load
> `MC.NEO` from the `MSL-CMD` folder; in the emulator, point the storage
> path at that subdirectory: `neo path:msl-cmd msl-cmd/mc.neo`.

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

## Screenshots

| | |
|---|---|
| ![Wave 1](screenshots/wave1.png) | ![Wave 2](screenshots/wave2.png) |
| Wave 1: ICBM and ABM trails crossing over two ground blasts. | Wave 2: heavy trail traffic and a blast at the city line. |
| ![Wave 2 flyers](screenshots/wave2-flyers.png) | |
| Wave 2: the jet and the flying saucer cross the sky while an ABM (yellow) climbs to intercept. | |

See [`docs/README.md`](docs/README.md) for the complete gameplay rules,
controls, build/run instructions, the verification harnesses, and the
differences from the original BASIC build.

## Build and run

```sh
./build.sh          # Linux/WSL   (.\build.ps1 on Windows)
```

Add `--dist` (`-Dist` on Windows) to assemble a release: `dist/msl-cmd/`
gets the packaged `mc.neo`, the sprite bank `graphics.gfx`, and a short
README.txt — zipped to `dist/msl-cmd.zip`. This is the publish step, not
part of a normal build: `dist/` is committed, so rebuild it only when
publishing a release and commit the refreshed folder and zip.

then:

```sh
neo mc.neo keys
```

`keys` lets the program receive `ESC`. The emulator's storage maps to the
repository `storage/` directory (that is where `graphics.gfx` and the
high score live). Full prerequisites, paths, and troubleshooting are in
[`docs/README.md`](docs/README.md).

## Files

- `src/` — the game's C sources
- `include/` — the game's headers
- `tests/` — the standalone verification harnesses (`*test.c` and the
  pixel/cost probes)
- `screenshots/` — gameplay captures (linked above), taken with a
  scripted emulator driver
- `build.sh`, `build.ps1`, `build_harness.sh`, `neo6502.cfg` — build
  scripts and the cc65 linker config (project root)
- `dist/msl-cmd` — the distributable build (`./build.sh --dist` /
  `.\build.ps1 -Dist`): `mc.neo`, `graphics.gfx`, `README.txt`, zipped
  to `dist/msl-cmd.zip` (gitignored output, regenerated on demand)
- `docs/README.md` — the full build/dev/harness documentation
- `gfx_src/` — sprite bank generator (`make_sprites.py` + `makeimg`)
  and the arcade capture (`atari000.avi`, untracked) the art was
  measured from
- `storage/` — emulator storage: the sprite bank, the high score
  (`HIGS`), and the `BLIT.ENABLE` marker for the cached-scenery path
- `port-to-c-plan.md` — the phase-by-phase port record and measurements
- `optimize-plan.md` — the BASIC-era optimisation history (background)
- `AGENTS.md` — agent workflow instructions
