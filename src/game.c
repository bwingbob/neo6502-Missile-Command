/*
 * game.c - shared game state definitions (.bsc globals).
 *
 * Zero initialisation matches a fresh NeoBasic run unless a value is set
 * explicitly here.  city.x comes from .bsc lines 190-195.
 */

#include "game.h"

Sim      g_sim;
uint8_t  g_quit;
uint8_t  g_gameOver;
uint8_t  g_mousePresent;
uint8_t  g_redrawDefer;
uint8_t  g_redrawPending;
uint8_t  g_expRoundEnabled;     /* .bsc default: off; opt-in not ported yet */
uint8_t  g_expRoundSet;

Aim       g_aim;
int32_t   g_score;
int32_t   g_highscore;
uint8_t   g_wave;
uint8_t   g_multiplier;
uint8_t   g_spareCities;
uint32_t  g_nextBonusAt;
uint8_t   g_ammoBase;
uint8_t   g_ammoReserve;
int16_t   g_ammoDrawn;
uint8_t   g_statusDirty;
uint8_t   g_baseDamaged;
uint16_t  g_baseHitTimer;
uint8_t   g_cityAlive[CITY_COUNT];
const int16_t g_cityX[CITY_COUNT] = { 35, 75, 115, 205, 245, 285 };
uint8_t   g_blitEnabled;
uint8_t   g_blitValid;
uint8_t   g_blitErr;
uint8_t   g_fireWas;
uint8_t   g_cityStartNewGame;
uint8_t   g_citiesDestroyedWave;
uint8_t   g_fullSpeed;
uint16_t  g_waveToSpawn;
uint16_t  g_smartToSpawn;
uint16_t  g_icbmSpawned;
uint16_t  g_smartSpawned;
uint16_t  g_waveSpawned;
uint16_t  g_waveResolved;
uint16_t  g_waveSplitSpawned;
uint8_t   g_waveMirvSplit;
uint8_t   g_enemyN;
uint8_t   g_abmActive;
uint8_t   g_expActive;

/* ABM/explosion machinery; overload guard is default-on (.bsc line 139). */
uint8_t   g_abmOverloadEnabled = 1;
uint8_t   g_abmOverloadLimit = ABM_SLOTS;
uint8_t   g_fireGateOff;
int16_t   g_expNew = -1;
uint32_t  g_expSerial;
uint8_t   g_expCursor;          /* blast round-robin cursor (all 20 slots) */
uint16_t  g_overloadCount;
uint8_t   g_lowWarned;

/* MC_DEBUG event stream; written by entities.c, printed by harnesses. */
char      g_dbgEvents[100];

/* Input state; mouse.last starts at the -1 sentinel (.bsc lines 24-25). */
int16_t   g_mouseLastX = -1;
int16_t   g_mouseLastY = -1;
uint8_t   g_mousePress;
uint32_t  g_lastMove;
uint16_t  g_dbgFires;

/* Wave color scheme (arcade-style change every 2 waves). */
uint8_t   g_colorBg = 0;
uint8_t   g_colorBand = 4;
uint8_t   g_colorCity = 10;
uint8_t   g_colorTrail = 1;
uint8_t   g_colorAbm = 6;
