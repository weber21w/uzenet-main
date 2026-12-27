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

typedef struct {
	u32 start;
	u32 pos;
	u32 length;
	u32 bytes_left;
	u8 volume;
	u8 loop;
	u8 active;
	u8 packed;
	u8 symbols_left;
	u8 accumulator;
	u8 slope;
	u8 up_count;
	u8 down_count;
	u8 neutral_count;
} TorAdpcmVoice;

static TorAdpcmVoice tor_music_voice;
static TorAdpcmVoice tor_sfx_voice;

static void __attribute__((noinline)) TorAdpcmResetVoice(TorAdpcmVoice *v){
	v->pos = v->start;
	v->bytes_left = v->length;
	v->packed = 0;
	v->symbols_left = 0;
	v->accumulator = 0x80;
	v->slope = 2;
	v->up_count = 0;
	v->down_count = 0;
	v->neutral_count = 0;
}

static void __attribute__((noinline)) TorAdpcmStartVoice(TorAdpcmVoice *v, u32 start, u32 length,
                                                         u8 volume, u8 loop){
	v->active = 0;
	if(!length)
		return;
	v->start = start;
	v->length = length;
	v->volume = volume;
	v->loop = loop;
	TorAdpcmResetVoice(v);
	v->active = 1;
}

void TorAdpcmStart(u32 start, u32 length, u8 volume, u8 loop){
	TorAdpcmStartVoice(&tor_music_voice, start, length, volume, loop);
}

void TorAdpcmStop(void){
	tor_music_voice.active = 0;
	tor_sfx_voice.active = 0;
}

u8 TorAdpcmIsPlaying(void){
	return tor_music_voice.active;
}

u8 TorAdpcmSfxIsPlaying(void){
	return tor_sfx_voice.active;
}

void TorAdpcmSfxStop(void){
	tor_sfx_voice.active = 0;
}

void TorAdpcmSfxStart(u32 start, u16 length, u8 volume){
	TorAdpcmStartVoice(&tor_sfx_voice, start, (u32)length, volume, 0);
}

static u8 __attribute__((noinline)) TorAdpcmDecode2Bit(TorAdpcmVoice *v, u8 code){
	if(code & 2){
		v->accumulator += v->slope;
		v->up_count++;
		v->down_count = 0;
	}else{
		v->accumulator -= v->slope;
		v->down_count++;
		v->up_count = 0;
	}

	if(code & 1){
		v->accumulator += v->slope >> 1;
		v->up_count++;
		v->down_count = 0;
	}else{
		v->accumulator -= v->slope >> 1;
		v->down_count++;
		v->up_count = 0;
	}

	if(++v->neutral_count == 4){
		v->up_count = 0;
		v->down_count = 0;
		v->neutral_count = 0;
		if(v->slope > 2)
			v->slope--;
	}
	if(v->up_count == 2 || v->down_count == 2){
		v->up_count = 0;
		v->down_count = 0;
		v->neutral_count = 0;
		if(v->slope < 16)
			v->slope++;
	}
	return v->accumulator;
}

static void __attribute__((noinline)) TorAdpcmMixVoice(TorAdpcmVoice *v, u16 mix_pos){
	if(!v->active)
		return;

	SpiRamSeqReadStart((u8)(v->pos >> 16), (u16)(v->pos & 0xffff));
	u8 spi_open = 1;

	for(u16 i = 0; i < MIX_BANK_SIZE; i++){
		if(!v->symbols_left){
			if(!v->bytes_left){
				SpiRamSeqReadEnd();
				spi_open = 0;
				if(!v->loop){
					v->active = 0;
					break;
				}
				TorAdpcmResetVoice(v);
				SpiRamSeqReadStart((u8)(v->pos >> 16),
				                   (u16)(v->pos & 0xffff));
				spi_open = 1;
			}

			v->packed = SpiRamSeqReadU8();
			v->pos++;
			v->bytes_left--;
			v->symbols_left = 4;
		}

		u8 sample = TorAdpcmDecode2Bit(v, v->packed & 3);
		v->packed >>= 2;
		v->symbols_left--;

		s16 scaled = ((s16)((s16)sample - 128) * (s16)v->volume) >> 8;
		s16 mixed = (s16)mix_buf[mix_pos + i] + scaled;
		if(mixed < 0)
			mixed = 0;
		else if(mixed > 255)
			mixed = 255;
		mix_buf[mix_pos + i] = (u8)mixed;
	}

	if(spi_open)
		SpiRamSeqReadEnd();
}

void TorAdpcmMixInactiveBank(void){
	/*
	 * Snapshot the per-frame ISR-owned selector once. If bank 1 is active,
	 * write bank 0; if bank 0 is active, write bank 1. Never re-read it
	 * partway through this fill because a frame boundary could redirect the
	 * remaining samples into the other bank.
	 */
	u16 mix_pos = tor_active_mix_bank ? 0 : MIX_BANK_SIZE;

	/*
	 * The EX mixer has no MIDI channels to seed a fresh bank. Clear the bank
	 * here so decoded samples never accumulate across frames.
	 */
	for(u16 i = 0; i < MIX_BANK_SIZE; i++)
		mix_buf[mix_pos + i] = 128;

	TorAdpcmMixVoice(&tor_music_voice, mix_pos);
	TorAdpcmMixVoice(&tor_sfx_voice, mix_pos);
}
