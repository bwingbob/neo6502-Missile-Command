/*
 * neo6502_api.c - typed wrappers for the Neo6502 firmware API.
 *
 * The functions here are deliberately thin: they write the parameter block
 * and the command byte, then read the result.  They are not a complete SDK;
 * they cover the calls needed by a typical game or graphics program and
 * demonstrate the pattern for adding the rest.
 *
 * SPDX-License-Identifier: MIT
 */

#include "neo6502_api.h"

/* ------------------------------------------------------------------ */
/* Command block                                                       */
/* ------------------------------------------------------------------ */

void __fastcall__ neoWait(void)
{
    while (NEO_CMD != 0) {
        /* The firmware clears $FF00 when it has accepted the command. */
    }
}

/* ------------------------------------------------------------------ */
/* System (group 1)                                                    */
/* ------------------------------------------------------------------ */

uint16_t __fastcall__ neoGetTimer16(void)
{
    NEO_CALL(API_GROUP_SYSTEM, API_FN_TIMER);
    return NEO_GET16(0);
}

uint32_t __fastcall__ neoGetTimer32(void)
{
    NEO_CALL(API_GROUP_SYSTEM, API_FN_TIMER);
    return (uint32_t)NEO_GET16(0) | ((uint32_t)NEO_GET16(2) << 16);
}

uint8_t __fastcall__ neoKeyStatus(uint8_t key)
{
    NEO_SET8(0, key);
    NEO_CALL(API_GROUP_SYSTEM, API_FN_KEY_STATUS);
    return NEO_GET8(0);
}

void __fastcall__ neoGetVersion(uint8_t *major, uint8_t *minor, uint8_t *patch)
{
    NEO_CALL(API_GROUP_SYSTEM, API_FN_API_VERS);
    *major = NEO_GET8(0);
    *minor = NEO_GET8(1);
    *patch = NEO_GET8(2);
}

/* ------------------------------------------------------------------ */
/* Console (group 2)                                                   */
/* ------------------------------------------------------------------ */

void __fastcall__ neoWriteChar(uint8_t c)
{
    NEO_SET8(0, c);
    NEO_CALL(API_GROUP_CONSOLE, API_FN_WRITE_CHAR);
}

uint8_t __fastcall__ neoReadChar(void)
{
    NEO_CALL(API_GROUP_CONSOLE, API_FN_READ_CHAR);
    return NEO_GET8(0);
}

uint8_t __fastcall__ neoConsoleStatus(void)
{
    NEO_CALL(API_GROUP_CONSOLE, API_FN_CONSOLE_STATUS);
    return NEO_GET8(0);
}

void __fastcall__ neoCls(void)
{
    NEO_CALL(API_GROUP_CONSOLE, API_FN_CLEAR_SCREEN);
}

void __fastcall__ neoSetCursor(uint8_t x, uint8_t y)
{
    NEO_SET8(0, x);
    NEO_SET8(1, y);
    NEO_CALL(API_GROUP_CONSOLE, API_FN_SET_CURSOR_POS);
}

void __fastcall__ neoGetCursor(uint8_t *x, uint8_t *y)
{
    NEO_CALL(API_GROUP_CONSOLE, API_FN_GET_CURSOR_POS);
    *x = NEO_GET8(0);
    *y = NEO_GET8(1);
}

void __fastcall__ neoGetScreenSize(uint8_t *width, uint8_t *height)
{
    NEO_CALL(API_GROUP_CONSOLE, API_FN_SCREEN_SIZE);
    /* Firmware writes width to P0 and height to P1.  The API listing
     * has these the other way round; the firmware source is authoritative. */
    *width = NEO_GET8(0);
    *height = NEO_GET8(1);
}

void __fastcall__ neoSetTextColour(uint8_t fg, uint8_t bg)
{
    NEO_SET8(0, fg);
    NEO_SET8(1, bg);
    NEO_CALL(API_GROUP_CONSOLE, API_FN_SET_TEXT_COLOUR);
}

void __fastcall__ neoGetTextColour(uint8_t *fg, uint8_t *bg)
{
    NEO_CALL(API_GROUP_CONSOLE, API_FN_GET_INK_PAPER_COLOUR);
    *fg = NEO_GET8(0);
    *bg = NEO_GET8(1);
}

/* ------------------------------------------------------------------ */
/* Graphics (group 5)                                                  */
/* ------------------------------------------------------------------ */

void __fastcall__ neoGfxDefaults(uint8_t andMask, uint8_t xorColour,
                                 uint8_t solid, uint8_t size, uint8_t flip)
{
    NEO_SET8(0, andMask);
    NEO_SET8(1, xorColour);
    NEO_SET8(2, solid);
    NEO_SET8(3, size);
    NEO_SET8(4, flip);
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_SET_GFX);
}

void __fastcall__ neoGfxColour(uint8_t colour)
{
    NEO_SET8(0, colour);
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_SET_COLOUR);
}

void __fastcall__ neoGfxSolid(uint8_t solid)
{
    NEO_SET8(0, solid);
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_SET_SOLID_FLAG);
}

void __fastcall__ neoGfxSize(uint8_t size)
{
    NEO_SET8(0, size);
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_SET_DRAW_SIZE);
}

void __fastcall__ neoGfxFlip(uint8_t flip)
{
    NEO_SET8(0, flip);
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_SET_FLIP);
}

static void __fastcall__ neoGfxXY(int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    NEO_SET16(0, x0);
    NEO_SET16(2, y0);
    NEO_SET16(4, x1);
    NEO_SET16(6, y1);
}

void __fastcall__ neoDrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    neoGfxXY(x0, y0, x1, y1);
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_DRAW_LINE);
}

void __fastcall__ neoDrawRect(int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    neoGfxXY(x0, y0, x1, y1);
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_DRAW_RECT);
}

void __fastcall__ neoDrawEllipse(int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    neoGfxXY(x0, y0, x1, y1);
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_DRAW_ELLIPSE);
}

void __fastcall__ neoDrawPixel(int16_t x, int16_t y)
{
    NEO_SET16(0, x);
    NEO_SET16(2, y);
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_DRAW_PIXEL);
}

void __fastcall__ neoDrawText(int16_t x, int16_t y, const char *text)
{
    /* The firmware expects a length-prefixed string.  Keep a shared buffer:
     * this is a drawing helper, not a re-entrant string API. */
    static uint8_t buffer[256];
    uint8_t n = 0;

    while (text[n] != '\0' && n < 255) {
        buffer[n + 1] = (uint8_t)text[n];
        ++n;
    }
    buffer[0] = n;

    NEO_SET16(0, x);
    NEO_SET16(2, y);
    NEO_SET16(4, (uint16_t)buffer);
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_DRAW_TEXT);
}

void __fastcall__ neoDrawImage(int16_t x, int16_t y, uint8_t imageId)
{
    NEO_SET16(0, x);
    NEO_SET16(2, y);
    NEO_SET8(4, imageId);
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_DRAW_IMAGE);
}

uint8_t __fastcall__ neoReadPixel(int16_t x, int16_t y)
{
    NEO_SET16(0, x);
    NEO_SET16(2, y);
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_READ_PIXEL);
    return NEO_GET8(0);
}

uint8_t __fastcall__ neoReadSpritePixel(int16_t x, int16_t y)
{
    NEO_SET16(0, x);
    NEO_SET16(2, y);
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_READ_SPRITE_PXL);
    return NEO_GET8(0);
}

void __fastcall__ neoWritePixel(int16_t x, int16_t y, uint8_t colour)
{
    NEO_SET16(0, x);
    NEO_SET16(2, y);
    NEO_SET8(4, colour);
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_WRITE_PIXEL);
}

void __fastcall__ neoSetPalette(uint8_t index, uint8_t r, uint8_t g, uint8_t b)
{
    NEO_SET8(0, index);
    NEO_SET8(1, r);
    NEO_SET8(2, g);
    NEO_SET8(3, b);
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_SET_PALETTE);
}

void __fastcall__ neoGetPalette(uint8_t index, uint8_t *r, uint8_t *g, uint8_t *b)
{
    NEO_SET8(0, index);
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_GET_PALETTE);
    *r = NEO_GET8(1);
    *g = NEO_GET8(2);
    *b = NEO_GET8(3);
}

void __fastcall__ neoResetPalette(void)
{
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_RESET_PALETTE);
}

uint32_t __fastcall__ neoFrameCount(void)
{
    NEO_CALL(API_GROUP_GRAPHICS, API_FN_FRAME_COUNT);
    return (uint32_t)NEO_GET16(0) | ((uint32_t)NEO_GET16(2) << 16);
}

/* ------------------------------------------------------------------ */
/* Sprites (group 6)                                                   */
/* ------------------------------------------------------------------ */

void __fastcall__ neoSpritesReset(void)
{
    NEO_CALL(API_GROUP_SPRITES, API_FN_SPRITE_RESET);
}

void __fastcall__ neoSpriteSet(uint8_t id, int16_t x, int16_t y,
                               uint8_t image, uint8_t flip, uint8_t anchor)
{
    NEO_SET8(0, id);
    NEO_SET16(1, x);
    NEO_SET16(3, y);
    NEO_SET8(5, image);
    NEO_SET8(6, flip);
    NEO_SET8(7, anchor);
    NEO_CALL(API_GROUP_SPRITES, API_FN_SPRITE_SET);
}

void __fastcall__ neoSpriteHide(uint8_t id)
{
    NEO_SET8(0, id);
    NEO_CALL(API_GROUP_SPRITES, API_FN_SPRITE_HIDE);
}

uint8_t __fastcall__ neoSpriteCollision(uint8_t a, uint8_t b, uint8_t distance)
{
    NEO_SET8(0, a);
    NEO_SET8(1, b);
    NEO_SET8(2, distance);
    NEO_CALL(API_GROUP_SPRITES, API_FN_SPRITE_COLLISION);
    return NEO_GET8(0);
}

void __fastcall__ neoSpritePos(uint8_t id, int16_t *x, int16_t *y)
{
    NEO_SET8(0, id);
    NEO_CALL(API_GROUP_SPRITES, API_FN_SPRITE_POS);
    *x = (int16_t)NEO_GET16(1);
    *y = (int16_t)NEO_GET16(3);
}

/* ------------------------------------------------------------------ */
/* Controller (group 7)                                                */
/* ------------------------------------------------------------------ */

uint8_t __fastcall__ neoController(void)
{
    NEO_CALL(API_GROUP_CONTROLLER, API_FN_READ_CONTROLLER);
    return NEO_GET8(0);
}

uint8_t __fastcall__ neoControllerCount(void)
{
    /* Function 2: read controller count. */
    NEO_CALL(API_GROUP_CONTROLLER, 2);
    return NEO_GET8(0);
}

uint32_t __fastcall__ neoControllerRead(uint8_t index)
{
    /* Function 3: read a specific controller into P0..P3. */
    NEO_SET8(0, index);
    NEO_CALL(API_GROUP_CONTROLLER, 3);
    return (uint32_t)NEO_GET16(0) | ((uint32_t)NEO_GET16(2) << 16);
}

/* ------------------------------------------------------------------ */
/* Mouse (group 11)                                                    */
/* ------------------------------------------------------------------ */

void __fastcall__ neoMouseShow(uint8_t visible)
{
    NEO_SET8(0, visible);
    NEO_CALL(11, 2);
}

uint8_t __fastcall__ neoMousePresent(void)
{
    NEO_CALL(11, 4);
    return NEO_GET8(0);
}

void __fastcall__ neoMouseState(uint16_t *x, uint16_t *y,
                                uint8_t *buttons, uint8_t *wheel)
{
    NEO_CALL(11, 3);
    *x = NEO_GET16(0);
    *y = NEO_GET16(2);
    *buttons = NEO_GET8(4);
    *wheel = NEO_GET8(5);
}

void __fastcall__ neoMouseMove(uint16_t x, uint16_t y)
{
    NEO_SET16(0, x);
    NEO_SET16(2, y);
    NEO_CALL(11, 1);
}

/* ------------------------------------------------------------------ */
/* Sound (group 8)                                                     */
/* ------------------------------------------------------------------ */

void __fastcall__ neoBeep(void)
{
    NEO_CALL(API_GROUP_SOUND, 3);
}

void __fastcall__ neoResetSound(void)
{
    NEO_CALL(API_GROUP_SOUND, API_FN_RESET_SOUND);
}

void __fastcall__ neoPlaySound(uint8_t channel, uint8_t effect)
{
    NEO_SET8(0, channel);
    NEO_SET8(1, effect);
    NEO_CALL(API_GROUP_SOUND, API_FN_PLAY_SOUND);
}

uint8_t __fastcall__ neoSoundStatus(uint8_t channel)
{
    NEO_SET8(0, channel);
    NEO_CALL(API_GROUP_SOUND, API_FN_SOUND_STATUS);
    return NEO_GET8(0);
}

uint8_t __fastcall__ neoResetChannel(uint8_t channel)
{
    NEO_SET8(0, channel);
    NEO_CALL(API_GROUP_SOUND, 2);
    return NEO_GET8(0);
}

/* Group 8 function 4: channel, frequency, duration (cs), slide, source.
 * Source 0 = the default square-wave generator. */
void __fastcall__ neoQueueSound(uint8_t channel, uint16_t freq,
                                uint16_t durationCS, int16_t slide)
{
    NEO_SET8(0, channel);
    NEO_SET16(1, freq);
    NEO_SET16(3, durationCS);
    NEO_SET16(5, (uint16_t)slide);
    NEO_SET8(7, 0);
    NEO_CALL(API_GROUP_SOUND, 4);
}

/* Group 8 function 7: adds waveform type and volume.  The volume byte
 * sits at parameter 8 ($FF0C) - outside the nominal block - matching
 * the firmware's DCOMMAND[12] read.  CAVEAT (verified at runtime):
 * this emulator build silently ignores fn 7 (no queue entry, no
 * DERROR); neoQueueSound is the portable path. */
void __fastcall__ neoQueueSoundEx(uint8_t channel, uint16_t freq,
                                  uint16_t durationCS, int16_t slide,
                                  uint8_t type, uint8_t volume)
{
    NEO_SET8(0, channel);
    NEO_SET16(1, freq);
    NEO_SET16(3, durationCS);
    NEO_SET16(5, (uint16_t)slide);
    NEO_SET8(7, type);
    NEO_SET8(8, volume);
    NEO_CALL(API_GROUP_SOUND, 7);
}

/* ------------------------------------------------------------------ */
/* Blitter (group 12)                                                  */
/* ------------------------------------------------------------------ */

uint8_t __fastcall__ neoBlitterBusy(void)
{
    NEO_CALL(12, 1);
    return NEO_GET8(0);
}

uint8_t __fastcall__ neoBlitSimple(uint8_t fromPage, uint16_t from,
                                   uint8_t toPage, uint16_t to,
                                   uint16_t size)
{
    NEO_SET8(0, fromPage);
    NEO_SET16(1, from);
    NEO_SET8(3, toPage);
    NEO_SET16(4, to);
    NEO_SET16(6, size);
    NEO_CALL(12, 2);
    neoWait();
    return NEO_ERR;
}

uint8_t __fastcall__ neoBlitComplex(uint8_t action, uint16_t source,
                                    uint16_t target)
{
    NEO_SET8(0, action);
    NEO_SET16(1, source);
    NEO_SET16(3, target);
    NEO_CALL(12, 3);
    neoWait();
    return NEO_ERR;
}

uint8_t __fastcall__ neoBlitImage(uint8_t action, uint16_t source,
                                  int16_t x, int16_t y, uint8_t destFormat)
{
    NEO_SET8(0, action);
    NEO_SET16(1, source);
    NEO_SET16(3, x);
    NEO_SET16(5, y);
    NEO_SET8(7, destFormat);
    NEO_CALL(12, 4);
    neoWait();
    return NEO_ERR;
}
