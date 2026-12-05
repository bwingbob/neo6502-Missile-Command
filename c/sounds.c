/*
 * sounds.c - Missile Command sound design (Atari-style, per the user
 * request; the .bsc game is silent, so this is a deliberate
 * enhancement beyond parity).
 *
 * Channel plan (4 firmware channels, 32-note queues each):
 *   0  enemy missile fall whistle (queued falling tone; the engine's
 *      100..1200 Hz slide wrap repeats it, like the arcade siren)
 *   1  ABM launch (queued rising tone) and fire-failure tweets
 *      ("tweet tweet" when the press cannot launch: all 8 ABMs in
 *      flight, or out of ammo)
 *   2  detonation explosions (queued noise burst)
 *   3  impacts (built-in long explosion) and UI jingles
 *
 * Everything is built from queued tones/noise (group 8 functions 4/7)
 * except the impact, which uses the built-in EXPL_LONG effect.  The
 * generated SFX table is firmware-version-dependent: this emulator's
 * accepts effects 0..0x13 only (EXPL_MEDIUM/SHORT and LASER_* are
 * rejected with an empty queue - verified at runtime), so presets
 * above that number are deliberately not used.
 *
 * Notes: slide is Hz per centisecond; the engine wraps frequency
 * through 100..1200 Hz; volume is 0..100; waveform type 0 = square,
 * 1 = noise.  Noise "frequency" sets the noise character.
 */

#include <string.h>

#include "sounds.h"
#include "neo6502_api.h"
#include "game.h"

#define MC_SFX_EXPL_LONG     0x13   /* the one preset verified here */

static uint8_t explToggle;          /* alternates detonation channels  */

void sounds_reset(void)
{
    neoResetSound();
    explToggle = 0;
}

/* Enemy missile fall: a descending square tone that wraps through the
 * 100..1200 Hz window roughly every 0.9 s for the missile's flight.
 * durationCS approximates the remaining flight time (1 tick ~= 4 cs).
 * The channel resets first so the newest fall replaces the previous
 * whistle (4 channels cannot overlap eight falls). */
void sfx_enemy_fall(uint16_t durationCS)
{
    if (durationCS > 440u) {
        durationCS = 440u;
    }
    if (durationCS < 40u) {
        durationCS = 40u;
    }
    neoResetChannel(0);
    neoQueueSound(0, 1100, durationCS, -11);
}

/* ABM launch: a rising whoosh, 150 Hz sweeping to ~870 Hz in 12 cs. */
void sfx_abm_launch(void)
{
    neoQueueSound(1, 150, 12, 60);
}

/* Fire failure (all 8 ABM slots busy, or out of ammo): two short high
 * chirps - "tweet tweet".  Channel 1 carries launch sounds only, so
 * the tweets are appended without a channel reset (resetting would cut
 * a launch whoosh that is still decaying).  Each tweet falls
 * 1100 -> ~860 Hz in 5 cs; the second restarts at 1100, which makes it
 * a distinct chirp.  The 1100 Hz start sits just inside the engine's
 * 100..1200 Hz window (top frequency is firmware-fixed). */
void sfx_fire_fail(void)
{
    neoQueueSound(1, 1100, 5, -60);
    neoQueueSound(1, 1100, 5, -60);
}

/* Detonation: a low square rumble, alternating channels 2/3 so two
 * overlapping explosions do not cut each other off.  The extended
 * queue (fn 7, noise + volume) is silently ignored by this emulator
 * build (verified: no queue entry, no DERROR), so the burst uses the
 * proven fn 4 path; a low tone reads as a rumble. */
void sfx_detonation(void)
{
    neoQueueSound((uint8_t)(2 + (explToggle & 1)), 110, 12, 0);
    explToggle ^= 1;
}

/* City or base destruction: the built-in long explosion (verified on
 * this firmware). */
void sfx_impact(void)
{
    neoPlaySound(3, MC_SFX_EXPL_LONG);
}

/* Wave start: three rising square notes on the UI channel. */
void sfx_wave_start(void)
{
    neoQueueSound(3, 200, 8, 0);
    neoQueueSound(3, 400, 8, 0);
    neoQueueSound(3, 800, 12, 0);
}

/* Game over: three falling notes. */
void sfx_game_over(void)
{
    neoQueueSound(3, 800, 10, 0);
    neoQueueSound(3, 400, 10, 0);
    neoQueueSound(3, 200, 16, 0);
}
