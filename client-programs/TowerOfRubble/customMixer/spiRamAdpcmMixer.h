#ifndef SPIRAM_ADPCM_MIXER_H
#define SPIRAM_ADPCM_MIXER_H

#include <uzebox.h>
#include <avr/io.h>

/*
 * Generic SPI-RAM ADPCM scanline-mixer synchronization helpers.
 *
 * GPIOR2 is owned by soundMixerSpiRamAdpcm.s while the mixer is active.
 * Bits 0..2 are the eight-call SPI/audio scheduler phase; bit 3 extends that
 * phase into a four-bit epoch. Normal HSync advances the epoch once per line.
 * The nine VBlank audio calls also advance it so the decoder still produces
 * the kernel's full 262 samples/frame; bit 7 marks those VBlank epochs.
 */
#define SPIRAM_ADPCM_PHASE_MASK 0x07U
#define SPIRAM_ADPCM_EPOCH_MASK 0x0fU
#define SPIRAM_ADPCM_VBLANK_MASK 0x80U

static inline u8 SpiRamAdpcmScanlineEpoch(void){
	return (u8)(GPIOR2 & SPIRAM_ADPCM_EPOCH_MASK);
}

static inline void SpiRamAdpcmWaitNextScanline(void){
	u8 old_epoch = SpiRamAdpcmScanlineEpoch();
	while(SpiRamAdpcmScanlineEpoch() == old_epoch){
	}
}

/*
 * Wait until the scanline mixer has just completed a phase which closes its
 * SPI transaction. Epoch low bits 2 and 6 mean phase 1 and phase 5 have just
 * completed respectively. The following two scheduler phases are SPI-free.
 * Foreground SPI work using this helper must finish before the third HSync.
 */
static inline void SpiRamAdpcmWaitSpiRamWindow(void){
	u8 old_epoch = SpiRamAdpcmScanlineEpoch();
	for(;;){
		u8 epoch;
		do{
			epoch = SpiRamAdpcmScanlineEpoch();
		}while(epoch == old_epoch);
		old_epoch = epoch;
		/* VBlank calls also advance the audio epoch, but their slow-path refills
		 * may use SPI. Only expose windows produced by normal HSync. */
		if(GPIOR2 & SPIRAM_ADPCM_VBLANK_MASK)
			continue;
		if(((epoch & SPIRAM_ADPCM_PHASE_MASK) == 2U) ||
		   ((epoch & SPIRAM_ADPCM_PHASE_MASK) == 6U))
			return;
	}
}

#endif
