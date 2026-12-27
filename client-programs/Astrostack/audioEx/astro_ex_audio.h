#ifndef ASTRO_EX_AUDIO_H
#define ASTRO_EX_AUDIO_H

#include <uzebox.h>
#include "../customMixer/spiRamAdpcmMixer.h"

/*
 * Astrostack EX sampled-audio backend.
 *
 * dconvert transform 6 converts the unsigned 16 kHz raw files to full-rate
 * 2-bit Precedent Scaling ADPCM. One 128 KiB SPI-RAM music slot is reused by
 * the TOR intro cue, title music, play0.raw, and play1.raw. score.raw plus the
 * TOR menu click/blip cues stay resident at the top of SPI RAM. The EX mixer
 * decodes directly during HSync from small compressed FIFOs; there is no
 * frame-sized PCM mix buffer.
 */

u8 AstroExAudioInit(void);
void AstroExStartIntro(void);
void AstroExStartTitle(void);
void AstroExStartGame(u8 track);
void AstroExStopMusic(void);
void AstroExStopAll(void);
void AstroExPlayScore(u8 volume);
void AstroExPlayMenuClick(u8 volume);
void AstroExPlayMenuBlip(u8 volume);
void AstroExSetMusicVolume(u8 volume);
u8 AstroExAudioReady(void);
/* Compatibility aliases. New code may include spiRamAdpcmMixer.h directly. */
#define AstroExScanlineEpoch      SpiRamAdpcmScanlineEpoch
#define AstroExWaitNextScanline   SpiRamAdpcmWaitNextScanline
#define AstroExWaitSpiRamWindow   SpiRamAdpcmWaitSpiRamWindow

#endif
