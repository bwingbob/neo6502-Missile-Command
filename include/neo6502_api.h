/*
 * neo6502_api.h - small, typed wrappers for the Neo6502 firmware API.
 *
 * This header is intentionally independent of any one application.  It
 * includes PeteGollan's cc65 headers (neo6502.h / neo6502apilib.h) so the
 * constant names match the upstream library and api.lib helpers remain
 * available.
 *
 * The firmware API is a memory-mapped command block at $FF00:
 *
 *   $FF00  command group       write this last to start a call
 *   $FF01  function number
 *   $FF02  error / status byte
 *   $FF03  hardware status bits
 *   $FF04..$FF0B  eight parameter bytes
 *
 * All addresses and parameter indexes below were checked against the
 * firmware sources.  Graphics text coordinates are
 * pixel coordinates in the current firmware even though the API listing
 * calls them character cells; see references/graphics.md.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef NEO6502_API_H
#define NEO6502_API_H

#include <stdint.h>

/* Pull in the upstream cc65 definitions.  The build include path must point
 * at PeteGollan's Neo6502inc directory. */
#include "neo6502.h"
#include "neo6502apilib.h"

/* PeteGollan's C header covers the console, file, maths, sound and a few
 * system calls, but not graphics, sprites or the controller.  Fill in the
 * missing names from neo6502.asm.inc so source can use one spelling. */
#ifndef API_GROUP_GRAPHICS
#define API_GROUP_GRAPHICS  5
#endif
#ifndef API_FN_SET_GFX
#define API_FN_SET_GFX      1
#endif
#ifndef API_FN_DRAW_LINE
#define API_FN_DRAW_LINE    2
#endif
#ifndef API_FN_DRAW_RECT
#define API_FN_DRAW_RECT    3
#endif
#ifndef API_FN_DRAW_ELLIPSE
#define API_FN_DRAW_ELLIPSE 4
#endif
#ifndef API_FN_DRAW_PIXEL
#define API_FN_DRAW_PIXEL   5
#endif
#ifndef API_FN_DRAW_TEXT
#define API_FN_DRAW_TEXT    6
#endif
#ifndef API_FN_DRAW_IMAGE
#define API_FN_DRAW_IMAGE   7
#endif
#ifndef API_FN_SET_PALETTE
#define API_FN_SET_PALETTE   32
#endif
#ifndef API_FN_READ_PIXEL
#define API_FN_READ_PIXEL    33
#endif
#ifndef API_FN_RESET_PALETTE
#define API_FN_RESET_PALETTE 34
#endif
#ifndef API_FN_READ_SPRITE_PXL
#define API_FN_READ_SPRITE_PXL 36
#endif
#ifndef API_FN_FRAME_COUNT
#define API_FN_FRAME_COUNT   37
#endif
#ifndef API_FN_GET_PALETTE
#define API_FN_GET_PALETTE   38
#endif
#ifndef API_FN_WRITE_PIXEL
#define API_FN_WRITE_PIXEL   39
#endif
#ifndef API_FN_SET_COLOUR
#define API_FN_SET_COLOUR    64
#endif
#ifndef API_FN_SET_SOLID_FLAG
#define API_FN_SET_SOLID_FLAG 65
#endif
#ifndef API_FN_SET_DRAW_SIZE
#define API_FN_SET_DRAW_SIZE 66
#endif
#ifndef API_FN_SET_FLIP
#define API_FN_SET_FLIP      67
#endif

#ifndef API_GROUP_SPRITES
#define API_GROUP_SPRITES       6
#endif
#ifndef API_FN_SPRITE_RESET
#define API_FN_SPRITE_RESET     1
#endif
#ifndef API_FN_SPRITE_SET
#define API_FN_SPRITE_SET       2
#endif
#ifndef API_FN_SPRITE_HIDE
#define API_FN_SPRITE_HIDE      3
#endif
#ifndef API_FN_SPRITE_COLLISION
#define API_FN_SPRITE_COLLISION 4
#endif
#ifndef API_FN_SPRITE_POS
#define API_FN_SPRITE_POS       5
#endif

#ifndef API_GROUP_CONTROLLER
#define API_GROUP_CONTROLLER    7
#endif
#ifndef API_FN_READ_CONTROLLER
#define API_FN_READ_CONTROLLER  1
#endif

#ifndef API_GROUP_SOUND
#define API_GROUP_SOUND         8
#endif
#ifndef API_GROUP_BLITTER
#define API_GROUP_BLITTER       12
#endif
#ifndef API_FN_RESET_SOUND
#define API_FN_RESET_SOUND      1
#endif
#ifndef API_FN_SOUND_STATUS
#define API_FN_SOUND_STATUS     6
#endif

/* ------------------------------------------------------------------ */
/* Command block                                                       */
/* ------------------------------------------------------------------ */

#define NEO_CMD      (*(volatile uint8_t *)0xFF00)
#define NEO_FN       (*(volatile uint8_t *)0xFF01)
#define NEO_ERR      (*(volatile uint8_t *)0xFF02)
#define NEO_STATUS   (*(volatile uint8_t *)0xFF03)
#define NEO_P(i)     (*(volatile uint8_t *)(0xFF04 + (i)))

#define NEO_CALL(group, fn) \
    do { NEO_FN = (uint8_t)(fn); NEO_CMD = (uint8_t)(group); } while (0)

/* Parameter set/get helpers.  Use literal indexes (0..7). */
#define NEO_SET8(i, v)   (NEO_P(i) = (uint8_t)(v))
#define NEO_SET16(i, v) \
    do { uint16_t _neo_v = (uint16_t)(v); \
         NEO_P(i) = (uint8_t)(_neo_v & 0xFF); \
         NEO_P((i) + 1) = (uint8_t)(_neo_v >> 8); } while (0)
#define NEO_GET8(i)      (NEO_P(i))
#define NEO_GET16(i)     ((uint16_t)NEO_P(i) | ((uint16_t)NEO_P((i) + 1) << 8))

/* "Do not change" values used by sprite set. */
#define NEO_KEEP8        0x80
#define NEO_KEEP16       0x8080

/* Wait until the command block accepts the command (normally immediate).
 * This is a handshake for command acceptance, not for asynchronous work:
 * use neoBlitterBusy() for DMA completion. */
void __fastcall__ neoWait(void);

/* True when any command is still pending. */
#define NEO_BUSY()       (NEO_CMD != 0)

/* ------------------------------------------------------------------ */
/* System (group 1)                                                    */
/* ------------------------------------------------------------------ */

uint16_t __fastcall__ neoGetTimer16(void);
uint32_t __fastcall__ neoGetTimer32(void);
uint8_t  __fastcall__ neoKeyStatus(uint8_t key);
void     __fastcall__ neoGetVersion(uint8_t *major, uint8_t *minor, uint8_t *patch);

/* neoKeyStatus() takes a USB HID key code (0..0x64), not an ASCII code.
 * These are the codes defined by the firmware's kbdcodes.h. */
#define NEO_KEY_A          0x04
#define NEO_KEY_1          0x1E
#define NEO_KEY_ENTER      0x28
#define NEO_KEY_ESC        0x29
#define NEO_KEY_BACKSPACE  0x2A
#define NEO_KEY_TAB        0x2B
#define NEO_KEY_SPACE      0x2C
#define NEO_KEY_F1         0x3A
#define NEO_KEY_DELETE     0x4C
#define NEO_KEY_RIGHT      0x4F
#define NEO_KEY_LEFT       0x50
#define NEO_KEY_DOWN       0x51
#define NEO_KEY_UP         0x52
#define NEO_KEY_MAX        0x64

/* ------------------------------------------------------------------ */
/* Console (group 2)                                                   */
/* ------------------------------------------------------------------ */

void    __fastcall__ neoWriteChar(uint8_t c);
uint8_t __fastcall__ neoReadChar(void);
uint8_t __fastcall__ neoConsoleStatus(void);
void    __fastcall__ neoCls(void);
void    __fastcall__ neoSetCursor(uint8_t x, uint8_t y);
void    __fastcall__ neoGetCursor(uint8_t *x, uint8_t *y);
void    __fastcall__ neoGetScreenSize(uint8_t *width, uint8_t *height);
void    __fastcall__ neoSetTextColour(uint8_t fg, uint8_t bg);
void    __fastcall__ neoGetTextColour(uint8_t *fg, uint8_t *bg);

/* ------------------------------------------------------------------ */
/* Graphics (group 5)                                                  */
/* ------------------------------------------------------------------ */

void    __fastcall__ neoGfxDefaults(uint8_t andMask, uint8_t xorColour,
                                    uint8_t solid, uint8_t size, uint8_t flip);
void    __fastcall__ neoGfxColour(uint8_t colour);
void    __fastcall__ neoGfxSolid(uint8_t solid);
void    __fastcall__ neoGfxSize(uint8_t size);
void    __fastcall__ neoGfxFlip(uint8_t flip);

void    __fastcall__ neoDrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1);
void    __fastcall__ neoDrawRect(int16_t x0, int16_t y0, int16_t x1, int16_t y1);
void    __fastcall__ neoDrawEllipse(int16_t x0, int16_t y0, int16_t x1, int16_t y1);
void    __fastcall__ neoDrawPixel(int16_t x, int16_t y);
void    __fastcall__ neoDrawText(int16_t x, int16_t y, const char *text);
void    __fastcall__ neoDrawImage(int16_t x, int16_t y, uint8_t imageId);

uint8_t __fastcall__ neoReadPixel(int16_t x, int16_t y);
uint8_t __fastcall__ neoReadSpritePixel(int16_t x, int16_t y);
void    __fastcall__ neoWritePixel(int16_t x, int16_t y, uint8_t colour);

void    __fastcall__ neoSetPalette(uint8_t index, uint8_t r, uint8_t g, uint8_t b);
void    __fastcall__ neoGetPalette(uint8_t index, uint8_t *r, uint8_t *g, uint8_t *b);
void    __fastcall__ neoResetPalette(void);
uint32_t __fastcall__ neoFrameCount(void);

/* ------------------------------------------------------------------ */
/* Sprites (group 6)                                                   */
/* ------------------------------------------------------------------ */

/* Anchor values follow the firmware table:
 *   0 = centre (default), 1 = bottom-left, 2 = bottom, 3 = bottom-right,
 *   4 = left, 5 = centre, 6 = right, 7 = top-left, 8 = top, 9 = top-right.
 */
#define NEO_ANCHOR_CENTRE  0
#define NEO_ANCHOR_BL      1
#define NEO_ANCHOR_B       2
#define NEO_ANCHOR_BR      3
#define NEO_ANCHOR_L       4
#define NEO_ANCHOR_C       5
#define NEO_ANCHOR_R       6
#define NEO_ANCHOR_TL      7
#define NEO_ANCHOR_T       8
#define NEO_ANCHOR_TR      9

/* Sprite image ID bit 6 selects a 32x32 sprite instead of 16x16.
 * The firmware reads only parameters P0..P7 for sprite set; the "flags"
 * byte mentioned in the API listing has no parameter slot and is ignored
 * by current firmware. */
#define NEO_SPRITE_32      0x40

void    __fastcall__ neoSpritesReset(void);
void    __fastcall__ neoSpriteSet(uint8_t id, int16_t x, int16_t y,
                                  uint8_t image, uint8_t flip, uint8_t anchor);
void    __fastcall__ neoSpriteHide(uint8_t id);
uint8_t __fastcall__ neoSpriteCollision(uint8_t a, uint8_t b, uint8_t distance);
void    __fastcall__ neoSpritePos(uint8_t id, int16_t *x, int16_t *y);

/* ------------------------------------------------------------------ */
/* Controller (group 7)                                                */
/* ------------------------------------------------------------------ */

#define NEO_JOY_LEFT   0x01
#define NEO_JOY_RIGHT  0x02
#define NEO_JOY_UP     0x04
#define NEO_JOY_DOWN   0x08
#define NEO_JOY_A      0x10
#define NEO_JOY_B      0x20
#define NEO_JOY_X      0x40
#define NEO_JOY_Y      0x80

uint8_t  __fastcall__ neoController(void);
uint8_t  __fastcall__ neoControllerCount(void);
uint32_t __fastcall__ neoControllerRead(uint8_t index);

/* ------------------------------------------------------------------ */
/* Mouse (group 11)                                                    */
/* ------------------------------------------------------------------ */

void    __fastcall__ neoMouseShow(uint8_t visible);
uint8_t __fastcall__ neoMousePresent(void);
void    __fastcall__ neoMouseState(uint16_t *x, uint16_t *y,
                                   uint8_t *buttons, uint8_t *wheel);
void    __fastcall__ neoMouseMove(uint16_t x, uint16_t y);

/* ------------------------------------------------------------------ */
/* Sound (group 8)                                                     */
/* ------------------------------------------------------------------ */

void    __fastcall__ neoBeep(void);
void    __fastcall__ neoResetSound(void);
void    __fastcall__ neoPlaySound(uint8_t channel, uint8_t effect);
uint8_t __fastcall__ neoSoundStatus(uint8_t channel);

/* Group 8 function 4: queue a tone (square wave, volume 100).  Slide is
 * Hz per centisecond, signed; the engine wraps frequency through
 * 100..1200 Hz. */
void    __fastcall__ neoQueueSound(uint8_t channel, uint16_t freq,
                                   uint16_t durationCS, int16_t slide);

/* Group 8 function 2: reset (silence and empty) one channel. */
uint8_t __fastcall__ neoResetChannel(uint8_t channel);

/* Group 8 function 7: queue with waveform type (0 square, 1 noise) and
 * volume 0..100.  NOTE: the volume byte is written to $FF0C, one byte
 * past the nominal parameter block, matching the firmware source.
 * CAVEAT (verified at runtime): this emulator build silently ignores
 * function 7 - no queue entry, no DERROR.  Use neoQueueSound unless
 * the target firmware is known to support it. */
void    __fastcall__ neoQueueSoundEx(uint8_t channel, uint16_t freq,
                                     uint16_t durationCS, int16_t slide,
                                     uint8_t type, uint8_t volume);

/* ------------------------------------------------------------------ */
/* Blitter (group 12)                                                  */
/* ------------------------------------------------------------------ */

#define NEO_PAGE_CPU      0x00   /* 6502 RAM */
#define NEO_PAGE_VIDEO0   0x80   /* video RAM */
#define NEO_PAGE_VIDEO1   0x81
#define NEO_PAGE_GRAPHICS 0x90   /* graphics working memory */

#define NEO_BLIT_COPY     0
#define NEO_BLIT_MASK     1
#define NEO_BLIT_SOLID    2

#define NEO_BLTFMT_BYTE   0
#define NEO_BLTFMT_PAIR   1
#define NEO_BLTFMT_BITS   2
#define NEO_BLTFMT_HIGH   3
#define NEO_BLTFMT_LOW    4

uint8_t __fastcall__ neoBlitterBusy(void);
uint8_t __fastcall__ neoBlitSimple(uint8_t fromPage, uint16_t from,
                                   uint8_t toPage, uint16_t to,
                                   uint16_t size);
uint8_t __fastcall__ neoBlitComplex(uint8_t action, uint16_t source,
                                    uint16_t target);
uint8_t __fastcall__ neoBlitImage(uint8_t action, uint16_t source,
                                  int16_t x, int16_t y, uint8_t destFormat);

#endif /* NEO6502_API_H */
