# Project instructions

This is a Neo6502 C project. The game is the C port (cc65, packaged as
`mc.neo` at the project root): sources in `src/`, headers in `include/`,
verification harnesses in `tests/`, build scripts at the project root.
That build is the source of truth. The original NeoBasic implementation
(`missile_command.bsc`) was retired when the port completed — it is
recoverable from git history (present through commit `be5ca2f`) and is
not part of the build.

- For any C task (editing `src/*.c`/`include/*.h`, building, running,
  harness verification), call the `skill` tool with id
  `neo6502-c-programming` before writing or reviewing code. Follow its
  routing table and verification checklist.
- Build from the project root with:
  `wsl -e bash -lc 'cd /mnt/t/bobwi/Projects/neo_missle_cmd && ./build.sh'`
  or `build.ps1` on Windows. A change is not done until the build
  exits 0.
- Run from a fresh emulator with
  `T:\bobwi\Projects\neo6502\neo.exe mc.neo keys` from the project
  root (or `neo mc.neo keys` once the emulator is on PATH; see
  `docs/README.md`).
- Keep several seconds between emulator launches. Rapid back-to-back
  relaunches intermittently start with a never-rendered (black) window
  and die later with 0xC0000005 inside the emulator's sprite
  compositor — an environment failure, not a program bug.
- For runtime text/output or keyboard-input claims, use the skill's
  scripted check:
  `.opencode/skills/neo6502-c-programming/scripts/neo_c_smoke.ps1`.
  Do not pipe program input to emulator stdin.
- After every source edit, rebuild and re-run the affected harness
  smoke (`tests/*.c` built with `./build_harness.sh <name>`;
  expectations per `docs/README.md`) before reporting success. Flag
  unverified claims instead of guessing.
- Emulator storage is the project `storage/` directory; put data files
  there and test file I/O there. Harnesses that reach game over
  overwrite `storage/HIGS` (the real high score) — restore it
  afterwards.
- Generated artefacts (`*.nee`, `*.neo`, `*.map`, `*.o`, `*.s`,
  `memory.dump`) are build/run outputs, not sources; never hand-edit
  them.
- `dist/` is the published release (`dist/msl-cmd/` + `msl-cmd.zip`,
  committed).  `./build.sh --dist` / `.\build.ps1 -Dist` is the publish
  step only — run it (and commit the refreshed folder and zip) when
  publishing a release, not during normal builds; it regenerates the
  tracked artifacts and dirties the tree otherwise.
- The sprite bank (`storage/graphics.gfx`) is generated:
  `gfx_src/make_sprites.py` + `makeimg` (the first 14 sprites stay
  byte-stable). The ground-scene art is drawn in `src/render.c` from
  the measured capture bitmaps.
