#include <uzebox.h>
#include <spiram.h>

#include "spiram_adpcm.h"

/*
 * The kernel changes mix_bank each video frame to identify the bank currently
 * being played. uzebox.h exposes the symbol without consistently preserving
 * its ISR-owned volatility across kernel revisions, so bind a volatile C name
 * to the same linker symbol.
 */
extern volatile u8 tor_active_mix_bank __asm__("mix_bank");

static u32 tor_adpcm_start;
static u32 tor_adpcm_pos;
static u32 tor_adpcm_length;
static u32 tor_adpcm_bytes_left;

static u8 tor_adpcm_volume;
static u8 tor_adpcm_loop;
static u8 tor_adpcm_active;
static u8 tor_adpcm_packed;
static u8 tor_adpcm_symbols_left;
static u8 tor_adpcm_accumulator;
static u8 tor_adpcm_slope;
static u8 tor_adpcm_up_count;
static u8 tor_adpcm_down_count;
static u8 tor_adpcm_neutral_count;

/*
 * Menu effects are deliberately a small, fixed 2-bit voice. Their encoded
 * bytes live in SPI RAM, so only decoder state consumes internal SRAM.
 */
static u32 tor_sfx_pos;
static u16 tor_sfx_bytes_left;
static u8 tor_sfx_volume;
static u8 tor_sfx_active;
static u8 tor_sfx_packed;
static u8 tor_sfx_symbols_left;
static u8 tor_sfx_accumulator;
static u8 tor_sfx_slope;
static u8 tor_sfx_up_count;
static u8 tor_sfx_down_count;
static u8 tor_sfx_neutral_count;

static void TorAdpcmResetDecoder(void){
	tor_adpcm_pos = tor_adpcm_start;
	tor_adpcm_bytes_left = tor_adpcm_length;
	tor_adpcm_packed = 0;
	tor_adpcm_symbols_left = 0;
	tor_adpcm_accumulator = 0x80;
	tor_adpcm_slope = 2;
	tor_adpcm_up_count = 0;
	tor_adpcm_down_count = 0;
	tor_adpcm_neutral_count = 0;
}

void TorAdpcmStart(u32 start, u32 length, u8 volume, u8 loop){
	tor_adpcm_active = 0;
	if(!length)
		return;

	tor_adpcm_start = start;
	tor_adpcm_length = length;
	tor_adpcm_volume = volume;
	tor_adpcm_loop = loop;
	TorAdpcmResetDecoder();
	tor_adpcm_active = 1;
}

void TorAdpcmStop(void){
	tor_adpcm_active = 0;
	tor_sfx_active = 0;
}

u8 TorAdpcmIsPlaying(void){
	return tor_adpcm_active;
}

u8 TorAdpcmSfxIsPlaying(void){
	return tor_sfx_active;
}

void TorAdpcmSfxStop(void){
	tor_sfx_active = 0;
}

void TorAdpcmSfxStart(u32 start, u16 length, u8 volume){
	tor_sfx_pos = start;
	tor_sfx_bytes_left = length;
	tor_sfx_volume = volume;
	tor_sfx_packed = 0;
	tor_sfx_symbols_left = 0;
	tor_sfx_accumulator = 0x80;
	tor_sfx_slope = 2;
	tor_sfx_up_count = 0;
	tor_sfx_down_count = 0;
	tor_sfx_neutral_count = 0;
	tor_sfx_active = (length != 0);
}

static u8 TorAdpcmDecode2Bit(u8 code){
	if(code & 2){
		tor_adpcm_accumulator += tor_adpcm_slope;
		tor_adpcm_up_count++;
		tor_adpcm_down_count = 0;
	}else{
		tor_adpcm_accumulator -= tor_adpcm_slope;
		tor_adpcm_down_count++;
		tor_adpcm_up_count = 0;
	}

	if(code & 1){
		tor_adpcm_accumulator += tor_adpcm_slope/2;
		tor_adpcm_up_count++;
		tor_adpcm_down_count = 0;
	}else{
		tor_adpcm_accumulator -= tor_adpcm_slope/2;
		tor_adpcm_down_count++;
		tor_adpcm_up_count = 0;
	}

	if(++tor_adpcm_neutral_count == 4){
		tor_adpcm_up_count = 0;
		tor_adpcm_down_count = 0;
		tor_adpcm_neutral_count = 0;
		if(tor_adpcm_slope > 2)
			tor_adpcm_slope--;
	}
	if(tor_adpcm_up_count == 2 || tor_adpcm_down_count == 2){
		tor_adpcm_up_count = 0;
		tor_adpcm_down_count = 0;
		tor_adpcm_neutral_count = 0;
		if(tor_adpcm_slope < 16)
			tor_adpcm_slope++;
	}
	return tor_adpcm_accumulator;
}

static u8 TorAdpcmDecodeSfx(u8 code){
	if(code & 2){
		tor_sfx_accumulator += tor_sfx_slope;
		tor_sfx_up_count++;
		tor_sfx_down_count = 0;
	}else{
		tor_sfx_accumulator -= tor_sfx_slope;
		tor_sfx_down_count++;
		tor_sfx_up_count = 0;
	}

	if(code & 1){
		tor_sfx_accumulator += tor_sfx_slope/2;
		tor_sfx_up_count++;
		tor_sfx_down_count = 0;
	}else{
		tor_sfx_accumulator -= tor_sfx_slope/2;
		tor_sfx_down_count++;
		tor_sfx_up_count = 0;
	}

	if(++tor_sfx_neutral_count == 4){
		tor_sfx_up_count = 0;
		tor_sfx_down_count = 0;
		tor_sfx_neutral_count = 0;
		if(tor_sfx_slope > 2)
			tor_sfx_slope--;
	}
	if(tor_sfx_up_count == 2 || tor_sfx_down_count == 2){
		tor_sfx_up_count = 0;
		tor_sfx_down_count = 0;
		tor_sfx_neutral_count = 0;
		if(tor_sfx_slope < 16)
			tor_sfx_slope++;
	}
	return tor_sfx_accumulator;
}

void TorAdpcmMixInactiveBank(void){
	u16 mix_pos;
	u8 spi_open = 0;

	/*
	 * Snapshot the per-frame ISR-owned selector once. If bank 1 is active,
	 * write bank 0; if bank 0 is active, write bank 1. Never re-read it
	 * partway through this fill because a frame boundary could redirect the
	 * remaining samples into the other bank.
	 */
	u8 active_bank = tor_active_mix_bank;
	mix_pos = active_bank ? 0 : MIX_BANK_SIZE;

	/*
	 * The EX mixer has no MIDI channels to seed a fresh bank. Clear the bank
	 * here so decoded samples never accumulate across frames.
	 */
	for(u16 i=0; i<MIX_BANK_SIZE; i++)
		mix_buf[mix_pos+i] = 128;

	if(tor_adpcm_active){
		SpiRamSeqReadStart((u8)(tor_adpcm_pos >> 16),
		                   (u16)(tor_adpcm_pos & 0xffff));
		spi_open = 1;
	}

	for(u16 i=0; i<MIX_BANK_SIZE; i++){
		if(!tor_adpcm_active)
			break;

		if(!tor_adpcm_symbols_left){
			if(!tor_adpcm_bytes_left){
				SpiRamSeqReadEnd();
				spi_open = 0;
				if(!tor_adpcm_loop){
					tor_adpcm_active = 0;
					break;
				}
				TorAdpcmResetDecoder();
				SpiRamSeqReadStart((u8)(tor_adpcm_pos >> 16),
				                   (u16)(tor_adpcm_pos & 0xffff));
				spi_open = 1;
			}

			tor_adpcm_packed = SpiRamSeqReadU8();
			tor_adpcm_pos++;
			tor_adpcm_bytes_left--;
			tor_adpcm_symbols_left = 4;
		}

		u8 sample = TorAdpcmDecode2Bit(tor_adpcm_packed & 3);
		tor_adpcm_packed >>= 2;
		tor_adpcm_symbols_left--;

		s16 scaled = ((s16)((s16)sample-128)*(s16)tor_adpcm_volume) >> 8;
		s16 mixed = (s16)mix_buf[mix_pos+i] + scaled;
		if(mixed < 0)
			mixed = 0;
		else if(mixed > 255)
			mixed = 255;
		mix_buf[mix_pos+i] = (u8)mixed;
	}

	if(spi_open)
		SpiRamSeqReadEnd();

	if(!tor_sfx_active)
		return;

	SpiRamSeqReadStart((u8)(tor_sfx_pos >> 16),
	                   (u16)(tor_sfx_pos & 0xffff));
	spi_open = 1;
	for(u16 i=0; i<MIX_BANK_SIZE; i++){
		if(!tor_sfx_symbols_left){
			if(!tor_sfx_bytes_left){
				tor_sfx_active = 0;
				break;
			}
			tor_sfx_packed = SpiRamSeqReadU8();
			tor_sfx_pos++;
			tor_sfx_bytes_left--;
			tor_sfx_symbols_left = 4;
		}

		u8 sample = TorAdpcmDecodeSfx(tor_sfx_packed & 3);
		tor_sfx_packed >>= 2;
		tor_sfx_symbols_left--;

		s16 scaled =
			((s16)((s16)sample-128)*(s16)tor_sfx_volume) >> 8;
		s16 mixed = (s16)mix_buf[mix_pos+i] + scaled;
		if(mixed < 0)
			mixed = 0;
		else if(mixed > 255)
			mixed = 255;
		mix_buf[mix_pos+i] = (u8)mixed;
	}
	if(spi_open)
		SpiRamSeqReadEnd();
}
