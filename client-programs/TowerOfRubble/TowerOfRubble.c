#include <string.h>
#include "TowerOfRubble.h"
#if TOR_BUILD_EX
#include <avr/interrupt.h>
#endif
#if TOR_BUILD_EX
#include "adpcmMixer/spiram_adpcm.h"
#include "mode3Ex/tor_spiram_restore.h"
#else
#include "data/inc/music-compressed.inc"
#endif

#if TOR_BUILD_EX
extern u8 tor_mix_buf[] __asm__("mix_buf");
extern u16 tor_mix_pos __asm__("mix_pos");
extern volatile u8 tor_mix_bank __asm__("mix_bank");
extern u8 tor_sound_enabled __asm__("sound_enabled");

static void TorPlayMenuSfx(u8 patch, u8 volume){
	if(patch == TOR_PATCH_MENU_ADJUST){
		TorAdpcmSfxStart(
			TOR_SPI_SFX_CLICK_ADDR,
			TOR_ADPCM_MENU_CLICK_BYTES,
			volume
		);
	}else{
		TorAdpcmSfxStart(
			TOR_SPI_SFX_BLIP_ADDR,
			TOR_ADPCM_MENU_BLIP_BYTES,
			volume
		);
	}
}

#define TorTriggerFx(patch,volume,retrigger) \
	do{ \
		(void)(retrigger); \
		TorPlayMenuSfx((patch),(volume)); \
	}while(0)

static void __attribute__((noinline)) TorCustomMixerSilence(void){
	memset(tor_mix_buf, 128, MIX_BUF_SIZE);
}

/* Stop both ADPCM voices, retire one inactive bank as silence, then clear the
 * full ring. This prevents the last two filled banks from repeating during
 * blocking SD/SPI copies or bootloader handoff. */
static void TorCustomMixerDisable(void){
	tor_sound_enabled = 0;
}

static void TorCustomMixerEnable(void){
	tor_sound_enabled = 1;
}

static void TorQuietExMixerNow(void){
	TorAdpcmStop();
	TorCustomMixerDisable();
	TorCustomMixerSilence();
	TorAdpcmMixInactiveBank();
	TorCustomMixerSilence();
}

static void TorCustomMixerInit(void){
	TorCustomMixerSilence();
	tor_mix_pos = (u16)tor_mix_buf;
	tor_mix_bank = 0;
	/* Keep the custom audio ISR disabled during the silent boot/logo fall.
	 * The EX ROM does not need audio until SD/SPI resources are loaded, and
	 * the hardware lock reported after Pass 64 happened before any ADPCM
	 * stream was active. */
	TorCustomMixerDisable();
}
#else
#define TorTriggerFx(patch,volume,retrigger) \
	TriggerFx((patch),(volume),(retrigger))
#endif


/* The original star_map[] was generated once and then stored as a raw VRAM
 * table.  Preserve its visible 30x24 star positions exactly with one bit per
 * cell (90 bytes), while deriving only the cosmetic 0..7 star variant from a
 * coordinate hash.  The moon occupied nine fixed cells in the original table.
 *
 * ground_map[] only supplied three cosmetic ground variants in the visible
 * 30x24 region, so those variants can be regenerated directly. */
static const u8 tor_star_mask[90] PROGMEM = {
	0x8B, 0x1C, 0xEA, 0x2A, 0xB2, 0x44, 0x5B, 0xC3, 0x65, 0x01, 0x00, 0x50, 0x6C, 0xCD, 0x20,
	0x22, 0x15, 0x01, 0x28, 0x43, 0x00, 0xC8, 0x48, 0xAC, 0x4A, 0x20, 0x80, 0x14, 0x84, 0xA4,
	0x7C, 0x70, 0xCB, 0x42, 0x30, 0x22, 0x84, 0x4E, 0x21, 0xA9, 0x08, 0x20, 0x16, 0x33, 0x4A,
	0x20, 0x82, 0x10, 0x21, 0x70, 0xA7, 0x54, 0xB1, 0x6A, 0x40, 0x00, 0xC8, 0x2C, 0x08, 0x76,
	0x44, 0x20, 0x4A, 0x01, 0x88, 0xC8, 0x82, 0x97, 0x12, 0x02, 0x02, 0x08, 0xE3, 0x4B, 0x49,
	0x4A, 0x55, 0x39, 0x09, 0x49, 0x09, 0x15, 0x35, 0x68, 0x40, 0xE2, 0x16, 0x25, 0x94, 0x2A,
};

static u8 TorBgHash(u16 off){
	u16 h=(u16)(off*25173U+13849U);
	h ^= h>>7;
	return (u8)(h^(h>>8));
}

static u8 __attribute__((noinline)) TorStarMapTile(u16 off){
	/* Exact moon cells from the original raw star_map[]. */
	if(off>=13U && off<=15U)
		return (u8)(0x7CU+off-13U);
	if(off>=43U && off<=45U)
		return (u8)(0x7FU+off-43U);
	if(off>=73U && off<=75U)
		return (u8)(0x82U+off-73U);

	if(!(pgm_read_byte(&tor_star_mask[off>>3]) & (1U<<(off&7U))))
		return 0x1FU;
	return (u8)(0x6CU+(TorBgHash(off)&7U));
}

static u8 __attribute__((noinline)) TorGroundMapTile(u16 off){
	/* Equal-ish selection of the original visible ground variants 0x8D..0x8F. */
	u8 h=TorBgHash(off);
	return (u8)(0x8DU+(((u16)h*3U)>>8));
}

typedef char TorSpritePoolSizeCheck[
	(MAX_SPRITES >= (MAX_PLAYERS+4)) ? 1 : -1
];

/*
 * The EX scanline mixer produces audio continuously in HSync. Mode 3 restore
 * records and UzeNet's spill queue are now internal-SRAM backed, so neither
 * foreground subsystem competes with audio for SPI RAM during gameplay.
 */
static void __attribute__((noinline)) TorWaitVsync(u8 frames){
	while(frames--){
#if TOR_BUILD_EX
		/* EX keeps Mode 3 restore records in SPI RAM. Process sprites while
		 * the foreground is stopped, render one frame, then restore VRAM and
		 * refill the inactive audio bank before returning to game code. */
		if(TorSpiRestoreIsReady())
			ProcessSprites();
#endif
		WaitVsync(1);
#if TOR_BUILD_EX
		if(TorSpiRestoreIsReady()){
			TorSpiRestoreBackground();
			TorAdpcmMixInactiveBank();
		}
#endif
	}
}

extern bool volatile fadeActive;

static void __attribute__((noinline)) TorFade(u8 in, u8 speed, bool blocking){
	if(in)
		FadeIn(speed,false);
	else
		FadeOut(speed,false);
	if(speed && blocking){
		while(fadeActive)
			TorWaitVsync(1);
	}
}

#define WaitVsync(frames) TorWaitVsync(frames)
#define FadeIn(speed,blocking) TorFade(1,(speed),(blocking))
#define FadeOut(speed,blocking) TorFade(0,(speed),(blocking))

static void __attribute__((noinline)) TorAnimWait(void){
	AnimateStars();
	WaitVsync(1);
}

static void __attribute__((noinline)) TorPrintTable(const char *p){
	for(;;){
		u8 x = pgm_read_byte(p++);
		if(x == 0xFFu)
			return;
		u8 y = pgm_read_byte(p++);
		TorPrint(x, y, p);
		while(pgm_read_byte(p++))
			;
	}
}

#if TOR_BUILD_EX
/*
 * Before a long SD copy or bootloader handoff, let the short menu ADPCM voice
 * finish and stop the scanline voices. Long resource copies are then the only
 * SPI owner until the next music stream is started.
 */
static void TorQuietExAudioBeforeLoad(void){
	for(u8 i=0; i<16 && TorAdpcmSfxIsPlaying(); i++)
		WaitVsync(1);

	TorQuietExMixerNow();
	WaitVsync(1);
	TorCustomMixerSilence();
}

static u32 tor_resource_cluster;
static u16 tor_resource_sector[6];
static u16 tor_logo_sector[14];
/*
 * The title stream is intentionally overlaid on the beginning of the cached
 * level stream.  This byte records which prefix is currently valid:
 * TITLE means title-over-level, LEVEL means the complete level stream.
 */
static u8 tor_adpcm_cache = TOR_ADPCM_SONG_NONE;
#endif
static u8 tor_lava_restore[SCREEN_TILES_H];
static struct EepromBlockStruct tor_high_scores;
static u8 tor_bot_menu_start;

/*
 * Let the title loop play three complete times before the hands-off demo
 * starts.  EX can compute this from the 2-bit ADPCM stream length.  BASE does
 * not compile those EX-only resource constants, so it uses the matching known
 * 990-frame title-loop budget instead.
 */
#define TOR_ADPCM_SAMPLES_PER_BYTE 4UL
#if TOR_BUILD_EX
#define TOR_TITLE_MUSIC_FRAMES \
	((u16)(((TOR_ADPCM_TITLE_BYTES*TOR_ADPCM_SAMPLES_PER_BYTE)+ \
		(MIX_BANK_SIZE-1UL))/MIX_BANK_SIZE))
#else
#define TOR_TITLE_MUSIC_FRAMES ((u16)990U)
#endif
#define TOR_ATTRACT_TIMEOUT_FRAMES ((u16)(TOR_TITLE_MUSIC_FRAMES*3U))
static u16 tor_title_idle_frames;
static u8 tor_attract_active;
static u8 tor_attract_backup_pads;
static u8 tor_attract_backup_ptype;
static u8 tor_attract_backup_pmax;
static u8 tor_attract_backup_game_state;

static u8 TorTileIsGround(u8 t);
static u8 TorTileIsAnyGround(u8 t);
static u8 TorTileIsGroundLavaOverlay(u8 t);
static u8 TorTileIsBeamBlock(u8 t);
#if TOR_BUILD_EX
static u8 tor_net_cancel_mode;
static u8 tor_net_pads[MAX_PLAYERS];
static u8 tor_net_local_start;
static u8 tor_net_round;
static u8 tor_net_check_tick;
static u8 TorUzenetRoomSetup(void);
static void TorShowUzenetErrorScreen(void);
static void TorShowUzenetScoresScreen(void);
static void TorSubmitOnlineScore(u16 score);

void TorNetYieldFrame(void){
	TorWaitVsync(1);
}

u8 TorNetCancelPressed(void){
	u8 p0 = (u8)ReadJoypad(0);
	if(tor_net_cancel_mode)
		return (u8)((p0 & (BTN_START | BTN_SELECT)) == (BTN_START | BTN_SELECT));
	return (u8)((p0 & BTN_SELECT) != 0u);
}

static u32 TorComputeStateHash(void){
	u32 h = 5381UL;
	u8 buf[28];
	u8 n = 0;
	for(u8 i = 0; i < MAX_PLAYERS; i++){
		buf[n++] = px[i];
		buf[n++] = py[i];
		buf[n++] = pstate[i];
		buf[n++] = (u8)pscore[i];
		buf[n++] = pwins[i];
	}
	buf[n++] = beam_drop_count;
	buf[n++] = beam_v_next;
	buf[n++] = beam_v_x;
	buf[n++] = beam_vw_next;
	buf[n++] = beam_h_next;
	buf[n++] = beam_h_y;
	buf[n++] = (u8)global_frame;
	buf[n++] = (u8)(global_frame >> 8);
	for(u8 i = 0; i < n; i++)
		h = ((h << 5) + h) ^ buf[i];
	return h;
}
#endif

// Uzebox EEPROM blocks contain a 16-bit ID followed by exactly 30 application
// bytes.  All five 6-byte score records therefore begin at data[0]; there is
// no additional four-byte header inside data[].
typedef char TorHighScoreEepromPayloadSizeCheck[
	(sizeof(((struct EepromBlockStruct *)0)->data) == TOR_HIGHSCORE_DATA_BYTES) ? 1 : -1
];
typedef char TorHighScoreDefaultSizeCheck[
	(sizeof(default_eeprom_data) == TOR_HIGHSCORE_DATA_BYTES) ? 1 : -1
];

#define TOR_HISCORE_SPACE_CODE 63
#define TOR_HISCORE_BLANK_TILE RAM_TILES_COUNT

static void TorHighScoreLoadDefaults(struct EepromBlockStruct *ebs){
	ebs->id = TOWER_OF_RUBBLE_EEPROM_ID;
	for(u8 i=0; i<TOR_HIGHSCORE_DATA_BYTES; i++)
		ebs->data[i] = pgm_read_byte(&default_eeprom_data[i]);
}

static void TorHighScoreInit(void){
	struct EepromBlockStruct *ebs = &tor_high_scores;

	ebs->id = TOWER_OF_RUBBLE_EEPROM_ID;
	if(EepromReadBlock(ebs->id, ebs)){
		TorHighScoreLoadDefaults(ebs);
		// An unregistered block starts with the built-in score table. Defaults
		// remain valid for this session even if EEPROM is completely full.
		(void)EepromWriteBlock(ebs);
	}
	game_state &= ~GS_HIGHSCORE_DIRTY;
}

/*
 * Score qualification and display use the SRAM copy. Persist a changed table
 * only during a faded title transition after stopping the active audio stream.
 */
static void TorHighScoreFlush(void){
#if TOR_BUILD_EX
	TorAdpcmStop();
	TorCustomMixerSilence();
#else
	StopSong();
#endif
	game_state &= ~GS_SONG_LOADED;
	WaitVsync(2);

	if(!(game_state & GS_HIGHSCORE_DIRTY))
		return;

	(void)EepromWriteBlock(&tor_high_scores);
	game_state &= ~GS_HIGHSCORE_DIRTY;
}

// Packed name codes 0..25 are A..Z.  Reserve the otherwise-unused 6-bit code
// 63 for a real blank, preserving older symbol/number codes 26..39.
static u8 TorHighScoreCodeToTile(u8 code, u8 base){
	return (code == TOR_HISCORE_SPACE_CODE) ?
		TOR_HISCORE_BLANK_TILE : (u8)(base+code);
}

static u8 TorHighScoreTileToCode(u8 tile, u8 base){
	if(tile == TOR_HISCORE_BLANK_TILE || tile == 0)
		return TOR_HISCORE_SPACE_CODE;
	return (u8)((tile-base)&0x3f);
}

u8 HighScore(u8 p, u8 *name, u8 *draw){
	u16 eoff = 0;
	struct EepromBlockStruct *ebs = &tor_high_scores;
	u8 base = FIRST_ALPHA_TILE+RAM_TILES_COUNT;

	// -----------------------------------------------------------------------
	// MODE 3: draw existing entry "p" at tile pointer "draw"
	// -----------------------------------------------------------------------
	if(draw != NULL){
		if(p >= NUM_EEPROM_ENTRIES)
			return 255;

		eoff = (u16)p*(u16)EEPROM_SLOT_SIZE;

		u8 b0 = ebs->data[eoff+0];
		u8 b1 = ebs->data[eoff+1];
		u8 b2 = ebs->data[eoff+2];
		u8 b3 = ebs->data[eoff+3];

		u8 c0 = b0 & 0x3f;
		u8 c1 = b1 & 0x3f;
		u8 c2 = b2 & 0x3f;
		u8 c3 = b3 & 0x3f;
		u8 c4 = ((b0 >> 6) & 0x03) |
		        (((b1 >> 6) & 0x03) << 2) |
		        (((b2 >> 6) & 0x03) << 4) |
		        (((b3 >> 6) & 0x03) << 6);
		c4 &= 0x3f;

		draw[0] = TorHighScoreCodeToTile(c0,base);
		draw[1] = TorHighScoreCodeToTile(c1,base);
		draw[2] = TorHighScoreCodeToTile(c2,base);
		draw[3] = TorHighScoreCodeToTile(c3,base);
		draw[4] = TorHighScoreCodeToTile(c4,base);

		u16 s = (u16)((u16)ebs->data[eoff+4] << 8);
		s |= (u16)ebs->data[eoff+5];

		u16 off = (u16)(draw - vram);
		u8 x = (u8)(off % VRAM_TILES_H);
		u8 y = (u8)(off / VRAM_TILES_H);

		TorPrintInt(x+6, y, s);

		return p;
	}

	// -----------------------------------------------------------------------
	// MODE 1 + 2: find slot for pscore[p] (query / write)
	// -----------------------------------------------------------------------
	u8 best = 255;
	eoff = 0;

	for(u8 i=0; i<NUM_EEPROM_ENTRIES; i++){
		u16 scoff = eoff + 4;	// score is after 4 bytes of packed name
		u16 s = (u16)((u16)ebs->data[scoff] << 8);
		s |= (u16)ebs->data[scoff+1];

		if(pscore[p] > s){
			best = i;
			eoff = (u16)i*(u16)EEPROM_SLOT_SIZE;	// slot start
			break;
		}
		eoff += EEPROM_SLOT_SIZE;
	}

	// MODE 1: query only
	if(name == NULL)
		return best;

	// MODE 2: write name + score into found slot
	if(best == 255)
		return 255;	// didn't place

	//shift down scores + names from bottom to 'best'
	for(s8 i = (s8)(NUM_EEPROM_ENTRIES - 1); i > (s8)best; i--){
		u16 dst = (u16)i       * EEPROM_SLOT_SIZE;
		u16 src = (u16)(i - 1) * EEPROM_SLOT_SIZE;
		for(u8 b=0; b<EEPROM_SLOT_SIZE; b++)
			ebs->data[dst + b] = ebs->data[src + b];
	}
	eoff = (u16)best*(u16)EEPROM_SLOT_SIZE;
	u8 c0 = TorHighScoreTileToCode(name[0],base);
	u8 c1 = TorHighScoreTileToCode(name[1],base);
	u8 c2 = TorHighScoreTileToCode(name[2],base);
	u8 c3 = TorHighScoreTileToCode(name[3],base);
	u8 c4 = TorHighScoreTileToCode(name[4],base);

	ebs->data[eoff+0] = c0 | (((c4 >> 0) & 0x03) << 6);	// bits 1:0
	ebs->data[eoff+1] = c1 | (((c4 >> 2) & 0x03) << 6);	// bits 3:2
	ebs->data[eoff+2] = c2 | (((c4 >> 4) & 0x03) << 6);	// bits 5:4
	ebs->data[eoff+3] = c3 | (((c4 >> 6) & 0x03) << 6);	// bits 7:6

	u16 score = pscore[p];
	ebs->data[eoff+4] = (u8)((score >> 8) & 0xff);
	ebs->data[eoff+5] = (u8)(score & 0xff);

	game_state |= GS_HIGHSCORE_DIRTY;
	return best;
}

u8 IsSolidT(u8 x, u8 y){
	// Never let an underflowed cx-1/cy-1 or an off-screen probe read an
	// unrelated VRAM/SRAM byte and reinterpret it as ground.  That produced
	// layout-dependent "solid stars", especially near the top of the map.
	if(x >= SCREEN_TILES_H || y >= SCREEN_TILES_V)
		return 0;

	u8 t = vram[((u16)y*VRAM_TILES_H)+x];
	// Only permanent/animated terrain is player-solid.  Materializing beam
	// outlines and beam columns are deliberately excluded even when their tile
	// indices sit near the terrain ranges in the generated sheet.
	return TorTileIsAnyGround(t);
}



u8 IsSolidP(u8 x, u8 y){
	if(x >= SCREEN_TILES_H*8U || y >= SCREEN_TILES_V*8U)
		return 0;
	x>>=3;
	y>>=3;
	return IsSolidT(x,y);
}



void ResetSprites(){
	sprite_num = 0;
	for(u8 i=0;i<MAX_SPRITES;i++)
		sprites[i].flags = SPRITE_OFF;
}



void SetSprite(u8 x, u8 y, u8 t, u8 f){
	if(sprite_num >= MAX_SPRITES)
		return;
	sprites[sprite_num].x = x;
	sprites[sprite_num].y = y;
	sprites[sprite_num].tileIndex = t;
	sprites[sprite_num++].flags = f;
}


u8 IsDangerBelow(u8 cx, u8 cy){
	// cy, cx are tile coords; look one tile *under* the player tile row
	if(cy+1 >= SCREEN_TILES_V)
		return 1; // off bottom == bad

	u16 off = ((u16)(cy+1)*(u16)VRAM_TILES_H) + cx;
	u8 t = vram[off];

	// Active lava
	if(t >= RAM_TILES_COUNT+FIRST_LAVA_TILE &&
	   t <= RAM_TILES_COUNT+LAST_LAVA_TILE)
		return 1;

	// Ground dissolving away
	if(t >= RAM_TILES_COUNT+FIRST_GROUND_DISSOLVE_TILE &&
	   t <= RAM_TILES_COUNT+LAST_GROUND_DISSOLVE_TILE)
		return 1;

	// Ground currently being hit by a horizontal beam
	if(t >= RAM_TILES_COUNT+FIRST_GROUND_BEAM_TILE &&
	   t <= RAM_TILES_COUNT+LAST_GROUND_BEAM_TILE)
		return 1;

	// Beam blocks themselves are lethal if they “land” under you
	if(t >= RAM_TILES_COUNT+FIRST_BEAM_BLOCK_TILE &&
	   t <= RAM_TILES_COUNT+LAST_BEAM_BLOCK_TILE)
		return 1;

	return 0;
}

#define TOR_AI_DIR_NONE	0
#define TOR_AI_MIN_HOLD_FRAMES	48
#define TOR_AI_HOLD_VARIANCE	31
#define TOR_AI_MIN_PAUSE_FRAMES	4
#define TOR_AI_PAUSE_VARIANCE	7
#define TOR_AI_HAZARD_ESCAPE_FRAMES	40
#define TOR_AI_MAX_SAFE_DROP_TILES	3
#define TOR_AI_RUNWAY_TILES	6
#define TOR_AI_EDGE_RUNWAY_TILES	2

#define TOR_AI_ROUTE_NONE	0
#define TOR_AI_ROUTE_TRAPPED	1
#define TOR_AI_ROUTE_ESCAPABLE	2
#define TOR_AI_ROUTE_SUPPORTED	3

/*
 * Direction, hold time, and pause time are mutually exclusive for each bot.
 * Encode them in one byte:
 *   0..11   = no direction, optional pause countdown
 *   16..95  = LEFT plus a 0..79 hold countdown
 *   96..175 = RIGHT plus a 0..79 hold countdown
 */
#define TOR_AI_STATE_LEFT_BASE	16
#define TOR_AI_STATE_RIGHT_BASE	96
#define TOR_AI_MAX_HOLD_FRAMES	(TOR_AI_MIN_HOLD_FRAMES+TOR_AI_HOLD_VARIANCE)
typedef char TorAIStateFitsByte[
	((TOR_AI_STATE_RIGHT_BASE+TOR_AI_MAX_HOLD_FRAMES) <= 255) ? 1 : -1
];
typedef char TorAIPauseFitsEncoding[
	((TOR_AI_MIN_PAUSE_FRAMES+TOR_AI_PAUSE_VARIANCE) < TOR_AI_STATE_LEFT_BASE) ? 1 : -1
];
static u8 tor_ai_state[MAX_PLAYERS];

static u8 TorAIDirection(u8 p){
	u8 state = tor_ai_state[p];
	if(state >= TOR_AI_STATE_RIGHT_BASE)
		return BTN_RIGHT;
	if(state >= TOR_AI_STATE_LEFT_BASE)
		return BTN_LEFT;
	return TOR_AI_DIR_NONE;
}

static u8 TorAITimer(u8 p){
	u8 state = tor_ai_state[p];
	if(state >= TOR_AI_STATE_RIGHT_BASE)
		return state-TOR_AI_STATE_RIGHT_BASE;
	if(state >= TOR_AI_STATE_LEFT_BASE)
		return state-TOR_AI_STATE_LEFT_BASE;
	return state;
}

static void TorAIAdvanceTimer(u8 p){
	u8 state = tor_ai_state[p];
	if(!state)
		return;
	if(state < TOR_AI_STATE_LEFT_BASE ||
	   (state > TOR_AI_STATE_LEFT_BASE && state < TOR_AI_STATE_RIGHT_BASE) ||
	   state > TOR_AI_STATE_RIGHT_BASE)
		tor_ai_state[p] = state-1;
}

static void TorAIChooseDirection(u8 p, u8 direction, u8 hold_frames);

// Vertical hazards advertise their lethal columns for many frames before
// impact.  The older AI looked only at the terrain under its feet, so it could
// calmly wait inside a visible beam until the block materialized.  Treat every
// active target column as dangerous, including the final timer-zero frame that
// is resolved later in the same video frame by UpdateMap().
static u8 TorAIColumnThreatened(u8 x){
	if(x >= SCREEN_TILES_H)
		return 1;
	if(beam_v_x != 255 && x == beam_v_x)
		return 1;
	for(u8 i=0; i<3; i++){
		if(beam_v_tall_x[i] != 255 && x == beam_v_tall_x[i])
			return 1;
	}
	for(u8 i=0; i<2; i++){
		if(beam_vw_x[i] != 255 &&
		   (x == beam_vw_x[i] || x == (u8)(beam_vw_x[i]+1)))
			return 1;
	}
	if(island_dissolve_next){
		for(u8 i=0; i<2; i++){
			if(island_dissolve_x[i] != 255 &&
			   (x == island_dissolve_x[i] || x == (u8)(island_dissolve_x[i]+1)))
				return 1;
		}
	}
	return 0;
}

static u8 TorAIPlayerInThreatenedColumn(u8 p){
	u8 x0 = px[p] >> 3;
	u8 x1 = (px[p]+7U) >> 3;
	return TorAIColumnThreatened(x0) || TorAIColumnThreatened(x1);
}

static u8 TorAIStableSupport(u8 x, u8 y){
	if(x >= SCREEN_TILES_H || y >= SCREEN_TILES_V || !IsSolidT(x,y))
		return 0;
	u8 t = vram[((u16)y*VRAM_TILES_H)+x];
	if(t >= RAM_TILES_COUNT+FIRST_GROUND_DISSOLVE_TILE &&
	   t <= RAM_TILES_COUNT+LAST_GROUND_DISSOLVE_TILE)
		return 0;
	if(t >= RAM_TILES_COUNT+FIRST_GROUND_BEAM_TILE &&
	   t <= RAM_TILES_COUNT+LAST_GROUND_BEAM_TILE)
		return 0;
	return 1;
}

static u8 TorAIColumnLandingDepth(u8 x, u8 start_y){
	// A forced escape may enter a shallow gap, but never select a deep shaft
	// whose eventual floor is too far below to be a reliable survival move.
	if(x >= SCREEN_TILES_H || start_y >= SCREEN_TILES_V)
		return 255;
	for(u8 depth=0; depth<=TOR_AI_MAX_SAFE_DROP_TILES; depth++){
		u8 y = start_y+depth;
		if(y >= SCREEN_TILES_V)
			break;
		if(TorAIStableSupport(x,y))
			return depth;
	}
	return 255;
}

static u8 TorAIWallClimbable(u8 x, u8 y){
	if(x >= SCREEN_TILES_H || !y || TorAIColumnThreatened(x))
		return 0;
	return TorAIStableSupport(x,y) && !IsSolidT(x,y-1);
}

static u8 TorAIPitEscapable(u8 x, u8 start_y, u8 depth){
	if(!depth || depth == 255)
		return 0;

	// depth identifies the support row below the eventual standing position.
	// From that landing, accept either a stable horizontal exit or an exposed
	// wall that the normal hang/climb action can scale.
	u8 support_y = start_y+depth;
	u8 player_y = support_y-1;
	if(support_y >= SCREEN_TILES_V)
		return 0;

	if(x && !TorAIColumnThreatened(x-1)){
		if((!IsSolidT(x-1,player_y) &&
		    TorAIStableSupport(x-1,support_y)) ||
		   TorAIWallClimbable(x-1,player_y))
			return 1;
	}
	if(x+1 < SCREEN_TILES_H && !TorAIColumnThreatened(x+1)){
		if((!IsSolidT(x+1,player_y) &&
		    TorAIStableSupport(x+1,support_y)) ||
		   TorAIWallClimbable(x+1,player_y))
			return 1;
	}
	return 0;
}

static u8 TorAIImmediateDirectionSafe(u8 p, u8 direction){
	u16 edge_x;
	u8 tx;

	if(direction == BTN_LEFT){
		if(!px[p])
			return 0;
		edge_x = px[p]-1U;
	}else{
		if(px[p]+8U >= SCREEN_TILES_H*8U)
			return 0;
		edge_x = px[p]+8U;
	}
	tx = edge_x>>3;

	// Check the actual next leading pixel, not only the player's current tile.
	// This stops an already-running AI before its script carries it over an edge.
	if(IsSolidP(edge_x,py[p]) || IsSolidP(edge_x,py[p]+7U))
		return 0;
	if(!TorAIStableSupport(tx,(py[p]+8U)>>3))
		return 0;
	if(TorAIColumnThreatened(tx))
		return 0;
	return 1;
}

static u8 TorAIRunway(u8 p, u8 direction){
	u8 cx = px[p]>>3;
	u8 cy = py[p]>>3;
	u8 count = 0;
	for(u8 step=1; step<=TOR_AI_RUNWAY_TILES; step++){
		s16 sx = (direction == BTN_LEFT) ? (s16)cx-step : (s16)cx+step;
		if(sx < 0 || sx >= SCREEN_TILES_H)
			break;
		u8 x = (u8)sx;
		if(IsSolidT(x,cy) || !TorAIStableSupport(x,cy+1) ||
		   TorAIColumnThreatened(x))
			break;
		count++;
	}
	return count;
}

static u8 TorAIPreferInterior(u8 p, u8 direction){
	// Turn around before entering an island's outer two tiles when the opposite
	// direction has real interior runway. Narrow islands and emergency routes
	// remain usable because this is a preference, never a prohibition.
	if(TorAIRunway(p,direction) > TOR_AI_EDGE_RUNWAY_TILES)
		return TOR_AI_DIR_NONE;
	u8 reverse = (direction == BTN_LEFT) ? BTN_RIGHT : BTN_LEFT;
	if(TorAIImmediateDirectionSafe(p,reverse) &&
	   TorAIRunway(p,reverse) > TOR_AI_EDGE_RUNWAY_TILES)
		return reverse;
	return TOR_AI_DIR_NONE;
}

static u8 TorAIPlayerSupported(u8 p){
	u8 y = (py[p]+8U)>>3;
	return TorAIStableSupport(px[p]>>3,y) ||
	       TorAIStableSupport((px[p]+7U)>>3,y);
}

static u8 TorAIChooseHazardEscape(u8 p, u8 cx, u8 cy, u8 allow_pits){
	u8 left_open = (cx > 0 && !IsSolidT(cx-1,cy) &&
	                !TorAIColumnThreatened(cx-1));
	u8 right_open = (cx+1 < SCREEN_TILES_H && !IsSolidT(cx+1,cy) &&
	                 !TorAIColumnThreatened(cx+1));
	u8 left_safe = left_open && TorAIImmediateDirectionSafe(p,BTN_LEFT);
	u8 right_safe = right_open && TorAIImmediateDirectionSafe(p,BTN_RIGHT);
	u8 left_depth = left_open ? TorAIColumnLandingDepth(cx-1,cy+1) : 255;
	u8 right_depth = right_open ? TorAIColumnLandingDepth(cx+1,cy+1) : 255;
	u8 left_route = left_safe ? TOR_AI_ROUTE_SUPPORTED :
		(!allow_pits || left_depth == 255 ? TOR_AI_ROUTE_NONE :
		 (TorAIPitEscapable(cx-1,cy+1,left_depth) ?
		  TOR_AI_ROUTE_ESCAPABLE : TOR_AI_ROUTE_TRAPPED));
	u8 right_route = right_safe ? TOR_AI_ROUTE_SUPPORTED :
		(!allow_pits || right_depth == 255 ? TOR_AI_ROUTE_NONE :
		 (TorAIPitEscapable(cx+1,cy+1,right_depth) ?
		  TOR_AI_ROUTE_ESCAPABLE : TOR_AI_ROUTE_TRAPPED));
	u8 direction = TOR_AI_DIR_NONE;

	// Rank supported terrain above an escapable pit, and an escapable pit above
	// a trapped landing. A trapped pit is still preferable to certain impact.
	if(left_route || right_route){
		if(left_route != right_route){
			direction = (left_route > right_route) ? BTN_LEFT : BTN_RIGHT;
		}else if(left_route == TOR_AI_ROUTE_SUPPORTED){
			u8 left_run = TorAIRunway(p,BTN_LEFT);
			u8 right_run = TorAIRunway(p,BTN_RIGHT);
			if(left_run == right_run)
				direction = (pstate[p]&STATE_RIGHT) ? BTN_RIGHT : BTN_LEFT;
			else
				direction = (left_run > right_run) ? BTN_LEFT : BTN_RIGHT;
		}else{
			if(left_depth == right_depth)
				direction = (pstate[p]&STATE_RIGHT) ? BTN_RIGHT : BTN_LEFT;
			else
				direction = (left_depth < right_depth) ? BTN_LEFT : BTN_RIGHT;
		}
	}

	if(direction != TOR_AI_DIR_NONE)
		TorAIChooseDirection(p,direction,TOR_AI_HAZARD_ESCAPE_FRAMES);
	return direction;
}

static void TorAIChooseDirection(u8 p, u8 direction, u8 hold_frames){
	tor_ai_state[p] =
		(direction == BTN_RIGHT ? TOR_AI_STATE_RIGHT_BASE : TOR_AI_STATE_LEFT_BASE) +
		hold_frames;
}

static void TorAIPause(u8 p, u8 pause_frames){
	tor_ai_state[p] = pause_frames;
}

u8 AIThink(u8 p){
	u8 buttons = 0;
	u8 state = (pstate[p] & 127);
	u8 cx = px[p] >> 3;
	u8 cy = py[p] >> 3;
	u8 solid_here;
	u8 left_clear;
	u8 right_clear;
	u8 left_safe;
	u8 right_safe;

	if(pstate[p] >= STATE_DYING || state == STATE_FALLING){
		TorAIPause(p, 0);
		return 0;
	}

	// Visible vertical hazards override idle pauses and ordinary route holds.
	// Hanging players push directly away from the held wall; standing/running
	// players choose a non-targeted adjacent column and commit to the escape.
	if(TorAIPlayerInThreatenedColumn(p)){
		u8 escape;
		if(state == STATE_HANG && poffset[p] >= TOR_HANG_GRACE_FRAMES){
			escape = (pstate[p] & STATE_RIGHT) ? BTN_LEFT : BTN_RIGHT;
			TorAIChooseDirection(p,escape,TOR_AI_HAZARD_ESCAPE_FRAMES);
			return escape;
		}
		if(state == STATE_IDLE || state == STATE_RUN){
			escape = TorAIChooseHazardEscape(p,cx,cy,1);
			if(escape)
				return escape;
		}
	}

	// A committed action must not be reconsidered every planning turn. In
	// particular, recomputing direction during FLIP made an AI reverse the
	// reversal and visibly chatter left/right at ledges.
	if(TorAIDirection(p) == TOR_AI_DIR_NONE && TorAITimer(p))
		return 0;

	// Let state scripts finish with their established intent.  A zero intent
	// deliberately allows RUN to finish and settle into IDLE for a short pause.
	if(state == STATE_FLIP || state == STATE_HOP || state == STATE_JUMP)
		return TorAIDirection(p);
	if(state == STATE_RUN){
		u8 direction = TorAIDirection(p);
		if(!TorAITimer(p) && direction != TOR_AI_DIR_NONE){
			TorAIPause(p, TOR_AI_MIN_PAUSE_FRAMES+(GetPrngNumber(0)&TOR_AI_PAUSE_VARIANCE));
			return 0;
		}
		if(direction != TOR_AI_DIR_NONE && TorAIImmediateDirectionSafe(p,direction)){
			u8 interior = TorAIPreferInterior(p,direction);
			if(interior){
				TorAIChooseDirection(p,interior,TOR_AI_MIN_HOLD_FRAMES);
				return interior;
			}
			return direction;
		}

		// The route may have become unsafe between tile boundaries.  Stop before
		// the next script pixel walks off the platform; reverse only when the other
		// direction is immediately supported.
		u8 reverse = (direction == BTN_LEFT) ? BTN_RIGHT : BTN_LEFT;
		if(direction != TOR_AI_DIR_NONE && TorAIImmediateDirectionSafe(p,reverse)){
			TorAIChooseDirection(p,reverse,TOR_AI_MIN_HOLD_FRAMES);
			return reverse;
		}
		TorAIPause(p,TOR_AI_MIN_PAUSE_FRAMES);
		return 0;
	}

	// Hanging is handled as a separate decision.  Prefer climbing; if the top
	// is blocked, wait rather than alternating push-off directions every frame.
	if(state == STATE_HANG){
		if(poffset[p] < TOR_HANG_GRACE_FRAMES)
			return 0;
		if(pstate[p] & STATE_RIGHT){
			if(cx+1 < SCREEN_TILES_H && !IsSolidT(cx+1,cy-1))
				return BTN_UP;
		}else{
			if(cx > 0 && !IsSolidT(cx-1,cy-1))
				return BTN_UP;
		}
		TorAIPause(p, TOR_AI_MIN_PAUSE_FRAMES);
		return 0;
	}

	if(state == STATE_CLIMB_U || state == STATE_CLIMB_D)
		return 0;

	solid_here = TorAIPlayerSupported(p);
	left_clear = (cx > 0) ? !IsSolidT(cx-1, cy) : 0;
	right_clear = (cx+1 < SCREEN_TILES_H) ? !IsSolidT(cx+1, cy) : 0;
	left_safe = left_clear && TorAIImmediateDirectionSafe(p,BTN_LEFT);
	right_safe = right_clear && TorAIImmediateDirectionSafe(p,BTN_RIGHT);

	// A bot that landed in a boxed-in but escapable pit must deliberately face
	// an exposed wall and climb it. The old random, facing-only probe could
	// leave it waiting forever beside the usable wall. Do this before the
	// ground-danger fallback so a threatened pit floor cannot suppress its exit.
	if(!left_safe && !right_safe){
		u8 left_climb = cx && TorAIWallClimbable(cx-1,cy);
		u8 right_climb = (cx+1 < SCREEN_TILES_H) &&
			TorAIWallClimbable(cx+1,cy);
		if(left_climb || right_climb){
			u8 direction;
			if(left_climb && right_climb)
				direction = (pstate[p]&STATE_RIGHT) ? BTN_RIGHT : BTN_LEFT;
			else
				direction = left_climb ? BTN_LEFT : BTN_RIGHT;
			if(((pstate[p]&STATE_RIGHT) != 0) == (direction == BTN_RIGHT))
				return BTN_UP;
			TorAIChooseDirection(p,direction,TOR_AI_MIN_HOLD_FRAMES);
			return direction;
		}
	}

	// Immediate danger may override a commitment, but choose once and then
	// hold that choice. Emergency routing may use an escapable pit, or a trapped
	// pit only when no supported/escapable route exists.
	if(!solid_here || IsDangerBelow(cx, cy)){
		u8 escape = TorAIChooseHazardEscape(p,cx,cy,0);
		if(escape)
			return escape;
		TorAIPause(p, TOR_AI_MIN_PAUSE_FRAMES+(GetPrngNumber(0)&TOR_AI_PAUSE_VARIANCE));
		return 0;
	}

	// Keep a safe committed direction until its dwell time expires.
	if(TorAIDirection(p) == BTN_LEFT && TorAITimer(p) && left_safe){
		u8 interior = TorAIPreferInterior(p,BTN_LEFT);
		if(interior){
			TorAIChooseDirection(p,interior,TOR_AI_MIN_HOLD_FRAMES);
			return interior;
		}
		return BTN_LEFT;
	}
	if(TorAIDirection(p) == BTN_RIGHT && TorAITimer(p) && right_safe){
		u8 interior = TorAIPreferInterior(p,BTN_RIGHT);
		if(interior){
			TorAIChooseDirection(p,interior,TOR_AI_MIN_HOLD_FRAMES);
			return interior;
		}
		return BTN_RIGHT;
	}

	// If the committed route became unsafe, reverse only once.  If both routes
	// are blocked, pause; do not issue alternating FLIP commands.
	if(TorAIDirection(p) == BTN_LEFT && !left_safe){
		if(right_safe){
			TorAIChooseDirection(p, BTN_RIGHT, TOR_AI_MIN_HOLD_FRAMES);
			return BTN_RIGHT;
		}
		TorAIPause(p, TOR_AI_MIN_PAUSE_FRAMES+(GetPrngNumber(0)&TOR_AI_PAUSE_VARIANCE));
		return 0;
	}
	if(TorAIDirection(p) == BTN_RIGHT && !right_safe){
		if(left_safe){
			TorAIChooseDirection(p, BTN_LEFT, TOR_AI_MIN_HOLD_FRAMES);
			return BTN_LEFT;
		}
		TorAIPause(p, TOR_AI_MIN_PAUSE_FRAMES+(GetPrngNumber(0)&TOR_AI_PAUSE_VARIANCE));
		return 0;
	}

	// End of a normal movement commitment: visibly stop for a short interval.
	if(TorAIDirection(p) != TOR_AI_DIR_NONE){
		TorAIPause(p, TOR_AI_MIN_PAUSE_FRAMES+(GetPrngNumber(0)&TOR_AI_PAUSE_VARIANCE));
		return 0;
	}

	// From rest, occasionally use an adjacent wall; otherwise choose a safe
	// horizontal route and keep it long enough to look intentional.
	if((GetPrngNumber(0)&3) == 0){
		u8 facing_right = (pstate[p] & STATE_RIGHT) ? 1 : 0;
		u8 adjx = facing_right ? cx+1 : cx-1;
		if(adjx > 0 && adjx < SCREEN_TILES_H-1 &&
		   TorAIWallClimbable(adjx,cy))
			return BTN_UP;
	}

	if(left_safe || right_safe){
		u8 direction;
		if(left_safe && right_safe){
			u8 left_run = TorAIRunway(p,BTN_LEFT);
			u8 right_run = TorAIRunway(p,BTN_RIGHT);
			if(left_run == right_run)
				direction = (pstate[p] & STATE_RIGHT) ? BTN_RIGHT : BTN_LEFT;
			else
				direction = (left_run > right_run) ? BTN_LEFT : BTN_RIGHT;
		}else{
			direction = left_safe ? BTN_LEFT : BTN_RIGHT;
		}
		TorAIChooseDirection(p, direction,
			TOR_AI_MIN_HOLD_FRAMES+(GetPrngNumber(0)&TOR_AI_HOLD_VARIANCE));
		buttons |= direction;
	}else{
		TorAIPause(p, TOR_AI_MIN_PAUSE_FRAMES+(GetPrngNumber(0)&TOR_AI_PAUSE_VARIANCE));
	}

	return buttons;
}

static u8 TorAICachedInput(u8 p){
	u8 state = pstate[p]&127;

	if(pstate[p] >= STATE_DYING || state == STATE_FALLING ||
	   (TorAIDirection(p) == TOR_AI_DIR_NONE && TorAITimer(p)))
		return 0;
	if(state == STATE_FLIP || state == STATE_HOP || state == STATE_JUMP)
		return TorAIDirection(p);
	if((state == STATE_IDLE || state == STATE_RUN) &&
	   TorAITimer(p))
		return TorAIDirection(p);
	return 0;
}

// Atari 2600 Tower Of Rubble player action scripts, translated once at
// compile time to the current Uzebox sprite-frame layout.
//
// The 2600 ROM script byte format is preserved:
//   bits 7..2 = sprite frame
//   bit 0     = next byte is a movement command
//   bit 1     = clear current movement command
//   $ff       = terminate script
//
// The TOR_FR_2600_xx names still refer to the logical 2600 source frame, but
// each value is the already-matched Uzebox sprite frame. This avoids a runtime
// tor2600_frame_to_uze_frame[] PROGMEM lookup while keeping the scripts easy to
// verify against the ROM/disassembly.
#define TOR_SF_NONE		0x00
#define TOR_SF_SET_MOVE		0x01
#define TOR_SF_CLEAR_MOVE	0x02
#define TOR_SPR(frame, flags)	((((frame) & 0x3f) << 2) | ((flags) & 0x03))
#define TOR_MOVE(cmd)		((cmd) & 0xff)
#define TOR_SCRIPT_END		0xff
#define TOR_SCRIPT_INACTIVE	0xff

#define TOR_FR_2600_00	32
#define TOR_FR_2600_01	46
#define TOR_FR_2600_02	47
#define TOR_FR_2600_03	33
#define TOR_FR_2600_04	34
#define TOR_FR_2600_05	35
#define TOR_FR_2600_06	36
#define TOR_FR_2600_07	37
#define TOR_FR_2600_08	38
#define TOR_FR_2600_09	39
#define TOR_FR_2600_10	40
#define TOR_FR_2600_11	41
#define TOR_FR_2600_12	42
#define TOR_FR_2600_13	43
#define TOR_FR_2600_14	44
#define TOR_FR_2600_15	45
#define TOR_FR_2600_16	16
#define TOR_FR_2600_17	17
#define TOR_FR_2600_18	18
#define TOR_FR_2600_19	19
#define TOR_FR_2600_20	20
#define TOR_FR_2600_21	21
#define TOR_FR_2600_22	22
#define TOR_FR_2600_23	23
#define TOR_FR_2600_24	24
#define TOR_FR_2600_25	25
#define TOR_FR_2600_26	26
#define TOR_FR_2600_27	27
#define TOR_FR_2600_28	28
#define TOR_FR_2600_29	29
#define TOR_FR_2600_30	30
#define TOR_FR_2600_31	31
#define TOR_FR_2600_32	0
#define TOR_FR_2600_33	1
#define TOR_FR_2600_34	2
#define TOR_FR_2600_35	3
#define TOR_FR_2600_36	4
#define TOR_FR_2600_37	5
#define TOR_FR_2600_38	6
#define TOR_FR_2600_39	7
#define TOR_FR_2600_40	8
#define TOR_FR_2600_41	9
#define TOR_FR_2600_42	10
#define TOR_FR_2600_43	11
#define TOR_FR_2600_44	12
#define TOR_FR_2600_45	13
#define TOR_FR_2600_46	14
#define TOR_FR_2600_47	15

static const u8 tor2600_script_table[] PROGMEM = {
	/*00*/ TOR_SPR(TOR_FR_2600_03, TOR_SF_SET_MOVE), TOR_MOVE(0x02), TOR_SPR(TOR_FR_2600_04, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_05, TOR_SF_NONE),
	/*04*/ TOR_SPR(TOR_FR_2600_06, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_10, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_07, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_08, TOR_SF_NONE),
	/*08*/ TOR_SPR(TOR_FR_2600_00, TOR_SF_SET_MOVE), TOR_MOVE(0x42), TOR_SCRIPT_END, TOR_SPR(TOR_FR_2600_12, TOR_SF_SET_MOVE),
	/*0C*/ TOR_MOVE(0x01), TOR_SPR(TOR_FR_2600_00, TOR_SF_SET_MOVE), TOR_MOVE(0x81), TOR_SCRIPT_END,
	/*10*/ TOR_SPR(TOR_FR_2600_13, TOR_SF_SET_MOVE), TOR_MOVE(0x01), TOR_SPR(TOR_FR_2600_14, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_15, TOR_SF_NONE),
	/*14*/ TOR_SCRIPT_END, TOR_SPR(TOR_FR_2600_15, TOR_SF_CLEAR_MOVE), TOR_SPR(TOR_FR_2600_14, TOR_SF_SET_MOVE), TOR_MOVE(0x40),
	/*18*/ TOR_SPR(TOR_FR_2600_13, TOR_SF_CLEAR_MOVE), TOR_SPR(TOR_FR_2600_00, TOR_SF_NONE), TOR_SCRIPT_END, TOR_SPR(TOR_FR_2600_16, TOR_SF_SET_MOVE),
	/*1C*/ TOR_MOVE(0x01), TOR_SPR(TOR_FR_2600_17, TOR_SF_SET_MOVE), TOR_MOVE(0x23), TOR_SPR(TOR_FR_2600_18, TOR_SF_NONE),
	/*20*/ TOR_SPR(TOR_FR_2600_19, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_20, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_21, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_22, TOR_SF_SET_MOVE),
	/*24*/ TOR_MOVE(0x21), TOR_SPR(TOR_FR_2600_23, TOR_SF_SET_MOVE), TOR_MOVE(0x22), TOR_SPR(TOR_FR_2600_24, TOR_SF_NONE),
	/*28*/ TOR_SPR(TOR_FR_2600_25, TOR_SF_SET_MOVE), TOR_MOVE(0x02), TOR_SPR(TOR_FR_2600_26, TOR_SF_CLEAR_MOVE), TOR_SPR(TOR_FR_2600_27, TOR_SF_NONE),
	/*2C*/ TOR_SPR(TOR_FR_2600_00, TOR_SF_NONE), TOR_SCRIPT_END, TOR_SPR(TOR_FR_2600_27, TOR_SF_CLEAR_MOVE), TOR_SPR(TOR_FR_2600_26, TOR_SF_NONE),
	/*30*/ TOR_SPR(TOR_FR_2600_25, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_24, TOR_SF_SET_MOVE), TOR_MOVE(0x05), TOR_SPR(TOR_FR_2600_23, TOR_SF_SET_MOVE),
	/*34*/ TOR_MOVE(0x0D), TOR_SPR(TOR_FR_2600_22, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_21, TOR_SF_SET_MOVE), TOR_MOVE(0x09),
	/*38*/ TOR_SPR(TOR_FR_2600_20, TOR_SF_SET_MOVE), TOR_MOVE(0x0D), TOR_SPR(TOR_FR_2600_19, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_18, TOR_SF_NONE),
	/*3C*/ TOR_SPR(TOR_FR_2600_17, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_16, TOR_SF_NONE), TOR_SCRIPT_END, TOR_SPR(TOR_FR_2600_03, TOR_SF_SET_MOVE),
	/*40*/ TOR_MOVE(0x02), TOR_SPR(TOR_FR_2600_09, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_05, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_06, TOR_SF_NONE),
	/*44*/ TOR_SPR(TOR_FR_2600_10, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_11, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_11, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_02, TOR_SF_NONE),
	/*48*/ TOR_SCRIPT_END, TOR_SPR(TOR_FR_2600_36, TOR_SF_SET_MOVE), TOR_MOVE(0x40), TOR_SPR(TOR_FR_2600_37, TOR_SF_CLEAR_MOVE),
	/*4C*/ TOR_SPR(TOR_FR_2600_13, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_00, TOR_SF_NONE), TOR_SCRIPT_END, TOR_SPR(TOR_FR_2600_02, TOR_SF_SET_MOVE),
	/*50*/ TOR_MOVE(0x18), TOR_SPR(TOR_FR_2600_02, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_02, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_02, TOR_SF_NONE),
	/*54*/ TOR_SCRIPT_END, TOR_SPR(TOR_FR_2600_32, TOR_SF_SET_MOVE), TOR_MOVE(0x80), TOR_SPR(TOR_FR_2600_33, TOR_SF_SET_MOVE),
	/*58*/ TOR_MOVE(0x20), TOR_SPR(TOR_FR_2600_34, TOR_SF_SET_MOVE), TOR_MOVE(0x22), TOR_SPR(TOR_FR_2600_34, TOR_SF_NONE),
	/*5C*/ TOR_SPR(TOR_FR_2600_34, TOR_SF_SET_MOVE), TOR_MOVE(0x02), TOR_SPR(TOR_FR_2600_33, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_33, TOR_SF_NONE),
	/*60*/ TOR_SPR(TOR_FR_2600_33, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_35, TOR_SF_SET_MOVE), TOR_MOVE(0x0A), TOR_SPR(TOR_FR_2600_35, TOR_SF_NONE),
	/*64*/ TOR_SPR(TOR_FR_2600_02, TOR_SF_SET_MOVE), TOR_MOVE(0x08), TOR_SCRIPT_END, TOR_SPR(TOR_FR_2600_02, TOR_SF_SET_MOVE),
	/*68*/ TOR_MOVE(0x18), TOR_SPR(TOR_FR_2600_38, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_38, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_39, TOR_SF_NONE),
	/*6C*/ TOR_SPR(TOR_FR_2600_40, TOR_SF_CLEAR_MOVE), TOR_SPR(TOR_FR_2600_31, TOR_SF_SET_MOVE), TOR_MOVE(0x41), TOR_SCRIPT_END,
	/*70*/ TOR_SPR(TOR_FR_2600_03, TOR_SF_SET_MOVE), TOR_MOVE(0x02), TOR_SPR(TOR_FR_2600_09, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_05, TOR_SF_NONE),
	/*74*/ TOR_SPR(TOR_FR_2600_06, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_10, TOR_SF_SET_MOVE), TOR_MOVE(0x22), TOR_SPR(TOR_FR_2600_10, TOR_SF_NONE),
	/*78*/ TOR_SPR(TOR_FR_2600_39, TOR_SF_SET_MOVE), TOR_MOVE(0x0A), TOR_SPR(TOR_FR_2600_39, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_40, TOR_SF_CLEAR_MOVE),
	/*7C*/ TOR_SPR(TOR_FR_2600_31, TOR_SF_SET_MOVE), TOR_MOVE(0x41), TOR_SCRIPT_END, TOR_SPR(TOR_FR_2600_32, TOR_SF_SET_MOVE),
	/*80*/ TOR_MOVE(0x80), TOR_SPR(TOR_FR_2600_28, TOR_SF_CLEAR_MOVE), TOR_SPR(TOR_FR_2600_29, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_30, TOR_SF_NONE),
	/*84*/ TOR_SPR(TOR_FR_2600_31, TOR_SF_NONE), TOR_SCRIPT_END, TOR_SPR(TOR_FR_2600_32, TOR_SF_SET_MOVE), TOR_MOVE(0x80),
	/*88*/ TOR_SPR(TOR_FR_2600_33, TOR_SF_SET_MOVE), TOR_MOVE(0x20), TOR_SPR(TOR_FR_2600_34, TOR_SF_SET_MOVE), TOR_MOVE(0x22),
	/*8C*/ TOR_SPR(TOR_FR_2600_34, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_34, TOR_SF_SET_MOVE), TOR_MOVE(0x02), TOR_SPR(TOR_FR_2600_33, TOR_SF_NONE),
	/*90*/ TOR_SPR(TOR_FR_2600_33, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_33, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_35, TOR_SF_SET_MOVE), TOR_MOVE(0x0A),
	/*94*/ TOR_SPR(TOR_FR_2600_35, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_41, TOR_SF_SET_MOVE), TOR_MOVE(0x08), TOR_SPR(TOR_FR_2600_30, TOR_SF_CLEAR_MOVE),
	/*98*/ TOR_SPR(TOR_FR_2600_31, TOR_SF_SET_MOVE), TOR_MOVE(0x40), TOR_SCRIPT_END, TOR_SPR(TOR_FR_2600_42, TOR_SF_CLEAR_MOVE),
	/*9C*/ TOR_SPR(TOR_FR_2600_43, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_44, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_45, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_45, TOR_SF_SET_MOVE),
	/*A0*/ TOR_MOVE(0x80), TOR_SPR(TOR_FR_2600_44, TOR_SF_CLEAR_MOVE), TOR_SPR(TOR_FR_2600_43, TOR_SF_NONE), TOR_SPR(TOR_FR_2600_42, TOR_SF_NONE),
	/*A4*/ TOR_SCRIPT_END,
};

// Fail the build if a future edit shifts a verified script start or silently
// changes the table length relative to the 0xA5-byte Atari 2600 reference.
typedef char Tor2600ScriptTableSizeCheck[
	(sizeof(tor2600_script_table) == TOR2600_SCRIPT_TABLE_BYTES) ? 1 : -1
];

static void Tor2600_StopScript(u8 p){
#if TOR_PARITY_DEBUG
	if(p < MAX_PLAYERS && pscript_pos[p] != TOR_SCRIPT_INACTIVE)
		tor_player_trace_flags[p] |= TOR_PLAYER_TRACE_SCRIPT_END;
#endif
	pscript_pos[p] = TOR_SCRIPT_INACTIVE;
	pscript_delay[p] = 0;
	pmove_cmd[p] = 0;
}

static u8 Tor2600_ScriptRunning(u8 p){
	return pscript_pos[p] != TOR_SCRIPT_INACTIVE;
}

static void Tor2600_ClampPlayer(u8 p){
	// The full 30-tile playfield is valid player space.  Earlier code clamped
	// to columns 1..28, which made a legitimate hang on wall column 0 collapse
	// as soon as the state tried to settle or climb, and prevented standing on
	// either edge column.  Collision probes are now bounds-safe, so columns 0
	// and SCREEN_TILES_H-1 can be supported directly.
	u8 max_x = (SCREEN_TILES_H-1)*8;
	u8 max_y = (SCREEN_TILES_V-1)*8;

	if(px[p] > max_x)
		px[p] = max_x;
	if(py[p] > max_y)
		py[p] = max_y;
}

static void Tor2600_ApplyMove(u8 p, u8 cmd){
	u8 max_x = (SCREEN_TILES_H-1)*8;
	u8 max_y = (SCREEN_TILES_V-1)*8;

	if(cmd & 0x02){
		// Preserve the verified 2600 movement exactly: each horizontal command
		// moves one pixel.  The hop script contains eight such commands, so a hop
		// travels one tile.  A one-cell gap therefore ends in the gap and may
		// transition into a grab on the far ledge; it must not teleport two tiles.
		if(pstate[p] & STATE_RIGHT){
			if(px[p] < max_x)
				px[p]++;
		}else{
			if(px[p] > 0)
				px[p]--;
		}
	}
	if(cmd & 0x04){
		if(pstate[p] & STATE_RIGHT){
			if(px[p] > 0)
				px[p]--;
		}else{
			if(px[p] < max_x)
				px[p]++;
		}
	}
	if((cmd & 0x08) && py[p] < max_y)
		py[p]++;
	if((cmd & 0x10) && py[p] < max_y)
		py[p]++;
	if((cmd & 0x20) && py[p])
		py[p]--;
	if(cmd & 0x80)
		pstate[p] ^= STATE_RIGHT;

	Tor2600_ClampPlayer(p);
}

static void Tor2600_StartScript(u8 p, u8 start){
	pscript_pos[p] = start;
	pscript_delay[p] = 0;
	pmove_cmd[p] = 0;
#if TOR_PARITY_DEBUG
	if(p < MAX_PLAYERS)
		tor_player_trace_flags[p] |= TOR_PLAYER_TRACE_SCRIPT_START;
#endif
}

static u8 Tor2600_UpdateScript(u8 p){
	u8 pos;
	u8 raw;
	if(pscript_pos[p] == TOR_SCRIPT_INACTIVE)
		return 0;

	if(pscript_delay[p]){
		pscript_delay[p]--;
		return 1;
	}

	pos = pscript_pos[p];
	if(pos >= sizeof(tor2600_script_table)){
		Tor2600_StopScript(p);
		return 0;
	}

	raw = pgm_read_byte(&tor2600_script_table[pos++]);
	if(raw == 0xff){
		Tor2600_StopScript(p);
		return 0;
	}

	if(raw & 0x01){
		if(pos < sizeof(tor2600_script_table)){
			pmove_cmd[p] = pgm_read_byte(&tor2600_script_table[pos++]);
		}
	}else if(raw & 0x02){
		pmove_cmd[p] = 0;
	}

	pscript_pos[p] = pos;
	pframe[p] = raw >> 2;
	if((pstate[p]&127) == STATE_FLIP){
		// The reference flip script uses logical frames 32,28,29,30,31.
		// Those numbers do not map to grounded turn artwork in the custom
		// Uzebox sheet: 28..31 are airborne/tumbling poses.  Preserve the
		// verified script timing and facing command, but display a compact
		// grounded shuffle using idle/run frames.
		switch(pframe[p]){
			case TOR_FR_2600_32: pframe[p] = IDLE_SPRITE; break;
			case TOR_FR_2600_28: pframe[p] = FIRST_RUN_SPRITE; break;
			case TOR_FR_2600_29: pframe[p] = FIRST_RUN_SPRITE+1; break;
			case TOR_FR_2600_30: pframe[p] = FIRST_RUN_SPRITE; break;
			case TOR_FR_2600_31: pframe[p] = IDLE_SPRITE; break;
		}
	}
	pscript_delay[p] = (pmove_cmd[p] & 0x01) ? 2 : 1;
	Tor2600_ApplyMove(p, pmove_cmd[p]);
	return 1;
}

static void TorClimbRememberTopFromHang(u8 p, u8 cx, u8 cy){
	// A climb from a hang finishes in the empty tile diagonally above the
	// ledge.  Keep this fixed for the whole animation: px/py move every script
	// step, so recomputing the check from the moving player coordinates sweeps
	// through unrelated tiles and can report a false crush near completion.
	if(pstate[p] & STATE_RIGHT)
		pclimb_top_x[p] = cx+1;
	else
		pclimb_top_x[p] = cx ? cx-1 : 0;
	pclimb_top_y[p] = cy ? cy-1 : 0;
}

static void TorClimbRememberTopFromStanding(u8 p, u8 cx, u8 cy){
	// Descending starts with the player standing in the top destination tile.
	// Preserve it so an UP reversal returns to the exact same tile.
	pclimb_top_x[p] = cx;
	pclimb_top_y[p] = cy;
}

static void TorClimbSnapToTop(u8 p){
	px[p] = pclimb_top_x[p]<<3;
	py[p] = pclimb_top_y[p]<<3;
	Tor2600_ClampPlayer(p);
}

static void TorClimbSnapToHang(u8 p){
	u8 top_x = pclimb_top_x[p];
	u8 top_y = pclimb_top_y[p];

	if(pstate[p] & STATE_RIGHT)
		px[p] = (top_x ? top_x-1 : 0)<<3;
	else
		px[p] = (top_x+1)<<3;
	py[p] = (top_y+1)<<3;
	Tor2600_ClampPlayer(p);
}

static u8 TorCanGrabLedge(u8 wall_x, u8 wall_y, u8 player_x){
	// A grabbable ledge is the exposed top block of a wall, not an arbitrary
	// solid tile in the middle of a column.  The cell occupied by the hanging
	// player must also be clear.
	if(wall_x >= SCREEN_TILES_H || player_x >= SCREEN_TILES_H)
		return 0;
	if(!IsSolidT(wall_x,wall_y))
		return 0;
	if(wall_y && IsSolidT(wall_x,wall_y-1))
		return 0;
	if(IsSolidT(player_x,wall_y))
		return 0;
	return 1;
}

static void Tor2600_StartStateScript(u8 p, u8 state, u8 script);

static void TorStartHop(u8 p){
	Tor2600_StartStateScript(p, STATE_HOP, TOR2600_SCRIPT_HOP);
}

static void Tor2600_StartStateScript(u8 p, u8 state, u8 script){
	pstate[p] = (pstate[p] & STATE_RIGHT) | state;
	poffset[p] = 0;
	pftime[p] = 0;
	Tor2600_StartScript(p, script);
	Tor2600_UpdateScript(p);

}

static u8 TorPlayerEnabled(u8 p){
	if(p >= MAX_PLAYERS)
		return 0;
	return (pads_active & (1<<p)) ? 1 : 0;
}

static u8 TorActivePlayerCount(void){
	u8 count = 0;
	for(u8 p=0; p<MAX_PLAYERS; p++){
		if(TorPlayerEnabled(p))
			count++;
	}
	return count;
}

static u8 TorLivingGameplayPlayerCount(void){
	u8 count = 0;
	for(u8 p=0; p<MAX_PLAYERS; p++){
		if(TorPlayerEnabled(p) && pstate[p] < STATE_DYING)
			count++;
	}
	return count;
}

static void TorRunBootIntroOnce(void){
	static u8 intro_complete = 0;
	if(intro_complete)
		return;
	intro_complete = 1;
	Intro();
}

static u8 TorRoundAliveLimit(void){
	// Scoring mode keeps the round going until everyone is gone.
	// Survival/match mode ends when only one enabled player remains.
	if(game_state & GS_SCORING)
		return 0;
	if(TorActivePlayerCount() <= 1)
		return 0;
	return 1;
}

static void TorKillPlayer(u8 p);
static void TorKillPlayerNow(u8 p);

#if TOR_BUILD_EX
static void TorUzenetConfigureMatch(void){
	u8 active = Uzenet_ActiveMask();
	if(!active)
		active = 1u;
	pads_active = active;
	ptype = 0;
	pmax = 0;
	for(u8 i = 0; i < MAX_PLAYERS; i++){
		if(active & (u8)(1u << i))
			pmax = i;
	}
	net_ids = 1;
	tor_net_round = 0;
	tor_net_check_tick = 0;
}

static void TorUzenetSeedRound(void){
	u32 s = Uzenet_MatchSeed() + ((u32)(tor_net_round + 1u) << 11) + tor_net_round;
	u16 s16 = (u16)(s ^ (s >> 16));
	GetPrngNumber(s16 ? s16 : 1u);
	tor_net_round++;
	tor_net_check_tick = 0;
	first_frame_player = 0;
	global_frame = 0;
}
#endif

static void TorApplyActivePlayers(void){
	for(u8 p=0; p<MAX_PLAYERS; p++){
		if(p > pmax || !TorPlayerEnabled(p)){
			Tor2600_StopScript(p);
			pstate[p] = STATE_DEAD;
		}
	}
}

static u8 TorTitleHumanMask(void){
	return (u8)(pads_active & (u8)~ptype & ((1U<<MAX_PLAYERS)-1U));
}

/*
 * Controller 1 remains the local abort controller even when player slot 1 is
 * assigned to AI.  Its raw hardware state must be kept separate from pad[0],
 * which contains AIThink() output during a bot match.
 */
static void TorArmBotMenuPad(void){
	tor_bot_menu_start = (ReadJoypad(0) & BTN_START) ? 1 : 0;
}

static u8 TorBotMenuPressed(void){
	u8 was_pressed = tor_bot_menu_start;
	tor_bot_menu_start = (ReadJoypad(0) & BTN_START) ? 1 : 0;
	return tor_bot_menu_start && !was_pressed;
}

static void TorPrepareTitlePracticePlayers(void){
	u8 human_mask = TorTitleHumanMask();
	u8 any = 0;
	u8 highest = 0;

	for(u8 p=0; p<MAX_PLAYERS; p++){
		if(human_mask & (1U<<p)){
			any = 1;
			highest = p;
		}
	}
	pmax = any ? highest : 0;
}

static void TorApplyTitlePracticePlayers(void){
	u8 human_mask = TorTitleHumanMask();
	for(u8 p=0; p<MAX_PLAYERS; p++){
		if(!(human_mask & (1U<<p))){
			Tor2600_StopScript(p);
			pstate[p] = STATE_DEAD;
		}
	}
}


static void TorBeginAttractMode(void){
	if(tor_attract_active)
		return;
	tor_attract_backup_pads = pads_active;
	tor_attract_backup_ptype = ptype;
	tor_attract_backup_pmax = pmax;
	tor_attract_backup_game_state = game_state;
	tor_attract_active = 1;

	pads_active = (u8)((1U<<MAX_PLAYERS)-1U);
	ptype = pads_active;
	pmax = MAX_PLAYERS-1;
	/* Scoring mode keeps the demo alive until every bot has been killed. */
	game_state |= GS_SCORING;
	game_state &= (u8)~GS_GHOSTS;
}

static void TorEndAttractMode(void){
	if(!tor_attract_active)
		return;
	tor_attract_active = 0;
	pads_active = tor_attract_backup_pads;
	ptype = tor_attract_backup_ptype;
	pmax = tor_attract_backup_pmax;
	game_state = tor_attract_backup_game_state;
	tor_title_idle_frames = 0;
}

static u8 TorAttractAbortPressed(void){
	return tor_attract_active && ReadJoypad(0);
}

#define TOR_HISCORE_SOLO_NAME_X 12
#define TOR_HISCORE_SOLO_NAME_Y 12
#define TOR_HISCORE_BLINK_HALF_PERIOD 16

/*
 * A player entering a high score cannot simultaneously be climbing. Reuse
 * that player's latched climb-x byte for the blink restore tile. During
 * STATE_HISCORE, px is the selected name position and py is the blink-hidden
 * flag, so neither needs a second four-player shadow array.
 */
#define tor_hiscore_blink_tile pclimb_top_x

static u16 TorHighScoreNameOffset(u8 p){
	if(TorActivePlayerCount() <= 1)
		return ((u16)TOR_HISCORE_SOLO_NAME_Y * VRAM_TILES_H) + TOR_HISCORE_SOLO_NAME_X;

	// Preserve the compact two-row layout used when several human players may
	// be entering names while a scoring-mode round is still resolving.
	return 5U + ((u16)p * 15U);
}

static const char tor_hiscore_entry_tbl[] PROGMEM =
	"\x0A\x07" "HIGH SCORE\0"
	"\x09\x09" "ENTER NAME\0"
	"\x06\x0F" "UP DOWN A-Z SPACE\0"
	"\x07\x10" "LEFT RIGHT MOVE\0"
	"\x09\x12" "START SAVE\0"
	"\x0A\x15" "SCORE\0"
	"\xFF";

static void TorPrepareHighScoreEntry(u8 p){
	u16 name_off = TorHighScoreNameOffset(p);
	u8 a_tile = FIRST_ALPHA_TILE + RAM_TILES_COUNT;

	px[p] = 0; // selected character, 0..4
	py[p] = 0;
	pftime[p] = 0;
	pframe[p] = TOR_HISCORE_BLINK_HALF_PERIOD-1; // begin visible, then blink
	tor_hiscore_blink_tile[p] = a_tile;

	if(TorActivePlayerCount() <= 1){
		// A solo high-score entry should be an obvious mode, not five unexplained
		// editable tiles left over in the gameplay HUD.
		ClearVram();
		PopulateStars();
		TorPrintTable(tor_hiscore_entry_tbl);
		TorPrintInt(16,21,pscore[p]);
	}

	// Start with one editable A and four real blanks.  This makes short initials
	// natural while still showing where entry begins.
	vram[name_off] = a_tile;
	for(u8 i=1; i<5; i++)
		vram[name_off+i] = TOR_HISCORE_BLANK_TILE;
}

static void TorRestoreHighScoreBlink(u8 p, u16 name_off){
	if(!py[p])
		return;
	// Input follows this restore, so px still names the tile hidden last frame.
	vram[name_off+px[p]] = tor_hiscore_blink_tile[p];
	py[p] = 0;
}

static void TorUpdateHighScoreBlink(u8 p, u16 name_off){
	// pframe is otherwise unused while entering a name, so blink remains alive
	// even after gameplay/map updates have frozen at the end of a solo round.
	pframe[p]++;
	if(pframe[p] & TOR_HISCORE_BLINK_HALF_PERIOD)
		return;

	tor_hiscore_blink_tile[p] = vram[name_off+px[p]];
	vram[name_off+px[p]] = TOR_HISCORE_BLANK_TILE;
	py[p] = 1;
}

#if TOR_PARITY_DEBUG
static void TorResetPlayerTrace(void){
	for(u8 p=0; p<MAX_PLAYERS; p++){
		tor_player_trace_flags[p] = TOR_PLAYER_TRACE_STATE_CHANGE;
		tor_player_trace_state[p] = pstate[p];
		tor_player_state_frames[p] = 0;
		tor_player_collision_flags[p] = 0;
		tor_player_collision_x[p] = 255;
		tor_player_collision_y[p] = 255;
		tor_player_death_flags[p] = 0;
		tor_player_death_x[p] = 255;
		tor_player_death_y[p] = 255;
		tor_player_input_raw[p] = 0;
		tor_player_input_pressed[p] = 0;
		tor_player_action_flags[p] = 0;
		tor_player_action_x[p] = 255;
		tor_player_action_y[p] = 255;
		tor_player_action_frame[p] = 0;
		tor_player_reject_flags[p] = 0;
		tor_player_reject_x[p] = 255;
		tor_player_reject_y[p] = 255;
		tor_player_reject_frame[p] = 0;
	}
	tor_hazard_select_flags = 0;
	tor_hazard_select_candidate = 255;
	tor_hazard_select_result = 255;
	tor_hazard_select_attempts = 0;
	tor_hazard_select_extra = 255;
	tor_hazard_select_count = 0;
	tor_hazard_select_frame = global_frame;
	tor_parity_frame_sig = 0;
	tor_parity_roll_sig = 0xACE1;
	tor_parity_map_sig = 0;
	tor_parity_capture_count = 0;
	tor_parity_event_flags = 0;
	tor_parity_event_player = 255;
	tor_parity_event_detail = 0;
	tor_parity_event_x = 255;
	tor_parity_event_y = 255;
	tor_parity_event_state = 0;
	tor_parity_event_input = 0;
	tor_parity_event_drop_count = 0;
	tor_parity_event_frame = 0;
	tor_parity_event_frame_sig = 0;
	tor_parity_event_roll_sig = 0;
	tor_parity_event_capture = 0;
	tor_parity_event_count = 0;
	tor_parity_event_history_head = 0;
	tor_parity_event_history_count = 0;
	for(u8 i=0; i<TOR_PARITY_EVENT_HISTORY_DEPTH; i++){
		tor_parity_event_history[i].sequence = 0;
		tor_parity_event_history[i].frame = 0;
		tor_parity_event_history[i].capture = 0;
		tor_parity_event_history[i].frame_sig = 0;
		tor_parity_event_history[i].roll_sig = 0;
		tor_parity_event_history[i].flags = 0;
		tor_parity_event_history[i].player = 255;
		tor_parity_event_history[i].detail = 0;
		tor_parity_event_history[i].x = 255;
		tor_parity_event_history[i].y = 255;
		tor_parity_event_history[i].state = 0;
		tor_parity_event_history[i].input = 0;
		tor_parity_event_history[i].drop_count = 0;
	}
	tor_score_trace_flags = 0;
	tor_score_trace_mask = 0;
	tor_round_trace_flags = 0;
	tor_round_trace_winner = 255;
	tor_round_trace_alive = 0;
	tor_round_trace_limit = 255;
	tor_round_trace_award_player = 255;
	tor_round_trace_award_wins = 255;
	tor_round_trace_match_points = match_points;
	tor_round_trace_drop_count = beam_drop_count;
	tor_round_trace_frame = global_frame;
	for(u8 p=0; p<MAX_PLAYERS; p++)
		tor_round_trace_wins[p] = pwins[p];
}

static void TorTracePlayerDeath(u8 p, u8 flags, u8 x, u8 y){
	if(p >= MAX_PLAYERS)
		return;
	tor_player_death_flags[p] |= flags;
	tor_player_death_x[p] = x;
	tor_player_death_y[p] = y;
}

static void TorTraceInputSample(u8 p){
	if(p >= MAX_PLAYERS)
		return;
	tor_player_input_raw[p] = pad[p];
	tor_player_input_pressed[p] = pad[p] & (u8)(~last_pad[p]);
}

static void TorTraceAction(u8 p, u8 flags, u8 x, u8 y){
	if(p >= MAX_PLAYERS)
		return;
	tor_player_action_flags[p] |= flags;
	tor_player_action_x[p] = x;
	tor_player_action_y[p] = y;
	tor_player_action_frame[p] = global_frame;
}

static void TorTraceRejectedInput(u8 p, u8 flags, u8 x, u8 y){
	if(p >= MAX_PLAYERS)
		return;
	tor_player_reject_flags[p] |= flags;
	tor_player_reject_x[p] = x;
	tor_player_reject_y[p] = y;
	tor_player_reject_frame[p] = global_frame;
}

static void TorTraceHazardSelect(u8 flags, u8 candidate, u8 result, u8 attempts, u8 extra){
	tor_hazard_select_flags |= flags;
	tor_hazard_select_candidate = candidate;
	tor_hazard_select_result = result;
	tor_hazard_select_attempts = attempts;
	tor_hazard_select_extra = extra;
	tor_hazard_select_count++;
	tor_hazard_select_frame = global_frame;
}

static void TorTracePlayerCollision(u8 p, u8 flags, u8 x, u8 y){
	if(p >= MAX_PLAYERS)
		return;
	tor_player_collision_flags[p] |= flags;
	tor_player_collision_x[p] = x;
	tor_player_collision_y[p] = y;
	if(flags & TOR_COLLISION_TRACE_CRUSH)
		TorTracePlayerDeath(p, TOR_DEATH_TRACE_CRUSH, x, y);
	if(flags & TOR_COLLISION_TRACE_LAVA)
		TorTracePlayerDeath(p, TOR_DEATH_TRACE_LAVA, x, y);
}

static void TorUpdatePlayerTrace(void){
	for(u8 p=0; p<MAX_PLAYERS; p++){
		u8 old_state = tor_player_trace_state[p];
		u8 new_state = pstate[p];

		if((old_state & 127) != (new_state & 127)){
			tor_player_trace_flags[p] |= TOR_PLAYER_TRACE_STATE_CHANGE;
			tor_player_state_frames[p] = 0;
		}else if(tor_player_state_frames[p] != 255){
			tor_player_state_frames[p]++;
		}

		if((old_state ^ new_state) & STATE_RIGHT)
			tor_player_trace_flags[p] |= TOR_PLAYER_TRACE_DIR_CHANGE;

		tor_player_trace_state[p] = new_state;
	}
}

static u8 TorTraceAliveCount(void){
	u8 count = 0;
	for(u8 p=0; p<MAX_PLAYERS; p++){
		if(!TorPlayerEnabled(p))
			continue;
		if(pstate[p] < STATE_DYING)
			count++;
	}
	return count;
}

static u16 TorParityMix16(u16 sig, u16 value){
	// Jenkins-style one-word fold. Use a 32-bit temporary so host syntax
	// checks and AVR builds avoid signed-promotion corner cases.
	u32 work = (u32)(sig ^ value);
	work += 0x9E37UL;
	work += (work << 5);
	work ^= (work >> 2);
	return (u16)work;
}

static void TorCaptureFrameSignature(void){
	u16 sig = 0x544FU; // "TO" marker for Tower of Rubble parity captures
	u16 map_sig = 0x5242U; // "RB" marker for rubble/playfield content

	sig = TorParityMix16(sig, global_frame);
	sig = TorParityMix16(sig, beam_drop_count);
	sig = TorParityMix16(sig, beam_v_next);
	sig = TorParityMix16(sig, beam_v_x);
	sig = TorParityMix16(sig, beam_vw_next);
	sig = TorParityMix16(sig, (u16)beam_vw_x[0] | ((u16)beam_vw_x[1] << 8));
	for(u8 i=0; i<3; i++){
		sig = TorParityMix16(sig, beam_v_tall_next[i]);
		sig = TorParityMix16(sig, beam_v_tall_x[i]);
	}
	sig = TorParityMix16(sig, beam_h_next);
	sig = TorParityMix16(sig, beam_h_y);
	sig = TorParityMix16(sig, island_dissolve_next);
	sig = TorParityMix16(sig, (u16)island_dissolve_x[0] | ((u16)island_dissolve_x[1] << 8));
	sig = TorParityMix16(sig, tor_hazard_trace_flags);
	sig = TorParityMix16(sig, (u16)tor_hazard_trace_x | ((u16)tor_hazard_trace_y << 8));
	sig = TorParityMix16(sig, tor_hazard_select_flags);
	sig = TorParityMix16(sig, (u16)tor_hazard_select_candidate | ((u16)tor_hazard_select_result << 8));
	sig = TorParityMix16(sig, (u16)tor_hazard_select_attempts | ((u16)tor_hazard_select_extra << 8));
	sig = TorParityMix16(sig, tor_hazard_select_count);
	sig = TorParityMix16(sig, game_state);
	sig = TorParityMix16(sig, pads_active);
	sig = TorParityMix16(sig, ptype);
	sig = TorParityMix16(sig, pmax);
	sig = TorParityMix16(sig, first_frame_player);
	sig = TorParityMix16(sig, tor_score_trace_flags);
	sig = TorParityMix16(sig, tor_score_trace_mask);

	for(u8 p=0; p<MAX_PLAYERS; p++){
		sig = TorParityMix16(sig, px[p]);
		sig = TorParityMix16(sig, py[p]);
		sig = TorParityMix16(sig, pstate[p]);
		sig = TorParityMix16(sig, pframe[p]);
		sig = TorParityMix16(sig, poffset[p]);
		sig = TorParityMix16(sig, pscript_pos[p]);
		sig = TorParityMix16(sig, pscript_delay[p]);
		sig = TorParityMix16(sig, pmove_cmd[p]);
		sig = TorParityMix16(sig, pad[p]);
		sig = TorParityMix16(sig, last_pad[p]);
		sig = TorParityMix16(sig, pscore[p]);
		sig = TorParityMix16(sig, tor_player_trace_flags[p]);
		sig = TorParityMix16(sig, tor_player_collision_flags[p]);
		sig = TorParityMix16(sig, tor_player_death_flags[p]);
		sig = TorParityMix16(sig, tor_player_action_flags[p]);
		sig = TorParityMix16(sig, tor_player_reject_flags[p]);
	}

	for(u16 i=0; i<VRAM_SIZE; i++)
		map_sig = TorParityMix16(map_sig, (u16)vram[i] + i);

	tor_parity_map_sig = map_sig;
	tor_parity_frame_sig = TorParityMix16(sig, map_sig);
	{
		u16 rolled = (u16)(((u32)tor_parity_roll_sig << 1) | ((u32)tor_parity_roll_sig >> 15));
		tor_parity_roll_sig = TorParityMix16(rolled, tor_parity_frame_sig);
	}
	if(tor_parity_capture_count != 65535)
		tor_parity_capture_count++;
}

static void TorStoreParityEventHistory(void){
	TorParityEventRecord *event = &tor_parity_event_history[tor_parity_event_history_head];

	event->sequence = tor_parity_event_count;
	event->frame = tor_parity_event_frame;
	event->capture = tor_parity_event_capture;
	event->frame_sig = tor_parity_event_frame_sig;
	event->roll_sig = tor_parity_event_roll_sig;
	event->flags = tor_parity_event_flags;
	event->player = tor_parity_event_player;
	event->detail = tor_parity_event_detail;
	event->x = tor_parity_event_x;
	event->y = tor_parity_event_y;
	event->state = tor_parity_event_state;
	event->input = tor_parity_event_input;
	event->drop_count = tor_parity_event_drop_count;

	tor_parity_event_history_head++;
	if(tor_parity_event_history_head >= TOR_PARITY_EVENT_HISTORY_DEPTH)
		tor_parity_event_history_head = 0;
	if(tor_parity_event_history_count < TOR_PARITY_EVENT_HISTORY_DEPTH)
		tor_parity_event_history_count++;
}

static const TorParityEventRecord *TorGetParityEventHistory(u8 age){
	u8 index;

	if(age >= tor_parity_event_history_count)
		return NULL;

	index = tor_parity_event_history_head;
	do{
		if(index == 0)
			index = TOR_PARITY_EVENT_HISTORY_DEPTH;
		index--;
	}while(age--);

	return &tor_parity_event_history[index];
}

static void TorLatchParityEvent(u8 flags, u8 player, u8 detail, u8 x, u8 y){
	tor_parity_event_flags = flags;
	tor_parity_event_player = player;
	tor_parity_event_detail = detail;
	tor_parity_event_x = x;
	tor_parity_event_y = y;
	tor_parity_event_drop_count = beam_drop_count;
	tor_parity_event_frame = global_frame;
	tor_parity_event_frame_sig = tor_parity_frame_sig;
	tor_parity_event_roll_sig = tor_parity_roll_sig;
	tor_parity_event_capture = tor_parity_capture_count;

	if(player < MAX_PLAYERS){
		tor_parity_event_state = pstate[player];
		tor_parity_event_input = tor_player_input_raw[player];
	}else{
		tor_parity_event_state = game_state;
		tor_parity_event_input = 0;
	}

	if(tor_parity_event_count != 65535)
		tor_parity_event_count++;
	TorStoreParityEventHistory();
}

static void TorCaptureParityEvent(void){
	u8 flags = 0;
	u8 player = 255;
	u8 detail = 0;
	u8 x = 255;
	u8 y = 255;

	if(tor_hazard_trace_flags || tor_hazard_select_flags)
		flags |= TOR_EVENT_TRACE_HAZARD;
	if(tor_score_trace_flags)
		flags |= TOR_EVENT_TRACE_SCORE;

	for(u8 p=0; p<MAX_PLAYERS; p++){
		if(tor_player_trace_flags[p])
			flags |= TOR_EVENT_TRACE_STATE;
		if(tor_player_collision_flags[p])
			flags |= TOR_EVENT_TRACE_COLLISION;
		if(tor_player_action_flags[p])
			flags |= TOR_EVENT_TRACE_ACTION;
		// Most blocked decisions repeat while a direction is held. Latch them
		// only on the input edge, except release-stop which is itself an edge.
		if(tor_player_reject_flags[p] &&
		   (tor_player_input_pressed[p] ||
		    (tor_player_reject_flags[p] & TOR_REJECT_TRACE_RELEASE_STOP)))
			flags |= TOR_EVENT_TRACE_REJECT;
		if(tor_player_death_flags[p])
			flags |= TOR_EVENT_TRACE_DEATH;
	}

	if(!flags)
		return;

	// Select one compact detail record by severity, while preserving every
	// category that happened in tor_parity_event_flags.
	for(u8 p=0; p<MAX_PLAYERS; p++){
		if(tor_player_death_flags[p]){
			player = p;
			detail = tor_player_death_flags[p];
			x = tor_player_death_x[p];
			y = tor_player_death_y[p];
			goto event_selected;
		}
	}
	for(u8 p=0; p<MAX_PLAYERS; p++){
		if(tor_player_collision_flags[p]){
			player = p;
			detail = tor_player_collision_flags[p];
			x = tor_player_collision_x[p];
			y = tor_player_collision_y[p];
			goto event_selected;
		}
	}
	for(u8 p=0; p<MAX_PLAYERS; p++){
		if(tor_player_action_flags[p]){
			player = p;
			detail = tor_player_action_flags[p];
			x = tor_player_action_x[p];
			y = tor_player_action_y[p];
			goto event_selected;
		}
	}
	for(u8 p=0; p<MAX_PLAYERS; p++){
		if(tor_player_reject_flags[p] &&
		   (tor_player_input_pressed[p] ||
		    (tor_player_reject_flags[p] & TOR_REJECT_TRACE_RELEASE_STOP))){
			player = p;
			detail = tor_player_reject_flags[p];
			x = tor_player_reject_x[p];
			y = tor_player_reject_y[p];
			goto event_selected;
		}
	}
	if(tor_hazard_trace_flags){
		detail = tor_hazard_trace_flags;
		x = tor_hazard_trace_x;
		y = tor_hazard_trace_y;
		goto event_selected;
	}
	if(tor_hazard_select_flags){
		detail = tor_hazard_select_flags;
		x = tor_hazard_select_candidate;
		y = tor_hazard_select_result;
		goto event_selected;
	}
	if(tor_score_trace_flags){
		detail = tor_score_trace_mask;
		x = tor_score_trace_flags;
		goto event_selected;
	}
	for(u8 p=0; p<MAX_PLAYERS; p++){
		if(tor_player_trace_flags[p]){
			player = p;
			detail = tor_player_trace_flags[p];
			x = px[p] >> 3;
			y = py[p] >> 3;
			goto event_selected;
		}
	}

 event_selected:
	// Ignore the synthetic state-change marker installed by LoadMap() when it
	// is the only event on the first captured frame. Round start has its own
	// persistent boundary record.
	if(flags == TOR_EVENT_TRACE_STATE && tor_parity_capture_count <= 1)
		return;
	TorLatchParityEvent(flags, player, detail, x, y);
}

static void TorCaptureRoundTrace(u8 flags, u8 winner, u8 alive_limit){
	tor_round_trace_flags = flags;
	tor_round_trace_winner = winner;
	tor_round_trace_alive = TorTraceAliveCount();
	tor_round_trace_limit = alive_limit;
	tor_round_trace_award_player = 255;
	tor_round_trace_award_wins = 255;
	tor_round_trace_match_points = match_points;
	tor_round_trace_drop_count = beam_drop_count;
	tor_round_trace_frame = global_frame;
	for(u8 p=0; p<MAX_PLAYERS; p++)
		tor_round_trace_wins[p] = pwins[p];
}

static void TorTraceRoundStart(u8 alive_limit){
	TorCaptureRoundTrace(TOR_ROUND_TRACE_ROUND_START, 255, alive_limit);
	TorLatchParityEvent(TOR_EVENT_TRACE_ROUND, 255, tor_round_trace_flags, tor_round_trace_alive, alive_limit);
}

static void TorTraceTitleExit(void){
	TorCaptureRoundTrace(TOR_ROUND_TRACE_TITLE_EXIT, 255, 255);
	TorLatchParityEvent(TOR_EVENT_TRACE_ROUND, 255, tor_round_trace_flags, 255, 255);
}

static void TorTraceRoundEnd(u8 rule_flags, u8 winner, u8 alive_limit){
	u8 flags = TOR_ROUND_TRACE_ROUND_END | rule_flags;
	if(winner == 255){
		flags |= TOR_ROUND_TRACE_DRAW;
	}else{
		flags |= TOR_ROUND_TRACE_WINNER;
	}
	TorCaptureRoundTrace(flags, winner, alive_limit);
	if(winner != 255){
		tor_round_trace_award_player = winner;
		if(pwins[winner] < 255)
			tor_round_trace_award_wins = pwins[winner]+1;
		else
			tor_round_trace_award_wins = 255;
	}
	TorLatchParityEvent(TOR_EVENT_TRACE_ROUND, winner, tor_round_trace_flags, tor_round_trace_alive, alive_limit);
}

static void TorTraceMatchWin(u8 winner){
	TorCaptureRoundTrace(TOR_ROUND_TRACE_MATCH_WIN | TOR_ROUND_TRACE_WINNER, winner, 255);
	TorLatchParityEvent(TOR_EVENT_TRACE_ROUND, winner, tor_round_trace_flags, (winner < MAX_PLAYERS) ? pwins[winner] : 255, match_points);
}
#else
#define TorResetPlayerTrace()
#define TorTracePlayerCollision(p,flags,x,y)
#define TorTracePlayerDeath(p,flags,x,y)
#define TorTraceInputSample(p)
#define TorTraceAction(p,flags,x,y)
#define TorTraceRejectedInput(p,flags,x,y)
#define TorUpdatePlayerTrace()
#define TorTraceRoundStart(alive_limit)
#define TorTraceTitleExit()
#define TorTraceRoundEnd(rule_flags,winner,alive_limit)
#define TorTraceMatchWin(winner)
#endif

static u8 TorEnterHangAtLedge(u8 p, u8 wall_x, u8 wall_y, u8 facing_right){
	u8 player_x;

	if(facing_right){
		if(!wall_x)
			return 0;
		player_x = wall_x-1;
	}else{
		if(wall_x+1 >= SCREEN_TILES_H)
			return 0;
		player_x = wall_x+1;
	}

	if(!TorCanGrabLedge(wall_x,wall_y,player_x))
		return 0;

	px[p] = player_x << 3;
	py[p] = wall_y << 3;
	pstate[p] = STATE_HANG | (facing_right ? STATE_RIGHT : 0);
	pframe[p] = LAST_HANG_SPRITE;
	poffset[p] = 0;
	Tor2600_StopScript(p);
	Tor2600_ClampPlayer(p);
	TorTracePlayerCollision(p,TOR_COLLISION_TRACE_GRAB,wall_x,wall_y);
	return 1;
}

static u8 TorAirTryGrabNearestLedge(u8 p){
	u8 wall_x;

	// Round around the player's vertical midpoint instead of flooring py.  The
	// reference jump rises only three pixels; flooring made the first 1-pixel
	// rise select the row a full tile above and snap onto an unreachable ledge.
	u8 wall_y = (u8)(((u16)py[p] + 4U) >> 3);
	if(wall_y >= SCREEN_TILES_V)
		return 0;

	// Test the pixel immediately beyond the player's leading edge, not the tile
	// beyond the player's current tile coordinate.  All successful entries now
	// go through TorEnterHangAtLedge(), so airborne, falling, and standing grabs
	// share identical exposed-ledge and snap rules.
	if(pstate[p] & STATE_RIGHT){
		wall_x = (u8)(((u16)px[p] + 8U) >> 3);
		if(wall_x >= SCREEN_TILES_H)
			return 0;
		return TorEnterHangAtLedge(p,wall_x,wall_y,1);
	}

	if(!px[p])
		return 0;
	wall_x = (u8)((px[p]-1U) >> 3);
	if(wall_x >= SCREEN_TILES_H)
		return 0;
	return TorEnterHangAtLedge(p,wall_x,wall_y,0);
}

static u8 TorHangJumpDirectionClear(u8 cx, u8 cy, u8 jump_right){
	u8 wall_x;

	// A push-off may begin toward open space or toward an immediately adjacent
	// exposed ledge.  It must not begin toward a solid tile buried in a taller
	// wall: the movement script has no reason to enter that cell, and doing so
	// previously left the player standing inside the wall.
	if(jump_right){
		if(cx+1U >= SCREEN_TILES_H)
			return 0;
		wall_x = cx+1U;
	}else{
		if(!cx)
			return 0;
		wall_x = cx-1U;
	}

	if(!IsSolidT(wall_x,cy))
		return 1;
	return TorCanGrabLedge(wall_x,cy,cx);
}

static u8 TorAirSideBlocked(u8 p, u8 old_x, u8 *hit_x, u8 *hit_y){
	u8 probe_x;
	u8 probe_y;

	if(px[p] == old_x)
		return 0;

	// Probe the leading side at the player's vertical midpoint.  This catches a
	// wall without treating the platform below a descending player as a side
	// collision.
	if(px[p] > old_x)
		probe_x = (u8)(((u16)px[p] + 7U) >> 3);
	else
		probe_x = px[p] >> 3;
	probe_y = (u8)(((u16)py[p] + 4U) >> 3);

	if(hit_x != NULL)
		*hit_x = probe_x;
	if(hit_y != NULL)
		*hit_y = probe_y;

	if(probe_x >= SCREEN_TILES_H || probe_y >= SCREEN_TILES_V)
		return 1;
	return IsSolidT(probe_x,probe_y);
}

u8 UpdatePlayers(){
	ResetSprites();
	u8 title_p1_sampled = 0;
	if(game_state & GS_TITLE_SCREEN){
		TitleScreenUpdate();
		title_p1_sampled = 1;
	}

	u8 num_alive = 0;

	// rotate update/draw order over [0..pmax]
	u8 start = first_frame_player;
	if(start > pmax)
		start = 0;

	for(u8 s=0; s<=pmax; s++){
		u8 p = start + s;
		if(p > pmax)
			p -= (pmax+1);

		// TitleScreenUpdate() already sampled controller 1 and advanced its
		// last_pad state. Sampling it again here destroyed one-frame presses such
		// as DOWN-to-climb from a platform. Other players still use the normal
		// per-frame path.
		if(!(title_p1_sampled && p == 0)){
			last_pad[p] = pad[p];
			if(ptype & (1<<p)){
				// Reuse the rotating player order as the planning schedule.
				// One slot receives full planning per frame, while every bot's
				// commitment timers continue at the native 60 Hz.
				TorAIAdvanceTimer(p);
				if(p == start)
					pad[p] = AIThink(p);
				else
					pad[p] = TorAICachedInput(p);
			}
			else{
#if TOR_BUILD_EX
				if(Uzenet_IsPlaying())
					pad[p] = tor_net_pads[p];
				else
#endif
				pad[p] = ReadJoypad(p);
			}
		}
		TorTraceInputSample(p);

		if(pstate[p] == STATE_DEAD)
			continue;

		if(pftime[p])
			pftime[p]--;

		if(pstate[p] == STATE_DYING){
			if(!pftime[p]){
				pftime[p] = STATE_DYING_DELAY;
				pframe[p]++;
				if(pframe[p] > LAST_DYING_FRAME){//done animating explosion?
					if(
#if TOR_BUILD_EX
					   Uzenet_IsPlaying() ||
#endif
					   (ptype&(1<<p))){//AI or network match?
						pstate[p] = STATE_DEAD;
					}else if(!pscore[p] || HighScore(p,NULL,NULL) == 255){
						// Zero-point or non-qualifying runs skip name entry.
						pstate[p] = STATE_DEAD;
					}else{//human high-score entry
						pstate[p] = STATE_HISCORE;
						TorPrepareHighScoreEntry(p);
					}
				}else{
					pftime[p] = STATE_DYING_DELAY;
				}
			}
		}

		if(pstate[p] == STATE_HISCORE){
			u16 name_off = TorHighScoreNameOffset(p);
			u8 name_base = FIRST_ALPHA_TILE+RAM_TILES_COUNT;

			// Restore a character hidden by the previous blink phase before reading,
			// moving, editing, or saving it.
			TorRestoreHighScoreBlink(p,name_off);

			// name entry controls
			if((pad[p] & BTN_START) && !(last_pad[p] & BTN_START)){
				// commit name + score
				pstate[p] = STATE_DEAD;
				HighScore(p, (u8*)(vram + name_off), NULL);
				continue;
			}else if(px[p] && (pad[p] & BTN_LEFT) && !(last_pad[p] & BTN_LEFT)){
				px[p]--;
			}else if(px[p] < 4 && (pad[p] & BTN_RIGHT) && !(last_pad[p] & BTN_RIGHT)){
				// restrict to 5 chars (0..4)
				px[p]++;
			}else if((pad[p] & BTN_UP) && !(last_pad[p] & BTN_UP)){
				u16 voff = name_off + px[p];
				u8 code = TorHighScoreTileToCode(vram[voff],name_base);
				if(code == 25)
					code = TOR_HISCORE_SPACE_CODE;
				else if(code == TOR_HISCORE_SPACE_CODE)
					code = 0;
				else
					code++;
				vram[voff] = TorHighScoreCodeToTile(code,name_base);
			}else if((pad[p] & BTN_DOWN) && !(last_pad[p] & BTN_DOWN)){
				u16 voff = name_off + px[p];
				u8 code = TorHighScoreTileToCode(vram[voff],name_base);
				if(code == 0)
					code = TOR_HISCORE_SPACE_CODE;
				else if(code == TOR_HISCORE_SPACE_CODE)
					code = 25;
				else
					code--;
				vram[voff] = TorHighScoreCodeToTile(code,name_base);
			}
			TorUpdateHighScoreBlink(p,name_off);

			// Keep high-score entry blocking the round end until START commits it.
			num_alive++;
			continue;
		}
		num_alive++;

		u8 cx = px[p]>>3;
		u8 cy = py[p]>>3;
		/*if((IsSolidT(cx,cy+1) == 0)){//regardless of state, check for falling
			if((pstate[p]&127) == STATE_FLIP)
				pstate[p] ^= STATE_RIGHT;
			pstate[p] = STATE_FALLING | (pstate[p]&STATE_RIGHT);
			pftime[p] = 0;
			pframe[p] = FALLING_SPRITE;
			poffset[p] = 0;
		}
		*/

		if((pstate[p]&127) == STATE_FALLING){//outcomes: FALL(continued), IDLE, HANG, DEAD
			py[p]++;
			pframe[p] = FALLING_SPRITE;
			if((py[p]&7) == 0){//fell 1 tile height?
				cy++;
				if((IsSolidT(cx,cy+1) != 0) || (py[p] > (SCREEN_TILES_V-1)*8)){//hit ground?
					if(py[p] > (SCREEN_TILES_V-1)*8){//hit lava?
						TorTracePlayerCollision(p,TOR_COLLISION_TRACE_LAVA,cx,cy);
						TorKillPlayer(p);
						continue;
					}
					TorTracePlayerCollision(p,TOR_COLLISION_TRACE_LAND,cx,cy);
					pstate[p] = (pstate[p] & STATE_RIGHT) | STATE_IDLE;//overridden below if a ledge is available
				}
				if(pstate[p] & STATE_RIGHT){
					TorEnterHangAtLedge(p,cx+1,cy,1);
				}else if(cx){
					TorEnterHangAtLedge(p,cx-1,cy,0);
				}
			}
		}

				if((pstate[p]&127) == STATE_HANG){//outcomes: HANG(continued), IDLE, FALL, JUMP, CLIMB UP
			// keep hang pose steady (no extra mini-animation)
			pframe[p] = LAST_HANG_SPRITE;

			// A newly settled block in the player's hanging cell is a direct
			// body impact.  Previously the state only checked the held block and
			// hand clearance, allowing a valid hang to become embedded in ground.
			if(IsSolidT(cx,cy)){
				TorTracePlayerCollision(p,TOR_COLLISION_TRACE_CRUSH,cx,cy);
				TorKillPlayer(p);
				continue;
			}

			// 1) ledge itself disappeared (block we're holding)
			if(pstate[p] & STATE_RIGHT){
				if(IsSolidT(cx+1,cy) == 0){
					TorTracePlayerCollision(p,TOR_COLLISION_TRACE_LEDGE_LOST,cx+1,cy);
					if(IsSolidT(cx,cy+1) == 0){
						TorTracePlayerCollision(p,TOR_COLLISION_TRACE_FALL,cx,cy);
						pstate[p] = STATE_FALLING|STATE_RIGHT;
						pframe[p] = FALLING_SPRITE;
					}else{
						pstate[p] = STATE_IDLE|STATE_RIGHT;
						pframe[p] = IDLE_SPRITE;
					}
					poffset[p] = 0;
					continue;
				}

				// 2) block fell ONTO our hands
				if(IsSolidT(cx+1,cy-1) != 0){
					TorTracePlayerCollision(p,TOR_COLLISION_TRACE_HAND_BLOCKED,cx+1,cy-1);
					if(IsSolidT(cx,cy+1) == 0){
						TorTracePlayerCollision(p,TOR_COLLISION_TRACE_FALL,cx,cy);
						pstate[p] = STATE_FALLING|STATE_RIGHT;
						pframe[p] = FALLING_SPRITE;
					}else{
						pstate[p] = STATE_IDLE|STATE_RIGHT;
						pframe[p] = IDLE_SPRITE;
					}
					poffset[p] = 0;
					continue;
				}
			}else{
				// facing left

				// 1) ledge itself disappeared
				if(IsSolidT(cx-1,cy) == 0){
					TorTracePlayerCollision(p,TOR_COLLISION_TRACE_LEDGE_LOST,cx-1,cy);
					if(IsSolidT(cx,cy+1) == 0){
						TorTracePlayerCollision(p,TOR_COLLISION_TRACE_FALL,cx,cy);
						pstate[p] = STATE_FALLING;
						pframe[p] = FALLING_SPRITE;
					}else{
						pstate[p] = STATE_IDLE;
						pframe[p] = IDLE_SPRITE;
					}
					poffset[p] = 0;
					continue;
				}

				// 2) block fell ONTO our hands
				if(IsSolidT(cx-1,cy-1) != 0){
					TorTracePlayerCollision(p,TOR_COLLISION_TRACE_HAND_BLOCKED,cx-1,cy-1);
					if(IsSolidT(cx,cy+1) == 0){
						TorTracePlayerCollision(p,TOR_COLLISION_TRACE_FALL,cx,cy);
						pstate[p] = STATE_FALLING;
						pframe[p] = FALLING_SPRITE;
					}else{
						pstate[p] = STATE_IDLE;
						pframe[p] = IDLE_SPRITE;
					}
					poffset[p] = 0;
					continue;
				}
			}

			// grace window: hang for a few frames without reacting to input
			if(poffset[p] < TOR_HANG_GRACE_FRAMES){
				if(pad[p] & (BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT))
					TorTraceRejectedInput(p,TOR_REJECT_TRACE_HANG_GRACE,cx,cy);
				poffset[p]++;
				continue;
			}

			// input handling once fully settled on the ledge
			if(pad[p] & BTN_DOWN){
				TorTraceAction(p,TOR_ACTION_TRACE_DROP,cx,cy);
				TorTracePlayerCollision(p,TOR_COLLISION_TRACE_DROP_INPUT,cx,cy);
				if(IsSolidT(cx,cy+1) != 0){
					if(pstate[p] & STATE_RIGHT)
						pstate[p] = STATE_IDLE|STATE_RIGHT;
					else
						pstate[p] = STATE_IDLE;
				}else{
					TorTracePlayerCollision(p,TOR_COLLISION_TRACE_FALL,cx,cy);
					if(pstate[p] & STATE_RIGHT)
						pstate[p] = STATE_FALLING|STATE_RIGHT;
					else
						pstate[p] = STATE_FALLING;
				}
				poffset[p] = 0;
				continue;
			}else if(pad[p] & BTN_UP){
				TorTraceAction(p,TOR_ACTION_TRACE_CLIMB_UP,cx,cy);
				TorClimbRememberTopFromHang(p,cx,cy);
				Tor2600_StartStateScript(p, STATE_CLIMB_U, TOR2600_SCRIPT_CLIMB_U);
				continue;
			}else if(pad[p] & BTN_LEFT){
				// push off from a right-facing hang: jump LEFT
				if(pstate[p] & STATE_RIGHT){
					if(!TorHangJumpDirectionClear(cx,cy,0)){
						TorTraceRejectedInput(p,TOR_REJECT_TRACE_SIDE_BLOCKED,cx ? cx-1U : 0,cy);
						continue;
					}
					TorTraceAction(p,TOR_ACTION_TRACE_JUMP,cx,cy);
					// The verified 2600 jump script starts with move command 0x80,
					// which flips facing exactly once.  Do not pre-flip here or the
					// two flips cancel and drive the player back into the held wall.
					Tor2600_StartStateScript(p, STATE_JUMP, TOR2600_SCRIPT_JUMP);
					// Do not grab again in the same update that started the jump.
					// The first jump pose must be visible for at least one frame.
					continue;
				}else{
					TorTraceRejectedInput(p,TOR_REJECT_TRACE_WRONG_DIR,cx,cy);
				}
			}else if(pad[p] & BTN_RIGHT){
				// push off from a left-facing hang: jump RIGHT
				if(!(pstate[p] & STATE_RIGHT)){
					if(!TorHangJumpDirectionClear(cx,cy,1)){
						TorTraceRejectedInput(p,TOR_REJECT_TRACE_SIDE_BLOCKED,cx+1U,cy);
						continue;
					}
					TorTraceAction(p,TOR_ACTION_TRACE_JUMP,cx,cy);
					// Facing is flipped by the first command in the verified jump
					// script.  Pre-flipping here would reverse the jump back into
					// the block currently being held.
					Tor2600_StartStateScript(p, STATE_JUMP, TOR2600_SCRIPT_JUMP);
					// Do not grab again in the same update that started the jump.
					// The first jump pose must be visible for at least one frame.
					continue;
				}else{
					TorTraceRejectedInput(p,TOR_REJECT_TRACE_WRONG_DIR,cx,cy);
				}
			}
		}
		if((pstate[p]&127) == STATE_FLIP){//outcomes: FLIP(continued), IDLE, FALLING(handled above)
				if(!Tor2600_UpdateScript(p)){
					pstate[p] = (pstate[p] & STATE_RIGHT) | STATE_IDLE;
					pframe[p] = IDLE_SPRITE;
				}
			continue;		
		}

		if((pstate[p]&127) == STATE_IDLE){//outcomes: IDLE(continue), FLIP, HOP, CLIMB_U, CLIMB_D, FALLING(handled above)
			pframe[p] = 32;
			//pftime[p] = 0;
			if(!IsSolidT(cx,cy+1)){
				TorTracePlayerCollision(p,TOR_COLLISION_TRACE_FALL,cx,cy);
				pstate[p] = (pstate[p] & STATE_RIGHT) | STATE_FALLING;
				pftime[p] = 0;
				continue;
			}
			if((pad[p] & BTN_UP)){
				if(pstate[p] & STATE_RIGHT){
					u8 tx = cx+1;
					if(IsSolidT(tx,cy) != 0){
						if(IsSolidT(tx,cy-1) == 0){//climb up
							if(TorEnterHangAtLedge(p,tx,cy,1)){
								TorTraceAction(p,TOR_ACTION_TRACE_GRAB,tx,cy);
								continue;
							}
						}else{
							TorTraceRejectedInput(p,TOR_REJECT_TRACE_HAND_BLOCKED,tx,cy-1);
						}
					}else{
						TorTraceRejectedInput(p,TOR_REJECT_TRACE_NO_LEDGE,tx,cy);
					}
				}else{
					u8 tx = cx-1;
					if(IsSolidT(tx,cy) != 0){
						if(IsSolidT(tx,cy-1) == 0){
							if(TorEnterHangAtLedge(p,tx,cy,0)){
								TorTraceAction(p,TOR_ACTION_TRACE_GRAB,tx,cy);
								continue;
							}
						}else{
							TorTraceRejectedInput(p,TOR_REJECT_TRACE_HAND_BLOCKED,tx,cy-1);
						}
					}else{
						TorTraceRejectedInput(p,TOR_REJECT_TRACE_NO_LEDGE,tx,cy);
					}
				}
			}else if((pad[p] & BTN_DOWN) && !(last_pad[p] & BTN_DOWN)){
				// Drop from top to ledge hang (one-shot CLIMB_D)
				if(pstate[p] & STATE_RIGHT){
					u8 tx = cx-1;
					if(IsSolidT(tx,cy+1) == 0){
						TorTraceAction(p,TOR_ACTION_TRACE_CLIMB_DOWN,tx,cy+1);
						TorTracePlayerCollision(p,TOR_COLLISION_TRACE_DROP_INPUT,tx,cy+1);
						TorClimbRememberTopFromStanding(p,cx,cy);
						Tor2600_StartStateScript(p, STATE_CLIMB_D, TOR2600_SCRIPT_CLIMB_D);
						continue;
					}else{
						TorTraceRejectedInput(p,TOR_REJECT_TRACE_DROP_BLOCKED,tx,cy+1);
					}
				}else{
					u8 tx = cx+1;
					if(IsSolidT(tx,cy+1) == 0){
						TorTraceAction(p,TOR_ACTION_TRACE_CLIMB_DOWN,tx,cy+1);
						TorTracePlayerCollision(p,TOR_COLLISION_TRACE_DROP_INPUT,tx,cy+1);
						TorClimbRememberTopFromStanding(p,cx,cy);
						Tor2600_StartStateScript(p, STATE_CLIMB_D, TOR2600_SCRIPT_CLIMB_D);
						continue;
					}else{
						TorTraceRejectedInput(p,TOR_REJECT_TRACE_DROP_BLOCKED,tx,cy+1);
					}
				}
			}
			if((pad[p] & BTN_LEFT)){
				if(pstate[p] & STATE_RIGHT){
					TorTraceAction(p,TOR_ACTION_TRACE_FLIP,cx,cy);
					Tor2600_StartStateScript(p, STATE_FLIP, TOR2600_SCRIPT_FLIP);
				}else{//already facing left
					if(cx && (IsSolidT(cx-1,cy) == 0)){//can move left?
						if((IsSolidT(cx-1,cy+1) == 0)){//nothing to run on?
							TorTraceAction(p,TOR_ACTION_TRACE_HOP,cx-1,cy+1);
							TorStartHop(p);
						}else{//run on ground
							TorTraceAction(p,TOR_ACTION_TRACE_RUN,cx-1,cy+1);
							Tor2600_StartStateScript(p, STATE_RUN, TOR2600_SCRIPT_WALK_A);
						}
					}else{
						TorTraceRejectedInput(p,TOR_REJECT_TRACE_SIDE_BLOCKED,cx-1,cy);
					}
				}
				continue;
			}else if((pad[p] & BTN_RIGHT)){
				if(pstate[p] & STATE_RIGHT){//already facing right
					if((cx+1 < SCREEN_TILES_H) && (IsSolidT(cx+1,cy) == 0)){//can move right?
						if((IsSolidT(cx+1,cy+1) == 0)){//nothing to run on?
							TorTraceAction(p,TOR_ACTION_TRACE_HOP,cx+1,cy+1);
							TorStartHop(p);
						}else{//run on ground
							TorTraceAction(p,TOR_ACTION_TRACE_RUN,cx+1,cy+1);
							Tor2600_StartStateScript(p, STATE_RUN, TOR2600_SCRIPT_WALK_A);
						}
					}else{
						TorTraceRejectedInput(p,TOR_REJECT_TRACE_SIDE_BLOCKED,cx+1,cy);
					}
				}else{
					TorTraceAction(p,TOR_ACTION_TRACE_FLIP,cx,cy);
					Tor2600_StartStateScript(p, STATE_FLIP, TOR2600_SCRIPT_FLIP);
				}
				continue;
			}

		}

		if((pstate[p]&127) == STATE_RUN){//outcomes: RUN(continued), IDLE, FALLING(handled above)
			if(!Tor2600_UpdateScript(p)){
				cx = px[p]>>3;
				cy = py[p]>>3;
				if(pstate[p] & STATE_RIGHT){
					if(!(pad[p] & BTN_RIGHT)){
						TorTraceRejectedInput(p,TOR_REJECT_TRACE_RELEASE_STOP,cx,cy);
						pstate[p] = STATE_IDLE|STATE_RIGHT;
						pframe[p] = IDLE_SPRITE;
					}else if(cx+1 >= SCREEN_TILES_H || IsSolidT(cx+1,cy)){
						TorTraceRejectedInput(p,TOR_REJECT_TRACE_SIDE_BLOCKED,cx+1,cy);
						pstate[p] = STATE_IDLE|STATE_RIGHT;
						pframe[p] = IDLE_SPRITE;
					}else if(!IsSolidT(cx+1,cy+1)){
						TorTraceAction(p,TOR_ACTION_TRACE_HOP,cx+1,cy+1);
						TorStartHop(p);
					}else{
						TorTraceAction(p,TOR_ACTION_TRACE_RUN,cx+1,cy+1);
						Tor2600_StartStateScript(p, STATE_RUN, TOR2600_SCRIPT_WALK_A);
					}
				}else{
					if(!(pad[p] & BTN_LEFT)){
						TorTraceRejectedInput(p,TOR_REJECT_TRACE_RELEASE_STOP,cx,cy);
						pstate[p] = STATE_IDLE;
						pframe[p] = IDLE_SPRITE;
					}else if(!cx || IsSolidT(cx-1,cy)){
						TorTraceRejectedInput(p,TOR_REJECT_TRACE_SIDE_BLOCKED,cx-1,cy);
						pstate[p] = STATE_IDLE;
						pframe[p] = IDLE_SPRITE;
					}else if(!IsSolidT(cx-1,cy+1)){
						TorTraceAction(p,TOR_ACTION_TRACE_HOP,cx-1,cy+1);
						TorStartHop(p);
					}else{
						TorTraceAction(p,TOR_ACTION_TRACE_RUN,cx-1,cy+1);
						Tor2600_StartStateScript(p, STATE_RUN, TOR2600_SCRIPT_WALK_A);
					}
				}

				if(!IsSolidT(cx,cy+1)){
					TorTracePlayerCollision(p,TOR_COLLISION_TRACE_FALL,cx,cy);
					pstate[p] = (pstate[p] & STATE_RIGHT) | STATE_FALLING;
					pftime[p] = 0;
					Tor2600_StopScript(p);
				}
				continue;
			}
		}

		if((pstate[p]&127) == STATE_CLIMB_U){//outcomes: CLIMB_U(continued), IDLE(on top), FALLING/DYING if blocked
			// Test the one latched top destination tile.  Using cx/cy here is
			// incorrect now that the 2600 script updates px/py directly: near the
			// end of the climb those moving coordinates point one tile beyond the
			// actual destination, causing layout-dependent deaths with no hazard.
			if(IsSolidT(pclimb_top_x[p],pclimb_top_y[p])){
				TorTracePlayerCollision(p,TOR_COLLISION_TRACE_CRUSH,pclimb_top_x[p],pclimb_top_y[p]);
				TorKillPlayer(p);
				continue;
			}

			if((pad[p] & BTN_DOWN) && Tor2600_ScriptRunning(p)){
				TorTraceAction(p,TOR_ACTION_TRACE_CLIMB_DOWN,cx,cy);
				Tor2600_StartStateScript(p, STATE_CLIMB_D, TOR2600_SCRIPT_CLIMB_D);
				continue;
			}else if(pad[p] & BTN_DOWN){
				TorTraceRejectedInput(p,TOR_REJECT_TRACE_SCRIPT_LOCK,cx,cy);
			}

			if(!Tor2600_UpdateScript(p)){
				TorClimbSnapToTop(p);
				pstate[p] = (pstate[p] & STATE_RIGHT) | STATE_IDLE;
				pframe[p] = IDLE_SPRITE;
				poffset[p] = 0;
			}
		}else if((pstate[p]&127) == STATE_CLIMB_D){//outcomes: CLIMB_D(continued), CLIMB_U, HANG
			// Match the old offset-based renderer: while descending, the original
			// top tile is the cell that must remain clear.  Do not follow the
			// moving px/py tile coordinates through the animation.
			if(IsSolidT(pclimb_top_x[p],pclimb_top_y[p])){
				TorTracePlayerCollision(p,TOR_COLLISION_TRACE_CRUSH,pclimb_top_x[p],pclimb_top_y[p]);
				TorKillPlayer(p);
				continue;
			}

			if(pad[p] & BTN_UP){
				TorTraceAction(p,TOR_ACTION_TRACE_CLIMB_UP,cx,cy);
				Tor2600_StartStateScript(p, STATE_CLIMB_U, TOR2600_SCRIPT_CLIMB_U);
				continue;
			}

			if(!Tor2600_UpdateScript(p)){
				TorClimbSnapToHang(p);
				pstate[p] = (pstate[p] & STATE_RIGHT) | STATE_HANG;
				pframe[p] = LAST_HANG_SPRITE;
				poffset[p] = TOR_HANG_GRACE_FRAMES;
				continue;
			}
		}else if((pstate[p]&127) == STATE_HOP){
			u8 old_x = px[p];
			u8 hit_x;
			u8 hit_y;
			Tor2600_UpdateScript(p);
			cx = px[p] >> 3;
			cy = py[p] >> 3;

			// A normal hop travels one tile.  When that tile is a gap, the leading
			// edge may contact and grab the exposed block on the far side.
			if(!TorAirTryGrabNearestLedge(p) && ((pstate[p]&127) == STATE_HOP) &&
			   TorAirSideBlocked(p,old_x,&hit_x,&hit_y)){
				// Non-exposed walls are not valid ledges.  Stop at the wall and fall
				// rather than allowing the script to place the player inside terrain.
				px[p] = old_x;
				Tor2600_StopScript(p);
				TorTraceRejectedInput(p,TOR_REJECT_TRACE_SIDE_BLOCKED,hit_x,hit_y);
				pstate[p] = (pstate[p] & STATE_RIGHT) | STATE_FALLING;
				pframe[p] = FALLING_SPRITE;
				poffset[p] = 0;
				continue;
			}

			if(!Tor2600_ScriptRunning(p) && ((pstate[p]&127) == STATE_HOP)){
				if(IsSolidT(cx,cy+1)){
					TorTracePlayerCollision(p,TOR_COLLISION_TRACE_LAND,cx,cy);
					pstate[p] = (pstate[p] & STATE_RIGHT) | STATE_IDLE;
					pframe[p] = IDLE_SPRITE;
				}else{
					TorTracePlayerCollision(p,TOR_COLLISION_TRACE_FALL,cx,cy);
					pstate[p] = (pstate[p] & STATE_RIGHT) | STATE_FALLING;
					pframe[p] = FALLING_SPRITE;
				}
				poffset[p] = 0;
						}
		}else if((pstate[p]&127) == STATE_JUMP){//outcomes: JUMP(continued), HANG, FALLING/IDLE
			u8 old_x = px[p];
			u8 hit_x;
			u8 hit_y;
			Tor2600_UpdateScript(p);
			if(!TorAirTryGrabNearestLedge(p) && ((pstate[p]&127) == STATE_JUMP) &&
			   TorAirSideBlocked(p,old_x,&hit_x,&hit_y)){
				// A push-off can pass an exposed ledge and grab it, but it may not
				// cross a solid tile in the middle of a taller wall.
				px[p] = old_x;
				Tor2600_StopScript(p);
				TorTraceRejectedInput(p,TOR_REJECT_TRACE_SIDE_BLOCKED,hit_x,hit_y);
				pstate[p] = (pstate[p] & STATE_RIGHT) | STATE_FALLING;
				pframe[p] = FALLING_SPRITE;
				poffset[p] = 0;
				continue;
			}

			if(!Tor2600_ScriptRunning(p) && ((pstate[p]&127) == STATE_JUMP)){
				cx = px[p] >> 3;
				cy = py[p] >> 3;

				if(IsSolidT(cx,cy+1)){
					TorTracePlayerCollision(p,TOR_COLLISION_TRACE_LAND,cx,cy);
					pstate[p] = (pstate[p] & STATE_RIGHT) | STATE_IDLE;
					pframe[p] = IDLE_SPRITE;
				}else{
					TorTracePlayerCollision(p,TOR_COLLISION_TRACE_FALL,cx,cy);
					pstate[p] = (pstate[p] & STATE_RIGHT) | STATE_FALLING;
					pframe[p] = FALLING_SPRITE;
				}
				poffset[p] = 0;
			}
		}
	}
	TorUpdatePlayerTrace();

	for(u8 p=0; p<=pmax; p++){
		if(pstate[p] == STATE_DEAD || pstate[p] == STATE_HISCORE)
			continue;
		s8 xoff = 0;
		s8 yoff = 0;
		// Movement actions now update px/py directly through the 2600 script table.
		// Do not add the old Uzebox arc offsets here, or hops/jumps/climbs double-move.
		SetSprite(px[p]+xoff,py[p]+yoff,pframe[p]+(p*48),(pstate[p]&STATE_RIGHT)?0:SPRITE_FLIP_X);
	//	if(((pstate[p]&127) == STATE_CLIMB_D))
	//		WaitVsync(2);
	}

	// next frame starts from next player
	first_frame_player = start + 1;
	if(first_frame_player > pmax)
		first_frame_player = 0;

	return num_alive;
}

void LoadMap(const u8 *map){
	WaitVsync(1);
	global_frame = 0;
	beam_drop_count = 0;
#if TOR_PARITY_DEBUG
	tor_hazard_trace_flags = 0;
	tor_hazard_trace_x = 255;
	tor_hazard_trace_y = 255;
	tor_hazard_select_flags = 0;
	tor_hazard_select_candidate = 255;
	tor_hazard_select_result = 255;
	tor_hazard_select_attempts = 0;
	tor_hazard_select_extra = 255;
	tor_hazard_select_count = 0;
	tor_hazard_select_frame = 0;
#endif
	TorResetPlayerTrace();

	beam_v_next = 0;
	beam_v_x = 255;

	beam_vw_next = 0;
	beam_vw_x[0] = 255;
	beam_vw_x[1] = 255;

	beam_h_next = 0;
	beam_h_y = 255;

	for(u8 i=0; i<3; i++){
		beam_v_tall_next[i] = 0;
		beam_v_tall_x[i] = 255;
	}

	island_dissolve_next = 0;
	island_dissolve_x[0] = 255;
	island_dissolve_x[1] = 255;

	if(!(game_state & GS_TITLE_SCREEN))
		ClearVram();
	PopulateStars();

	u8 h = pgm_read_byte(map++);
	for(u8 i=0; i<MAX_PLAYERS; i++){
		pclimb_top_x[i] = 0;
		pclimb_top_y[i] = 0;
		if(i > pmax){
			map += 2;
			continue;
		}
		px[i] = (pgm_read_byte(map++))*8;
		py[i] = ((SCREEN_TILES_V-1)-pgm_read_byte(map++))*8;
		pframe[i] = 32;
		pftime[i] = 0;
		poffset[i] = 0;
		tor_ai_state[i] = 0;
		Tor2600_StopScript(i);
		if(px[i] < (SCREEN_TILES_H/2)*8)
			pstate[i] = STATE_IDLE|STATE_RIGHT;
		else
			pstate[i] = STATE_IDLE;
#if TOR_PARITY_DEBUG
		tor_player_trace_state[i] = pstate[i];
		tor_player_state_frames[i] = 0;
		tor_player_trace_flags[i] = TOR_PLAYER_TRACE_STATE_CHANGE;
#endif
	}
	u8 bits = 0;
	u8 t;
	for(u8 y=SCREEN_TILES_V-h; y<SCREEN_TILES_V; y++){
		bits = 0;
		u16 voff = y*VRAM_TILES_H;
		for(u8 x=0;x<SCREEN_TILES_H;x++){
			if(!bits){
				t = pgm_read_byte(map++);
				bits = 8;
			}
			if(t&128){
				vram[voff] = TorGroundMapTile(voff);
			}//else if(y == SCREEN_TILES_V-1)//set initial lava tiles so animation works right
			//	SetTile(x,y,FIRST_LAVA_TILE+1);
			t<<=1;
			bits--;
			voff++;
		}
	}

	//for(u8 i=0;i<VRAM_TILES_H;i++)
	//	lava_restore[i] = vram[(VRAM_TILES_H*(SCREEN_TILES_V-1))+i];
	for(u8 i=0; i<SCREEN_TILES_H; i++)
		tor_lava_restore[i] =
			vram[(VRAM_TILES_H*(SCREEN_TILES_V-1))+i];
}

#if TOR_BUILD_EX
static u8 __attribute__((noinline)) TorReadSectorTable(u8 base, u8 count, u16 *dst){
	for(u8 i = 0; i < count; i++){
		u16 off = (u16)(base + i) * 4U;
		if(ram_tiles[off+2] || ram_tiles[off+3])
			return 0;
		dst[i] = (u16)ram_tiles[off] | ((u16)ram_tiles[off+1] << 8);
	}
	return 1;
}

static u8 TorReadResourceDirectory(void){
	if(!TorReadSectorTable(0, 14U, tor_logo_sector) ||
	   !TorReadSectorTable(TOR_RESOURCE_INTRO, 5U, tor_resource_sector))
		return 0;
	/* The exact 30x16 title is appended after dconvert as a 300-byte,
	 * five-bit-per-tile asset. Its sector also serves as the end marker for
	 * the final menu-blip resource. */
	tor_resource_sector[5] = TOR_TITLE_MAP_SECTOR;

	if(!tor_resource_sector[0])
		return 0;
	for(u8 i=1; i<6; i++){
		if(tor_resource_sector[i-1] >= tor_resource_sector[i])
			return 0;
	}
	return 1;
}

static u8 __attribute__((noinline)) TorSeekResourceSector(u16 sector){
	FS_Select_Cluster(&sd_struct,tor_resource_cluster);
	while(sector--){
		if(FS_Next_Sector(&sd_struct))
			return 0;
	}
	return 1;
}

static u8 __attribute__((noinline)) TorCopyResourceBytesToSpi(u16 first, u32 bytes, u32 dst){
	if(!bytes || dst+bytes > SPIROFF_VAR_START || !TorSeekResourceSector(first))
		return 0;

	while(bytes){
		if(FS_Read_Sector(&sd_struct))
			return 0;

		u16 chunk = (bytes > 512UL) ? 512U : (u16)bytes;
		SpiRamSeqWriteStart((u8)(dst>>16),(u16)(dst&0xffff));
		for(u16 i=0; i<chunk; i++)
			SpiRamSeqWriteU8(ram_tiles[i]);
		SpiRamSeqWriteEnd();

		dst += chunk;
		bytes -= chunk;
		if(bytes && FS_Next_Sector(&sd_struct))
			return 0;
	}
	return 1;
}

static u8 __attribute__((noinline)) TorCopyResourceRangeToSpi(u16 first, u16 end, u32 dst){
	if(first >= end)
		return 0;
	return TorCopyResourceBytesToSpi(first, (u32)(end-first)*512UL, dst);
}

static u8 TorPrepareMenuSfx(void){
	u16 click_first = tor_resource_sector[
		TOR_RESOURCE_MENU_CLICK-TOR_RESOURCE_INTRO
	];
	u16 blip_first = tor_resource_sector[
		TOR_RESOURCE_MENU_BLIP-TOR_RESOURCE_INTRO
	];

	if(!TorCopyResourceBytesToSpi(
		click_first,
		TOR_ADPCM_MENU_CLICK_BYTES,
		TOR_SPI_SFX_CLICK_ADDR
	))
		return 0;
	if(!TorCopyResourceBytesToSpi(
		blip_first,
		TOR_ADPCM_MENU_BLIP_BYTES,
		TOR_SPI_SFX_BLIP_ADDR
	))
		return 0;

	return 1;
}

static u8 TorResourcesAvailable(void){
	return !(game_state & (GS_NO_SD|GS_NO_SPIR));
}

static u8 TorAdpcmCacheFailure(void){
	game_state |= GS_NO_SD;
	game_state &= ~GS_SONG_LOADED;
	tor_adpcm_cache = TOR_ADPCM_SONG_NONE;
	return 0;
}

/*
 * Keep only the level tail that survives the title overlay.  A cold boot does
 * not need to copy the level prefix because the title stream immediately
 * overwrites that same sector-rounded prefix.  Starting a match later repairs
 * the overwritten prefix with TorPrepareLevelCache().
 */
static u8 TorPrepareTitleCache(void){
	u16 title_first = tor_resource_sector[
		TOR_RESOURCE_TITLE-TOR_RESOURCE_INTRO
	];
	u16 title_end = tor_resource_sector[
		TOR_RESOURCE_LEVEL-TOR_RESOURCE_INTRO
	];
	u16 level_first = title_end;
	u16 level_end = tor_resource_sector[
		TOR_RESOURCE_MENU_CLICK-TOR_RESOURCE_INTRO
	];
	u16 title_sectors = title_end-title_first;
	u16 level_tail_first = level_first+title_sectors;

	TorQuietExMixerNow();
	game_state &= ~GS_SONG_LOADED;

	if(tor_adpcm_cache == TOR_ADPCM_SONG_TITLE)
		return 1;

	if(tor_adpcm_cache != TOR_ADPCM_SONG_LEVEL &&
	   level_tail_first < level_end){
		if(!TorCopyResourceRangeToSpi(
			level_tail_first,
			level_end,
			SPIROFF_AUDIO_START+((u32)title_sectors*512UL)
		))
			return TorAdpcmCacheFailure();
	}

	if(!TorCopyResourceRangeToSpi(
		title_first,
		title_end,
		SPIROFF_AUDIO_START
	))
		return TorAdpcmCacheFailure();

	tor_adpcm_cache = TOR_ADPCM_SONG_TITLE;
	return 1;
}

/*
 * The title overlay ends on a sector boundary.  Restore exactly that many
 * sectors from the start of the level resource; its remaining sectors never
 * left SPI RAM.
 */
static u8 TorPrepareLevelCache(void){
	u16 title_first = tor_resource_sector[
		TOR_RESOURCE_TITLE-TOR_RESOURCE_INTRO
	];
	u16 level_first = tor_resource_sector[
		TOR_RESOURCE_LEVEL-TOR_RESOURCE_INTRO
	];
	u16 level_end = tor_resource_sector[
		TOR_RESOURCE_MENU_CLICK-TOR_RESOURCE_INTRO
	];

	TorQuietExMixerNow();
	game_state &= ~GS_SONG_LOADED;

	if(tor_adpcm_cache == TOR_ADPCM_SONG_LEVEL)
		return 1;

	if(tor_adpcm_cache == TOR_ADPCM_SONG_TITLE){
		u16 repair_end = level_first+(level_first-title_first);
		if(repair_end > level_end)
			repair_end = level_end;
		if(!TorCopyResourceRangeToSpi(
			level_first,
			repair_end,
			SPIROFF_AUDIO_START
		))
			return TorAdpcmCacheFailure();
	}else{
		if(!TorCopyResourceRangeToSpi(
			level_first,
			level_end,
			SPIROFF_AUDIO_START
		))
			return TorAdpcmCacheFailure();
	}

	tor_adpcm_cache = TOR_ADPCM_SONG_LEVEL;
	return 1;
}

u8 LoadSpiRamSong(u8 song){
	u8 resource;
	u8 dir_index;
	u32 byte_length;
	u32 start_offset = 0;

	if(song == TOR_ADPCM_SONG_TITLE){
		resource = TOR_RESOURCE_TITLE;
		byte_length = TOR_ADPCM_TITLE_BYTES;
	}else if(song == TOR_ADPCM_SONG_LEVEL){
		resource = TOR_RESOURCE_LEVEL;
		byte_length = TOR_ADPCM_LEVEL_BYTES;
		start_offset = TOR_ADPCM_LEVEL_LOOP_SKIP_BYTES;
	}else{
		return 0;
	}
	dir_index = resource-TOR_RESOURCE_INTRO;

	if(!TorResourcesAvailable())
		return 0;

	u16 first = tor_resource_sector[dir_index];
	u16 end = tor_resource_sector[dir_index+1];
	if(byte_length > (u32)(end-first)*512UL)
		return 0;
	if(start_offset >= byte_length)
		return 0;
	byte_length -= start_offset;

	/*
	 * TitleScreenSetup can be re-entered after backing out of a setup menu.
	 * If its looping ADPCM is already active, preserve its decoder position
	 * instead of restarting the song after the screen fade.
	 */
	if(tor_adpcm_cache == song && TorAdpcmIsPlaying()){
		game_state |= GS_SONG_LOADED;
		return 1;
	}

	if(song == TOR_ADPCM_SONG_TITLE){
		if(!TorPrepareTitleCache())
			return 0;
	}else{
		if(!TorPrepareLevelCache())
			return 0;
	}

	/* EX has no MIDI mixer. Keep output disabled while replacing/priming
	 * banks so no stale or uninitialized sample can be played. */
	TorCustomMixerDisable();
	TorCustomMixerSilence();
	TorAdpcmStart(
		SPIROFF_AUDIO_START+start_offset,
		byte_length,
		192,
		1
	);
	TorAdpcmMixInactiveBank();
	TorCustomMixerEnable();
	game_state |= GS_SONG_LOADED;
	return 1;
}

static void __attribute__((noinline)) TorStartSongEx(u8 song){
	if(LoadSpiRamSong(song))
		return;

	TorAdpcmStop();
	game_state &= ~GS_SONG_LOADED;
	tor_adpcm_cache = TOR_ADPCM_SONG_NONE;
	if(song == TOR_ADPCM_SONG_TITLE)
		TorCustomMixerSilence();
}

static void TorStartTitleMusic(){
	TorStartSongEx(TOR_ADPCM_SONG_TITLE);
}

static void TorStartGameplayMusic(){
	TorStartSongEx(TOR_ADPCM_SONG_LEVEL);
}
#else
static void TorStartTitleMusic(void){
	game_state &= ~GS_SONG_LOADED;
	StartSong(mus_title);
}

static void TorStartGameplayMusic(void){
	game_state &= ~GS_SONG_LOADED;
	StartSong(mus_level);
}
#endif

#if TOR_BUILD_EX
/*
 * Foreground SPI-RAM read for title/logo resources. The EX build is back on
 * the stable frame-bank ADPCM mixer, so audio only touches SPI from
 * TorAdpcmMixInactiveBank() after WaitVsync returns. Keeping this as a small
 * burst loop preserves the previous call sites without depending on the
 * experimental scanline mixer's private SPI-window state.
 */
static void __attribute__((noinline)) TorSpiRamReadWindowed(u32 src, u8 *dst, u16 bytes){
	SpiRamSeqReadStart((u8)(src >> 16),(u16)(src & 0xffff));
	while(bytes--)
		*dst++ = SpiRamSeqReadU8();
	SpiRamSeqReadEnd();
}



/* gconvert emits every DA frame as a fixed 10x2 map and none uses a RAM-tile
 * index above 19. Keep those build-time facts out of the runtime renderer:
 * always stage 20 map bytes and 20 tile slots. Reading unused tail bytes on
 * early frames is harmless because their maps never reference those slots. */
#define TOR_DA_MAP_W 10U
#define TOR_DA_MAP_H 2U
#define TOR_DA_MAP_BYTES (TOR_DA_MAP_W*TOR_DA_MAP_H)
#define TOR_DA_TILE_BYTES (20U*64U)
#define TOR_DA_FRAME_COUNT 7U
/* Seven reveal frames, five frame-5/6 hold steps, then frames 5..0. */
#define TOR_DA_SEQUENCE_FRAMES ((TOR_DA_FRAME_COUNT*2U)+4U)
static u8 TorReadTitleMapSector(void){
	return TorSeekResourceSector(TOR_TITLE_MAP_SECTOR) && !FS_Read_Sector(&sd_struct);
}

static void TorDrawTitleMap(void){
	/* Decode the exact original 30x16 title directly from the SD sector buffer
	 * into vram[].  Blank title-map cells become deterministic star/moon tiles,
	 * so no persistent 300-byte title-map mirror is needed in SRAM. */
	u16 bits=0;
	u8 bit_count=0;
	u16 src=0;
	if(!TorReadTitleMapSector()){
		for(u16 i=0; i<TOR_TITLE_MAP_TILES; i++)
			vram[i] = TorStarMapTile(i);
		return;
	}
	for(u16 i=0; i<TOR_TITLE_MAP_TILES; i++){
		while(bit_count < 5U){
			bits |= (u16)ram_tiles[src++] << bit_count;
			bit_count += 8U;
		}
		u8 tile = (u8)(bits & 31U);
		vram[i] = tile ? (u8)(tile+RAM_TILES_COUNT) : TorStarMapTile(i);
		bits >>= 5;
		bit_count -= 5U;
	}
}

__attribute__((noinline))
static void TorClearScreenToRomBlank(void){
	/* In Mode 3, indices below RAM_TILES_COUNT select mutable RAM tiles. */
	memset(vram, RAM_TILES_COUNT, VRAM_SIZE);
}


static void __attribute__((noinline)) TorDrawD3thLogoFrame(u8 frame){
	/* Leave the last valid frame in VRAM if a future sequence edit ever
	 * attempts to step beyond the seven resources. */
	if(frame >= TOR_DA_FRAME_COUNT)
		return;
	u32 map_addr = (u32)tor_logo_sector[frame*2U]*512UL;
	u32 tile_addr = (u32)tor_logo_sector[frame*2U+1U]*512UL;

	TorSpiRamReadWindowed(map_addr+2UL,ram_tiles,TOR_DA_MAP_BYTES);
	u8 *map = ram_tiles;
	for(u8 y=10U; y<10U+TOR_DA_MAP_H; y++){
		u16 off = (u16)y*VRAM_TILES_H+10U;
		for(u8 x=0; x<TOR_DA_MAP_W; x++)
			vram[off+x] = *map++;
	}
	TorSpiRamReadWindowed(tile_addr,ram_tiles,TOR_DA_TILE_BYTES);
}
#else
static void TorDrawTitleMap(void){
	DrawMapRLE(0,0,(const char *)title_map);
}
#endif

const char ub_string[] PROGMEM = {'U','Z','E','B','O','X'};
static const char tor_text_pad[] PROGMEM = {'P','A','D',0};
static const char tor_text_on[] PROGMEM = {'O','N',0};
static const char tor_text_off[] PROGMEM = {'O','F','F',0};
#if TOR_BUILD_EX
static const char tor_text_uzenet[] PROGMEM = {'U','Z','E','N','E','T',0};
static const char tor_text_connecting_uzenet[] PROGMEM = {
	'C','O','N','N','E','C','T','I','N','G',0
};
static const char tor_text_uzenet_error[] PROGMEM = {
	'U','Z','E','N','E','T',' ','E','R','R','O','R',0
};
static const char tor_text_error_num[] PROGMEM = {'E','R','R','O','R',0};
static const char tor_text_press_button[] PROGMEM = {
	'P','R','E','S','S',' ','A',' ','B','U','T','T','O','N',0
};
static const char tor_text_select_cancel[] PROGMEM = {
	'S','E','L','E','C','T',' ','T','O',' ','C','A','N','C','E','L',0
};
#endif
static const char tor_credits_tbl[] PROGMEM =
	"\x03\x01" "CREDITS\0"
	"\x03\x04" "ORIGINAL VERSION a_`f\0"
	"\x06\x05" "BY FLATGUB\0"
	"\x03\x08" "Cec PETSCII TITLE GFX\0"
	"\x06\x09" "BY WORRIOR`\0"
	"\x03\x0C" "ae__ PORT INSPIRATION\0"
	"\x06\x0D" "BY DIONOID\0"
	"\x03\x10" "UZEBOX PORT a_ac\0"
	"\x06\x11" "BY LEE WEBER\0"
	"\x03\x16" "THANKS FOR THE INTEREST\0"
	"\x04\x17" "UZEBOX FORUM MEMBERS]\0"
	"\xFF";

void Intro(){
	ResetSprites();
	ClearVram();
	FadeOut(0,1);
	PopulateStars();
	FadeIn(4,0);

	for(u8 i=0;i<6;i++){//copy over text data to ram_tiles(so we can recolor a bit)
		char c = pgm_read_byte(&ub_string[i])-28;
		for(u8 j=0;j<64;j++){
			u8 t = pgm_read_byte(&tile_data[(c*64)+j]);
			if(t)
				ram_tiles[(i*64)+j] = t&0b00000111;
		}
	}
	u8 x_start = ((SCREEN_TILES_H/2)-(6/2));
	for(u8 i=0;i<6;i++){//each letter
		for(u8 y=0;y<12;y++){//each falling position
			for(u8 j=0;j<y;j++)//draw beam above
				vram[x_start+i+(j*VRAM_TILES_H)] = RAM_TILES_COUNT+27+((y>>1)%2);
			vram[x_start+i+(y*VRAM_TILES_H)] = i;//point to ram_tile[] version of font tiles
			for(u8 j=0;j<2;j++)
				TorAnimWait();
		}
		u16 voff = x_start+i;//restore star column
		for(u8 i=0; i<SCREEN_TILES_V; i++){
			vram[voff] = TorStarMapTile(voff);
			voff += VRAM_TILES_H;
		}
		vram[x_start+i+(x_start*VRAM_TILES_H)] = i;
		//TriggerFx(TOR_PATCH_MENU_MOVE,255,1);
	}
	for(u8 i=0;i<120;i++){
		TorAnimWait();
		for(u8 j=0;j<2+(i/10);j++)
			ram_tiles[GetPrngNumber(0)%(64*6)] = 0;
		if(i == 45)
			FadeOut(8,0);
	}
	ClearVram();
	FadeIn(4,0);
	TorPrintTable(tor_credits_tbl);

	// Set up optional SD/SPI-RAM resources while the credits are visible.
	WaitVsync(1);
	ClearVsyncCounter();
#if TOR_BUILD_EX
	sd_struct.bufp = &(ram_tiles[0]);
	tor_adpcm_cache = TOR_ADPCM_SONG_NONE;
	game_state &= ~(GS_NO_SD|GS_NO_SPIR|GS_SONG_LOADED);

	u8 res = FS_Init(&sd_struct);
	if(res != 0U){
		/*
		 * The SPI-RAM driver requires SD initialization first so the card is
		 * deselected.
		 */
		game_state |= GS_NO_SD|GS_NO_SPIR;
	}else{
		if(!SpiRamInit()){
			game_state |= GS_NO_SPIR;
		}else{
			TorSpiRestoreSetReady(1);
			u32 file_pos = FS_Find(&sd_struct,
				((u16)('T') << 8) | ((u16)('O')),
				((u16)('W') << 8) | ((u16)('E')),
				((u16)('R') << 8) | ((u16)('U') ),
				((u16)('B') << 8) | ((u16)('L') ),
				((u16)('D') << 8) | ((u16)('A') ),
				((u16)('T') << 8) | ((u16)(0)));

			if(file_pos == 0U){
				game_state |= GS_NO_SD;
			}else{
				tor_resource_cluster = file_pos;
				FS_Select_Cluster(&sd_struct,tor_resource_cluster);
				if(FS_Read_Sector(&sd_struct) ||
				   !TorReadResourceDirectory() ||
				   !TorPrepareMenuSfx() ||
				   !TorCopyResourceRangeToSpi(
					   0,
					   tor_resource_sector[TOR_RESOURCE_TITLE-TOR_RESOURCE_INTRO],
					   0
				   )){
					game_state |= GS_NO_SD;
				}
			}
		}
	}

	if(!TorResourcesAvailable()){
		TorAdpcmStop();
		TorCustomMixerSilence();
		ClearVram();
		TorPrint(4,10,PSTR("TOWRUBEX REQUIRES"));
		TorPrint(4,12,PSTR("SD + 128K SPI RAM"));
		while(1)
			WaitVsync(1);
	}

	/*
	 * Intro audio and DA graphics share SPI RAM. Logo reads are split into
	 * bounded foreground bursts synchronized to the generic mixer safe windows,
	 * so they cannot collide with the scanline audio producer.
	 */
	if(TorResourcesAvailable()){
		s16 frames_left = 180-GetVsyncCounter();
		if(frames_left > 0)
			WaitVsync(frames_left);
		FadeOut(4,1);
		ClearVram();
		memset(ram_tiles, 0, RAM_TILES_COUNT*64);
		TorClearScreenToRomBlank();
		WaitVsync(1);
		FadeIn(2,0);

		u8 intro_index = TOR_RESOURCE_INTRO-TOR_RESOURCE_INTRO;
		u32 intro_start = (u32)tor_resource_sector[intro_index]*512UL;
		TorCustomMixerDisable();
		TorCustomMixerSilence();
		TorAdpcmStart(
			intro_start,
			TOR_ADPCM_INTRO_BYTES,
			192,
			0
		);
		TorAdpcmMixInactiveBank();
		TorCustomMixerEnable();

		for(u8 frame=0;frame<TOR_DA_SEQUENCE_FRAMES;frame++){
			u8 f;
			if(frame < TOR_DA_FRAME_COUNT)
				f = frame;
			else if(frame <= TOR_DA_FRAME_COUNT+4U)
				f = 5+(frame&2 ? 0:1);
			else
				f = (TOR_DA_SEQUENCE_FRAMES-1U)-frame;
			if(frame == TOR_DA_FRAME_COUNT+4U)
				WaitVsync(100);

			TorDrawD3thLogoFrame(f);
			if(frame > 8)
				WaitVsync(6);
			else
				WaitVsync(10);
		}
		/*
		 * The logo frames are displayed through Mode 3 RAM-tile indices 0..19.
		 * After the logo, the title preload and SD sector reads reuse ram_tiles[]
		 * as a scratch buffer.  If the old logo VRAM remains visible while that
		 * happens, the screen briefly shows whatever bytes were loaded into those
		 * RAM-tile slots. Retire the final one-pixel reverse frame to ROM blank,
		 * wait for one complete frame, and only then fade to black. This also lets
		 * the preload overwrite ram_tiles[] without exposing mutable tile data.
		 */
		TorClearScreenToRomBlank();
		WaitVsync(1);
		FadeOut(2,1);
		WaitVsync(56);
		TorAdpcmStop();
	}

	/*
	 * Cache the title plus only the level tail that the title does not
	 * overwrite.  TitleScreenSetup starts playback once, after Intro returns.
	 */
	if(TorResourcesAvailable())
		TorPrepareTitleCache();
#endif
	if(GetVsyncCounter() < 120)
		WaitVsync(120-GetVsyncCounter());
#if TOR_BUILD_EX
	/* Stay black on a safe ROM-tile screen. main() draws the real title after
	 * Intro returns, then starts the title fade-in. */
	TorClearScreenToRomBlank();
#else
	FadeOut(3,1);
	FadeIn(1,0);
#endif

	
}




void PopulateStars(){
	for(u16 i=0; i<VRAM_SIZE; i++){//this will draw the built-in moon map as well
		if(vram[i] > RAM_TILES_COUNT)//avoid any non-zero tile(ClearVram() isn't called if title screen is active)
			continue;
		vram[i] = TorStarMapTile(i);
	}
}


void AnimateStars(){
	u8 star_count = (VRAM_TILES_H/16);//(VRAM_TILES_H/8);
	while(star_count--){//animate stars randomly
		u16 voff = (u16)(GetPrngNumber(0)%(VRAM_SIZE-VRAM_TILES_H));
		u8 t = vram[voff];
		if(t < RAM_TILES_COUNT+FIRST_STAR_TILE || t > RAM_TILES_COUNT+LAST_STAR_TILE)
			continue;
		if(t < RAM_TILES_COUNT+FIRST_STAR_TILE+(NUM_STAR_TILES/2))
			vram[voff] += (NUM_STAR_TILES/2);
		else
			vram[voff] -= (NUM_STAR_TILES/2);
	}
}

void AnimateLava(){//this first saves the original tiles before overwriting(restored next frame)
//TODO ONLY USE SPRITES OVER CRUMBLING, SAVE THE RAM+CYCLES FOR 4P AND MUSIC
	if((global_frame&3) == 1)
		lava_timer = (lava_timer+1)%(NUM_LAVA_TILES/4);//0-7
//TorPrintInt(8,10,lava_timer);WaitVsync(60);
	u16 voff = VRAM_TILES_H*(SCREEN_TILES_V-1);

	// Four columns at most participate in one dissolve event.  Reuse fixed
	// sprite slots immediately after the player sprites so repeated calls from
	// pause/victory loops overwrite the same entries instead of consuming the
	// sprite list every frame.
	for(u8 i=0; i<4 && (u8)(sprite_num+i)<MAX_SPRITES; i++)
		sprites[sprite_num+i].flags = SPRITE_OFF;
	u8 dissolve_lava_sprites = 0;

	for(u8 i=0;i<SCREEN_TILES_H;i++){
		u8 t = vram[voff];
		
		if(TorTileIsGround(t)){
			// Normal ground has a dedicated lava-overlay version.
			tor_lava_restore[i] = t;
			t -= RAM_TILES_COUNT+FIRST_GROUND_TILE;//0-2
			t *= NUM_LAVA_FRAMES;
			t += (RAM_TILES_COUNT+FIRST_LAVA_TILE+NUM_LAVA_FRAMES);
			vram[voff] = t+lava_timer;
		}else if(t >= RAM_TILES_COUNT+FIRST_GROUND_DISSOLVE_TILE &&
		         t <= RAM_TILES_COUNT+LAST_GROUND_DISSOLVE_TILE){
			// The tile sheet has dissolve artwork and the sprite sheet has eight
			// transparent lava-overlay frames.  Keep the crumbling tile in VRAM and
			// composite the animated lava over its lower pixels with a sprite; using
			// the plain dissolve tile alone made the bottom row look cut out of the
			// lava strip.
			tor_lava_restore[i] = t;
			if(dissolve_lava_sprites < 4 &&
			   (u8)(sprite_num+dissolve_lava_sprites) < MAX_SPRITES){
				u8 si = sprite_num+dissolve_lava_sprites++;
				sprites[si].x = i<<3;
				sprites[si].y = (SCREEN_TILES_V-1)<<3;
				sprites[si].tileIndex = FIRST_LAVA_SPRITE+lava_timer;
				sprites[si].flags = 0;
			}
		}else if(TorTileIsAnyGround(t)){
			// Keep horizontal-beam ground artwork visible on the bottom row.
			tor_lava_restore[i] = t;
		}else if(!TorTileIsBeamBlock(t)){
			tor_lava_restore[i] = t;
			vram[voff] = RAM_TILES_COUNT+FIRST_LAVA_TILE+lava_timer;
		}else{//otherwise don't draw over beam blocks
			tor_lava_restore[i] = 255;
		}
		voff++;
	}
}

void RestoreLavaStrip(){//restore the tiles drawn over with lava tiles
	for(u8 i=0; i<SCREEN_TILES_H; i++){
		u8 t = tor_lava_restore[i];
		if(t == 255)
			continue;
		vram[(VRAM_TILES_H*(SCREEN_TILES_V-1))+i] = t;
	}
}

static u8 TorTileIsGround(u8 t){
	return (t >= RAM_TILES_COUNT+FIRST_GROUND_TILE &&
	        t <= RAM_TILES_COUNT+LAST_GROUND_TILE);
}

static u8 TorTileIsAnyGround(u8 t){
	return (t >= RAM_TILES_COUNT+FIRST_GROUND_TILE &&
	        t <= RAM_TILES_COUNT+LAST_GROUND_BEAM_TILE);
}

static u8 TorTileIsGroundLavaOverlay(u8 t){
	// The first lava animation group is empty lava.  Remaining groups are
	// normal ground composited with lava and therefore still support a beam.
	return (t >= RAM_TILES_COUNT+FIRST_LAVA_TILE+NUM_LAVA_FRAMES &&
	        t <= RAM_TILES_COUNT+LAST_LAVA_TILE);
}

static u8 TorTileSupportsVerticalBeam(u8 t){
	return TorTileIsAnyGround(t) || TorTileIsGroundLavaOverlay(t);
}

static u16 TorFindVerticalBeamLanding(u8 x){
	u16 voff = x;
	for(u8 y=0; y<SCREEN_TILES_V-1; y++){
		u16 below = voff + VRAM_TILES_H;
		if(TorTileSupportsVerticalBeam(vram[below]))
			return voff;
		voff = below;
	}
	// No terrain in the column: the falling block occupies the bottom row
	// rather than floating one tile above an empty lava cell.
	return voff;
}

static void TorSetPermanentGround(u16 voff){
	u8 ground = TorGroundMapTile(voff);
	vram[voff] = ground;
	if(voff >= (u16)(SCREEN_TILES_V-1)*VRAM_TILES_H &&
	   voff < (u16)(SCREEN_TILES_V-1)*VRAM_TILES_H+SCREEN_TILES_H){
		u8 x = (u8)(voff-((u16)(SCREEN_TILES_V-1)*VRAM_TILES_H));
		tor_lava_restore[x] = ground;
	}
}


static u8 TorTileIsBeamBlock(u8 t){
	return (t >= RAM_TILES_COUNT+FIRST_BEAM_BLOCK_TILE &&
	        t <= RAM_TILES_COUNT+LAST_BEAM_BLOCK_TILE);
}

static void TorRespawnTitlePlayer(u8 p){
	// The title screen is a playable attract/demo arena, not a real round.
	// Falling into lava should therefore reset the character immediately with
	// no explosion, high-score entry, round-end state, or title-flow change.
	const u8 *spawn = practice_map + 1 + ((u16)p * 2U);
	u8 spawn_x = pgm_read_byte(spawn++);
	u8 spawn_height = pgm_read_byte(spawn);

	px[p] = spawn_x << 3;
	py[p] = ((SCREEN_TILES_V-1) - spawn_height) << 3;
	pframe[p] = IDLE_SPRITE;
	pftime[p] = 0;
	poffset[p] = 0;
	pclimb_top_x[p] = 0;
	pclimb_top_y[p] = 0;
	Tor2600_StopScript(p);
	tor_ai_state[p] = 0;
	pstate[p] = STATE_IDLE | ((px[p] < (SCREEN_TILES_H/2)*8) ? STATE_RIGHT : 0);
	last_pad[p] = pad[p];
	Tor2600_ClampPlayer(p);
}

static void TorKillPlayerNow(u8 p){
	if(game_state & GS_TITLE_SCREEN){
		TorRespawnTitlePlayer(p);
		return;
	}
	if(pstate[p] >= STATE_DYING)
		return;
#if TOR_PARITY_DEBUG
	if(p < MAX_PLAYERS)
		tor_player_trace_flags[p] |= TOR_PLAYER_TRACE_KILLED;
#endif
	Tor2600_StopScript(p);
	pstate[p] = STATE_DYING;
	pframe[p] = FIRST_DYING_FRAME;
	pftime[p] = STATE_DYING_DELAY;
	poffset[p] = 0;
//	TriggerFx(TOR_PATCH_GAMEPLAY_FIRST,255,1);
}

static void TorKillPlayer(u8 p){
	TorKillPlayerNow(p);
}

static void CheckPlayerHitReason(u8 x, u8 y, u8 reason){
	for(u8 p=0;p<=pmax;p++){
		u8 x0,x1,y0,y1;

		if(pstate[p] >= STATE_DYING)
			continue;

		x0 = px[p] >> 3;
		x1 = (px[p]+7) >> 3;
		y0 = py[p] >> 3;
		y1 = (py[p]+7) >> 3;

		if(x >= x0 && x <= x1 && y >= y0 && y <= y1){
			TorTracePlayerDeath(p, reason, x, y);
			TorKillPlayer(p);
		}
	}
}

static void CheckPlayerHitColumnReason(u8 x, u8 reason){
	for(u8 p=0;p<=pmax;p++){
		u8 x0,x1;

		if(pstate[p] >= STATE_DYING)
			continue;

		x0 = px[p] >> 3;
		x1 = (px[p]+7) >> 3;

		if(x >= x0 && x <= x1){
			TorTracePlayerDeath(p, reason, x, 255);
			TorKillPlayer(p);
		}
	}
}

static void CheckPlayerHitRowReason(u8 y, u8 reason){
	for(u8 p=0;p<=pmax;p++){
		u8 y0,y1;

		if(pstate[p] >= STATE_DYING)
			continue;

		y0 = py[p] >> 3;
		y1 = (py[p]+7) >> 3;

		if(y >= y0 && y <= y1){
			TorTracePlayerDeath(p, reason, 255, y);
			TorKillPlayer(p);
		}
	}
}

void CheckPlayerHit(u8 x, u8 y){
	CheckPlayerHitReason(x, y, TOR_DEATH_TRACE_POINT);
}

void CheckPlayerHitColumn(u8 x){
	CheckPlayerHitColumnReason(x, TOR_DEATH_TRACE_POINT);
}

void CheckPlayerHitRow(u8 y){
	CheckPlayerHitRowReason(y, TOR_DEATH_TRACE_POINT);
}

/*
void RestoreStarColumn(u8 x){//this needs to be adjusted if SCREEN_TILES_V is modified from 24
	u16 voff = x;

	vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H; vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H;
	vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H; vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H;
	vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H; vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H;
	vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H; vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H;
	vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H; vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H;
	vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H; vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H;
	vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H; vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H;
	vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H; vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H;
	vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H; vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H;
	vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H; vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H;
	vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H; vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H;
	vram[voff] = TorStarMapTile(voff); voff += VRAM_TILES_H; vram[voff] = TorStarMapTile(voff);

}
*/
/*
void RestoreStarRow(u8 y){
	u16 voff = y*VRAM_TILES_H;
	vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++);
	vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++);
	vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++);
	vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++);
	vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++);
	vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++);
	vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++);
	vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++);
	vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++);
	vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff++); vram[voff] = TorStarMapTile(voff);
}
*/
void DropTilesAbove(u8 y){
	for(s16 i = (s16)((u16)y*(u16)VRAM_TILES_H) - 1; i >= (s16)VRAM_TILES_H; i--){
		if(vram[i] < RAM_TILES_COUNT+FIRST_GROUND_TILE ||
		   vram[i] > RAM_TILES_COUNT+FIRST_GROUND_TILE+NUM_GROUND_UNIQUE_TILES){
			vram[i+VRAM_TILES_H] = TorStarMapTile(i+VRAM_TILES_H);
			continue;
		}
		u8 t = TorStarMapTile(i);
		if(vram[i] >= RAM_TILES_COUNT+FIRST_GROUND_TILE &&
		   t < RAM_TILES_COUNT+FIRST_GROUND_TILE+NUM_GROUND_UNIQUE_TILES)
			vram[i+VRAM_TILES_H] = vram[i];

		vram[i] = TorStarMapTile(i);
	}
}

u8 FindGroundColumn(void){
	u8 attempts = 32;
	u16 base = (u16)(SCREEN_TILES_V-2)*(u16)VRAM_TILES_H;

	// 1) Try random columns a few times
	while(attempts--){
		u8 x = 1 + (GetPrngNumber(0) % (SCREEN_TILES_H-2));
		u8 t = vram[base + x];
		if(TorTileIsGround(t))
			return x;
	}

	// 2) Fallback: scan from left or right
	if(GetPrngNumber(0) & 1){
		// left -> right
		for(u8 x=1; x<SCREEN_TILES_H-1; x++){
			u8 t = vram[base + x];
			if(TorTileIsGround(t))
				return x;
		}
	}else{
		// right -> left
		for(s8 x=(s8)(SCREEN_TILES_H-2); x>=1; x--){
			u8 t = vram[base + (u8)x];
			if(TorTileIsGround(t))
				return (u8)x;
		}
	}

	// No ground at all
	return 255;
}

static u8 TorColumnBusy(u8 x){
	if(x == 255)
		return 1;
	if(x == beam_v_x)
		return 1;
	for(u8 i=0; i<2; i++){
		if(beam_vw_x[i] != 255 && (x == beam_vw_x[i] || x == beam_vw_x[i]+1))
			return 1;
	}
	for(u8 i=0; i<3; i++){
		if(beam_v_tall_x[i] != 255 && x == beam_v_tall_x[i])
			return 1;
	}
	return 0;
}

static u8 TorBottomCellSupportsPath(u8 x){
	u16 bottom = (u16)(SCREEN_TILES_V-1)*(u16)VRAM_TILES_H;
	u8 tile = vram[bottom+x];
	return TorTileSupportsVerticalBeam(tile) || TorTileIsBeamBlock(tile);
}

/*
 * Choose the middle of the widest internal lava gap. A single new block then
 * splits that gap as evenly as possible, so a three-to-five tile dead zone
 * immediately becomes a set of hang-jumpable spans. Only gaps bounded by
 * terrain on both sides count; filling an outside margin creates no escape
 * route. If another live hazard owns the midpoint, use the closest free column.
 */
static u8 TorChooseLongGapColumn(u8 *selected_width){
	u8 best_start = 255;
	u8 best_width = 0;
	u8 x = 1;

	*selected_width = 0;
	while(x < SCREEN_TILES_H-1){
		if(TorBottomCellSupportsPath(x)){
			x++;
			continue;
		}

		u8 start = x;
		while(x < SCREEN_TILES_H-1 && !TorBottomCellSupportsPath(x))
			x++;
		u8 width = x-start;

		if(start > 1 && x < SCREEN_TILES_H-1 &&
		   TorBottomCellSupportsPath(start-1) &&
		   TorBottomCellSupportsPath(x) &&
		   width >= TOR_GAP_FILL_MIN_WIDTH &&
		   width > best_width){
			best_start = start;
			best_width = width;
		}
	}

	if(best_start == 255)
		return 255;

	*selected_width = best_width;
	u8 middle = best_start+((best_width-1)>>1);
	if(!TorColumnBusy(middle))
		return middle;

	for(u8 distance=1; distance<best_width; distance++){
		if(middle >= best_start+distance){
			u8 candidate = middle-distance;
			if(!TorColumnBusy(candidate))
				return candidate;
		}
		if(middle+distance < best_start+best_width){
			u8 candidate = middle+distance;
			if(!TorColumnBusy(candidate))
				return candidate;
		}
	}
	return 255;
}

static u8 TorChooseAnyColumn(void){
	u8 attempts = 40;
	u8 tried = 0;
	u8 last_x = 255;
	(void)last_x;
	while(attempts--){
		u8 x = 1 + (GetPrngNumber(0) % (SCREEN_TILES_H-2));
		tried++;
		last_x = x;
		if(!TorColumnBusy(x)){
#if TOR_PARITY_DEBUG
			TorTraceHazardSelect(TOR_SELECT_TRACE_TALL|TOR_SELECT_TRACE_RANDOM_HIT, x, x, tried, 255);
#endif
			return x;
		}
	}
	for(u8 x=1; x<SCREEN_TILES_H-1; x++){
		last_x = x;
		if(!TorColumnBusy(x)){
#if TOR_PARITY_DEBUG
			TorTraceHazardSelect(TOR_SELECT_TRACE_TALL|TOR_SELECT_TRACE_FALLBACK, x, x, tried, 255);
#endif
			return x;
		}
	}
#if TOR_PARITY_DEBUG
	TorTraceHazardSelect(TOR_SELECT_TRACE_TALL|TOR_SELECT_TRACE_FALLBACK|TOR_SELECT_TRACE_FAILED, last_x, 255, tried, 255);
#endif
	return 255;
}

static u8 TorWideBaseBusy(u8 x, u8 avoid){
	if(x == 255 || x >= SCREEN_TILES_H-2)
		return 1;
	if(TorColumnBusy(x) || TorColumnBusy(x+1))
		return 1;
	if(avoid != 255){
		if(x == avoid || x == avoid+1 || x+1 == avoid || x+1 == avoid+1)
			return 1;
	}
	return 0;
}

static u8 TorChooseWideBase(u8 avoid){
	u8 attempts = 48;
	u8 tried = 0;
	u8 last_x = 255;
	(void)last_x;
	while(attempts--){
		u8 x = 1 + (GetPrngNumber(0) % (SCREEN_TILES_H-3));
		tried++;
		last_x = x;
		if(!TorWideBaseBusy(x, avoid)){
#if TOR_PARITY_DEBUG
			TorTraceHazardSelect(TOR_SELECT_TRACE_WIDE|TOR_SELECT_TRACE_RANDOM_HIT, x, x, tried, avoid);
#endif
			return x;
		}
	}
	for(u8 x=1; x<SCREEN_TILES_H-2; x++){
		last_x = x;
		if(!TorWideBaseBusy(x, avoid)){
#if TOR_PARITY_DEBUG
			TorTraceHazardSelect(TOR_SELECT_TRACE_WIDE|TOR_SELECT_TRACE_FALLBACK, x, x, tried, avoid);
#endif
			return x;
		}
	}
#if TOR_PARITY_DEBUG
	TorTraceHazardSelect(TOR_SELECT_TRACE_WIDE|TOR_SELECT_TRACE_FALLBACK|TOR_SELECT_TRACE_FAILED, last_x, 255, tried, avoid);
#endif
	return 255;
}

#if TOR_PARITY_DEBUG
static void TorTraceHazard(u8 flag, u8 x, u8 y);
#else
#define TorTraceHazard(flag,x,y)
#endif

static void TorStartTallBeam(u8 slot){
	if(slot >= 3 || beam_v_tall_next[slot] || beam_v_tall_x[slot] != 255)
		return;
	beam_v_tall_x[slot] = TorChooseAnyColumn();
	if(beam_v_tall_x[slot] == 255)
		return;
	beam_v_tall_next[slot] = TOR_HAZARD_ACTIVE_FRAMES;
	TorTraceHazard((u8)(TOR_HAZARD_TRACE_TALL0 << slot), beam_v_tall_x[slot], 255);
}

static void TorStartWideBeam(void){
	if(beam_vw_next || beam_vw_x[0] != 255 || beam_vw_x[1] != 255)
		return;

	beam_vw_x[0] = TorChooseWideBase(255);
	beam_vw_x[1] = TorChooseWideBase(beam_vw_x[0]);

	if(beam_vw_x[0] == 255 || beam_vw_x[1] == 255){
		beam_vw_x[0] = 255;
		beam_vw_x[1] = 255;
		return;
	}

	beam_vw_next = TOR_HAZARD_ACTIVE_FRAMES;
	TorTraceHazard(TOR_HAZARD_TRACE_WIDE, beam_vw_x[0], 255);
}

static u8 TorChooseHorizontalBeamRow(void){
	u8 first_ground_y = SCREEN_TILES_V-2;
	u16 voff = 0;

	for(u8 y=0; y<SCREEN_TILES_V-1; y++){
		for(u8 x=0; x<SCREEN_TILES_H; x++){
			u8 t = vram[voff++];
			if(TorTileIsGround(t)){
				first_ground_y = y;
				y = SCREEN_TILES_V;
				break;
			}
		}
	}

	if(first_ground_y >= SCREEN_TILES_V-1){
#if TOR_PARITY_DEBUG
		TorTraceHazardSelect(TOR_SELECT_TRACE_HROW|TOR_SELECT_TRACE_FALLBACK, 255, SCREEN_TILES_V-2, 0, first_ground_y);
#endif
		return SCREEN_TILES_V-2;
	}

	u8 roll = GetPrngNumber(0);
	u8 y = first_ground_y + (roll % (SCREEN_TILES_V-(1+first_ground_y)));
#if TOR_PARITY_DEBUG
	TorTraceHazardSelect(TOR_SELECT_TRACE_HROW|TOR_SELECT_TRACE_RANDOM_HIT, roll, y, 1, first_ground_y);
#endif
	return y;
}

static void TorStartHorizontalBeam(void){
	if(beam_h_next || beam_h_y != 255)
		return;
	beam_h_y = TorChooseHorizontalBeamRow();
	beam_h_next = TOR_HAZARD_ACTIVE_FRAMES;
	TorTraceHazard(TOR_HAZARD_TRACE_HBEAM, 255, beam_h_y);
}

static void TorStartIslandDissolve(void){
	u16 voff = (u16)(SCREEN_TILES_V-1)*(u16)VRAM_TILES_H;
	u8 width = 0;
	u8 run_start = 0;
	u8 largest_x = 255;
	u8 largest_width = 0;
#if TOR_PARITY_DEBUG
	u8 tie_rolls = 0;
	u8 last_candidate = 255;
#endif

	if(island_dissolve_next || island_dissolve_x[0] != 255 || island_dissolve_x[1] != 255)
		return;

	for(u8 x=1; x<SCREEN_TILES_H-1; x++){
		u8 t = vram[voff+x];
		// UpdateMap() animates the lava before scheduling hazards, so bottom-row
		// ground is normally represented by a ground-over-lava tile here.  The
		// old raw-ground-only test therefore saw no island and silently cancelled
		// every dissolve event.
		u8 solid = (TorTileSupportsVerticalBeam(t) || TorTileIsBeamBlock(t)) ? 1 : 0;
		if(solid){
			if(!width)
				run_start = x;
			width++;
		}else{
			u8 choose_run = 0;
			if(width > largest_width){
				choose_run = 1;
			}else if(width && width == largest_width){
#if TOR_PARITY_DEBUG
				tie_rolls++;
				last_candidate = run_start;
#endif
				if(GetPrngNumber(0)&1)
					choose_run = 1;
			}
			if(choose_run){
				largest_width = width;
				largest_x = run_start;
			}
			width = 0;
		}
	}
	{
		u8 choose_run = 0;
		if(width > largest_width){
			choose_run = 1;
		}else if(width && width == largest_width){
#if TOR_PARITY_DEBUG
			tie_rolls++;
			last_candidate = run_start;
#endif
			if(GetPrngNumber(0)&1)
				choose_run = 1;
		}
		if(choose_run){
			largest_width = width;
			largest_x = run_start;
		}
	}

	if(largest_x == 255 || largest_width < 2){
#if TOR_PARITY_DEBUG
		TorTraceHazardSelect(TOR_SELECT_TRACE_DISSOLVE|TOR_SELECT_TRACE_FAILED, last_candidate, 255, tie_rolls, largest_width);
#endif
		return;
	}

	if(largest_width >= 4){
		island_dissolve_x[0] = largest_x;
		island_dissolve_x[1] = largest_x + largest_width - 2;
	}else{
		island_dissolve_x[0] = largest_x;
		island_dissolve_x[1] = 255;
	}

	island_dissolve_next = (NUM_GROUND_DISSOLVE_FRAMES*64) + SCREEN_TILES_V;
#if TOR_PARITY_DEBUG
	TorTraceHazardSelect((u8)(TOR_SELECT_TRACE_DISSOLVE|(tie_rolls ? TOR_SELECT_TRACE_RANDOM_HIT : TOR_SELECT_TRACE_FALLBACK)), largest_x, island_dissolve_x[0], tie_rolls, largest_width);
#endif
	TorTraceHazard(TOR_HAZARD_TRACE_DISSOLVE, island_dissolve_x[0], 255);
}



#if TOR_PARITY_DEBUG
static void TorTraceHazard(u8 flag, u8 x, u8 y){
	tor_hazard_trace_flags |= flag;
	tor_hazard_trace_x = x;
	tor_hazard_trace_y = y;
}
#endif

static void TorAdvanceHazardSchedule(void){
#if TOR_PARITY_DEBUG
	tor_hazard_trace_flags = TOR_HAZARD_TRACE_PRIMARY;
	tor_hazard_trace_x = beam_v_x;
	tor_hazard_trace_y = 255;
#endif

	if(beam_drop_count != 255)
		beam_drop_count++;
	else
		beam_drop_count = 1;

	if(beam_drop_count >= TOR_TALL_FIRST_DROP &&
	   ((beam_drop_count-TOR_TALL_FIRST_DROP) % TOR_TALL_REPEAT_DROPS) == 0){
		// Rotate through the three storage slots.  The active animation lasts
		// only three primary-drop intervals, so an eight-drop cadence leaves
		// the selected slot free while preserving the existing beam machinery.
		u8 event = (beam_drop_count-TOR_TALL_FIRST_DROP) / TOR_TALL_REPEAT_DROPS;
		TorStartTallBeam(event % 3);
	}

	if(beam_drop_count >= TOR_WIDE_FIRST_DROP &&
	   ((beam_drop_count-TOR_WIDE_FIRST_DROP) % TOR_WIDE_REPEAT_DROPS) == 0)
		TorStartWideBeam();

	if(beam_drop_count == TOR_HBEAM_FIRST_DROP ||
	   (beam_drop_count > TOR_HBEAM_FIRST_DROP &&
	    ((beam_drop_count-TOR_HBEAM_FIRST_DROP) % TOR_HBEAM_REPEAT_DROPS) == 0))
		TorStartHorizontalBeam();

	if(beam_drop_count == TOR_DISSOLVE_FIRST_DROP ||
	   (beam_drop_count > TOR_DISSOLVE_FIRST_DROP &&
	    ((beam_drop_count-TOR_DISSOLVE_FIRST_DROP) % TOR_DISSOLVE_REPEAT_DROPS) == 0))
		TorStartIslandDissolve();
}

static void TorRenderTallBeam(u8 slot){
	u8 x = beam_v_tall_x[slot];
	u8 beam_f = (RAM_TILES_COUNT+FIRST_V_BEAM_TILE)+((beam_v_tall_next[slot]/3)>>3);
	u16 block_off;

	if(x == 255)
		return;

	block_off = TorFindVerticalBeamLanding(x);
	for(u16 voff=x; voff<block_off; voff+=VRAM_TILES_H)
		vram[voff] = beam_f;

	vram[block_off] = (RAM_TILES_COUNT+FIRST_BEAM_BLOCK_TILE)+((global_frame>>2)%NUM_BEAM_BLOCK_TILES);
	if(block_off >= VRAM_TILES_H)
		vram[block_off-VRAM_TILES_H] = (RAM_TILES_COUNT+FIRST_BEAM_BLOCK_TILE)+(((global_frame>>2)+1)%NUM_BEAM_BLOCK_TILES);
}

static void TorFinishTallBeam(u8 slot){
	u8 x = beam_v_tall_x[slot];
	u16 bottom_off;
	u16 top_off;

	if(x == 255)
		return;

	// Do not depend on finding the animated outline in VRAM.  On an empty
	// bottom-row column AnimateLava() restores that marker after every rendered
	// frame, so the old marker scan found nothing on the completion frame and
	// columns 4 / 24 / 25 appeared to swallow tall-beam blocks.  Recalculate the
	// current landing and commit both permanent cells directly.
	bottom_off = TorFindVerticalBeamLanding(x);
	top_off = (bottom_off >= VRAM_TILES_H) ? bottom_off-VRAM_TILES_H : bottom_off;

	for(u16 voff=x; voff<top_off; voff+=VRAM_TILES_H)
		vram[voff] = TorStarMapTile(voff);

	TorSetPermanentGround(top_off);
	if(bottom_off != top_off)
		TorSetPermanentGround(bottom_off);

	CheckPlayerHitColumnReason(x, TOR_DEATH_TRACE_TALL);
	beam_v_tall_x[slot] = 255;
}

static void TorUpdateTallBeams(void){
	for(u8 i=0; i<3; i++){
		if(!beam_v_tall_next[i])
			continue;
		beam_v_tall_next[i]--;
		if(beam_v_tall_next[i])
			TorRenderTallBeam(i);
		else
			TorFinishTallBeam(i);
	}
}

static u8 TorDissolveGroundBase(u8 tile, u8 *base){
	if(tile >= RAM_TILES_COUNT+FIRST_GROUND_TILE &&
	   tile <= RAM_TILES_COUNT+LAST_GROUND_TILE){
		*base = tile-(RAM_TILES_COUNT+FIRST_GROUND_TILE);
		return 1;
	}
	if(tile >= RAM_TILES_COUNT+FIRST_GROUND_DISSOLVE_TILE &&
	   tile <= RAM_TILES_COUNT+LAST_GROUND_DISSOLVE_TILE){
		*base = (tile-(RAM_TILES_COUNT+FIRST_GROUND_DISSOLVE_TILE)) /
		        NUM_GROUND_DISSOLVE_FRAMES;
		return 1;
	}
	// AnimateLava temporarily replaces bottom-row ground with one of three
	// ground-over-lava tile groups.  Decode that temporary tile too, otherwise
	// a one-tile-high column never shows the dissolve artwork and its final
	// removal is undone by RestoreLavaStrip().
	if(tile >= RAM_TILES_COUNT+FIRST_LAVA_TILE+NUM_LAVA_FRAMES &&
	   tile <= RAM_TILES_COUNT+LAST_LAVA_TILE){
		*base = (tile-(RAM_TILES_COUNT+FIRST_LAVA_TILE+NUM_LAVA_FRAMES)) /
		        NUM_LAVA_FRAMES;
		return (*base < NUM_GROUND_UNIQUE_TILES);
	}
	return 0;
}

static void TorUpdateIslandDissolve(void){
	if(!island_dissolve_next)
		return;

	island_dissolve_next--;

	if(island_dissolve_next <= SCREEN_TILES_V){
		u8 y = SCREEN_TILES_V - island_dissolve_next;
		if(y < SCREEN_TILES_V){
			for(u8 i=0; i<2; i++){
				if(island_dissolve_x[i] == 255)
					continue;
				for(u8 j=0; j<2; j++){
					u8 x = island_dissolve_x[i]+j;
					if(x >= SCREEN_TILES_H)
						continue;
					u16 voff = ((u16)y*(u16)VRAM_TILES_H)+x;
					u8 t = vram[voff];
					u8 base;
					if(TorTileIsAnyGround(t) || TorDissolveGroundBase(t,&base)){
						vram[voff] = TorStarMapTile(voff);
						// AnimateLava saved the pre-update bottom tile for the
						// post-frame restore.  Cancel that restore when the final
						// dissolve sweep removes the bottom block, or it reappears.
						if(y == SCREEN_TILES_V-1)
							tor_lava_restore[x] = 255;
					}
				}
			}
		}
	}else{
		// Advance from dissolve frame 0 through frame 4.  The former code
		// started at frame 4 and, after writing it once, rejected the resulting
		// dissolve tile on every later update.  That made the supplied graphics
		// appear disabled instead of animating.
		u16 animation_left = island_dissolve_next-SCREEN_TILES_V;
		u16 elapsed = (NUM_GROUND_DISSOLVE_FRAMES*64U)-animation_left;
		u8 dissolve_frame = elapsed >> 6;
		if(dissolve_frame >= NUM_GROUND_DISSOLVE_FRAMES)
			dissolve_frame = NUM_GROUND_DISSOLVE_FRAMES-1;

		for(u8 i=0; i<2; i++){
			if(island_dissolve_x[i] == 255)
				continue;
			for(u8 j=0; j<2; j++){
				u8 x = island_dissolve_x[i]+j;
				if(x >= SCREEN_TILES_H)
					continue;
				u16 voff = x;
				for(u8 y=0; y<SCREEN_TILES_V; y++){
					u8 base;
					if(TorDissolveGroundBase(vram[voff],&base)){
						vram[voff] = RAM_TILES_COUNT+FIRST_GROUND_DISSOLVE_TILE+
						             (base*NUM_GROUND_DISSOLVE_FRAMES)+dissolve_frame;
					}
					voff += VRAM_TILES_H;
				}
			}
		}
	}

	if(!island_dissolve_next){
		island_dissolve_x[0] = 255;
		island_dissolve_x[1] = 255;
	}
}


#if TOR_PARITY_DEBUG
static void TorDrawParityDebug(void){
	TorPrint(0,1,PSTR("DROP"));
	TorPrintInt(5,1,beam_drop_count);
	TorPrint(10,1,PSTR("HZ"));
	TorPrintInt(13,1,tor_hazard_trace_flags);
	TorPrint(18,1,PSTR("X"));
	TorPrintInt(20,1,tor_hazard_trace_x);
	TorPrint(25,1,PSTR("Y"));
	TorPrintInt(27,1,tor_hazard_trace_y);

	TorPrint(0,2,PSTR("P0 S"));
	TorPrintInt(5,2,(u16)(pstate[0]&127));
	TorPrint(9,2,PSTR("F"));
	TorPrintInt(11,2,tor_player_state_frames[0]);
	TorPrint(15,2,PSTR("EV"));
	TorPrintInt(18,2,tor_player_trace_flags[0]);
	TorPrint(23,2,PSTR("SC"));
	TorPrintInt(26,2,pscore[0]);

	TorPrint(0,3,PSTR("P0 X"));
	TorPrintInt(5,3,(u16)(px[0]>>3));
	TorPrint(9,3,PSTR("Y"));
	TorPrintInt(11,3,(u16)(py[0]>>3));
	TorPrint(15,3,PSTR("SP"));
	TorPrintInt(18,3,pscript_pos[0]);
	TorPrint(23,3,PSTR("SD"));
	TorPrintInt(26,3,pscript_delay[0]);

	TorPrint(0,4,PSTR("P0 CO"));
	TorPrintInt(6,4,tor_player_collision_flags[0]);
	TorPrint(11,4,PSTR("CX"));
	TorPrintInt(14,4,tor_player_collision_x[0]);
	TorPrint(19,4,PSTR("CY"));
	TorPrintInt(22,4,tor_player_collision_y[0]);

	TorPrint(0,5,PSTR("P0 DF"));
	TorPrintInt(6,5,tor_player_death_flags[0]);
	TorPrint(11,5,PSTR("DX"));
	TorPrintInt(14,5,tor_player_death_x[0]);
	TorPrint(19,5,PSTR("DY"));
	TorPrintInt(22,5,tor_player_death_y[0]);

	TorPrint(0,6,PSTR("SF"));
	TorPrintInt(3,6,tor_score_trace_flags);
	TorPrint(8,6,PSTR("SM"));
	TorPrintInt(11,6,tor_score_trace_mask);

	TorPrint(0,7,PSTR("RF"));
	TorPrintInt(3,7,tor_round_trace_flags);
	TorPrint(8,7,PSTR("RW"));
	TorPrintInt(11,7,tor_round_trace_winner);
	TorPrint(16,7,PSTR("RA"));
	TorPrintInt(19,7,tor_round_trace_alive);
	TorPrint(24,7,PSTR("RL"));
	TorPrintInt(27,7,tor_round_trace_limit);

	TorPrint(0,8,PSTR("MP"));
	TorPrintInt(3,8,tor_round_trace_match_points);
	TorPrint(8,8,PSTR("AW"));
	TorPrintInt(11,8,tor_round_trace_award_player);
	TorPrint(16,8,PSTR("AP"));
	TorPrintInt(19,8,tor_round_trace_award_wins);
	TorPrint(24,8,PSTR("RD"));
	TorPrintInt(27,8,tor_round_trace_drop_count);

	TorPrint(0,9,PSTR("GF"));
	TorPrintInt(3,9,tor_round_trace_frame);
	TorPrint(10,9,PSTR("W"));
	TorPrintInt(12,9,tor_round_trace_wins[0]);
	TorPrintInt(15,9,tor_round_trace_wins[1]);
	TorPrintInt(18,9,tor_round_trace_wins[2]);
	TorPrintInt(21,9,tor_round_trace_wins[3]);

	TorPrint(0,10,PSTR("P0 IN"));
	TorPrintInt(6,10,tor_player_input_raw[0]);
	TorPrint(11,10,PSTR("IP"));
	TorPrintInt(14,10,tor_player_input_pressed[0]);
	TorPrint(19,10,PSTR("AC"));
	TorPrintInt(22,10,tor_player_action_flags[0]);

	TorPrint(0,11,PSTR("P0 AX"));
	TorPrintInt(6,11,tor_player_action_x[0]);
	TorPrint(11,11,PSTR("AY"));
	TorPrintInt(14,11,tor_player_action_y[0]);
	TorPrint(19,11,PSTR("AF"));
	TorPrintInt(22,11,tor_player_action_frame[0]);

	TorPrint(0,12,PSTR("P0 RJ"));
	TorPrintInt(6,12,tor_player_reject_flags[0]);
	TorPrint(11,12,PSTR("RX"));
	TorPrintInt(14,12,tor_player_reject_x[0]);
	TorPrint(19,12,PSTR("RY"));
	TorPrintInt(22,12,tor_player_reject_y[0]);

	TorPrint(0,13,PSTR("P0 RG"));
	TorPrintInt(6,13,tor_player_reject_frame[0]);

	TorPrint(0,14,PSTR("HS"));
	TorPrintInt(3,14,tor_hazard_select_flags);
	TorPrint(8,14,PSTR("HC"));
	TorPrintInt(11,14,tor_hazard_select_candidate);
	TorPrint(16,14,PSTR("HR"));
	TorPrintInt(19,14,tor_hazard_select_result);
	TorPrint(24,14,PSTR("HA"));
	TorPrintInt(27,14,tor_hazard_select_attempts);

	TorPrint(0,15,PSTR("HE"));
	TorPrintInt(3,15,tor_hazard_select_extra);
	TorPrint(8,15,PSTR("HN"));
	TorPrintInt(11,15,tor_hazard_select_count);
	TorPrint(16,15,PSTR("HF"));
	TorPrintInt(19,15,tor_hazard_select_frame);

	TorPrint(0,16,PSTR("FS"));
	TorPrintInt(3,16,tor_parity_frame_sig);
	TorPrint(8,16,PSTR("RS"));
	TorPrintInt(11,16,tor_parity_roll_sig);
	TorPrint(16,16,PSTR("MS"));
	TorPrintInt(19,16,tor_parity_map_sig);
	TorPrint(24,16,PSTR("FC"));
	TorPrintInt(27,16,tor_parity_capture_count);

	TorPrint(0,17,PSTR("EN"));
	TorPrintInt(3,17,tor_parity_event_count);
	TorPrint(9,17,PSTR("EF"));
	TorPrintInt(12,17,tor_parity_event_flags);
	TorPrint(18,17,PSTR("EP"));
	TorPrintInt(21,17,tor_parity_event_player);
	TorPrint(24,17,PSTR("ED"));
	TorPrintInt(27,17,tor_parity_event_detail);

	TorPrint(0,18,PSTR("EG"));
	TorPrintInt(3,18,tor_parity_event_frame);
	TorPrint(9,18,PSTR("EX"));
	TorPrintInt(12,18,tor_parity_event_x);
	TorPrint(16,18,PSTR("EY"));
	TorPrintInt(19,18,tor_parity_event_y);
	TorPrint(23,18,PSTR("EB"));
	TorPrintInt(26,18,tor_parity_event_drop_count);

	TorPrint(0,19,PSTR("ES"));
	TorPrintInt(3,19,tor_parity_event_state);
	TorPrint(9,19,PSTR("EI"));
	TorPrintInt(12,19,tor_parity_event_input);
	TorPrint(16,19,PSTR("LF"));
	TorPrintInt(19,19,tor_parity_event_frame_sig);

	TorPrint(0,20,PSTR("LR"));
	TorPrintInt(3,20,tor_parity_event_roll_sig);
	TorPrint(9,20,PSTR("LC"));
	TorPrintInt(12,20,tor_parity_event_capture);

	TorPrint(0,21,PSTR("HC"));
	TorPrintInt(3,21,tor_parity_event_history_count);
	TorPrint(9,21,PSTR("HH"));
	TorPrintInt(12,21,tor_parity_event_history_head);
	TorPrint(18,21,PSTR("HD"));
	TorPrintInt(21,21,TOR_PARITY_EVENT_HISTORY_DEPTH);

	// The current event is already shown in full above.  Show the two
	// immediately preceding records as a compact cause/effect trail.
	for(u8 age=1; age<=2; age++){
		const TorParityEventRecord *event = TorGetParityEventHistory(age);
		u8 row = 21+age;
		TorPrint(0,row,(age == 1) ? PSTR("H1 G") : PSTR("H2 G"));
		if(event == NULL)
			continue;
		TorPrintInt(5,row,event->frame);
		TorPrint(11,row,PSTR("F"));
		TorPrintInt(13,row,event->flags);
		TorPrint(17,row,PSTR("P"));
		TorPrintInt(19,row,event->player);
		TorPrint(23,row,PSTR("D"));
		TorPrintInt(25,row,event->detail);
	}
}
#endif

void UpdateMap(){
	AnimateStars();
	// Advance existing dissolve tiles before composing the bottom lava strip.
	// Previously the dissolve update ran after AnimateLava(), so the overlay
	// sprite chooser never saw the new dissolve tile and RestoreLavaStrip()
	// replaced it with the pre-dissolve ground on every frame.
	if(!(game_state & GS_TITLE_SCREEN))
		TorUpdateIslandDissolve();
	AnimateLava();
//WaitVsync(1);

//	beam_v_next = 0;//single block every second
//	beam_v_wide_next = 23*60;//2 horizontal blocks(starting at 23, then 33,43,53,etc.)
//	beam_v_tall_next[0] = 8*60;//2 vertical blocks(these will sometimes sync together..)
//	beam_v_tall_next[1] = 18*60;
//	beam_v_tall_next[2] = 63*80;//?
//	+g 30*60;//initial starts at 30, then at 45,60,75,etc.
//	island_dissolve_next = 11*60;//dissolves 2 sections of 2 horizontal tiles(on the same island, starts at 11, then 21, 31, etc);

	if(++global_frame > 60000UL)
		global_frame = 0;

	if(game_state & GS_TITLE_SCREEN)
		return;

	////////////////////////////////////////////////////////////////////////////////////////
	////////Vertical Beam(every 1s), single block drop to raise islands
	////////can fall on dissolving but not on water(double vertical and horizontal drop do)
	////////////////////////////////////////////////////////////////////////////////////////
	if(!beam_v_next){//place block at last position and test hit against player; otherwise setup the new target x/y position
		beam_v_next = TOR_PRIMARY_DROP_FRAMES;

		if(beam_v_x != 255){
			// Commit from geometry rather than searching for the outline marker.
			// This also covers a support column that was dissolved while the beam
			// was active and now lands directly in the lava row.
			u16 block_off = TorFindVerticalBeamLanding(beam_v_x);
			for(u16 voff=beam_v_x; voff<block_off; voff+=VRAM_TILES_H)
				vram[voff] = TorStarMapTile(voff);
			TorSetPermanentGround(block_off);
			CheckPlayerHitColumnReason(beam_v_x, TOR_DEATH_TRACE_PRIMARY);
			for(u8 p=0; p<=pmax; p++){//increment score for physically live players
				if(pstate[p] >= STATE_DYING)
					continue;
				if(pscore[p] < 65535){
					pscore[p]++;
#if TOR_PARITY_DEBUG
					tor_score_trace_flags |= TOR_SCORE_TRACE_INCREMENT;
					tor_score_trace_mask |= (1<<p);
#endif
				}
			}
			TorAdvanceHazardSchedule();
		}

		// --- choose a new column safely ---

		u8 attempts = 32;
		u8 random_attempts = 0;
		u8 last_candidate = 255;
		(void)last_candidate;
		u8 new_x = 255;
		u16 base = (u16)(SCREEN_TILES_V-2)*(u16)VRAM_TILES_H;

		/*
		 * Every fourth completed primary drop first repairs an internal gap
		 * wider than the two-tile hang-jump limit. Other drops retain the
		 * original island-top choice, so vertical growth remains dominant but
		 * can no longer leave a permanent, unescapable split.
		 */
		if(beam_drop_count &&
		   (beam_drop_count % TOR_GAP_FILL_PERIOD_DROPS) == 0){
			u8 gap_width;
			new_x = TorChooseLongGapColumn(&gap_width);
			if(new_x != 255){
				last_candidate = new_x;
#if TOR_PARITY_DEBUG
				TorTraceHazardSelect(
					TOR_SELECT_TRACE_PRIMARY|TOR_SELECT_TRACE_FALLBACK,
					new_x,
					new_x,
					0,
					gap_width
				);
#endif
			}
		}

		// 1) random tries on existing island columns
		while(new_x == 255 && attempts--){
			u8 x = 1+(GetPrngNumber(0)%(SCREEN_TILES_H-2));
			u8 t;
			random_attempts++;
			last_candidate = x;

			if(TorColumnBusy(x))
				continue;

			t = vram[base + x];
			if(TorTileIsGround(t)){
				new_x = x;
#if TOR_PARITY_DEBUG
				TorTraceHazardSelect(TOR_SELECT_TRACE_PRIMARY|TOR_SELECT_TRACE_RANDOM_HIT, last_candidate, new_x, random_attempts, 255);
#endif
				break;
			}
		}

		// 2) fallback: scan left or right if random failed
		if(new_x == 255){
			u8 scan_left_to_right = GetPrngNumber(0) & 1;
			if(scan_left_to_right){
				// left -> right
				for(u8 x=1; x<SCREEN_TILES_H-1; x++){
					u8 t = vram[base + x];
					last_candidate = x;
					if(!TorColumnBusy(x) && TorTileIsGround(t)){
						new_x = x;
#if TOR_PARITY_DEBUG
						TorTraceHazardSelect(TOR_SELECT_TRACE_PRIMARY|TOR_SELECT_TRACE_FALLBACK, last_candidate, new_x, random_attempts, 1);
#endif
						break;
					}
				}
			}else{
				// right -> left
				for(s8 x=(s8)(SCREEN_TILES_H-2); x>=1; x--){
					u8 ux = (u8)x;
					u8 t = vram[base + ux];
					last_candidate = ux;
					if(!TorColumnBusy(ux) && TorTileIsGround(t)){
						new_x = ux;
#if TOR_PARITY_DEBUG
						TorTraceHazardSelect(TOR_SELECT_TRACE_PRIMARY|TOR_SELECT_TRACE_FALLBACK, last_candidate, new_x, random_attempts, 0);
#endif
						break;
					}
				}
			}
#if TOR_PARITY_DEBUG
			if(new_x == 255)
				TorTraceHazardSelect(TOR_SELECT_TRACE_PRIMARY|TOR_SELECT_TRACE_FALLBACK|TOR_SELECT_TRACE_FAILED, last_candidate, 255, random_attempts, scan_left_to_right);
#endif
		}

		beam_v_x = new_x;

		// If we still didn't find anything, cancel this cycle so we don't
		// animate with an invalid column.
		if(beam_v_x == 255)
			beam_v_next = 0;

	}else{//update already placed beam

		beam_v_next--;
		u8 beam_v_f = (RAM_TILES_COUNT+FIRST_V_BEAM_TILE)+(beam_v_next>>3);//((beam_v_next>>3)%NUM_V_BEAM_TILES);
		u16 voff = beam_v_x;
		//u8 beam_v_t;
		for(u8 y=0; y<SCREEN_TILES_V-1; y++){
			u8 t = vram[voff+VRAM_TILES_H];
			if(t >= (RAM_TILES_COUNT+FIRST_GROUND_TILE) && t <= (RAM_TILES_COUNT+LAST_GROUND_TILE))
				break;
			vram[voff] = beam_v_f;
			voff += VRAM_TILES_H;
		}
		vram[voff] = (RAM_TILES_COUNT+FIRST_BEAM_BLOCK_TILE)+((global_frame>>2)%NUM_BEAM_BLOCK_TILES);
	}
//8,14,20,
//8,18,20,26,
//8,16,22,28,36,40,
//8,16,
//8,14,18,20,30,34,38,40,44,48(both),52,54,
//8,14,18,20,22,26,30,34,38,42(both),46(both),50,52,56(both),
//[0],6,[10],12,   [14],18,[22],26,    [30],
//10,4,8,8,
//6,6,8,
//8,12,16,  20(both),24, 28,30,32, 34,36,38, 40,42,44, 48(both),52, 56(both),60(both),
//~12,8,8,
	////////////////////////////////////////////////////////////////////////////////////////
	////////Vertical Beam Tall(every 8 primary drops after first start), 2 stacked vertical blocks
	////////can fall directly on water/lava and is lethal by column on impact
	////////////////////////////////////////////////////////////////////////////////////////
	TorUpdateTallBeams();

	////////////////////////////////////////////////////////////////////////////////////////////////
	////////Vertical Beam Wide(every 8 primary drops after first start), 2 horizontal blocks
	////////can fall directly on water
	////////////////////////////////////////////////////////////////////////////////////////////////

	if(beam_vw_next){
		beam_vw_next--;
		if(beam_vw_next){
			u8 beam_vw_f = (RAM_TILES_COUNT+FIRST_V_BEAM_TILE)+((beam_vw_next/3)>>3);
			for(u8 i=0; i<2; i++){//2 sets
				if(beam_vw_x[i] == 255)
					continue;
				for(u8 j=0; j<2; j++){//2 blocks wide
					u16 block_off = TorFindVerticalBeamLanding(beam_vw_x[i]+j);
					for(u16 voff=beam_vw_x[i]+j; voff<block_off; voff+=VRAM_TILES_H)
						vram[voff] = beam_vw_f;
					vram[block_off] = (RAM_TILES_COUNT+FIRST_BEAM_BLOCK_TILE)+((global_frame>>2)%NUM_BEAM_BLOCK_TILES);
				}
			}
		}else{
			for(u8 i=0; i<2; i++){//clean up old beams
				if(beam_vw_x[i] == 255)
					continue;
				for(u8 j=0; j<2; j++){
					u8 x = beam_vw_x[i]+j;
					u16 block_off = TorFindVerticalBeamLanding(x);
					// As with tall beams, the bottom outline may have been restored
					// to lava before this completion frame.  Commit the calculated
					// landing cell directly instead of looking for that marker.
					for(u16 voff=x; voff<block_off; voff+=VRAM_TILES_H)
						vram[voff] = TorStarMapTile(voff);
					TorSetPermanentGround(block_off);
					CheckPlayerHitColumnReason(x, TOR_DEATH_TRACE_WIDE);
				}
			}
			beam_vw_x[0] = 255;
			beam_vw_x[1] = 255;
		}
	}

	////////////////////////////////////////////////////////////////////////////////////////////////
	////////Horizontal Beam(starting at 30s then every 15s, lasting 2s), eliminate entire horizontal block row(drawn last)
	////////can fall directly on water
	////////////////////////////////////////////////////////////////////////////////////////////////

	if(beam_h_next){
		beam_h_next--;
		if(beam_h_next){
			if(beam_h_y != 255){
				u8 beam_h_f = (RAM_TILES_COUNT+FIRST_H_BEAM_TILE)+(beam_h_next>>5);
				u8 beam_h_gf = (beam_h_next>>6);
				u16 voff = (u16)beam_h_y*(u16)VRAM_TILES_H;

				for(u8 x=0; x<SCREEN_TILES_H; x++){
					u8 t = vram[voff];
					if(t >= RAM_TILES_COUNT+FIRST_GROUND_TILE && t <= RAM_TILES_COUNT+LAST_GROUND_TILE){
						t -= RAM_TILES_COUNT+FIRST_GROUND_TILE;
						t *= NUM_GROUND_BEAM_FRAMES;
						vram[voff] = RAM_TILES_COUNT+FIRST_GROUND_BEAM_TILE+t+beam_h_gf;
					}else if(t >= RAM_TILES_COUNT+FIRST_GROUND_BEAM_TILE && t <= RAM_TILES_COUNT+LAST_GROUND_BEAM_TILE){
						t -= RAM_TILES_COUNT+FIRST_GROUND_BEAM_TILE;
						t /= NUM_GROUND_BEAM_FRAMES;
						t *= NUM_GROUND_BEAM_FRAMES;
						vram[voff] = RAM_TILES_COUNT+FIRST_GROUND_BEAM_TILE+t+beam_h_gf;
					}else{
						vram[voff] = beam_h_f;
					}
					voff++;
				}
			}
		}else{
			if(beam_h_y != 255){
				DropTilesAbove(beam_h_y);
				CheckPlayerHitRowReason(beam_h_y, TOR_DEATH_TRACE_HBEAM);
			}
			beam_h_y = 255;
		}
	}




	////////////////////////////////////////////////////////////////////////////////
	////////Island Dissolve(event-count scheduled), 2 sections x 2 columns
	////////Animation was advanced before AnimateLava() at the top of this frame
	////////so bottom-row dissolve art can receive the lava sprite overlay.
	////////////////////////////////////////////////////////////////////////////////

	////////////////////////////////////////////////////////////////////////////////////////////////


	for(u8 i=0;i<=pmax;i++){
		u8 x;
		if(i < 2)
			x = 1+(i*6);
		else
			x = 2+(SCREEN_TILES_H/2)+((i-2)*6);
		SetTile(x+0,0,FIRST_PLAYER_TILE+i);
		TorPrintInt(x+1,0,pscore[i]);
	}
#if TOR_PARITY_DEBUG
	TorCaptureFrameSignature();
	TorCaptureParityEvent();
	TorDrawParityDebug();
	for(u8 p=0; p<MAX_PLAYERS; p++){
		tor_player_trace_flags[p] = 0;
		tor_player_collision_flags[p] = 0;
		tor_player_collision_x[p] = 255;
		tor_player_collision_y[p] = 255;
		tor_player_death_flags[p] = 0;
		tor_player_death_x[p] = 255;
		tor_player_death_y[p] = 255;
		tor_player_action_flags[p] = 0;
		tor_player_action_x[p] = 255;
		tor_player_action_y[p] = 255;
		tor_player_action_frame[p] = 0;
		tor_player_reject_flags[p] = 0;
		tor_player_reject_x[p] = 255;
		tor_player_reject_y[p] = 255;
		tor_player_reject_frame[p] = 0;
	}
	tor_hazard_select_flags = 0;
	tor_hazard_select_candidate = 255;
	tor_hazard_select_result = 255;
	tor_hazard_select_attempts = 0;
	tor_hazard_select_extra = 255;
	tor_hazard_select_count = 0;
	tor_hazard_select_frame = global_frame;
	tor_score_trace_flags = 0;
	tor_score_trace_mask = 0;
#endif
//TorPrintInt(20,0,beam_h_y);
return;	
}



void LoadingTransition(){
return;
	FadeOut(1,1);
	SetRenderingParameters(4,4);
	SetRenderingParameters(10,SCREEN_TILES_V*TILE_HEIGHT);
	FadeIn(1,1);
return;
	for(u8 i=0;i<(SCREEN_TILES_V*TILE_HEIGHT)/2;i++){
		SetRenderingParameters(10+i, (SCREEN_TILES_V*TILE_HEIGHT)-(i+10));
		WaitVsync(1);
	}
	for(s16 i=(SCREEN_TILES_V*TILE_HEIGHT)/2; i>=0; i--){
		SetRenderingParameters(10+(u8)i, (SCREEN_TILES_V*TILE_HEIGHT)-((u8)i+10));
	}
}



void TitleScreenSetup(){
	game_state |= GS_TITLE_SCREEN;
	tor_title_idle_frames = 0;
	ClearVram();
	// A match may leave AI slots active.  Recompute the title arena's update
	// range from human slots only, then suppress every AI/off player after the
	// shared map loader has consumed the complete spawn table.
	TorPrepareTitlePracticePlayers();
	LoadMap(practice_map);
	TorApplyTitlePracticePlayers();
	/* EX title redraw reads one SD sector into ram_tiles[]. Do it before
	 * starting title ADPCM so the first visible title frame cannot block audio. */
	TorDrawTitleMap();
	TorStartTitleMusic();
	TorPrint((SCREEN_TILES_H/2)-3,17,PSTR("LOCAL"));
#if TOR_BUILD_EX
	TorPrint((SCREEN_TILES_H/2)-3,18,tor_text_uzenet);
	TorPrint((SCREEN_TILES_H/2)-3,19,PSTR("SCORES"));
#endif
}

static void TorBeginConfiguredGame(void){
#if TOR_BUILD_EX
	if(Uzenet_IsPlaying())
		Uzenet_PauseFlow();
	else
		net_ids = 0;
	TorQuietExAudioBeforeLoad();
#endif
	FadeOut(1,1);
	game_state &= ~GS_TITLE_SCREEN;
	game_state &= ~GS_SONG_LOADED;
	TorStartGameplayMusic();
	pmax = 0;
	for(u8 i=0; i<MAX_PLAYERS; i++){
		if(!(pads_active & (1<<i))){
			pstate[i] = STATE_DEAD;
			continue;
		}
		pstate[i] = STATE_IDLE;
		if(i > pmax) pmax = i;
	}
	LoadMap(game_map);
	TorApplyActivePlayers();
	TorTraceTitleExit();
	PopulateStars();
	FadeIn(1,0);
	LoadingTransition();
}


void TitleScreenUpdate(){
	static s8 cursor = 0;
	GetPrngNumber(0);//start with a "random" seed next round, depending on when start was pressed
	last_pad[0] = pad[0];
	pad[0] = ReadJoypad(0);
	if(pad[0]){
		tor_title_idle_frames = 0;
	}else if(tor_title_idle_frames < TOR_ATTRACT_TIMEOUT_FRAMES){
		tor_title_idle_frames++;
	}else{
		TorBeginAttractMode();
		TorBeginConfiguredGame();
		return;
	}
	//if(((pad[0] & BTN_UP) && !(last_pad[0] & BTN_UP)) || ((pad[0] & BTN_DOWN) && !(last_pad[0] & BTN_DOWN))){//move cursor
	if(((pad[0] & BTN_SELECT) && !(last_pad[0] & BTN_SELECT))){
#if TOR_BUILD_EX
		TorTriggerFx(TOR_PATCH_MENU_MOVE,200,1);
		if(++cursor > 2)
			cursor = 0;
#endif
	}

#if TOR_BUILD_EX
	for(u8 i=0;i<3;i++)//blank cursor
		SetTile((SCREEN_TILES_H/2)-4,17+i,0);
#else
	cursor = 0;
	SetTile((SCREEN_TILES_H/2)-4,17,0);
#endif
	SetTile((SCREEN_TILES_H/2)-4,17+cursor,CURSOR_TILE);

	if((pad[0] & BTN_START) && !(last_pad[0] & BTN_START)){
		if(cursor == 0){
			u8 r = LocalGameSetup();
			if(r != OPT_START){
				FadeOut(1,1);
				TitleScreenSetup();
				FadeIn(1,0);
				return;
			}
			TorBeginConfiguredGame();
		}
#if TOR_BUILD_EX
		else if(cursor == 1){
			if(UzenetGameSetup() == OPT_START){
				TorBeginConfiguredGame();
			}else{
				FadeOut(1,1);
				TitleScreenSetup();
				FadeIn(1,0);
				return;
			}
		}else{
			TorShowUzenetScoresScreen();
			FadeOut(1,1);
			TitleScreenSetup();
			FadeIn(1,0);
			return;
		}
#endif
	}
}

const u8 poutline[] PROGMEM = {
0b00000000,
0b00011000,
0b00011000,
0b00111000,
0b01011110,
0b01011000,
0b00010100,
0b00100100,
};

void DrawTilePlayer(u8 x, u8 y, u8 c){
	for(u8 j=0; j<8; j++){
		u8 t = pgm_read_byte(&poutline[j]);
		for(u8 i=0; i<8; i++){
			if(t&(128>>i))
				SetTile(x+i, y+j, (FIRST_PLAYER_TILE+4)+c);
		}
	}
}

void DrawMenuHeader(){
	TorDrawTitleMap();
	DrawMapRLE(10,6,(const char *)title_b_map);
	for(u16 i=10*VRAM_TILES_H; i<VRAM_SIZE; i++){
		vram[i] = TorStarMapTile(i);
	}
}

static void TorPrintFixedField(u8 x, u8 y, u8 width, const char *text){
	// TorPrint intentionally advances over spaces without drawing them. Clear
	// the complete field first so changing HUM/OFF to the shorter AI label
	// cannot leave the previous third character visible.
	for(u8 i=0; i<width; i++)
		SetTile(x+i,y,0);
	TorPrint(x,y,text);
}

u8 DetectMultitap(){
	return 0b00000011;//returns the connection status of up to 8 ports(4p max here)
}

void PrintOptionsHelp(u8 option, u8 val){
	u16 voff = (SCREEN_TILES_V-1)*VRAM_TILES_H;
	for(u8 i=0; i<SCREEN_TILES_H; i++){
		vram[voff] = TorStarMapTile(voff);
		voff++;
	}

	const char *s = NULL;
	if(option == OPT_SCORING){
		s = val?PSTR("PLAY UNTIL NO PLAYERS LEFT"):PSTR("PLAY UNTIL ` PLAYER LEFT");
	}else if(option == OPT_GHOSTS){
		s = val?PSTR("GHOST DROPS ENABLED "):PSTR("GHOST DROPS DISABLED");
	}else if(option == OPT_MATCH){
		s = PSTR("MATCH REQUIRES ` WIN");
		TorPrintInt(16,SCREEN_TILES_V-1,val);
		if(val > 1)
			TorPrint(21,SCREEN_TILES_V-1,PSTR("S"));
	}else if(option >= OPT_PAD1 && option <= OPT_PAD4){
		s = tor_text_pad;
		TorPrintInt(4,SCREEN_TILES_V-1,(option-OPT_PAD1)+1);
		const char *p = !(val & 2) ? PSTR("NOT DETECTED") :
		                (val & 1)  ? PSTR("ENABLED     ") :
		                             PSTR("DISABLED    ");
		TorPrint(6,SCREEN_TILES_V-1,p);
	}
	if(s)
		TorPrint(1,SCREEN_TILES_V-1,s);
}

static const char tor_local_setup_tbl[] PROGMEM =
	"\x08\x0B" "SCORING\0"
	"\x08\x0C" "MATCH\0"
	"\x08\x0D" "GHOSTS\0"
	"\x08\x14" "BACK TO TITLE\0"
	"\x08\x15" "START GAME\0"
	"\xFF";

u8 LocalGameSetup(){
	//static u8 pslots = 1;
	FadeOut(0,1);
	FadeIn(1,0);
	if(!pads_active){
		pads_active = 1;
		ptype &= ~1;
	}
	if(match_points < MIN_MATCH_POINTS || match_points > MAX_MATCH_POINTS)
		match_points = MIN_MATCH_POINTS;
	ClearVram();
	DrawMenuHeader();

	TorPrintTable(tor_local_setup_tbl);
	for(u8 i=0; i<MAX_PLAYERS; i++){
		TorPrintInt(11,15+i, i+1);
		TorPrint(8,15+i,tor_text_pad);
	}

	u8 cursor = 0;
	while(1){
		last_pad[0] = pad[0];
		pad[0] = ReadJoypad(0);
		if((pad[0] & BTN_UP) && !(last_pad[0] & BTN_UP)){
			TorTriggerFx(TOR_PATCH_MENU_MOVE,200,1);
			if(cursor)
				cursor--;
			else
				cursor = 10;
			if(cursor == 3 || cursor == 8)
				cursor--;
		}
		if((pad[0] & BTN_DOWN) && !(last_pad[0] & BTN_DOWN)){
			TorTriggerFx(TOR_PATCH_MENU_MOVE,200,1);
			if(cursor < 10)
				cursor++;
			else
				cursor = 0;
			if(cursor == 3 || cursor == 8)
				cursor++;
		}

		if(((pad[0] & BTN_LEFT) && !(last_pad[0] & BTN_LEFT)) || ((pad[0] & BTN_RIGHT) && !(last_pad[0] & BTN_RIGHT))){
			TorTriggerFx(TOR_PATCH_MENU_ADJUST,200,1);
			if(cursor == 0){//scoring
				game_state ^= GS_SCORING;
			}else if(cursor == 1){//match
				if((pad[0] & BTN_LEFT) && !(last_pad[0] & BTN_LEFT)){
					if(--match_points == 0 || match_points == 255)
						match_points = MAX_MATCH_POINTS;
				}else{
					if(++match_points > MAX_MATCH_POINTS)
						match_points = MIN_MATCH_POINTS;
				}
			}else if(cursor == 2){//ghosts
				game_state ^= GS_GHOSTS;
			}else if(cursor > 3 && cursor < 8){
				u8 bit = (u8)(1u << (cursor - 4));
				u8 state = !(pads_active & bit) ? 0u : ((ptype & bit) ? 2u : 1u);

				if((pad[0] & BTN_LEFT) && !(last_pad[0] & BTN_LEFT)){
					state = state ? (u8)(state - 1u) : 2u;
				}else{
					if(++state > 2u) state = 0u;
				}

				if(state)
					pads_active |= bit;
				else
					pads_active &= (u8)~bit;
				if(state == 2u)
					ptype |= bit;
				else
					ptype &= (u8)~bit;
			}
		}

		if((pad[0] & BTN_START) && !(last_pad[0] & BTN_START)){
			if(cursor == 9 || cursor == 10)
				break;
		}
		for(u8 i=11; i<SCREEN_TILES_V; i++)//clear cursor
			SetTile(7,i,0);

		TorPrintFixedField(16,11,3,(game_state&GS_SCORING)?tor_text_on:tor_text_off);//scoring enable(play continues until last player dies)?
		TorPrintFixedField(16,12,3,PSTR(""));
		TorPrintInt(16,12,match_points);
		TorPrintFixedField(16,13,3,(game_state&GS_GHOSTS)?tor_text_on:tor_text_off);

		SetTile(7,11+cursor,CURSOR_TILE);
		for(u8 i=0, bit=1; i<MAX_PLAYERS; i++, bit<<=1){
			const char *s = !(pads_active & bit) ? tor_text_off :
			                (ptype & bit)        ? PSTR("AI") :
			                                       PSTR("HUM");
			TorPrintFixedField(16,15+i,3,s);
		}

		//option help messages
		u8 item_val = 0;
		if(cursor == 0)
			item_val = (u8)((game_state & GS_SCORING) != 0);
		else if(cursor == 1)
			item_val = match_points;
		else if(cursor == 2)
			item_val = (u8)((game_state & GS_GHOSTS) != 0);
		else if(cursor > 3 && cursor < 8){
			u8 bit = (u8)(1u << (cursor - 4));
			if(pads_active & bit)
				item_val |= 1;
			if(DetectMultitap() & bit)
				item_val |= 2;
		}
		PrintOptionsHelp(cursor, item_val);
		TorAnimWait();
	}
	if(cursor == OPT_START && !pads_active){
		pads_active = 1;
		ptype &= ~1;
	}
	return cursor;
}

#if TOR_BUILD_EX
static void __attribute__((noinline)) TorPrintChar(u8 x, u8 y, u8 c){
	if(x >= SCREEN_TILES_H)
		return;
	if(c >= 'a' && c <= 'z')
		c = (u8)(c - ('a' - 'A'));
	if(c >= 'A' && c <= 'Z')
		c = (u8)(FIRST_ALPHA_TILE + (c - 'A'));
	else if(c >= '0' && c <= '9')
		c = (u8)(FIRST_NUM_TILE + (c - '0'));
	else if(c == ':')
		c = FIRST_SYMBOL_TILE + 0;
	else if(c == '>')
		c = FIRST_SYMBOL_TILE + 1;
	else if(c == '!')
		c = FIRST_SYMBOL_TILE + 2;
	else if(c == '.')
		c = FIRST_SYMBOL_TILE + 3;
	else
		c = 0;
	SetTile(x, y, c);
}

static void __attribute__((noinline)) TorPrintRam(u8 x, u8 y, const char *s){
	while(*s)
		TorPrintChar(x++, y, (u8)*s++);
}

static void __attribute__((noinline)) TorClearRows(u8 y0, u8 y1){
	for(u8 y = y0; y <= y1 && y < SCREEN_TILES_V; y++){
		for(u8 x = 1; x < SCREEN_TILES_H - 1; x++)
			SetTile(x, y, 0);
	}
}

static void __attribute__((noinline)) TorPrintStatusText(u8 top_y, const char *s){
	TorClearRows(top_y, (u8)(top_y + 1u));
	for(u8 row = 0u; row < 2u && *s; row++){
		u8 len = 0u;
		while(s[len] && s[len] != '\n')
			len++;
		u8 x = (len < SCREEN_TILES_H) ? (u8)((SCREEN_TILES_H - len) >> 1) : 0u;
		for(u8 i = 0u; i < len; i++)
			TorPrintChar(x++, (u8)(top_y + row), (u8)s[i]);
		s += len;
		if(*s == '\n')
			s++;
	}
}

static void TorWaitForButtonPress(void){
	while(ReadJoypad(0))
		WaitVsync(1);
	while(!ReadJoypad(0))
		TorAnimWait();
	while(ReadJoypad(0))
		WaitVsync(1);
}

static void __attribute__((noinline)) TorUzenetMenuFrame(void){
	FadeOut(0,1);
	FadeIn(1,0);
	ClearVram();
	DrawMenuHeader();
}

static void __attribute__((noinline)) TorUzenetLeaveClean(void){
	Uzenet_EndMatch();
	Uzenet_Close();
	net_ids = 0;
}

/* UzeNet menu/error/scores scratch overlays the unused upper half of
 * ram_tiles[] (past the 512 B SD sector buffer at [0..511] and before
 * InGameMenu's 64 B backup at [1920..1983]). Every caller invokes
 * ResetSprites() first so Mode 3 sprite rendering never touches ram_tiles[]. */
typedef struct {
	char status[UN_STATUS_MAX + 1u];
	char names[MAX_PLAYERS][UN_NAME_MAX_DISPLAY + 1u];
	TorScoreRow score_row;
} TorUzenetScratch;

static const u8 tor_uzenet_scratch_fits[
	(1024u + sizeof(TorUzenetScratch) <= (RAM_TILES_COUNT - 1u) * 64u) ? 1 : -1
] PROGMEM = { 1 };
#define TOR_NET_SCRATCH ((TorUzenetScratch *)(void *)&ram_tiles[1024])

static void TorShowUzenetErrorScreen(void){
	char *status = TOR_NET_SCRATCH->status;
	u8 err = uzenet_error;
	u8 has_status = 0u;

	ResetSprites();
	if(err != UN_ERROR_CANCELLED)
		has_status = Uzenet_FetchStatus(status, UN_STATUS_MAX, UN_STATUS_ERR_FLAGS);
	Uzenet_Close();
	net_ids = 0;
	if(err == UN_ERROR_CANCELLED)
		return;

	TorUzenetMenuFrame();
	TorPrint(9, 10, tor_text_uzenet_error);
	if(has_status){
		TorPrintStatusText(13, status);
	}else{
		TorPrint(9, 13, Uzenet_FallbackErrorText(err));
		TorPrint(9, 16, tor_text_error_num);
		TorPrintInt(16, 16, err);
	}
	TorPrint(8, 21, tor_text_press_button);
	TorWaitForButtonPress();
}

static void __attribute__((noinline)) TorSubmitOnlineScore(u16 score){
	if(!score)
		return;
	if(!Uzenet_IsPlaying())
		tor_net_cancel_mode = 0u;
	if(!Uzenet_ScoresBegin(1u))
		return;
	(void)Uzenet_ScoreSubmit(0u, (u32)score, NULL);
	Uzenet_ScoresEnd();
}

static void __attribute__((noinline)) TorUzenetConnectHeader(u8 x, const char *title){
	TorUzenetMenuFrame();
	TorPrint(x, 9, title);
	TorPrint(10, 14, tor_text_connecting_uzenet);
	TorPrint(7, 22, tor_text_select_cancel);
	tor_net_cancel_mode = 0u;
}

static void __attribute__((noinline)) TorShowUzenetScoresScreen(void){
	TorScoreRow *row = &TOR_NET_SCRATCH->score_row;
	u8 count = 0u;
	u8 ok = 0u;

	ResetSprites();
	TorUzenetConnectHeader(8, PSTR("UZENET SCORES"));
	if(Uzenet_ScoresBegin(0u) &&
	   Uzenet_ScoreTopBegin(0u, UN_SCORE_ROWS_MAX) &&
	   Uzenet_ScoreReadRow(0u, row, &count)){
		ok = 1u;
		TorClearRows(11, 22);
		if(!count){
			TorPrint(8, 14, PSTR("NO SCORES YET"));
		}else{
			for(u8 i = 0u; i < count; i++){
				if(i && !Uzenet_ScoreReadRow(i, row, &count))
					break;
				u8 y = (u8)(11u + i);
				TorPrintInt(2, y, row->rank);
				TorPrintChar(3, y, '.');
				TorPrintRam(5, y, row->name);
				TorPrintInt(21, y, (row->score >> 16) ? 65535u : (u16)row->score);
			}
		}
	}
	Uzenet_ScoresEnd();
	if(!ok){
		if(uzenet_error == UN_ERROR_CANCELLED || TorNetCancelPressed())
			return;
		TorClearRows(11, 22);
		TorPrint(6, 14, PSTR("SCORES UNAVAILABLE"));
	}
	TorPrint(8, 21, tor_text_press_button);
	TorWaitForButtonPress();
}

static void TorDrawUzenetRoster(u8 start_y, char names[MAX_PLAYERS][UN_NAME_MAX_DISPLAY + 1u], u8 show_ready){
	u8 active = Uzenet_ActiveMask();
	u8 ready = Uzenet_ReadyMask();
	u8 local = Uzenet_LocalPlayer();

	for(u8 s = 0u; s < MAX_PLAYERS; s++){
		u8 y = (u8)(start_y + s);
		TorClearRows(y, y);
		if(!(active & (u8)(1u << s)))
			continue;
		SetTile(4, y, (u8)(FIRST_PLAYER_TILE + s));
		if(names && names[s][0])
			TorPrintRam(6, y, names[s]);
		else{
			TorPrint(6, y, PSTR("PLAYER"));
			TorPrintInt(13, y, (u16)(s + 1u));
		}
		if(s == local)
			SetTile(3, y, CURSOR_TILE);
		if(show_ready && (ready & (u8)(1u << s)))
			TorPrint(20, y, PSTR("RDY"));
	}
}

static const char tor_room_setup_tbl[] PROGMEM =
	"\x09\x08" "UZENET ROOM\0"
	"\x08\x0F" "SCORING\0"
	"\x08\x10" "MATCH\0"
	"\x08\x11" "GHOSTS\0"
	"\x08\x13" "START MATCH\0"
	"\x08\x14" "LEAVE ROOM\0"
	"\xFF";

/* Shared lockstep rules screen: all consoles execute the host seat's exchanged
 * input so SCORING, MATCH, GHOSTS, and START stay bit-for-bit synchronized. */
static u8 TorUzenetRoomSetupWithNames(char names[MAX_PLAYERS][UN_NAME_MAX_DISPLAY + 1u]){
	u8 cursor = 0u;
	u8 host = Uzenet_HostPlayer();
	u8 last_host_pad = 0u;

	TorUzenetMenuFrame();
	TorPrintTable(tor_room_setup_tbl);
	TorDrawUzenetRoster(10, names, 0u);
	if(Uzenet_LocalPlayer() != host)
		TorPrint(5, 22, PSTR("HOST SETS THE RULES"));
	else
		TorPrint(7, 22, tor_text_select_cancel);

	/* Flush 2 neutral frames so lobby START does not leak into rules menu. */
	tor_net_cancel_mode = 0u;
	for(u8 i = 0u; i < 2u; i++){
		if(!Uzenet_Exchange(0u, tor_net_pads)){
			TorShowUzenetErrorScreen();
			return OPT_BACK;
		}
	}
	/* Reset rules to deterministic defaults agreed by every console. */
	game_state &= (u8)~(GS_SCORING | GS_GHOSTS);
	game_state |= GS_SCORING;
	match_points = 3u;

	while(Uzenet_IsPlaying()){
		u8 raw = (u8)ReadJoypad(0);
		if(raw & BTN_SELECT){
			TorUzenetLeaveClean();
			return OPT_BACK;
		}
		u8 send_pad = (u8)(raw & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT | BTN_START));
		if(!Uzenet_Exchange(send_pad, tor_net_pads)){
			TorShowUzenetErrorScreen();
			return OPT_BACK;
		}

		u8 hpad = tor_net_pads[host];
		u8 hpress = (u8)(hpad & (u8)~last_host_pad);
		last_host_pad = hpad;

		if(hpress & BTN_UP)
			cursor = cursor ? (u8)(cursor - 1u) : 4u;
		if(hpress & BTN_DOWN)
			cursor = (cursor < 4u) ? (u8)(cursor + 1u) : 0u;

		if(hpress & (BTN_LEFT | BTN_RIGHT)){
			if(cursor == 0u)
				game_state ^= GS_SCORING;
			else if(cursor == 1u){
				if(hpress & BTN_LEFT){
					if(--match_points < MIN_MATCH_POINTS)
						match_points = MAX_MATCH_POINTS;
				}else if(++match_points > MAX_MATCH_POINTS)
					match_points = MIN_MATCH_POINTS;
			}else if(cursor == 2u)
				game_state ^= GS_GHOSTS;
		}

		if(hpress & BTN_START){
			if(cursor == 3u){
				TorUzenetConfigureMatch();
				return OPT_START;
			}else if(cursor == 4u){
				TorUzenetLeaveClean();
				return OPT_BACK;
			}
		}

		for(u8 y = 15u; y <= 20u; y++)
			SetTile(7, y, 0);
		SetTile(7, (u8)(15u + cursor + (cursor > 2u ? 1u : 0u)), CURSOR_TILE);
		TorPrintFixedField(17, 15, 3, (game_state & GS_SCORING) ? tor_text_on : tor_text_off);
		TorPrintInt(17, 16, match_points);
		TorPrintFixedField(17, 17, 3, (game_state & GS_GHOSTS) ? tor_text_on : tor_text_off);
		TorAnimWait();
	}
	return OPT_BACK;
}

static u8 TorUzenetRoomSetup(void){
	return TorUzenetRoomSetupWithNames(NULL);
}

u8 UzenetGameSetup(void){
	char *status = TOR_NET_SCRATCH->status;
	char (*names)[UN_NAME_MAX_DISPLAY + 1u] = TOR_NET_SCRATCH->names;
	u8 name_mask = 0u;
	u8 poll_tick = 0u;
	u8 status_tick = 0u;
	u8 last_active = 0xFFu;
	u8 last_ready = 0xFFu;
	u8 want_ready = 0u;
	u8 last_start = 1u;

	if(Uzenet_IsPlaying())
		return TorUzenetRoomSetup();

	ResetSprites();
	for(u8 s = 0u; s < MAX_PLAYERS; s++)
		names[s][0] = 0;

	TorUzenetConnectHeader(12, tor_text_uzenet);
	Uzenet_Begin();

	while(uzenet_step != UN_STEP_LOBBY){
		u8 prev_step = uzenet_step;
		if(!Uzenet_StepConnect()){
			TorShowUzenetErrorScreen();
			return OPT_BACK;
		}
		if(prev_step == UN_STEP_START && uzenet_step == UN_STEP_START){
			if(Uzenet_FetchStatus(status, UN_STATUS_MAX, UN_STATUS_WAIT_FLAGS))
				TorPrintStatusText(14, status);
			for(u8 w = 0u; w < 15u; w++){
				if(TorNetCancelPressed()){
					Uzenet_Close();
					return OPT_BACK;
				}
				TorAnimWait();
			}
		}else{
			TorAnimWait();
		}
	}

	TorClearRows(9, 20);
	TorPrint(9, 9, PSTR("UZENET LOBBY"));
	TorPrint(7, 22, tor_text_select_cancel);

	while(uzenet_step == UN_STEP_LOBBY){
		u8 raw = (u8)ReadJoypad(0);
		if(raw & BTN_SELECT){
			Uzenet_Close();
			return OPT_BACK;
		}
		u8 start_down = (u8)((raw & BTN_START) != 0u);
		if(start_down && !last_start && Uzenet_PlayerCount() >= 2u)
			want_ready = 1u;
		last_start = start_down;

		if(!poll_tick){
			if(!Uzenet_LobbyPoll(want_ready)){
				TorShowUzenetErrorScreen();
				return OPT_BACK;
			}
			want_ready = 0u;
			if(Uzenet_LobbyStarted())
				break;

			u8 active = Uzenet_ActiveMask();
			u8 ready = Uzenet_ReadyMask();
			for(u8 s = 0u; s < MAX_PLAYERS; s++){
				if((active & (u8)(1u << s)) && !(name_mask & (u8)(1u << s))){
					if(Uzenet_FetchName(s, names[s], UN_NAME_MAX_DISPLAY)){
						name_mask |= (u8)(1u << s);
						last_active = 0xFFu;
					}
				}
			}
			if(active != last_active || ready != last_ready){
				last_active = active;
				last_ready = ready;
				TorDrawUzenetRoster(12, names, 1u);
				TorClearRows(17, 17);
				if(Uzenet_PlayerCount() >= 2u)
					TorPrint(5, 17, PSTR("PRESS START FOR READY"));
			}
			if(!status_tick){
				if(Uzenet_FetchStatus(status, UN_STATUS_MAX, UN_STATUS_WAIT_FLAGS))
					TorPrintStatusText(19, status);
				status_tick = 3u;
			}else{
				status_tick--;
			}
			poll_tick = 10u;
		}else{
			poll_tick--;
		}

		TorAnimWait();
	}

	if(!Uzenet_FinishLobby() || !Uzenet_Barrier(1u)){
		TorShowUzenetErrorScreen();
		return OPT_BACK;
	}
	return TorUzenetRoomSetupWithNames(names);
}
#endif

u8 InGameMenu(u8 instigator){
	ResetSprites();
	u16 roff = (RAM_TILES_COUNT*64)-64;
	u16 save_off = roff;
	u8 cursor = 0;
	const u8 menu_top = (SCREEN_TILES_V/2)-2;
	const u8 menu_bottom = (SCREEN_TILES_V/2)+3;
	const u8 menu_left = (SCREEN_TILES_H/2)-4;
	const u8 menu_right = (SCREEN_TILES_H/2)+3;

	// Six rows are required: top border, a blank row, BACK, QUIT, another
	// blank row, and a separate bottom border. The saved region is 8x6 = 48
	// bytes, still within the reserved 64-byte scratch area.
	for(u8 y=menu_top; y<=menu_bottom; y++){//save BG to ram_tiles..
		for(u8 x=menu_left; x<=menu_right; x++){//and draw menu
			ram_tiles[roff++] = vram[(y*VRAM_TILES_H)+x];
			if(y == menu_top || y == menu_bottom || x == menu_left || x == menu_right){
				SetTile(x,y,MENU_BORDER_TILE);
			}else
				SetTile(x,y,0);
		}
	}
	TorPrint((SCREEN_TILES_H/2)-2,(SCREEN_TILES_V/2)-0,PSTR("BACK"));
	TorPrint((SCREEN_TILES_H/2)-2,(SCREEN_TILES_V/2)+1,PSTR("QUIT"));
	while(1){
		last_pad[instigator] = pad[instigator];
#if TOR_BUILD_EX
		if(Uzenet_IsPlaying())
			pad[instigator] = ReadJoypad(0);
		else
#endif
		pad[instigator] = ReadJoypad(instigator);

		AnimateLava();
		AnimateStars();
		for(u8 i=0; i<2; i++)//blank cursor
			SetTile((SCREEN_TILES_H/2)-3,(SCREEN_TILES_V/2)+i,0);
		if((pad[instigator] & (BTN_UP|BTN_DOWN|BTN_SELECT)) && !(last_pad[instigator] & (BTN_UP|BTN_DOWN|BTN_SELECT))){
			TorTriggerFx(TOR_PATCH_MENU_MOVE,200,1);
			cursor = !cursor;
		}
		SetTile((SCREEN_TILES_H/2)-3,(SCREEN_TILES_V/2)+cursor,CURSOR_TILE);
		WaitVsync(1);
		RestoreLavaStrip();
		if((pad[instigator]&BTN_START) && !(last_pad[instigator]&BTN_START)){
			TorTriggerFx(TOR_PATCH_MENU_ADJUST,200,1);
			break;
		}
	}

	roff = save_off;
	for(u8 y=menu_top; y<=menu_bottom; y++){
		for(u8 x=menu_left; x<=menu_right; x++){
			vram[(y*VRAM_TILES_H)+x] = ram_tiles[roff++];
		}
	}

	return cursor;
}

void TorPrint(u8 x,u8 y,const char *string){
	u8 i=0;
	char c;

	while(1){
		c=pgm_read_byte(&(string[i++]));		
		if(c!=0){
			if(c == ' '){
				x++;
				continue;
			}
			c=((c&127)-28);
			SetFont(x++,y,c);
		}else{
			break;
		}
	}
}



void TorPrintInt(u8 x, u8 y, u16 v){
	if(v > 9999){x++;}
	if(v > 999){x++;}
	if(v > 99){x++;}
	if(v > 9){x++;}

	for(u8 i=0;i<5;i++){
		u8 c = v%10;
		SetTile(x--,y,c+FIRST_NUM_TILE);//65
		v = v/10;
		if(!v)
			break;
	}
}


#define DEV_GENERATE_STAR_MAP 0
#define DEV_GENERATE_GROUND_MAP 0

#if (DEV_GENERATE_STAR_MAP == 1)
void ExportStarMap(){//dump star restore map to EEPROM
	ClearVram();
	GetPrngNumber(0x1ACE);
	DrawMapRLE((SCREEN_TILES_H/2)-2,0,moon_map);

	for(u16 i=0;i<VRAM_SIZE-VRAM_TILES_H;i++){
		if(vram[i] == RAM_TILES_COUNT){
			u8 t = GetPrngNumber(0)%26;
			if(t > (NUM_STAR_TILES/2)-1)
				continue;
			vram[i] = RAM_TILES_COUNT+FIRST_STAR_TILE+t;
		}
	}

	for(u16 i=0;i<VRAM_SIZE-VRAM_TILES_H;i++){//build a raw value table for faster star/moon restores
		WriteEeprom(i, vram[i]);		
	}
	TorPrint(1, 14, PSTR("STAR MAP EXPORTED TO EEPROM"));
	while(1);
}
#endif

#if (DEV_GENERATE_GROUND_MAP == 1)
void ExportGroundMap(){
	ClearVram();
	for(u16 i=0;i<VRAM_SIZE;i++){
		u8 g = GetPrngNumber(0)%NUM_GROUND_UNIQUE_TILES;
		g += RAM_TILES_COUNT+FIRST_GROUND_TILE;
		vram[i] = g;
		WriteEeprom(i, g);
	}
	TorPrint(1, 14, PSTR("GROUND MAP EXPORTED TO EEPROM"));
	while(1);
}
#endif

static void TorWaitWithArenaAnimation(u8 frames){
	while(frames--){
		AnimateStars();
		AnimateLava();
		WaitVsync(1);
		RestoreLavaStrip();
	}
}

static void TorDrawHighScorePanel(void){
	const u8 left = 2;
	const u8 right = SCREEN_TILES_H-3;
	const u8 top = 12;
	const u8 bottom = 20;

	for(u8 y=top; y<=bottom; y++){
		for(u8 x=left; x<=right; x++){
			if(y == top || y == bottom || x == left || x == right)
				SetTile(x,y,MENU_BORDER_TILE);
			else
				SetTile(x,y,0);
		}
	}
	TorPrint(9,13,PSTR("HIGH SCORES"));
	for(u8 i=0; i<NUM_EEPROM_ENTRIES; i++){
		u8 *row = &vram[(14+i)*VRAM_TILES_H + 4];
		HighScore(i,NULL,row);
	}
}

void MatchVictory(u8 p){
	TorTraceMatchWin(p);
	ResetSprites();
	ClearVram();
	PopulateStars();

	TorPrint(10,4,PSTR("MATCH WINNER"));
	DrawTilePlayer(9,6,p);   // reuse your big player icon
#if TOR_PARITY_DEBUG
	TorDrawParityDebug();
#endif

	// Keep the animated lava strip and star field alive on the victory screen.
	TorWaitWithArenaAnimation(180);
}

u8 RoundEnd(){
	ResetSprites();
	u8 winner = 255;
	u8 live_count = 0;
	u8 live_player = 255;
	u8 trace_rule_flags = (game_state & GS_SCORING) ? TOR_ROUND_TRACE_SCORING_RULE : TOR_ROUND_TRACE_SURVIVAL_RULE;
	(void)trace_rule_flags;

	// Survival/match mode awards the round to the last enabled player still
	// physically alive. Scoring mode waits until everyone is gone and then uses
	// score magnitude instead.
	if(!(game_state & GS_SCORING)){
		for(u8 p=0; p<MAX_PLAYERS; p++){
			if(!TorPlayerEnabled(p))
				continue;
			if(pstate[p] < STATE_DYING){
				live_count++;
				live_player = p;
			}
		}
		if(live_count == 1)
			winner = live_player;
	}

	if(winner == 255){
		u16 mag = 0;
		u8 tied = 0;
		u8 seen = 0;

		for(u8 p=0; p<MAX_PLAYERS; p++){
			if(!TorPlayerEnabled(p))
				continue;
			if(!seen || pscore[p] > mag){
				mag = pscore[p];
				winner = p;
				tied = 0;
				seen = 1;
			}else if(pscore[p] == mag){
				tied = 1;
			}
		}

		if(tied)
			winner = 255;
	}

	TorTraceRoundEnd(trace_rule_flags, winner, TorRoundAliveLimit());

	if(TorActivePlayerCount() <= 1){
		TorPrint(10,4,PSTR("GAME OVER"));
		TorDrawHighScorePanel();
	}else if(winner == 255){
		TorPrint(10,4,PSTR("DRAW GAME"));
	}else{
		TorPrint(10,4,PSTR("VICTORY"));
		DrawTilePlayer(9,5,winner);
		TorDrawHighScorePanel();
	}
#if TOR_PARITY_DEBUG
	TorDrawParityDebug();
#endif
	TorWaitWithArenaAnimation(180);

	return winner;
}


int main(){
	// Scoring mode is the normal/default ruleset; the setup screen can still
	// toggle it off for last-player-standing rounds.
	game_state = GS_SCORING;
	//GetPrngNumber(GetTrueRandomSeed());
	//if(GetPrngNumber(0) == 0)
		GetPrngNumber(0xCE);

#if TOR_BUILD_EX
	TorCustomMixerInit();
#else
	InitMusicPlayer(patches);
	SetMasterVolume(224);
#endif
	SetTileTable((const char *)tile_data);
	SetSpritesTileBank(0,(const char *)sprite_data);
	TorHighScoreInit();

#if (DEV_GENERATE_STAR_MAP == 1)
	ExportStarMap();
#elif (DEV_GENERATE_GROUND_MAP == 1)
	ExportGroundMap();
#endif
	TorRunBootIntroOnce();
	s8 p;
	/* EX returns from its logo/preload path fully black. Draw the title first,
	 * then reveal it; BASE retains Intro's existing transition. */
	u8 title_needs_fade_in = TOR_BUILD_EX;
TITLE_TOP:
	TitleScreenSetup();
	if(title_needs_fade_in){
		FadeIn(1,0);
		title_needs_fade_in = 0;
	}

	// Stay on the title/setup flow until TitleScreenUpdate() clears
	// GS_TITLE_SCREEN after a confirmed local-game start.
	while(game_state & GS_TITLE_SCREEN){
		UpdatePlayers();
		UpdateMap();
		WaitVsync(1);
		RestoreLavaStrip();
	}

	// New match after title/setup.
	for(u8 i=0; i<MAX_PLAYERS; i++){
		pwins[i] = 0;
	}
	TorArmBotMenuPad();

MATCH_TOP:
	// New round: reset per-round scores
	for(u8 i=0; i<MAX_PLAYERS; i++){
		pscore[i] = 0;
	}

	// Re-spawn players for this round
	for(u8 i=0; i<=pmax; i++){
		if(!(pads_active & (1<<i))){
			pstate[i] = STATE_DEAD;
			continue;
		}
		// basic respawn; you already do this in LoadMap()
		// or you can centralize spawn logic if you like
	}

#if TOR_BUILD_EX
	if(Uzenet_IsPlaying())
		TorUzenetSeedRound();
#endif
	LoadMap(game_map);
	TorApplyActivePlayers();
	u8 round_alive_limit = TorRoundAliveLimit();
	TorTraceRoundStart(round_alive_limit);

#if TOR_BUILD_EX
	if(Uzenet_IsPlaying()){
		tor_net_cancel_mode = 1u;
		if(!Uzenet_Barrier((u8)(2u + (tor_net_round & 1u)))){
			TorShowUzenetErrorScreen();
			title_needs_fade_in = 1;
			goto TITLE_TOP;
		}
		for(u8 f = 0u; f < 2u; f++){
			if(!Uzenet_Exchange(0u, tor_net_pads)){
				TorShowUzenetErrorScreen();
				title_needs_fade_in = 1;
				goto TITLE_TOP;
			}
		}
		for(u8 i = 0u; i < MAX_PLAYERS; i++){
			pad[i] = 0;
			last_pad[i] = 0;
			tor_net_pads[i] = 0;
		}
		tor_net_local_start = (u8)((ReadJoypad(0) & BTN_START) != 0u);
	}
#endif

	while(1){
		if(TorAttractAbortPressed()){
			FadeOut(1,1);
			TorEndAttractMode();
			title_needs_fade_in = 1;
			goto TITLE_TOP;
		}
#if TOR_BUILD_EX
		if(Uzenet_IsPlaying()){
			u8 raw0 = (u8)ReadJoypad(0);
			u8 start_now = (u8)((raw0 & BTN_START) != 0u);
			if(start_now && !tor_net_local_start){
				FadeOut(1,1);
				TorUzenetLeaveClean();
				title_needs_fade_in = 1;
				goto TITLE_TOP;
			}
			tor_net_local_start = start_now;
			u8 game_in = (u8)(raw0 & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT | BTN_B | BTN_Y));
			if(!Uzenet_Exchange(game_in, tor_net_pads)){
				TorShowUzenetErrorScreen();
				title_needs_fade_in = 1;
				goto TITLE_TOP;
			}
		}
#endif
		p = UpdatePlayers();
		if(p <= round_alive_limit)
			break;

		u8 menu_instigator = 255;
#if TOR_BUILD_EX
		if(!Uzenet_IsPlaying())
#endif
		{
			if((ptype & 1) && TorBotMenuPressed()){
				menu_instigator = 0;
				/*
				 * Seed the menu's release gate with the physical opening press.
				 * pad[0] otherwise still contains AIThink() output, which would
				 * make the held START look like a second press and close at once.
				 */
				last_pad[0] = 0;
				pad[0] = BTN_START;
			}
			for(u8 i=0; i<=pmax && menu_instigator == 255; i++){
				if((ptype & (1<<i)) || pstate[i] >= STATE_DYING)
					continue;
				if((pad[i] & BTN_START) && !(last_pad[i] & BTN_START))
					menu_instigator = i;
			}
		}
		if(menu_instigator != 255){
			if(InGameMenu(menu_instigator)){
				// Draw the title while faded out, then explicitly restore the
				// palette.  Previously FadeOut() was followed by a bare goto,
				// leaving the newly drawn title permanently black.
				FadeOut(1,1);
				TorHighScoreFlush();
				title_needs_fade_in = 1;
				goto TITLE_TOP;
			}
			RestoreLavaStrip();
		}

		// Once the last physically live player is gone, keep processing the
		// death/high-score state but freeze hazards and score-producing map work.
		if(TorLivingGameplayPlayerCount())
			UpdateMap();
#if TOR_BUILD_EX
		if(Uzenet_IsPlaying() && ++tor_net_check_tick >= 64u){
			tor_net_check_tick = 0u;
			if(!Uzenet_CheckHash(TorComputeStateHash())){
				TorShowUzenetErrorScreen();
				title_needs_fade_in = 1;
				goto TITLE_TOP;
			}
		}
#endif
		WaitVsync(1);
		RestoreLavaStrip();
	}

	if(p <= round_alive_limit){ // round ended by selected survival/scoring rule
		if(tor_attract_active){
			FadeOut(1,1);
			TorEndAttractMode();
			title_needs_fade_in = 1;
			goto TITLE_TOP;
		}
#if TOR_BUILD_EX
		if(Uzenet_IsPlaying()){
			TorSubmitOnlineScore(pscore[Uzenet_LocalPlayer()]);
			Uzenet_PauseFlow();
		}
#endif
		u8 solo_game = (TorActivePlayerCount() <= 1);
		u8 winner = RoundEnd();
		if(solo_game){
			FadeOut(1,1);
			TorHighScoreFlush();
#if TOR_BUILD_EX
			if((pads_active & 1) && !(ptype & 1))
				TorSubmitOnlineScore(pscore[0]);
#endif
			title_needs_fade_in = 1;
			goto TITLE_TOP;
		}
		if(winner != 255){
			if(pwins[winner] < 255)
				pwins[winner]++;

			if(pwins[winner] >= match_points){
				MatchVictory(winner);
				FadeOut(1,1);
				TorHighScoreFlush();
#if TOR_BUILD_EX
				if(Uzenet_IsPlaying()){
					tor_net_cancel_mode = 0u;
					if(Uzenet_Barrier(4u) && TorUzenetRoomSetup() == OPT_START){
						for(u8 i = 0; i < MAX_PLAYERS; i++)
							pwins[i] = 0;
						TorBeginConfiguredGame();
						goto MATCH_TOP;
					}
					if(uzenet_step == UN_STEP_ERROR)
						TorShowUzenetErrorScreen();
					else
						Uzenet_Close();
					net_ids = 0;
				}
#endif
				title_needs_fade_in = 1;
				goto TITLE_TOP;   // back to title/setup
			}
		}
		// otherwise: next round in same match
		goto MATCH_TOP;
	}

	// Fallback: if we somehow break out with p != 0, just go back to title
	FadeOut(1,1);
	TorHighScoreFlush();
	title_needs_fade_in = 1;
	goto TITLE_TOP;
	return 0;
}
