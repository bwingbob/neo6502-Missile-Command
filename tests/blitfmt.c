/*
 * blitfmt.c - probe: does this firmware build honour the target data
 * format of the complex blit (BLTFMT_LOW = 4)?
 *
 * The smart-bomb ghost fix relies on Blit.Cache.Patch writing only the
 * low (colour) nibble into the scenery cache: a whole-byte patch that
 * runs while a bomb head sprite overlaps the strip stores the sprite
 * plane's pixels, and Restore.Scenery.Band repaints them as a frozen
 * "twin".  If this build ignores dst formats, the fix cannot work and
 * the fallback (parking before the city redraw) is all we have.
 *
 * CPU-to-CPU probe, no video involved:
 *   src 64 bytes of 0x5A (high nibble 5, low nibble A)
 *   dst 64 bytes of 0x00
 *   complex blit, src BYTE -> dst LOW
 *   expected with LOW honoured : dst = 0x0A
 *   expected with dst format ignored: dst = 0x5A
 *
 * Rows: P=<first 8 dst bytes as %02X>, DONE
 */

#include <stdio.h>
#include <string.h>

#include "game.h"
#include "scenery.h"

/* Blitter descriptor block: 12 bytes per area, src then dst. */
static uint8_t area[24];

/* Direct $FF00 API access; NEO_* macros come from neo6502_api.h. */
#include <peekpoke.h>

static uint8_t srcBuf[64];
static uint8_t dstBuf[64];

int main(void)
{
    uint8_t i;

    neoSetTextColour(7, 0);
    neoCls();

    memset(srcBuf, 0x5A, sizeof(srcBuf));
    memset(dstBuf, 0x00, sizeof(dstBuf));

    /* src descriptor: CPU page 0, byte format, no stride tricks. */
    memset(area, 0, sizeof(area));
    area[0] = (uint8_t)((uint16_t)srcBuf & 0xFF);
    area[1] = (uint8_t)((uint16_t)srcBuf >> 8);
    area[2] = 0x00;                             /* CPU page        */
    area[4] = 64 & 0xFF;                        /* stride          */
    area[5] = 0;
    area[6] = 0;                                /* BLTFMT_BYTE src */
    area[9] = 1;                                /* height          */
    area[10] = 64;                              /* width           */
    area[11] = 0;

    /* dst descriptor: CPU page 0, dst format LOW (4). */
    area[12] = (uint8_t)((uint16_t)dstBuf & 0xFF);
    area[13] = (uint8_t)((uint16_t)dstBuf >> 8);
    area[14] = 0x00;
    area[16] = 64 & 0xFF;
    area[17] = 0;
    area[18] = 4;                               /* BLTFMT_LOW dst  */

    while (neoBlitterBusy() != 0) {
        /* wait idle */
    }
    NEO_SET8(0, 0);                             /* action: copy    */
    NEO_SET16(1, (uint16_t)area);
    NEO_SET16(3, (uint16_t)(area + 12));
    NEO_CALL(12, 3);                            /* group 12, fn 3  */
    while (NEO_CMD != 0) {
        /* accepted */
    }
    while (neoBlitterBusy() != 0) {
        /* transfer */
    }

    printf("ERR=%u ", (unsigned)NEO_ERR);
    printf("P=");
    for (i = 0; i < 8; ++i) {
        printf("%02X", dstBuf[i]);
    }
    printf("\n");
    printf("DONE\n");
    return 0;
}
