Missile Command (Neo6502, C) - distribution
===========================================

mc.neo        the game (run it in the Neo6502 emulator)
graphics.gfx  the sprite bank (17 sprites) the game loads at start

Keep both files together in this folder and point the emulator's
storage path at it - the game loads graphics.gfx from its storage
root, and keeping them in this subdirectory means this graphics.gfx
cannot overwrite (or be overwritten by) another game's graphics.gfx
already installed on the drive:

    neo path:<this-folder> <this-folder>/mc.neo

Controls: mouse to aim, click or Z to fire ABMs, ESC to quit
(Ctrl+ESC leaves the emulator).
