/*
 * wraptest.c - Phase 1 wrapper-verification harness (throwaway).
 *
 * Exercises every UNVERIFIED API path that missile_command's C port depends
 * on, printing compact results for the scripted console decoder:
 *
 *   T1  graphics.gfx load (group 3 fn 2, dest $FFFF) + DERROR
 *   T2  neoDrawImage $80 (16x16 sprite 0) + neoReadPixel at two known pixels
 *   T3  neoSpriteSet/neoSpritePos round trip
 *   T4  neoSpriteCollision 5 px apart, radius 6  -> 1
 *   T5  neoSpriteHide then collision             -> 0
 *   T6  neoMousePresent/neoMouseState (values printed, not asserted)
 *   T7  neoBlitSimple CPU -> $90 -> CPU round trip
 *   T8  neoBlitComplex 4x8 descriptor copy with stride
 *   T9  stdio round trip on storage/WTEST.DAT + remove
 *   T10 neoKeyStatus(LEFT) after injecting the left arrow key
 *
 * Build (throwaway; not part of the game build):
 *   cl65 ... -o wraptest.nee wraptest.c neo6502_api.c api.lib
 *   exec.zip wraptest.nee@800 run@800 -owraptest.neo
 * Run with the emulator storage pointed at the repo storage/ directory so
 * graphics.gfx and the stdio test file resolve.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game.h"

static uint8_t loadName[16];        /* length-prefixed "graphics.gfx"  */
static uint8_t blitSrc[16];
static uint8_t blitDst[16];
static uint8_t cpxArea[4 * 40];     /* 4 rows, 40-byte stride          */
static uint8_t cpxDst[32];
static uint8_t cpxSrcDesc[12];
static uint8_t cpxDstDesc[12];

static void load_graphics_bank(void)
{
    static const char name[] = "graphics.gfx";
    uint8_t i;

    for (i = 0; name[i] != '\0'; ++i) {
        loadName[i + 1] = (uint8_t)name[i];
    }
    loadName[0] = i;

    NEO_SET16(0, (uint16_t)loadName);
    NEO_SET16(2, 0xFFFF);           /* $FFFF = graphics object memory */
    NEO_CALL(3, 2);                 /* file I/O group 3, function 2   */
    neoWait();
    printf("T1 GFXLOAD ERR=%u\n", (unsigned)NEO_ERR);
}

static void test_image_pixels(void)
{
    uint8_t px1;
    uint8_t px2;

    neoGfxDefaults(0, 0, 0, 1, 0);  /* AND 0, XOR set per draw below  */
    neoDrawImage(200, 100, 0x80);   /* fn7 $80-$BF: 16x16 sprite 0 =
                                       crosshair data at $0100 in this bank */
    neoWait();
    px1 = neoReadPixel(201, 108);   /* tile row 8, xc=1 -> colour 7   */
    px2 = neoReadPixel(208, 108);   /* tile row 8, xc=8 -> colour 1   */
    printf("T2 PX=%u,%u\n", (unsigned)px1, (unsigned)px2);
}

static void test_sprites(void)
{
    int16_t sx;
    int16_t sy;
    uint8_t coll;

    neoSpriteSet(0, 160, 120, 0, 0, NEO_ANCHOR_CENTRE);
    neoWait();
    neoSpritePos(0, &sx, &sy);
    printf("T3 SPRPOS=%d,%d\n", (int)sx, (int)sy);

    neoSpriteSet(1, 165, 120, 0, 0, NEO_ANCHOR_CENTRE);
    neoWait();
    coll = neoSpriteCollision(0, 1, 6);
    printf("T4 COLL=%u\n", (unsigned)coll);

    neoSpriteHide(1);
    neoWait();
    coll = neoSpriteCollision(0, 1, 6);
    printf("T5 COLL=%u\n", (unsigned)coll);
}

static void test_mouse(void)
{
    uint16_t mx;
    uint16_t my;
    uint8_t buttons;
    uint8_t wheel;
    uint8_t present;

    present = neoMousePresent();
    neoMouseState(&mx, &my, &buttons, &wheel);
    printf("T6 MOUSEP=%u XY=%u,%u B=%u W=%u\n",
           (unsigned)present, (unsigned)mx, (unsigned)my,
           (unsigned)buttons, (unsigned)wheel);
}

static void test_blit_simple(void)
{
    uint8_t i;
    uint8_t busy;
    uint8_t ok = 1;

    for (i = 0; i < sizeof(blitSrc); ++i) {
        blitSrc[i] = (uint8_t)(i * 0x11u);
    }
    memset(blitDst, 0, sizeof(blitDst));

    neoBlitSimple(NEO_PAGE_CPU, (uint16_t)blitSrc,
                  NEO_PAGE_GRAPHICS, 0x7000, sizeof(blitSrc));
    do {
        busy = neoBlitterBusy();
    } while (busy != 0);

    neoBlitSimple(NEO_PAGE_GRAPHICS, 0x7000,
                  NEO_PAGE_CPU, (uint16_t)blitDst, sizeof(blitDst));
    do {
        busy = neoBlitterBusy();
    } while (busy != 0);

    for (i = 0; i < sizeof(blitSrc); ++i) {
        if (blitDst[i] != blitSrc[i]) {
            ok = 0;
        }
    }
    printf("T7 BLITSIM %s E=%u\n", ok ? "OK" : "BAD", (unsigned)NEO_ERR);
}

static void test_blit_complex(void)
{
    uint8_t row;
    uint8_t col;
    uint8_t busy;
    uint8_t ok = 1;

    memset(cpxArea, 0, sizeof(cpxArea));
    memset(cpxDst, 0, sizeof(cpxDst));
    for (row = 0; row < 4; ++row) {
        for (col = 0; col < 8; ++col) {
            cpxArea[row * 40 + col] = (uint8_t)(0x10u * (row + 1u) + col);
        }
    }

    /* Source descriptor: CPU addr, stride 40, bytes, height 4, width 8. */
    cpxSrcDesc[0] = (uint8_t)((uint16_t)cpxArea & 0xFF);
    cpxSrcDesc[1] = (uint8_t)(((uint16_t)cpxArea >> 8) & 0xFF);
    cpxSrcDesc[2] = NEO_PAGE_CPU;
    cpxSrcDesc[3] = 0;
    cpxSrcDesc[4] = 40;
    cpxSrcDesc[5] = 0;
    cpxSrcDesc[6] = NEO_BLTFMT_BYTE;
    cpxSrcDesc[7] = 0;              /* transparent (unused: copy)      */
    cpxSrcDesc[8] = 0;              /* solid (unused: copy)            */
    cpxSrcDesc[9] = 4;              /* height                          */
    cpxSrcDesc[10] = 8;             /* width low                       */
    cpxSrcDesc[11] = 0;             /* width high                      */

    /* Target descriptor: CPU addr, stride 8 (contiguous). */
    cpxDstDesc[0] = (uint8_t)((uint16_t)cpxDst & 0xFF);
    cpxDstDesc[1] = (uint8_t)(((uint16_t)cpxDst >> 8) & 0xFF);
    cpxDstDesc[2] = NEO_PAGE_CPU;
    cpxDstDesc[3] = 0;
    cpxDstDesc[4] = 8;
    cpxDstDesc[5] = 0;
    cpxDstDesc[6] = NEO_BLTFMT_BYTE;

    neoBlitComplex(NEO_BLIT_COPY, (uint16_t)cpxSrcDesc, (uint16_t)cpxDstDesc);
    do {
        busy = neoBlitterBusy();
    } while (busy != 0);

    for (row = 0; row < 4; ++row) {
        for (col = 0; col < 8; ++col) {
            if (cpxDst[row * 8 + col] !=
                (uint8_t)(0x10u * (row + 1u) + col)) {
                ok = 0;
            }
        }
    }
    printf("T8 BLITCPX %s E=%u\n", ok ? "OK" : "BAD", (unsigned)NEO_ERR);
}

static void test_file_io(void)
{
    FILE *f;
    char line[16];
    unsigned value = 0;

    f = fopen("WTEST.DAT", "w");
    if (f == NULL) {
        printf("T9 FILE OPENFAIL\n");
        return;
    }
    fprintf(f, "%u\n", 4242u);
    fclose(f);

    f = fopen("WTEST.DAT", "r");
    if (f == NULL) {
        printf("T9 FILE REOPENFAIL\n");
        return;
    }
    if (fgets(line, sizeof(line), f) != NULL) {
        value = (unsigned)atoi(line);
    }
    fclose(f);
    remove("WTEST.DAT");
    printf("T9 FILE=%u\n", value);
}

int main(void)
{
    uint8_t pad;

    neoSetTextColour(INK_LIGHT_GREY, PAPER_BLACK_TRANSP);
    neoCls();
    printf("WRAPPER TEST PHASE1\n");
    printf("\n");

    load_graphics_bank();           /* T1 */
    test_image_pixels();            /* T2 */
    test_sprites();                 /* T3-T5 */
    test_mouse();                   /* T6 */
    test_blit_simple();             /* T7 */
    test_blit_complex();            /* T8 */
    test_file_io();                 /* T9 */

    pad = neoController();
    printf("PAD=$%02X\n", (unsigned)pad);
    printf("PRESS LEFT\n");
    while (neoKeyStatus(MC_KEY_LEFT) == 0) {
        /* Wait for the injected left-arrow key press. */
    }
    printf("T10 KEYLEFT OK\n");

    printf("MOVE MOUSE\n");
    {
        uint16_t mx = 0;
        uint16_t my = 0;
        uint8_t mb = 0;
        uint8_t mw = 0;
        do {
            neoMouseState(&mx, &my, &mb, &mw);
        } while (mx == 0 && my == 0 && mb == 0);
        printf("T11 MOUSE XY=%u,%u\n", (unsigned)mx, (unsigned)my);
    }

    printf("CLICK MOUSE\n");
    {
        uint16_t mx;
        uint16_t my;
        uint8_t mb = 0;
        uint8_t mw;
        do {
            neoMouseState(&mx, &my, &mb, &mw);
        } while (mb == 0);
        printf("T12 MBTN=%u\n", (unsigned)mb);
    }

    printf("PRESS ANY KEY\n");
    while (neoReadChar() == 0) {
        /* Wait for a queued key (smoke run injects Space to exit). */
    }
    return 0;
}
