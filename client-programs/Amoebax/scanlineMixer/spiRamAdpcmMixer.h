#ifndef SPIRAM_ADPCM_MIXER_H
#define SPIRAM_ADPCM_MIXER_H

#include <uzebox.h>
#include <avr/io.h>

/*
 * Generic SPI-RAM ADPCM scanline-mixer synchronization helpers.
 *
 * MegaBomber builds Mode 3 with SCROLLING=0, whose active renderer does not
 * use GPIOR1/GPIOR2.  Match Tower's proven register assignment: GPIOR0 and
 * GPIOR1 are the packed music/SFX bytes and GPIOR2 is the scanline epoch.
 * Bits 0..2 are the eight-call SPI/audio scheduler phase; bit 3 extends that
 * phase into a four-bit epoch. Normal HSync advances the epoch once per line.
 * MegaBomber advances it only on the 253 normal scanlines; vertical-sync
 * half-lines retain the original timing-only stub.
 */
#define SPIRAM_ADPCM_PHASE_MASK 0x07U
#define SPIRAM_ADPCM_EPOCH_MASK 0x0fU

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
		u8 status;
		u8 epoch;
		do{
			status = GPIOR2;
			epoch = (u8)(status & SPIRAM_ADPCM_EPOCH_MASK);
		}while(epoch == old_epoch);
		old_epoch = epoch;
		if(((epoch & SPIRAM_ADPCM_PHASE_MASK) == 2U) ||
		   ((epoch & SPIRAM_ADPCM_PHASE_MASK) == 6U))
			return;
	}
}

/*
 * Return immediately after a normal-HSync phase which has committed any
 * completed two-byte SPI fetch. At phase 3 or 7 the transaction-open and
 * fetch-valid latches are both clear, so foreground code can atomically gate
 * the mixer without losing a staged pair. The returned value is the complete
 * four-bit scheduler epoch and must be restored when resuming a paused stream.
 */
static inline u8 SpiRamAdpcmWaitQuiescentBoundary(void){
	u8 old_epoch = SpiRamAdpcmScanlineEpoch();
	for(;;){
		u8 status;
		u8 epoch;
		do{
			status = GPIOR2;
			epoch = (u8)(status & SPIRAM_ADPCM_EPOCH_MASK);
		}while(epoch == old_epoch);
		old_epoch = epoch;
		/* update_sound() increments GPIOR2 before dispatching through a table
		 * whose index 0 is phase 7. Therefore epoch low bits 4 and 0 mean
		 * phases 3 and 7 have just completed.  The old 3/7 test actually
		 * returned after phases 2/6; phase 2 may have an SFX SPI transaction
		 * open. The mixer also runs on VSYNC half-lines; accept only a
		 * full-length line so the caller's critical section cannot delay
		 * an equalizing or serration pulse. */
		if((((epoch & SPIRAM_ADPCM_PHASE_MASK) == 4U) ||
		    ((epoch & SPIRAM_ADPCM_PHASE_MASK) == 0U)) &&
		   OCR1A == HDRIVE_CL)
			return epoch;
	}
}

#endif
