#ifndef TOR_SPIRAM_ADPCM_H
#define TOR_SPIRAM_ADPCM_H

#include <uzebox.h>

/*
 * Starts a 2-bit dconvert "Precedent Scaling" stream already resident in SPI
 * RAM. start and length are byte addresses/counts. The stream is mixed into
 * the inactive kernel VSYNC bank by TorAdpcmMixInactiveBank().
 */
void TorAdpcmStart(u32 start, u32 length, u8 volume, u8 loop);
void TorAdpcmStop(void);
u8 TorAdpcmIsPlaying(void);
u8 TorAdpcmSfxIsPlaying(void);
void TorAdpcmSfxStop(void);
void TorAdpcmSfxStart(u32 start, u16 length, u8 volume);
void TorAdpcmMixInactiveBank(void);

#endif
