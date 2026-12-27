#include <uzebox.h>
#include <avr/interrupt.h>
#include <bootlib.h>
#include <spiram.h>

#include "astro_ex_audio.h"

extern u8 ram_tiles[];
extern u8 astro_sound_enabled __asm__("sound_enabled");

/*
 * dconvert transform 6 packs four unsigned 8-bit source samples per byte.
 * prepare_ex_pcm.py first pads every source to an eight-sample boundary by
 * repeating its final sample.  Every compressed resource is therefore an
 * even number of bytes, which lets the HSync producer refill exactly two
 * packed bytes at a time with no one-byte terminal case.
 */
#define ASTRO_EX_INTRO_SOURCE_SAMPLES       60893UL
#define ASTRO_EX_TITLE_SOURCE_SAMPLES      458507UL
#define ASTRO_EX_GAME0_SOURCE_SAMPLES      424839UL
#define ASTRO_EX_GAME1_SOURCE_SAMPLES      495744UL
#define ASTRO_EX_SCORE_SOURCE_SAMPLES       13509UL
#define ASTRO_EX_MENU_CLICK_SOURCE_SAMPLES    645UL
#define ASTRO_EX_MENU_BLIP_SOURCE_SAMPLES    1876UL

#define ASTRO_EX_PAD8(n) (((n) + 7UL) & ~7UL)
#define ASTRO_EX_INTRO_PLAY_SAMPLES      ASTRO_EX_PAD8(ASTRO_EX_INTRO_SOURCE_SAMPLES)
#define ASTRO_EX_TITLE_PLAY_SAMPLES      ASTRO_EX_PAD8(ASTRO_EX_TITLE_SOURCE_SAMPLES)
#define ASTRO_EX_GAME0_PLAY_SAMPLES      ASTRO_EX_PAD8(ASTRO_EX_GAME0_SOURCE_SAMPLES)
#define ASTRO_EX_GAME1_PLAY_SAMPLES      ASTRO_EX_PAD8(ASTRO_EX_GAME1_SOURCE_SAMPLES)
#define ASTRO_EX_SCORE_PLAY_SAMPLES      ASTRO_EX_PAD8(ASTRO_EX_SCORE_SOURCE_SAMPLES)
#define ASTRO_EX_MENU_CLICK_PLAY_SAMPLES ASTRO_EX_PAD8(ASTRO_EX_MENU_CLICK_SOURCE_SAMPLES)
#define ASTRO_EX_MENU_BLIP_PLAY_SAMPLES  ASTRO_EX_PAD8(ASTRO_EX_MENU_BLIP_SOURCE_SAMPLES)

#define ASTRO_EX_INTRO_BYTES      (ASTRO_EX_INTRO_PLAY_SAMPLES      / 4UL)
#define ASTRO_EX_TITLE_BYTES      (ASTRO_EX_TITLE_PLAY_SAMPLES      / 4UL)
#define ASTRO_EX_GAME0_BYTES      (ASTRO_EX_GAME0_PLAY_SAMPLES      / 4UL)
#define ASTRO_EX_GAME1_BYTES      (ASTRO_EX_GAME1_PLAY_SAMPLES      / 4UL)
#define ASTRO_EX_SCORE_BYTES      (ASTRO_EX_SCORE_PLAY_SAMPLES      / 4UL)
#define ASTRO_EX_MENU_CLICK_BYTES (ASTRO_EX_MENU_CLICK_PLAY_SAMPLES / 4UL)
#define ASTRO_EX_MENU_BLIP_BYTES  (ASTRO_EX_MENU_BLIP_PLAY_SAMPLES  / 4UL)

#define ASTRO_EX_RESOURCE_INTRO      0
#define ASTRO_EX_RESOURCE_TITLE      1
#define ASTRO_EX_RESOURCE_GAME0      2
#define ASTRO_EX_RESOURCE_GAME1      3
#define ASTRO_EX_RESOURCE_SCORE      4
#define ASTRO_EX_RESOURCE_MENU_CLICK 5
#define ASTRO_EX_RESOURCE_MENU_BLIP  6
#define ASTRO_EX_RESOURCE_END        7
#define ASTRO_EX_RESOURCE_COUNT      8

#define ASTRO_EX_MUSIC_NONE  0
#define ASTRO_EX_MUSIC_INTRO 1
#define ASTRO_EX_MUSIC_TITLE 2
#define ASTRO_EX_MUSIC_GAME0 3
#define ASTRO_EX_MUSIC_GAME1 4

/*
 * The four long-form streams are mutually exclusive and share 0x00000..0x1EFFF.
 * The resident resources use the padded/even packed lengths too.  With the
 * current assets they end at 0x1FFA9, leaving 86 bytes at the top of 128 KiB.
 */
#define ASTRO_EX_MUSIC_ADDR      0x00000UL
#define ASTRO_EX_SCORE_ADDR      0x1F000UL
#define ASTRO_EX_MENU_CLICK_ADDR (ASTRO_EX_SCORE_ADDR + ASTRO_EX_SCORE_BYTES)
#define ASTRO_EX_MENU_BLIP_ADDR  (ASTRO_EX_MENU_CLICK_ADDR + ASTRO_EX_MENU_CLICK_BYTES)
#define ASTRO_EX_RESIDENT_END    (ASTRO_EX_MENU_BLIP_ADDR + ASTRO_EX_MENU_BLIP_BYTES)
#define ASTRO_EX_SPIRAM_BYTES    0x20000UL

#if (ASTRO_EX_MUSIC_ADDR + ASTRO_EX_INTRO_BYTES) > ASTRO_EX_SCORE_ADDR
#error intro.raw does not fit in the EX music slot
#endif
#if (ASTRO_EX_MUSIC_ADDR + ASTRO_EX_TITLE_BYTES) > ASTRO_EX_SCORE_ADDR
#error title.raw does not fit in the EX music slot
#endif
#if (ASTRO_EX_MUSIC_ADDR + ASTRO_EX_GAME0_BYTES) > ASTRO_EX_SCORE_ADDR
#error play0.raw does not fit in the EX music slot
#endif
#if (ASTRO_EX_MUSIC_ADDR + ASTRO_EX_GAME1_BYTES) > ASTRO_EX_SCORE_ADDR
#error play1.raw does not fit in the EX music slot
#endif
#if ASTRO_EX_RESIDENT_END > ASTRO_EX_SPIRAM_BYTES
#error resident score/menu samples do not fit in 128 KiB SPI RAM
#endif

/*
 * Scanline mixer interface.
 *
 * There is deliberately no 524-byte mix_buf[].  GPIOR0/GPIOR1 contain the
 * packed byte currently being decoded and GPIOR2 is the eight-HSync refill
 * phase. SRAM queues exactly four packed bytes total: two for music and two
 * for SFX. Music starts on scheduler phase 4 with one current byte plus one
 * queued byte; the first phase-0/1/2 refill therefore arrives exactly when
 * the queue reaches zero, and all later refills stay two-byte aligned.
 */
volatile u8 spiram_adpcm_music_fifo[2];
volatile u8 spiram_adpcm_music_fifo_valid;
volatile u8 spiram_adpcm_music_pair_terminal;
volatile u8 spiram_adpcm_music_current_end;
volatile u8 spiram_adpcm_music_loop_reset_pending;
volatile u8 spiram_adpcm_music_active;
volatile u8 spiram_adpcm_music_loop;
volatile u8 spiram_adpcm_music_volume;
volatile u8 spiram_adpcm_music_accumulator;
volatile u8 spiram_adpcm_music_adpcm_state;
volatile u32 spiram_adpcm_music_refill_pos;
volatile u16 spiram_adpcm_music_refill_pairs;
volatile u32 spiram_adpcm_music_stream_start;
volatile u16 spiram_adpcm_music_total_pairs;

volatile u8 spiram_adpcm_sfx_fifo[2];
volatile u8 spiram_adpcm_sfx_fifo_valid;
volatile u8 spiram_adpcm_sfx_pair_terminal;
volatile u8 spiram_adpcm_sfx_current_end;
volatile u8 spiram_adpcm_sfx_active;
volatile u8 spiram_adpcm_sfx_pending;
volatile u8 spiram_adpcm_sfx_volume;
volatile u8 spiram_adpcm_sfx_pending_volume;
volatile u8 spiram_adpcm_sfx_accumulator;
volatile u8 spiram_adpcm_sfx_adpcm_state;
volatile u32 spiram_adpcm_sfx_refill_pos;
volatile u16 spiram_adpcm_sfx_refill_pairs;

volatile u8 spiram_adpcm_spi_enabled;
volatile u8 spiram_adpcm_spi_transaction_open;
volatile u8 spiram_adpcm_spi_fetch_valid;
volatile u16 spiram_adpcm_music_underruns;
volatile u16 spiram_adpcm_sfx_underruns;

static sdc_struct_t ex_sd;
static u32 ex_file_cluster;
static u16 ex_resource_sector[ASTRO_EX_RESOURCE_COUNT];
static u8 ex_ready;
static u8 ex_music_loaded;
static u32 ex_music_source_bytes;
/* First packed pair of each resident SFX.  Keeping these six bytes in SRAM
 * makes foreground SFX starts completely SPI-free, so they cannot interrupt
 * a just-in-time music seek/read transaction. */
static u8 ex_score_first_pair[2];
static u8 ex_menu_click_first_pair[2];
static u8 ex_menu_blip_first_pair[2];

static void AstroExPauseScanlineSpi(void){
	u8 sreg = SREG;
	cli();
	spiram_adpcm_spi_enabled = 0;
	/* A seek phase can leave CS asserted until the following read phase. */
	SpiRamSeqReadEnd();
	spiram_adpcm_spi_transaction_open = 0;
	spiram_adpcm_spi_fetch_valid = 0;
	SREG = sreg;
}

static void AstroExResumeScanlineSpi(void){
	u8 sreg = SREG;
	cli();
	spiram_adpcm_spi_transaction_open = 0;
	spiram_adpcm_spi_enabled = 1;
	SREG = sreg;
}

static void AstroExResetMixerState(void){
	AstroExPauseScanlineSpi();

	spiram_adpcm_music_fifo[0] = spiram_adpcm_music_fifo[1] = 0;
	spiram_adpcm_music_fifo_valid = 0;
	spiram_adpcm_music_pair_terminal = 0;
	spiram_adpcm_music_current_end = 0;
	spiram_adpcm_music_loop_reset_pending = 0;
	spiram_adpcm_music_active = 0;
	spiram_adpcm_music_loop = 0;
	spiram_adpcm_music_volume = 0;
	GPIOR0 = 0;
	spiram_adpcm_music_accumulator = 0x80;
	spiram_adpcm_music_adpcm_state = 0;
	spiram_adpcm_music_refill_pos = 0;
	spiram_adpcm_music_refill_pairs = 0;
	spiram_adpcm_music_stream_start = 0;
	spiram_adpcm_music_total_pairs = 0;

	spiram_adpcm_sfx_fifo[0] = spiram_adpcm_sfx_fifo[1] = 0;
	spiram_adpcm_sfx_fifo_valid = 0;
	spiram_adpcm_sfx_pair_terminal = 0;
	spiram_adpcm_sfx_current_end = 0;
	spiram_adpcm_sfx_active = 0;
	spiram_adpcm_sfx_pending = 0;
	spiram_adpcm_sfx_volume = 0;
	spiram_adpcm_sfx_pending_volume = 0;
	GPIOR1 = 0;
	spiram_adpcm_sfx_accumulator = 0x80;
	spiram_adpcm_sfx_adpcm_state = 0;
	spiram_adpcm_sfx_refill_pos = 0;
	spiram_adpcm_sfx_refill_pairs = 0;

	GPIOR2 = 0;
	OCR2A = 128;
	spiram_adpcm_spi_transaction_open = 0;
	spiram_adpcm_spi_fetch_valid = 0;
	spiram_adpcm_music_underruns = 0;
	spiram_adpcm_sfx_underruns = 0;
	astro_sound_enabled = 1;
}

static u16 AstroExDirectoryU16(u8 entry){
	u16 off = (u16)entry * 4U;
	return (u16)ram_tiles[off] | ((u16)ram_tiles[off+1U] << 8);
}

static u8 AstroExReadDirectory(void){
	for(u8 i=0; i<ASTRO_EX_RESOURCE_COUNT; i++){
		u16 off = (u16)i * 4U;
		if(ram_tiles[off+2U] || ram_tiles[off+3U])
			return 0;
		ex_resource_sector[i] = AstroExDirectoryU16(i);
	}
	if(!ex_resource_sector[0])
		return 0;
	for(u8 i=0; i<ASTRO_EX_RESOURCE_COUNT-1U; i++){
		if(ex_resource_sector[i] >= ex_resource_sector[i+1U])
			return 0;
	}
	return 1;
}

static u8 AstroExResourceFits(u8 resource, u32 bytes){
	if(resource >= ASTRO_EX_RESOURCE_END)
		return 0;
	return bytes <= (u32)(ex_resource_sector[resource+1U]-
	                     ex_resource_sector[resource])*512UL;
}

static u8 AstroExSelectFileSector(u16 sector){
	FS_Select_Cluster(&ex_sd,ex_file_cluster);
	for(u16 i=0; i<sector; i++){
		if(FS_Next_Sector(&ex_sd))
			return 0;
	}
	return 1;
}

/* Transition-only SD -> SPI-RAM copy. ram_tiles is bootlib's sector buffer. */
static u8 AstroExCopyResourceToSpi(u16 first_sector, u32 bytes, u32 dst){
	if(!bytes || dst+bytes > ASTRO_EX_SPIRAM_BYTES)
		return 0;
	if(!AstroExSelectFileSector(first_sector))
		return 0;

	while(bytes){
		if(FS_Read_Sector(&ex_sd))
			return 0;

		u16 chunk = (bytes > 512UL) ? 512U : (u16)bytes;
		SpiRamSeqWriteStart((u8)(dst >> 16),(u16)(dst & 0xffff));
		for(u16 i=0; i<chunk; i++)
			SpiRamSeqWriteU8(ram_tiles[i]);
		SpiRamSeqWriteEnd();

		dst += chunk;
		bytes -= chunk;
		if(bytes && FS_Next_Sector(&ex_sd))
			return 0;
	}
	return 1;
}

static u8 AstroExPrefillMusic(void){
	u32 bytes = ex_music_source_bytes;
	if(bytes < 2UL || (bytes & 1UL))
		return 0;

	SpiRamSeqReadStart((u8)(ASTRO_EX_MUSIC_ADDR >> 16),
	                   (u16)(ASTRO_EX_MUSIC_ADDR & 0xffff));
	GPIOR0 = SpiRamSeqReadU8();
	spiram_adpcm_music_fifo[0] = SpiRamSeqReadU8();
	SpiRamSeqReadEnd();

	/* Initial byte 1 lives in slot 1 because the track starts on phase 4 and
	 * phase 7 consumes slot 1. Normal refills then provide slots 0+1. */
	spiram_adpcm_music_fifo[1] = spiram_adpcm_music_fifo[0];
	spiram_adpcm_music_fifo[0] = 0;
	spiram_adpcm_music_fifo_valid = 2U;
	spiram_adpcm_music_pair_terminal = (bytes == 2UL) ? 1U : 0U;
	spiram_adpcm_music_current_end = 0;
	spiram_adpcm_music_refill_pos = ASTRO_EX_MUSIC_ADDR + 2UL;
	spiram_adpcm_music_refill_pairs = (u16)((bytes - 2UL) >> 1);
	spiram_adpcm_music_stream_start = ASTRO_EX_MUSIC_ADDR;
	spiram_adpcm_music_total_pairs = (u16)(bytes >> 1);
	return 1;
}

static u8 AstroExPrefillSfx(u32 addr, u32 bytes, const u8 *first_pair){
	if(bytes < 2UL || (bytes & 1UL) || first_pair == 0)
		return 0;

	/* No SPI transaction here.  The pair was cached while audio SPI was
	 * stopped during AstroExAudioInit(). */
	spiram_adpcm_sfx_fifo[0] = first_pair[0];
	spiram_adpcm_sfx_fifo[1] = first_pair[1];
	spiram_adpcm_sfx_fifo_valid = 3U;
	spiram_adpcm_sfx_pair_terminal = (bytes == 2UL) ? 1U : 0U;
	spiram_adpcm_sfx_current_end = 0;
	spiram_adpcm_sfx_refill_pos = addr + 2UL;
	spiram_adpcm_sfx_refill_pairs = (u16)((bytes - 2UL) >> 1);
	return 1;
}

static void AstroExCacheResidentPair(u32 addr, u8 *first_pair){
	SpiRamSeqReadStart((u8)(addr >> 16),(u16)(addr & 0xffff));
	first_pair[0] = SpiRamSeqReadU8();
	first_pair[1] = SpiRamSeqReadU8();
	SpiRamSeqReadEnd();
}

static void AstroExResetMusicDecoder(void){
	spiram_adpcm_music_fifo[0] = spiram_adpcm_music_fifo[1] = 0;
	spiram_adpcm_music_fifo_valid = 0;
	spiram_adpcm_music_pair_terminal = 0;
	spiram_adpcm_music_current_end = 0;
	spiram_adpcm_music_loop_reset_pending = 0;
	GPIOR0 = 0;
	spiram_adpcm_music_accumulator = 0x80;
	spiram_adpcm_music_adpcm_state = 0;
	spiram_adpcm_music_refill_pos = ASTRO_EX_MUSIC_ADDR;
	spiram_adpcm_music_refill_pairs = 0;
	spiram_adpcm_music_stream_start = ASTRO_EX_MUSIC_ADDR;
	spiram_adpcm_music_total_pairs = 0;
}

static void AstroExResetSfxDecoder(void){
	spiram_adpcm_sfx_fifo[0] = spiram_adpcm_sfx_fifo[1] = 0;
	spiram_adpcm_sfx_fifo_valid = 0;
	spiram_adpcm_sfx_pair_terminal = 0;
	spiram_adpcm_sfx_current_end = 0;
	GPIOR1 = 0;
	spiram_adpcm_sfx_accumulator = 0x80;
	spiram_adpcm_sfx_adpcm_state = 0;
	spiram_adpcm_sfx_refill_pos = 0;
	spiram_adpcm_sfx_refill_pairs = 0;
}

static u8 AstroExLoadMusic(u8 which){
	u16 sector;
	u32 bytes;

	if(ex_music_loaded == which)
		return 1;

	switch(which){
		case ASTRO_EX_MUSIC_INTRO:
			sector = ex_resource_sector[ASTRO_EX_RESOURCE_INTRO];
			bytes = ASTRO_EX_INTRO_BYTES;
			break;
		case ASTRO_EX_MUSIC_TITLE:
			sector = ex_resource_sector[ASTRO_EX_RESOURCE_TITLE];
			bytes = ASTRO_EX_TITLE_BYTES;
			break;
		case ASTRO_EX_MUSIC_GAME0:
			sector = ex_resource_sector[ASTRO_EX_RESOURCE_GAME0];
			bytes = ASTRO_EX_GAME0_BYTES;
			break;
		case ASTRO_EX_MUSIC_GAME1:
			sector = ex_resource_sector[ASTRO_EX_RESOURCE_GAME1];
			bytes = ASTRO_EX_GAME1_BYTES;
			break;
		default:
			return 0;
	}

	/* SD and SPI RAM share the hardware SPI bus.  Stop the scanline producer
	 * before replacing the shared long-form slot. */
	AstroExPauseScanlineSpi();
	spiram_adpcm_music_active = 0;
	spiram_adpcm_sfx_active = 0;
	spiram_adpcm_sfx_pending = 0;
	spiram_adpcm_music_volume = 0;
	spiram_adpcm_sfx_volume = 0;
	GPIOR0 = 0;
	GPIOR1 = 0;
	OCR2A = 128;
	if(!AstroExCopyResourceToSpi(sector,bytes,ASTRO_EX_MUSIC_ADDR)){
		ex_music_loaded = ASTRO_EX_MUSIC_NONE;
		AstroExResumeScanlineSpi();
		return 0;
	}
	ex_music_source_bytes = bytes;
	ex_music_loaded = which;
	AstroExResetMusicDecoder();
	return 1;
}

static void AstroExStartMusicCommon(u8 which, u8 loop){
	if(!ex_ready || !AstroExLoadMusic(which))
		return;
	AstroExPauseScanlineSpi();
	AstroExResetMusicDecoder();
	spiram_adpcm_music_volume = 192;
	spiram_adpcm_music_loop = loop;
	if(!AstroExPrefillMusic()){
		spiram_adpcm_music_volume = 0;
		AstroExResumeScanlineSpi();
		return;
	}
	/* Begin on phase 4. The first current byte then occupies phases 4..7;
	 * its one queued successor occupies phases 0..3 while phases 0..2 fetch
	 * the first normal two-byte refill pair. */
	GPIOR2 = 4;
	spiram_adpcm_music_active = 1;
	AstroExResumeScanlineSpi();
}

static void AstroExStartResidentSfx(u32 addr, u32 bytes,
                                    const u8 *first_pair, u8 volume){
	if(!ex_ready)
		return;

	/* Publish pending last.  Until then the ISR either finishes at most one
	 * sample of the old cue or sees the SFX voice inactive; it never observes
	 * a half-built new decoder state.  Most importantly, this path never
	 * touches SPDR/CS and therefore cannot disturb the music producer. */
	spiram_adpcm_sfx_pending = 0;
	spiram_adpcm_sfx_active = 0;
	spiram_adpcm_sfx_volume = 0;
	AstroExResetSfxDecoder();
	if(!AstroExPrefillSfx(addr,bytes,first_pair))
		return;
	spiram_adpcm_sfx_pending_volume = volume;
	/* The assembly mixer only activates a new SFX on scheduler phase 7.
	 * That makes the two-byte SFX queue line up with its phase-4/5/6 refill. */
	spiram_adpcm_sfx_pending = 1;
}

u8 AstroExAudioInit(void){
	ex_ready = 0;
	ex_music_loaded = ASTRO_EX_MUSIC_NONE;
	ex_music_source_bytes = 0;
	AstroExResetMixerState();

	/* SD must be initialized before SPI RAM so the card is left deselected. */
	ex_sd.bufp = &ram_tiles[0];
	if(FS_Init(&ex_sd) != 0U)
		return 0;
	if(!SpiRamInit())
		return 0;

	ex_file_cluster = FS_Find(&ex_sd,
		((u16)'A'<<8) | (u16)'S',
		((u16)'T'<<8) | (u16)'R',
		((u16)'O'<<8) | (u16)'E',
		((u16)'X'<<8) | (u16)' ',
		((u16)'D'<<8) | (u16)'A',
		((u16)'T'<<8) | 0U);
	if(!ex_file_cluster)
		return 0;

	FS_Select_Cluster(&ex_sd,ex_file_cluster);
	if(FS_Read_Sector(&ex_sd) || !AstroExReadDirectory())
		return 0;

	if(!AstroExResourceFits(ASTRO_EX_RESOURCE_INTRO,ASTRO_EX_INTRO_BYTES) ||
	   !AstroExResourceFits(ASTRO_EX_RESOURCE_TITLE,ASTRO_EX_TITLE_BYTES) ||
	   !AstroExResourceFits(ASTRO_EX_RESOURCE_GAME0,ASTRO_EX_GAME0_BYTES) ||
	   !AstroExResourceFits(ASTRO_EX_RESOURCE_GAME1,ASTRO_EX_GAME1_BYTES) ||
	   !AstroExResourceFits(ASTRO_EX_RESOURCE_SCORE,ASTRO_EX_SCORE_BYTES) ||
	   !AstroExResourceFits(ASTRO_EX_RESOURCE_MENU_CLICK,ASTRO_EX_MENU_CLICK_BYTES) ||
	   !AstroExResourceFits(ASTRO_EX_RESOURCE_MENU_BLIP,ASTRO_EX_MENU_BLIP_BYTES))
		return 0;

	/* Keep score and TOR menu cues resident across every music-slot swap. */
	if(!AstroExCopyResourceToSpi(ex_resource_sector[ASTRO_EX_RESOURCE_SCORE],
		ASTRO_EX_SCORE_BYTES,ASTRO_EX_SCORE_ADDR))
		return 0;
	if(!AstroExCopyResourceToSpi(ex_resource_sector[ASTRO_EX_RESOURCE_MENU_CLICK],
		ASTRO_EX_MENU_CLICK_BYTES,ASTRO_EX_MENU_CLICK_ADDR))
		return 0;
	if(!AstroExCopyResourceToSpi(ex_resource_sector[ASTRO_EX_RESOURCE_MENU_BLIP],
		ASTRO_EX_MENU_BLIP_BYTES,ASTRO_EX_MENU_BLIP_ADDR))
		return 0;

	/* The scanline producer is still stopped here.  Cache the initial pair of
	 * every resident cue once so runtime SFX triggers never seize the SPI bus. */
	AstroExCacheResidentPair(ASTRO_EX_SCORE_ADDR,ex_score_first_pair);
	AstroExCacheResidentPair(ASTRO_EX_MENU_CLICK_ADDR,ex_menu_click_first_pair);
	AstroExCacheResidentPair(ASTRO_EX_MENU_BLIP_ADDR,ex_menu_blip_first_pair);

	/* Cold boot loads the TOR intro cue first. Title replaces it after the logo. */
	if(!AstroExLoadMusic(ASTRO_EX_MUSIC_INTRO))
		return 0;

	AstroExResetSfxDecoder();
	ex_ready = 1;
	AstroExResumeScanlineSpi();
	return 1;
}

void AstroExStartIntro(void){
	AstroExStartMusicCommon(ASTRO_EX_MUSIC_INTRO,0);
}

void AstroExStartTitle(void){
	AstroExStartMusicCommon(ASTRO_EX_MUSIC_TITLE,1);
}

void AstroExStartGame(u8 track){
	AstroExStartMusicCommon(track ? ASTRO_EX_MUSIC_GAME1 : ASTRO_EX_MUSIC_GAME0,1);
}

void AstroExStopMusic(void){
	AstroExPauseScanlineSpi();
	spiram_adpcm_music_active = 0;
	spiram_adpcm_music_volume = 0;
	spiram_adpcm_music_fifo_valid = 0;
	spiram_adpcm_music_pair_terminal = 0;
	spiram_adpcm_music_loop_reset_pending = 0;
	spiram_adpcm_music_refill_pairs = 0;
	GPIOR0 = 0;
	AstroExResumeScanlineSpi();
}

void AstroExStopAll(void){
	AstroExPauseScanlineSpi();
	spiram_adpcm_music_active = 0;
	spiram_adpcm_sfx_active = 0;
	spiram_adpcm_sfx_pending = 0;
	spiram_adpcm_music_volume = 0;
	spiram_adpcm_sfx_volume = 0;
	spiram_adpcm_music_fifo_valid = 0;
	spiram_adpcm_sfx_fifo_valid = 0;
	spiram_adpcm_music_pair_terminal = 0;
	spiram_adpcm_sfx_pair_terminal = 0;
	spiram_adpcm_music_loop_reset_pending = 0;
	spiram_adpcm_music_refill_pairs = 0;
	spiram_adpcm_sfx_refill_pairs = 0;
	spiram_adpcm_sfx_pending_volume = 0;
	GPIOR0 = 0;
	GPIOR1 = 0;
	OCR2A = 128;
	AstroExResumeScanlineSpi();
}

void AstroExPlayScore(u8 volume){
	AstroExStartResidentSfx(ASTRO_EX_SCORE_ADDR,
		ASTRO_EX_SCORE_BYTES,ex_score_first_pair,volume);
}

void AstroExPlayMenuClick(u8 volume){
	AstroExStartResidentSfx(ASTRO_EX_MENU_CLICK_ADDR,
		ASTRO_EX_MENU_CLICK_BYTES,ex_menu_click_first_pair,volume);
}

void AstroExPlayMenuBlip(u8 volume){
	AstroExStartResidentSfx(ASTRO_EX_MENU_BLIP_ADDR,
		ASTRO_EX_MENU_BLIP_BYTES,ex_menu_blip_first_pair,volume);
}

void AstroExSetMusicVolume(u8 volume){
	spiram_adpcm_music_volume = volume;
}

u8 AstroExAudioReady(void){
	return ex_ready;
}
