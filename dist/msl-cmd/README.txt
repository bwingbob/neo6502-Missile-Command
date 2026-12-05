Missile Command (Neo6502, C) - distribution
===========================================

mc.neo        the game (run it in the Neo6502 emulator)
graphics.gfx  the sprite bank (17 sprites) the game loads at start

The game loads graphics.gfx from the emulator's storage root.  Either
point the emulator's storage at this folder:

    neo path:<this-folder> <this-folder>/mc.neo

or copy both files into your existing storage directory and run
`neo mc.neo`.

Controls: mouse to aim, click or Z to fire ABMs, ESC to quit
(Ctrl+ESC leaves the emulator).
