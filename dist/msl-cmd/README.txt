Missile Command (Neo6502, C) - distribution
===========================================

mc.neo        the game
graphics.gfx  the sprite bank (17 sprites) the game loads at start
              (blitter cache on by default; put an empty BLIT.DISABLE
               file here to force the BASIC redraw fallback)

Keep these files together in this subdirectory: the game looks for
graphics.gfx in its storage root, and keeping them here means this
graphics.gfx cannot overwrite (or be overwritten by) another game's
graphics.gfx already installed on the drive.

Real hardware: copy this whole folder to the root of the Neo6502's
drive and load the game from NeoBASIC, e.g.

    LOAD "MSL-CMD/MC.NEO"

The game locates graphics.gfx inside its own folder by itself (reported
working on real hardware from the msl-cmd subdirectory), and a game
over saves HIGS into the folder too, so nothing leaks to the drive root.

Emulator: point the storage path at this folder and run the game:

    neo path:<this-folder> <this-folder>/mc.neo

Controls: mouse to aim, click or Z to fire ABMs, ESC to quit
(Ctrl+ESC leaves the emulator).
