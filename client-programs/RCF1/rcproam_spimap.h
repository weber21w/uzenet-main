#pragma once
#include <stdint.h>
/*
 * Pass224: foreground reads of the track map from SPI RAM.
 *
 * The SPI bus is shared with the scanline audio mixer (every HSync ISR) and
 * the raster (the whole visible frame runs inside one ISR). A foreground SPI
 * transaction is safe when all of these hold:
 *   - the kernel is in its HSync phase (not VSync/equalization pulses);
 *   - no audio READ is left open across lines (seek phases 0/2/4 keep CS low
 *     until the next line: spiram_adpcm_spi_transaction_open);
 *   - Timer1 says the next HSync interrupt is far enough away for the whole
 *     transaction, and we are not inside the few clocks right after a compare
 *     where the ISR is pending.
 * RcpMapRead() spins until such a window, then reads a short run of tile IDs.
 * Nothing in the raster or mixer changes, so HSync timing is unaffected.
 */
#define RCP_MAP_W 128u
#define RCP_MAP_H 128u

void RcpMapRead(uint8_t tx,uint8_t ty,uint8_t n,uint8_t *dst);  /* n <= 28 */
/* Short read from the active track's map/AI/descriptor bank; n <= 28. */
void RcpTrackRead(uint16_t address,uint8_t n,uint8_t *dst);
uint8_t RcpMapReadU8(uint8_t tx,uint8_t ty);
/* Pass225: the 4x4-tile window at (ox,oy), ox,oy <= 124, from the quad copy
 * of the map, in one transaction. dst[dx*4+dy] = map[oy+dy][ox+dx]. */
/* Pass232: gated general SPI RAM read/write (24-bit address), any length. */
void    RcpSpiRead(uint32_t addr,uint16_t n,uint8_t *dst);
void    RcpSpiWrite(uint32_t addr,uint16_t n,const uint8_t *src);
void    RcpMapReadWindow(uint8_t ox,uint8_t oy,uint8_t *dst);
/* First two columns of a quad window: eight bytes, dst[dx*4+dy]. */
void    RcpMapReadHeads(uint8_t ox,uint8_t oy,uint8_t *dst);
extern uint16_t rcp_spi_wait_loops;
/* Pass225: spin until at least `need` clocks remain before the next HSync
 * interrupt (HSync phase, no audio READ open). Foreground code that must
 * cli() for more than a couple of clocks calls this first, so the sync ISR
 * is never delayed (the kernel only absorbs ~5 clocks of entry jitter). */
void    RcpWaitHsyncWindow(uint16_t need);   /* diagnostic: gate polls this frame */
