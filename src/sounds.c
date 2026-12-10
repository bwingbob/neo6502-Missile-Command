/*
 * sounds.c - Missile Command sound design (Atari-style, per the user
 * request; the .bsc game is silent, so this is a deliberate
 * enhancement beyond parity).
 *
 * Channel plan (4 firmware channels, 32-note queues each):
 *   0  smart-bomb / jet/saucer warble (shared; smart bomb has priority,
 *      matching the original arcade)
 *   1  wave-start jingle
 *   2  detonation explosions (queued rumble), alternated with ch 3
 *   3  detonation explosions (queued rumble), alternated with ch 2
 *
 * Original sounds (fall whistle, launch, fire-fail tweet, impact,
 * game-over) were removed; only the 4 reference-sample-based sounds
 * remain.  Everything is built from queued tones (group 8 function 4).
 * The extended queue (fn 7, noise + volume) is silently ignored by
 * this emulator build (verified), so fn 4 is the portable path.
 *
 * Notes: slide is Hz per centisecond; the engine wraps frequency
 * through 100..1200 Hz.  The reference samples in gfx_src/samples/ are
 * real Atari captures used as timing/character guides; the Neo6502
 * synth cannot play PCM, so these are square-tone approximations.
 */

#include <string.h>

#include "sounds.h"
#include "neo6502_api.h"
#include "game.h"

#define MC_SFX_EXPL_LONG     0x13   /* the one preset verified here */

static uint8_t explToggle;          /* alternates detonation channels  */
static uint8_t flyerFlip;           /* warble phase for jet/saucer     */
static uint8_t smartFlip;           /* warble phase for smart bomb     */

void sounds_reset(void)
{
    neoResetSound();
    explToggle = 0;
    flyerFlip = 0;
    smartFlip = 0;
}

/* Original fall whistle removed (reference-sample redesign). */
void sfx_enemy_fall(uint16_t durationCS)
{
    (void)durationCS;
}

/* Original launch whoosh removed. */
void sfx_abm_launch(void)
{
}

/* Original fire-fail "tweet" removed. */
void sfx_fire_fail(void)
{
}

/* Detonation: a longer low rumble, closer to the reference explosion
 * sample (~1.2s of decaying boom).  Built as a few descending square
 * segments on alternating channels 2/3 so overlapping explosions do
 * not cut each other off.  fn 4 only (fn 7 noise is ignored on this
 * emulator build). */
void sfx_detonation(void)
{
    uint8_t ch = (uint8_t)(2 + (explToggle & 1));
    neoQueueSound(ch, 220, 10, -12);
    neoQueueSound(ch, 140, 12, -6);
    neoQueueSound(ch, 100, 16, 0);
    explToggle ^= 1;
}

/* Original impact/game-over sounds removed. */
void sfx_impact(void)
{
}

void sfx_wave_start(void)
{
    uint8_t i;
    for (i = 0; i < 4; ++i) {
        neoQueueSound(1, 1100, 10, -80);
        neoQueueSound(1, 900, 10, -60);
        neoQueueSound(1, 700, 10, -40);
        neoQueueSound(1, 500, 10, -20);
    }
}

void sfx_game_over(void)
{
}

/* Free city: bright rising fanfare, approximating the bonus-city jingle
 * captured in gfx_src/samples/free_city.wav (2.7s of melodic arpeggio
 * phrases).  Queued on ch 1 so it plays just ahead of the wave-start
 * jingle when the deployed cities appear at the start of the level.
 * Queue budget: 9 + 16 notes < the 32-note channel queue. */
void sfx_free_city(void)
{
    static const uint16_t notes[] = { 330, 392, 523, 659,
                                      784, 659, 784, 1047 };
    uint8_t i;

    for (i = 0; i < 8; ++i) {
        neoQueueSound(1, notes[i], 18, 0);
    }
    neoQueueSound(1, 1047, 24, 0);
}

/* End-of-wave tally blips, approximating the dedicated captures:
 * - abmcount.mp3 (gfx_src/samples/abmcount.wav): a high ~3.4kHz click
 *   decaying through a low ~400-650Hz thump, ticks every ~0.12s.
 * - citycount.mp3 (gfx_src/samples/citycount.wav): a bell-like strike,
 *   ~500Hz body with a quiet ~4.7kHz ring tail.
 * The engine tops out at 1200 Hz, so each blip is a click + thump pair
 * on ch 3 (free between waves). */
void sfx_tally_abm(void)
{
    neoQueueSound(3, 1200, 2, -300);    /* the click        */
    neoQueueSound(3, 420, 6, -40);      /* decaying thump   */
}

void sfx_tally_city(void)
{
    neoQueueSound(3, 500, 6, -40);      /* strike           */
    neoQueueSound(3, 1100, 2, 0);       /* ring tail        */
}

/* Jet/saucer warble: shares ch 0 with the smart bomb.  Smart bomb has
 * priority (original arcade behavior) - when a smart bomb is alive the
 * flyer does not queue.  Called once per sim tick. */
void sfx_flyer_tick(uint8_t anyAlive, uint8_t smartBombAlive)
{
    if (!anyAlive) {
        flyerFlip = 0;
        return;
    }
    if (smartBombAlive) {
        return;
    }
    if (neoSoundStatus(0) != 0) {
        return;
    }
    if ((flyerFlip & 1) == 0) {
        neoQueueSound(0, 420, 6, 0);
        neoQueueSound(0, 760, 6, 0);
    } else {
        neoQueueSound(0, 760, 6, 0);
        neoQueueSound(0, 420, 6, 0);
    }
    flyerFlip ^= 1;
}

/* Smart bomb warble: active while any smart bomb (enemy kind 1/2) is
 * alive.  Called once per sim tick; queues on ch 0 when free.  Normal
 * enemy fall whistles reset/queue ch 0 on spawn, so they may briefly
 * interrupt this - acceptable, and the warble resumes next tick.
 * The reference smart_bomb sample is a faster, more frantic warble. */
void sfx_smart_bomb_tick(uint8_t anyAlive)
{
    if (!anyAlive) {
        smartFlip = 0;
        return;
    }
    if (neoSoundStatus(0) != 0) {
        return;
    }
    if ((smartFlip & 1) == 0) {
        neoQueueSound(0, 600, 4, 30);
        neoQueueSound(0, 1000, 4, -30);
    } else {
        neoQueueSound(0, 1000, 4, -30);
        neoQueueSound(0, 600, 4, 30);
    }
    smartFlip ^= 1;
}

/* Low-ammo warning (the 8-bit's last-batch alert): a short two-tone
 * descending honk on ch 2, played once when the last batch (6) is all
 * that remains. */
void sfx_low_ammo(void)
{
    neoQueueSound(2, 1000, 4, -120);
    neoQueueSound(2, 640, 8, -60);
}
