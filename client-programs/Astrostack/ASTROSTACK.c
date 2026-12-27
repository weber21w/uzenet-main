#include "AstroPile.h"
#include "network/astro_net.h"
#include <stddef.h>
#include <string.h>

#ifndef ASTROSTACK_BUILD_EX
#define ASTROSTACK_BUILD_EX 0
#endif

/* Named flash strings avoid avr-gcc 5.4 PSTR statement-expression warnings
 * when identical literals are merged or used inside ?: expressions. These
 * menus are compiled in both BASE and EX, so the strings must be shared too. */
static const char as_text_uzenet[] PROGMEM = "UZENET";
static const char as_text_you[] PROGMEM = "YOU";
static const char as_text_syncing[] PROGMEM = "SYNCING";

#if ASTROSTACK_BUILD_EX
#include "audioEx/astro_ex_audio.h"
#include "data/inc/da-logo-f0.inc"
#include "data/inc/da-logo-f1.inc"
#include "data/inc/da-logo-f2.inc"
#include "data/inc/da-logo-f3.inc"
#include "data/inc/da-logo-f4.inc"
#include "data/inc/da-logo-f5.inc"
#include "data/inc/da-logo-f6.inc"

/* EX-only semantic IDs. Keep these separate from Astrostack's normal patch
 * numbers because AS_SFX_MENU intentionally shares a patch with movement. */
#define AS_EX_SFX_MENU_BLIP  253U
#define AS_EX_SFX_MENU_CLICK 254U

#endif

#define GAME_MODE_SINGLE 1
#define GAME_MODE_VERSUS 2
#define GAME_MODE_UZENET 3

/* Explicit local input routing. Local versus always binds the left well to
 * the physical P1 port and the right well to the physical P2 port. */
#define INPUT_SOURCE_PAD1 0
#define INPUT_SOURCE_PAD2 1
#define INPUT_SOURCE_CPU  2
#define INPUT_SOURCE_NET  3

#define LOGIC_CONTINUE 0
#define LOGIC_RETURN_TITLE 1
#define LOGIC_NEXT_ROUND 2

#define MATCH_WINS_NEEDED 2

#define UI_TITLE       0
#define UI_CPU_MENU    1
#define UI_NET_CONNECT 2
#define UI_NET_MATCHUP 3
#define UI_GAME        4
#define UI_NET_ERROR   5

u8 g_ui_state = UI_TITLE;
u8 g_title_cursor = 1;

static u8 g_game_mode = GAME_MODE_SINGLE;
static u8 g_cpu_difficulty = AI_DEFAULT_DIFFICULTY;
u8 g_round_wins[MAX_PLAYERS] = {0,0};
static u8 g_round_awarded = 0;
static u8 g_round_result_visible = 0;
static u8 g_match_winner = 0;
static u8 g_round_seed_locked = 0;
static u8 g_prng_shuffle_enabled = 1;
static u16 g_prng_frame_seed = 0xACE1;
static u8 g_star_anim_offset = 0;
static u8 g_net_in_match = 0;
static u8 g_net_round_barrier = 1;
static u16 g_net_result_frames = 0;

static u8 CpuDifficultyMenu(void);
static u8 UzenetConnectScreen(void);
static void UzenetErrorScreen(void);
static u8 UzenetPrepareRound(u8 barrier_label, u8 show_matchup);
static void ResetAIState(void);
static void DrawMatchHud(void);
static void DrawGameplayHud(void);
static void DrawResultText(void);
static u8 RoundRestartRequested(void);
static void AwardRound(u8 winner);
static void StartRound(u8 game_mode);
static u8 NetplayActive(void);
static u8 NetplayPackPad(u16 buttons);
static u8 NetplayUnpackPad(u8 packed);
static u32 ComputeNetStateHash(void);
static void QueueIncomingGarbage(u8 i, u16 lines);
static void CommitGarbageAttack(u8 i, u16 send);
static u8 WellContainsScore(const u8 *well);
static u16 PendingGarbageFor(u8 i);
static void DrawIncomingGarbage(void);
static void DrawBigBlank(u8 x, u8 y);
static void DrawBigAsciiChar(u8 x, u8 y, char c);
static void DrawBigRamLine(u8 x, u8 y, const char *str, u8 max_chars);
static void DrawBigRamLines(u8 x, u8 y, const char *str, u8 max_cols, u8 max_rows);


void AddParticle(u8 x, u8 y, u8 style, u8 life){
	u8 low = 0;
	u8 mag = 255;
	for(u8 i=1;i<MAX_PARTICLES;i++){
		if(particles[i].time < mag){//found a particle that has been around longer/closer to death
			mag = particles[i].time;
			low = i;
		}
	}
	particles[low].x = x;
	particles[low].y = y;
	particles[low].time = life;
	particles[low].type = style;
}


void ProcessParticles(){
	sprite_count = 0;
	for(u8 i=0; i<MAX_SPRITES; i++){//hide all sprites below the rendered field
		sprites[i].x = 0;
		sprites[i].y = TILE_WIDTH*SCREEN_TILES_V;
	}
	
	for(u8 i=0; i<MAX_PARTICLES; i++){
		if(!particles[i].type)
			continue;
		if(!particles[i].time){
			particles[i].type = 0;//turn off
			continue;
		}else{
			particles[i].time--;
			if((global_frame & 3) == 3)
				particles[i].y--;
		}
		sprites[sprite_count].x = particles[i].x;
		sprites[sprite_count].y = particles[i].y;
		//if(particles[i].type < 16)
			sprites[sprite_count].tileIndex = particles[i].type;
		sprites[sprite_count++].flags = 0;
		
	}
}


static void FillVram(u8 t){
	for(u16 i=0;i<VRAM_SIZE;i++)
		vram[i] = t;
}


static u8 g_as_sfx_cd_move = 0;
static u8 g_as_sfx_cd_rotate = 0;
static u8 g_as_sfx_cd_reject = 0;
static u8 g_as_sfx_cd_chain = 0;
static u8 g_as_sfx_cd_lock = 0;
static u8 g_as_duck_frames = 0;
static u8 g_as_music_expression = AS_MUSIC_EXPRESSION_FULL;
static u8 g_as_music_id = AS_MUSIC_NONE;
static u8 g_as_game_track = 0;
static u8 g_as_pending_sfx_patch = AS_SFX_NONE;
static u8 g_as_pending_sfx_prio = 0;
static u8 g_as_pending_sfx_volume = 0;
static u8 g_as_pending_sfx_duck = 0;
static u8 g_as_pending_sfx_busy = 0;
static u8 g_as_fx_busy_frames = 0;
static u8 g_as_fx_busy_prio = 0;

static void AS_ApplyMusicExpression(void){
#ifdef ASTROSTACK_ENABLE_AUDIO
#if NO_CHAN_EXPRESSION == 0
	/* TriggerFx() marks stolen tracks as priority FX and resets their
	 * expression to full.  Only touch non-priority tracks here so music is
	 * ducked while the accepted SFX keeps its requested volume.
	 */
	for(u8 channel=0; channel<AS_MUSIC_TRACKS; channel++){
		if(!(tracks[channel].flags & TRACK_FLAGS_PRIORITY))
			tracks[channel].expressionVol = g_as_music_expression;
	}
#endif
#endif
}

static void AS_SetMusicExpression(u8 expression){
	g_as_music_expression = expression;
#if ASTROSTACK_BUILD_EX
	/* The EX backend has a single streamed music voice rather than MIDI tracks. */
	AstroExSetMusicVolume((u8)(((u16)AS_MASTER_VOLUME*(u16)expression) >> 8));
#else
	AS_ApplyMusicExpression();
#endif
}

static void AS_DuckMusic(u8 frames){
	if(g_as_duck_frames < frames)
		g_as_duck_frames = frames;
	if(g_as_music_expression > AS_MUSIC_EXPRESSION_DUCKED)
		AS_SetMusicExpression(AS_MUSIC_EXPRESSION_DUCKED);
}

static void AS_TriggerFxRaw(u8 patch, u8 volume){
#if ASTROSTACK_BUILD_EX
	if(patch >= AS_SFX_SCORE_FIRST && patch <= AS_SFX_SCORE_LAST)
		AstroExPlayScore(volume);
	else if(patch == AS_EX_SFX_MENU_BLIP)
		AstroExPlayMenuBlip(volume);
	else if(patch == AS_EX_SFX_MENU_CLICK)
		AstroExPlayMenuClick(volume);
#else
#ifdef ASTROSTACK_ENABLE_AUDIO
	TriggerFx(patch,volume,1);
#else
	(void)patch;
	(void)volume;
#endif
#endif
}

static u8 AS_RequestFx(u8 patch, u8 priority, u8 volume, u8 duck_frames, u8 busy_frames){
	/* The pending slot arbitrates all events requested during the current game
	 * frame. The busy guard then keeps the dedicated channel-5 SFX voice from
	 * being retriggered by equal-or-lower priority chatter while a previous sound
	 * is still useful.
	 */
	if(g_as_pending_sfx_patch != AS_SFX_NONE){
		if(priority <= g_as_pending_sfx_prio)
			return 0;
	}else if(g_as_fx_busy_frames && priority <= g_as_fx_busy_prio){
		return 0;
	}

	g_as_pending_sfx_patch = patch;
	g_as_pending_sfx_prio = priority;
	g_as_pending_sfx_volume = volume;
	g_as_pending_sfx_duck = duck_frames;
	g_as_pending_sfx_busy = busy_frames;
	return 1;
}

static void AS_FlushPendingFx(void){
	if(g_as_pending_sfx_patch == AS_SFX_NONE)
		return;
	if(g_as_pending_sfx_duck)
		AS_DuckMusic(g_as_pending_sfx_duck);
	AS_TriggerFxRaw(g_as_pending_sfx_patch,g_as_pending_sfx_volume);
	g_as_fx_busy_frames = g_as_pending_sfx_busy;
	g_as_fx_busy_prio = g_as_pending_sfx_prio;
	g_as_pending_sfx_patch = AS_SFX_NONE;
	g_as_pending_sfx_prio = 0;
	g_as_pending_sfx_volume = 0;
	g_as_pending_sfx_duck = 0;
	g_as_pending_sfx_busy = 0;
}

static u8 AS_RequestFxNow(u8 patch, u8 priority, u8 volume, u8 duck_frames, u8 busy_frames){
	/* Immediate one-shots are used only for player/round transition cues where
	 * a one-frame delay is noticeable.  They still respect the same pending-slot
	 * and busy-guard priority rules as normal queued effects.
	 */
	if(!AS_RequestFx(patch,priority,volume,duck_frames,busy_frames))
		return 0;
	AS_FlushPendingFx();
	return 1;
}

static u8 AS_LocalControlSfxAllowed(u8 i){
	/* Movement, rotation, hard-drop, and lock clicks are control-feedback sounds.
	 * Keep them tied to local human-controlled wells only, otherwise the CPU or
	 * remote netplay side can fill the shared FX slot with low-value chatter.
	 * Scoring, bomb, loss, and round cues remain global and are not gated here.
	 */
	return !p[i].network_state;
}

static void AS_AudioFrameTick(void){
	if(g_as_fx_busy_frames){
		g_as_fx_busy_frames--;
		if(!g_as_fx_busy_frames)
			g_as_fx_busy_prio = 0;
	}
	AS_FlushPendingFx();

	if(g_as_sfx_cd_move)
		g_as_sfx_cd_move--;
	if(g_as_sfx_cd_rotate)
		g_as_sfx_cd_rotate--;
	if(g_as_sfx_cd_reject)
		g_as_sfx_cd_reject--;
	if(g_as_sfx_cd_chain)
		g_as_sfx_cd_chain--;
	if(g_as_sfx_cd_lock)
		g_as_sfx_cd_lock--;

	if(g_as_duck_frames){
		g_as_duck_frames--;
		/* Re-apply every frame because a MIDI note-on can reinitialize a track
		 * after the duck began.
		 */
		AS_ApplyMusicExpression();
		return;
	}
	if(g_as_music_expression < AS_MUSIC_EXPRESSION_FULL){
		u16 expression = g_as_music_expression + AS_DUCK_RECOVER_STEP;
		if(expression > AS_MUSIC_EXPRESSION_FULL)
			expression = AS_MUSIC_EXPRESSION_FULL;
		AS_SetMusicExpression((u8)expression);
	}else{
		/* Restore channels that have just returned from priority-FX service. */
		AS_ApplyMusicExpression();
	}
}

static void AS_SfxMove(u8 i){
	if(!AS_LocalControlSfxAllowed(i) || g_as_sfx_cd_move)
		return;
	if(AS_RequestFx(AS_SFX_MOVE,AS_SFX_PRIO_MOVE,AS_SFX_VOL_MOVE,0,AS_FX_BUSY_MOVE))
		g_as_sfx_cd_move = AS_COOLDOWN_MOVE;
}

static void AS_SfxMenuMove(void){
#if ASTROSTACK_BUILD_EX
	/* TOR's click is the lighter cursor-step cue; use it for navigation. */
	AS_RequestFx(AS_EX_SFX_MENU_CLICK,AS_SFX_PRIO_MENU,AS_SFX_VOL_MENU,0,AS_FX_BUSY_MENU);
#else
	AS_RequestFx(AS_SFX_MENU,AS_SFX_PRIO_MENU,AS_SFX_VOL_MENU,0,AS_FX_BUSY_MENU);
#endif
}

static void AS_SfxRotate(u8 i){
	if(!AS_LocalControlSfxAllowed(i) || g_as_sfx_cd_rotate)
		return;
	if(AS_RequestFx(AS_SFX_ROTATE,AS_SFX_PRIO_ROTATE,AS_SFX_VOL_ROTATE,0,AS_FX_BUSY_ROTATE))
		g_as_sfx_cd_rotate = AS_COOLDOWN_ROTATE;
}

static void AS_SfxSelect(void){
#if ASTROSTACK_BUILD_EX
	/* TOR's blip has more weight, so use it for confirm/select. */
	AS_RequestFxNow(AS_EX_SFX_MENU_BLIP,AS_SFX_PRIO_SELECT,AS_SFX_VOL_SELECT,0,AS_FX_BUSY_SELECT);
#else
	AS_RequestFxNow(AS_SFX_SELECT,AS_SFX_PRIO_SELECT,AS_SFX_VOL_SELECT,0,AS_FX_BUSY_SELECT);
#endif
}

static void AS_SfxReady(void){
	AS_RequestFxNow(AS_SFX_READY,AS_SFX_PRIO_READY,AS_SFX_VOL_READY,0,AS_FX_BUSY_READY);
}

static void AS_SfxCountdown(void){
	AS_RequestFxNow(AS_SFX_COUNTDOWN,AS_SFX_PRIO_READY,AS_SFX_VOL_COUNTDOWN,0,AS_FX_BUSY_COUNTDOWN);
}

static void AS_SfxGo(void){
	AS_RequestFxNow(AS_SFX_GO,AS_SFX_PRIO_GO,AS_SFX_VOL_GO,AS_DUCK_GO,AS_FX_BUSY_GO);
}

static void AS_SfxReject(void){
	if(g_as_sfx_cd_reject)
		return;
	if(AS_RequestFxNow(AS_SFX_REJECT,AS_SFX_PRIO_REJECT,AS_SFX_VOL_REJECT,0,AS_FX_BUSY_REJECT))
		g_as_sfx_cd_reject = AS_COOLDOWN_REJECT;
}

static void AS_SfxBomb(void){
	AS_RequestFxNow(AS_SFX_BOMB,AS_SFX_PRIO_BOMB,AS_SFX_VOL_BOMB,AS_DUCK_BOMB,AS_FX_BUSY_BOMB);
}

static void AS_SfxLoss(void){
	AS_RequestFxNow(AS_SFX_LOSS,AS_SFX_PRIO_LOSS,AS_SFX_VOL_LOSS,AS_DUCK_LOSS,AS_FX_BUSY_LOSS);
}

static void AS_SfxChain(u8 chain){
	/* The scoring ladder is deliberately arithmetic and contiguous:
	 * score/chain 1..9 -> patches 32..40, 10+ -> patch 41.
	 */
	u8 priority = AS_SFX_PRIO_SCORE;
	u8 volume = AS_SFX_VOL_SCORE;
	u8 duck = AS_DUCK_SCORE;
	u8 busy = AS_FX_BUSY_SCORE;
	u8 cooldown = AS_COOLDOWN_CHAIN;

	if(chain < 1)
		chain = 1;
	if(chain >= 2){
		priority = AS_SFX_PRIO_CHAIN;
		volume = AS_SFX_VOL_CHAIN;
		duck = AS_DUCK_CHAIN;
		busy = AS_FX_BUSY_CHAIN;
	}
	if(chain >= 4){
		volume = AS_SFX_VOL_CHAIN_BIG;
		duck = AS_DUCK_CHAIN_BIG;
		busy = AS_FX_BUSY_CHAIN_BIG;
		cooldown = AS_COOLDOWN_CHAIN_BIG;
	}

	u8 score_index = (chain >= 10) ? 9 : (chain - 1);
	u8 patch = AS_SFX_SCORE_FIRST + score_index;

	if(g_as_sfx_cd_chain && chain < 4)
		return;
	if(AS_RequestFxNow(patch,priority,volume,duck,busy))
		g_as_sfx_cd_chain = cooldown;
}

static void AS_SfxDrop(u8 i){
	if(!AS_LocalControlSfxAllowed(i))
		return;
	AS_RequestFxNow(AS_SFX_DROP,AS_SFX_PRIO_DROP,AS_SFX_VOL_DROP,AS_DUCK_DROP,AS_FX_BUSY_DROP);
}

static void AS_SfxLock(u8 i){
	if(!AS_LocalControlSfxAllowed(i) || g_as_sfx_cd_lock)
		return;
	if(AS_RequestFxNow(AS_SFX_LOCK,AS_SFX_PRIO_LOCK,AS_SFX_VOL_LOCK,0,AS_FX_BUSY_LOCK))
		g_as_sfx_cd_lock = AS_COOLDOWN_LOCK;
}

static void AS_ClearPendingFx(void){
	g_as_pending_sfx_patch = AS_SFX_NONE;
	g_as_pending_sfx_prio = 0;
	g_as_pending_sfx_volume = 0;
	g_as_pending_sfx_duck = 0;
	g_as_pending_sfx_busy = 0;
}

static void AS_ClearFxBusy(void){
	g_as_fx_busy_frames = 0;
	g_as_fx_busy_prio = 0;
}

static void AS_ClearSfxCooldowns(void){
	g_as_sfx_cd_move = 0;
	g_as_sfx_cd_rotate = 0;
	g_as_sfx_cd_reject = 0;
	g_as_sfx_cd_chain = 0;
	g_as_sfx_cd_lock = 0;
}

static void AS_ResetMusicMix(void){
	g_as_duck_frames = 0;
#ifdef ASTROSTACK_ENABLE_AUDIO
	SetMasterVolume(AS_MASTER_VOLUME);
#endif
	AS_SetMusicExpression(AS_MUSIC_EXPRESSION_FULL);
}

static void AS_StartTitleSong(void){
	if(g_as_music_id == AS_MUSIC_TITLE)
		return;
	AS_FlushPendingFx();
#if ASTROSTACK_BUILD_EX
	AstroExStartTitle();
#else
#ifdef ASTROSTACK_ENABLE_AUDIO
	StartSong(Song1);
#endif
#endif
	g_as_music_id = AS_MUSIC_TITLE;
	AS_ClearPendingFx();
	AS_ClearSfxCooldowns();
	AS_ClearFxBusy();
	AS_ResetMusicMix();
}

static void AS_StartGameSong(void){
	if(g_as_music_id == AS_MUSIC_GAME)
		return;
	AS_FlushPendingFx();
#if ASTROSTACK_BUILD_EX
	/* Round 1 starts on play0.raw, then rounds alternate play1/play0 until
	 * more gameplay tracks are added. Each transition swaps the shared slot. */
	AstroExStartGame(g_as_game_track);
#else
#ifdef ASTROSTACK_ENABLE_AUDIO
	StartSong(Song2);
#endif
#endif
	g_as_music_id = AS_MUSIC_GAME;
	AS_ClearPendingFx();
	AS_ClearSfxCooldowns();
	AS_ClearFxBusy();
	AS_ResetMusicMix();
}

static void AS_RestartGameSong(void){
	g_as_music_id = AS_MUSIC_NONE;
	AS_StartGameSong();
}

static void AS_StopSong(void){
	AS_ClearPendingFx();
#if ASTROSTACK_BUILD_EX
	AstroExStopAll();
#else
#ifdef ASTROSTACK_ENABLE_AUDIO
	StopSong();
#endif
#endif
	g_as_music_id = AS_MUSIC_NONE;
	g_as_duck_frames = 0;
	AS_ClearSfxCooldowns();
	AS_ClearFxBusy();
}

static void AS_InitAudio(void){
#if ASTROSTACK_BUILD_EX
	/* The scanline mixer owns SPI RAM; stock Mode 3 keeps its restore list in SRAM. */
	(void)AstroExAudioInit();
#else
#ifdef ASTROSTACK_ENABLE_AUDIO
	InitMusicPlayer(patches);
#endif
#endif
	g_as_music_id = AS_MUSIC_NONE;
	AS_ClearPendingFx();
	AS_ClearSfxCooldowns();
	AS_ClearFxBusy();
	AS_ResetMusicMix();
}


static void ResetSprites(){
	/* In 256-pixel mode, x=SCREEN_TILES_H*8 wraps to zero in the u8 sprite
	 * coordinate. Hide inactive sprites vertically instead. */
	for(u8 i=0; i<MAX_SPRITES; i++){
		sprites[i].x = 0;
		sprites[i].y = SCREEN_TILES_V*TILE_WIDTH;
	}
	sprite_count = 0;
}


static void AS_ConsumePadEdges(void){
	/* A submenu can return before the next VSYNC has copied padState into
	 * oldPadState. Rebase both pads so the button that closed the submenu
	 * cannot be interpreted as a fresh press by the destination screen. */
	for(u8 i=0; i<MAX_PLAYERS; i++)
		p[i].oldPadState = p[i].padState;
}


static u8 CpuDifficultyMenu(){
	g_ui_state = UI_CPU_MENU;
	FillVram(BLACK_TILE+RAM_TILES_COUNT);
	DrawBigString(7,2,PSTR("CPU LEVEL"));
	u8 cursorpos = 1;
	u8 first_frame = 1;
	while(1){
		DrawBigString(10,8,PSTR("EASY"));
		DrawBigString(10,10,PSTR("NORMAL"));
		DrawBigString(10,12,PSTR("HARD"));
		DrawBigString(10,14,PSTR("EXPERT"));
		DrawBigString(10,20,PSTR("BACK"));
		/* Clear the complete 2x2 cursor at every legal position.  The old
		 * SetTile pair only erased the top row and also placed BACK at y=16
		 * instead of y=20, leaving cursor fragments behind. */
		DrawBlock(8,8,0);
		DrawBlock(8,10,0);
		DrawBlock(8,12,0);
		DrawBlock(8,14,0);
		DrawBlock(8,20,0);
		DrawBlock(8,(cursorpos == 5) ? 20 : (6+(cursorpos*2)),BLOCK_BLUE);

		/* Title selection fades to black before entering this menu.  Fade back
		 * in only after the complete first menu frame is present in VRAM.
		 */
		if(first_frame){
			FadeIn(1,false);
			first_frame = 0;
		}

		if((p[0].padState & BTN_UP) && !(p[0].oldPadState & BTN_UP)){
			if(--cursorpos == 0)
				cursorpos = 5;
			AS_SfxMenuMove();
		}else if((p[0].padState & BTN_DOWN) && !(p[0].oldPadState & BTN_DOWN)){
			if(++cursorpos > 5)
				cursorpos = 1;
			AS_SfxMenuMove();
		}

		if((p[0].padState & BTN_B) && !(p[0].oldPadState & BTN_B)){
			AS_SfxReject();
			return 255;
		}

		if((p[0].padState & BTN_START) && !(p[0].oldPadState & BTN_START)){
			AS_SfxSelect();
			if(cursorpos == 1)
				return AI_DIFFICULTY_EASY;
			if(cursorpos == 2)
				return AI_DIFFICULTY_NORMAL;
			if(cursorpos == 3)
				return AI_DIFFICULTY_HARD;
			if(cursorpos == 4)
				return AI_DIFFICULTY_EXPERT;
			return 255;
		}
		WaitVsync(1);
	}
}

static u8 HexGlyph(u8 v){
	v &= 15;
	return (v < 10) ? ('0' + v) : ('A' + (v - 10));
}

static void DrawHexByte(u8 x, u8 y, u8 v){
	DrawBigChar(x,y,HexGlyph(v >> 4));
	DrawBigChar(x+2,y,HexGlyph(v));
}

static void UzenetErrorScreen(void){
	g_ui_state = UI_NET_ERROR;
	ResetSprites();
	FillVram(BLACK_TILE+RAM_TILES_COUNT);
	DrawBigString(4,2,PSTR("UZENET ERROR"));

	const char *st = AstroNet_StatusText();
	if(st && st[0]){
		DrawBigRamLines(2,8,st,14,3);
	}else{
		u8 err = AstroNet_Error();
		if(err == ASTRO_NET_ERR_MODULE){
			DrawBigString(6,8,PSTR("NO UZENET"));
			DrawBigString(10,10,PSTR("MODULE"));
		}else if(err == ASTRO_NET_ERR_TIMEOUT){
			DrawBigString(7,10,PSTR("TIMED OUT"));
		}else if(err == ASTRO_NET_ERR_BAUD){
			DrawBigString(6,10,PSTR("BAUD ERROR"));
		}else{
			DrawBigString(6,10,PSTR("LINK ERROR"));
			DrawHexByte(14,14,err);
		}
	}
	DrawBigString(4,20,PSTR("START TITLE"));
	FadeIn(1,false);

	while(ReadJoypad(0) & (BTN_START | BTN_B))
		WaitVsync(1);
	u16 prev = ReadJoypad(0);
	while(1){
		WaitVsync(1);
		u16 held = ReadJoypad(0);
		u16 pressed = held & (held ^ prev);
		prev = held;
		if(pressed & (BTN_START | BTN_B)){
			AS_SfxSelect();
			AstroNet_Stop();
			AS_ConsumePadEdges();
			FadeOut(2,true);
			return;
		}
	}
}

static u8 UzenetConnectScreen(void){
	g_ui_state = UI_NET_CONNECT;
	ResetSprites();
	FillVram(BLACK_TILE+RAM_TILES_COUNT);
	DrawBigString(10,2,as_text_uzenet);
	DrawBigRamLines(2,8,"CONNECTING",14,3);
	DrawBigString(8,22,PSTR("B CANCEL"));
	FadeIn(1,false);

	AstroNet_Start();
	char last_status[45];
	last_status[0] = '\0';
	u16 prev = ReadJoypad(0);

	while(1){
		WaitVsync(1);
		u16 frame_start = GetVsyncCounter();
		AstroNet_Poll();
		u8 spins = 0;
		while(AstroNet_Status() == ASTRO_NET_CONNECTING &&
		      GetVsyncCounter() == frame_start && spins++ < 8){
			AstroNet_Poll();
		}

		const char *st = AstroNet_StatusText();
		if(st && strcmp(st, last_status) != 0){
			strncpy(last_status, st, sizeof(last_status) - 1);
			last_status[sizeof(last_status) - 1] = '\0';
			DrawBigRamLines(2,8,last_status,14,3);
		}

		u16 held = ReadJoypad(0);
		u16 pressed = held & (held ^ prev);
		prev = held;
		if(pressed & (BTN_B | BTN_SELECT)){
			AS_SfxReject();
			AstroNet_Stop();
			AS_ConsumePadEdges();
			FadeOut(2,true);
			return 0;
		}

		u8 ns = AstroNet_Status();
		if(ns == ASTRO_NET_MATCHED){
			AS_SfxReady();
			return 1;
		}
		if(ns == ASTRO_NET_ERROR){
			FadeOut(1,true);
			UzenetErrorScreen();
			return 0;
		}
	}
}

static u8 UzenetPrepareRound(u8 barrier_label, u8 show_matchup){
	g_ui_state = UI_NET_MATCHUP;
	ResetSprites();

	/* Hide VRAM and pause PA7 before loading gameplay music (EX copies PCM
	 * from SD to SPI RAM using ram_tiles as its sector buffer). */
	FadeOut(0,1);
	AstroNet_PauseFlow();
	AS_RestartGameSong();
	AstroNet_ResumeFlow();
	if(AstroNet_Status() == ASTRO_NET_ERROR){
		UzenetErrorScreen();
		return 0;
	}

	FillVram(BLACK_TILE+RAM_TILES_COUNT);
	if(show_matchup){
		DrawBigString(10,2,as_text_uzenet);
		DrawBigString(2,6,PSTR("LEFT"));
		if(AstroNet_LocalSeat() == 0)
			DrawBigString(14,6,as_text_you);
		DrawBigRamLine(2,8,AstroNet_PlayerName(0),14);
		DrawBigString(2,12,PSTR("RIGHT"));
		if(AstroNet_LocalSeat() == 1)
			DrawBigString(14,12,as_text_you);
		DrawBigRamLine(2,14,AstroNet_PlayerName(1),14);
		DrawBigString(9,18,as_text_syncing);
		DrawBigString(2,22,PSTR("SEL START QUIT"));
	}else{
		DrawBigString(6,10,PSTR("NEXT ROUND"));
		DrawBigString(9,14,as_text_syncing);
	}
	FadeIn(1,false);

	if(!AstroNet_EnterBarrier(barrier_label)){
		FadeOut(1,true);
		UzenetErrorScreen();
		return 0;
	}

	while(AstroNet_Status() == ASTRO_NET_BARRIER){
		WaitVsync(1);
		AstroNet_Poll();
		if((ReadJoypad(0) & (BTN_SELECT | BTN_START)) == (BTN_SELECT | BTN_START)){
			AS_StopSong();
			AstroNet_Stop();
			AS_ConsumePadEdges();
			FadeOut(2,true);
			return 0;
		}
		if(AstroNet_Status() == ASTRO_NET_ERROR){
			AS_StopSong();
			FadeOut(1,true);
			UzenetErrorScreen();
			return 0;
		}
	}

	if(AstroNet_Status() != ASTRO_NET_READY){
		AS_StopSong();
		FadeOut(1,true);
		UzenetErrorScreen();
		return 0;
	}

	if(show_matchup){
		DrawBigRamLine(2,18,"  GET READY!  ",14);
		u8 hold = 0;
		while(hold < 60){
			WaitVsync(1);
			if((ReadJoypad(0) & (BTN_SELECT | BTN_START)) == (BTN_SELECT | BTN_START)){
				AS_StopSong();
				AstroNet_Stop();
				AS_ConsumePadEdges();
				FadeOut(2,true);
				return 0;
			}
			u8 p0_pad = 0, p1_pad = 0;
			if(AstroNet_Exchange(0, &p0_pad, &p1_pad))
				hold++;
			if(AstroNet_Status() == ASTRO_NET_ERROR){
				AS_StopSong();
				FadeOut(1,true);
				UzenetErrorScreen();
				return 0;
			}
		}
	}

	FadeOut(1,true);
	return 1;
}

#ifdef ASTROSTACK_AUDIO_DIAGNOSTICS
static void AudioDiagnosticsScreen(void){
	u8 patch = AS_SFX_FIRST;
	u8 volume = 224;

	/* The title-screen entry chord may still be held on the first diagnostic
	 * frame. Wait for release so B cannot immediately exit the screen.
	 */
	while(p[0].padState & (BTN_START | BTN_B))
		WaitVsync(1);

	while(1){
		FillVram(BLACK_TILE+RAM_TILES_COUNT);
		DrawBigString(5,2,PSTR("SOUND TEST"));
		DrawBigString(2,6,PSTR("PATCH"));
		DrawBigChar(18,6,'0' + (patch / 10));
		DrawBigChar(20,6,'0' + (patch % 10));
		DrawBigString(2,10,PSTR("VOLUME"));
		DrawBigChar(18,10,HexGlyph(volume >> 4));
		DrawBigChar(20,10,HexGlyph(volume));
		DrawBigString(2,14,PSTR("SONG"));
		if(g_as_music_id == AS_MUSIC_GAME)
			DrawBigString(18,14,PSTR("G"));
		else
			DrawBigString(18,14,PSTR("T"));
		DrawBigString(2,18,PSTR("LR PATCH"));
		DrawBigString(2,20,PSTR("UD VOLUME"));
		DrawBigString(2,22,PSTR("START PLAY"));
		DrawBigString(2,24,PSTR("Y SONG B BACK"));

		if((p[0].padState & BTN_LEFT) && !(p[0].oldPadState & BTN_LEFT)){
			patch = (patch == AS_SFX_FIRST) ? AS_SFX_LAST : (patch - 1);
		}else if((p[0].padState & BTN_RIGHT) && !(p[0].oldPadState & BTN_RIGHT)){
			patch = (patch == AS_SFX_LAST) ? AS_SFX_FIRST : (patch + 1);
		}
		if((p[0].padState & BTN_UP) && !(p[0].oldPadState & BTN_UP)){
			volume = (volume > 239) ? 255 : (volume + 16);
		}else if((p[0].padState & BTN_DOWN) && !(p[0].oldPadState & BTN_DOWN)){
			volume = (volume < 16) ? 0 : (volume - 16);
		}
		if((p[0].padState & BTN_START) && !(p[0].oldPadState & BTN_START)){
			/* Diagnostics intentionally bypass normal cooldown and priority policy
			 * so every channel-5 patch can be retriggered on demand.
			 */
			AS_ClearPendingFx();
			AS_ClearFxBusy();
			AS_TriggerFxRaw(patch,volume);
		}
		if((p[0].padState & BTN_Y) && !(p[0].oldPadState & BTN_Y)){
			if(g_as_music_id == AS_MUSIC_GAME)
				AS_StartTitleSong();
			else
				AS_StartGameSong();
		}
		if((p[0].padState & BTN_B) && !(p[0].oldPadState & BTN_B)){
			AS_StartTitleSong();
			return;
		}
		WaitVsync(1);
	}
}
#endif

static u8 TitleScreen(){
TITLE_SCREEN_TOP:
	g_ui_state = UI_TITLE;
	g_prng_shuffle_enabled = 1;
	p[0].input_source = INPUT_SOURCE_PAD1;
	p[1].input_source = INPUT_SOURCE_PAD2;
	ResetSprites();
	FillVram(BLACK_TILE+RAM_TILES_COUNT);
	for(u8 y=0;y<10;y++){//TODO JUST ADD OFFSETS TO CONST DATA
		for(u8 x=0;x<22;x++){
			u8 t = pgm_read_byte(&title_map[(y*22)+x+2]);
			t += 163;
			//t += sizeof(rom_tiles)/64;
			SetTile(x+5,y+3,t);
		}
	}
/*	
	for(u8 i=0;i<sizeof(title_star_effect_pos)/2;i+=2){//set up for the ram tile effect
		u8 x = pgm_read_byte(&title_star_effect_pos[i+0]);
		u8 y = pgm_read_byte(&title_star_effect_pos[i+1]);
		u8 off = (y*VRAM_TILES_H)+x;
		vram[off++] = 0;
		vram[off++] = 1;
		off += VRAM_TILES_H-2;
		vram[off++] = 2;
		vram[off++] = 3;
	}
*/
/*
	FillVram(BLACK_TILE+RAM_TILES_COUNT);
	for(u8 i=0;i<sizeof(title_block_coords);i+=2)
		DrawBlock(pgm_read_byte(&title_block_coords[i]),pgm_read_byte(&title_block_coords[i+1]),BLOCK_STAR);
*/
	g_title_cursor = 1;
	u8 stars_x[3] = {2,5,7};
	u8 stars_y[3] = {2,3,6};
	
AS_StartTitleSong();
	/* Cold boot and submenu transitions may deliberately leave video at
	 * FadeOut(0). The title is complete now, so reveal it only after its audio
	 * stream is loaded and VRAM is stable. */
	FadeIn(1,false);

	while(1){
		for(u8 i=0;i<64*3;i++)
			ram_tiles[i] = 0;
		for(u8 i=0;i<3;i++){
			if(stars_x[i])
				stars_x[i]--;
			else
				stars_x[i] = 7;
			if(stars_y[i])
				stars_y[i]--;
			else
				stars_y[i] = 7;
			ram_tiles[(stars_y[i]*8)+stars_x[i]] = 255;
		}
		DrawBigString(10,20,PSTR("SINGLE"));
		DrawBigString(10,22,PSTR("VERSUS"));
		DrawBigString(10,24,as_text_uzenet);
		for(u8 i=20;i<SCREEN_TILES_V;i++){
			SetTile(8,i,BLACK_TILE);
			SetTile(9,i,BLACK_TILE);
		}

		u8 cursor_moved = 0;
		if((p[0].padState & BTN_UP) && !(p[0].oldPadState & BTN_UP)){
			g_title_cursor--;
			cursor_moved = 1;
		}else if((p[0].padState & BTN_DOWN) && !(p[0].oldPadState & BTN_DOWN)){
			g_title_cursor++;
			cursor_moved = 1;
		}
		if(g_title_cursor == 4)
			g_title_cursor = 1;
		else if(g_title_cursor < 1)
			g_title_cursor = 3;
		if(cursor_moved)
			AS_SfxMenuMove();

		DrawBlock(8,18+(g_title_cursor*2),BLOCK_BLUE);
#ifdef ASTROSTACK_AUDIO_DIAGNOSTICS
		/* AUDIO_TEST=1: hold B and press START on the title screen. */
		if((p[0].padState & (BTN_B | BTN_START)) == (BTN_B | BTN_START) &&
		   !(p[0].oldPadState & BTN_START)){
			AudioDiagnosticsScreen();
			goto TITLE_SCREEN_TOP;
		}
#endif
//p[0].padState = BTN_START;
		if((p[0].padState & BTN_START) && !(p[0].oldPadState & BTN_START)){
			/* Enter local versus unconditionally. The gameplay input router reads
			 * physical ports P1 and P2 directly; controller auto-detection is not a
			 * reliable gate in every emulator/adapter configuration. */
			AS_SfxSelect();
			if(g_title_cursor == 1){//single player: choose CPU, then P1 local vs P2 CPU
				FadeOut(2,true);
				u8 d = CpuDifficultyMenu();
				if(d == 255)
					goto TITLE_SCREEN_TOP;
				g_cpu_difficulty = d;
				FadeOut(2,true);
				return GAME_MODE_SINGLE;
			}else if(g_title_cursor == 2){//versus: P1 port controls left, P2 port controls right
				FadeOut(2,true);
				return GAME_MODE_VERSUS;
			}else{//Uzenet online versus
				FadeOut(2,true);
				if(UzenetConnectScreen()){
					AS_ConsumePadEdges();
					return GAME_MODE_UZENET;
				}
				AS_ConsumePadEdges();
				goto TITLE_SCREEN_TOP;
			}
		}
		WaitVsync(1);
	}
}


static u16 AIButtonsForPawn(u8 pawn){
	/* AI slots are not indexed by player number.  In single-player the sole
	 * ai[0] controls pawn 1, so reading ai[pawn] would access a removed second element beyond
	 * the one-entry array and leave the CPU with no usable input.
	 */
	for(u8 i=0; i<MAX_AIS; i++){
		if(ai[i].state && ai[i].pawn == pawn)
			return ai[i].padState;
	}
	return 0;
}


static void VsyncHook(){
	/* Human timing supplies a changing round seed without perturbing the
	 * deterministic per-player sequence once play begins. */
	if(g_prng_shuffle_enabled){
		g_prng_frame_seed = GetPrngNumber(0);
		if(!g_prng_frame_seed)
			g_prng_frame_seed = GetPrngNumber(0xACE1);
	}

	if(!g_net_in_match){
		u16 buttons = 0;
		for(u8 i=0; i<MAX_PLAYERS; i++){

			switch(p[i].input_source){
				case INPUT_SOURCE_PAD2:
					buttons = ReadJoypad(1);
					break;
				case INPUT_SOURCE_CPU:
					buttons = AIButtonsForPawn(i);
					break;
				case INPUT_SOURCE_NET:
					buttons = 0;
					break;
				case INPUT_SOURCE_PAD1:
				default:
					buttons = ReadJoypad(0);
					break;
			}
			p[i].oldPadState = p[i].padState;
			p[i].padState = buttons;
			
			if((buttons & BTN_SL) || (buttons & BTN_Y))
				p[i].padState |= BTN_Y;//this fits within 8 bits, BTN_SL does not
			if((buttons & BTN_SR) || (buttons & BTN_B))
				p[i].padState |= BTN_B;//this fits within 8 bits, BTN_SR does not
		}
	}
	AS_AudioFrameTick();
	
}


#define FIRST_BORDER_TILE 36

static void DrawPauseMenu(u8 selection){
	/* A single centered pause overlay is large enough for the complete
	 * CONTINUE label and is unambiguous in both single-player and versus. */
	DrawFrame(5,6,22,12);
	DrawRectangle(6,7,20,10,BLACK_TILE);
	DrawBigString(10,7,PSTR("PAUSED"));
	DrawBigString(8,11,PSTR("CONTINUE"));
	DrawBigString(12,14,PSTR("QUIT"));
	DrawBlock(6,(selection == SUBSTATE_PAUSE_MENU_CONTINUE) ? 11 : 14,BLOCK_BLUE);
}


static u8 PauseActive(void){
	return p[0].sub_state || p[1].sub_state;
}


static u8 ProcessPauseMenu(void){
	u8 i = p[0].sub_state ? 0 : 1;
	DrawPauseMenu(p[i].sub_state);

	if((p[i].padState & BTN_UP) && !(p[i].oldPadState & BTN_UP)){
		if((--p[i].sub_state) == 0)
			p[i].sub_state = SUBSTATE_PAUSE_MENU_QUIT;
		AS_SfxMenuMove();
	}else if((p[i].padState & BTN_DOWN) && !(p[i].oldPadState & BTN_DOWN)){
		if((++p[i].sub_state) > SUBSTATE_PAUSE_MENU_QUIT)
			p[i].sub_state = SUBSTATE_PAUSE_MENU_CONTINUE;
		AS_SfxMenuMove();
	}else if((p[i].padState & BTN_B) && !(p[i].oldPadState & BTN_B)){
		AS_SfxSelect();
		p[i].sub_state = 0;
		DrawScreen();
	}else if((p[i].padState & BTN_START) && !(p[i].oldPadState & BTN_START)){
		AS_SfxSelect();
		if(p[i].sub_state == SUBSTATE_PAUSE_MENU_CONTINUE){
			p[i].sub_state = 0;
			DrawScreen();
		}else{
			p[i].sub_state = 0;
			return LOGIC_RETURN_TITLE;
		}
	}

	return LOGIC_CONTINUE;
}


static void FillScreenPattern(){//return;
	u8 x = 0;
	u8 y = 0;
	u8 t = 0;
	u8 drew = 0;

	do{
		drew = 0;
		t = (FIRST_BORDER_TILE+8)-1;
		for(u8 i=y; i<y+4; i++){
			for(u8 j=x; j<x+2; j++){
				t++;
				if(j >= SCREEN_TILES_H || i >= SCREEN_TILES_V)
					continue;
				drew = 1;
				SetTile(j,i,t);
			}
		}
		x += 2;
		if(x >= SCREEN_TILES_H){
			x = 0;
			y += 4;
		}
	}while(drew);
}


void DrawRectangle(u8 x, u8 y, u8 w, u8 h, u8 t){
	for(u8 i=y; i<y+h; i++)
		for(u8 j=x; j<x+w; j++)
			SetTile(j,i,t);
}
static void DrawFrame(u8 x, u8 y, u8 w, u8 h){
	w--;h--;
	DrawRectangle(x,y,w,h,FIRST_BORDER_TILE);

	for(u8 i=1; i<w; i++){//draw horizontal lines
		if(x+i >= SCREEN_TILES_H)
			break;

		if(y+0 < SCREEN_TILES_V )
			SetTile(x+i,y+0,FIRST_BORDER_TILE+7);
		if(y+h < SCREEN_TILES_V )
			SetTile(x+i,y+h,FIRST_BORDER_TILE+7);

	}

	for(u8 i=1; i<h; i++){//draw vertical lines
		if(y+i >= SCREEN_TILES_V)
			break;

		if(x+0 < SCREEN_TILES_H )
			SetTile(x+0,y+i,FIRST_BORDER_TILE+5);
		if(x+w < SCREEN_TILES_H )
			SetTile(x+w,y+i,FIRST_BORDER_TILE+6);

	}

	if(x+0 < SCREEN_TILES_H && y+0 < SCREEN_TILES_V)//top left corner
		SetTile(x+0,y+0,FIRST_BORDER_TILE+1);
	if(x+w < SCREEN_TILES_H && y+0 < SCREEN_TILES_V)//top right corner
		SetTile(x+w,y+0,FIRST_BORDER_TILE+2);
	if(x+0 < SCREEN_TILES_H && y+h < SCREEN_TILES_V)//bottom left corner
		SetTile(x+0,y+h,FIRST_BORDER_TILE+3);
	if(x+w < SCREEN_TILES_H && y+h < SCREEN_TILES_V)//bottom right corner
		SetTile(x+w,y+h,FIRST_BORDER_TILE+4);
}


static void DrawClearBlockGrid(u8 x, u8 y, u8 i){
	if(y == 0)
		return;
	//TODO NO NEED FOR BOUNDS CHECK???
	u8 b = p[i].well[(y*WELL_WIDTH)+x];
	x <<= 1;//convert to vram coords
	x += WELL_SCREEN_X(i);//add border offset
	y<<= 1;//convert to vram coords
	if(b & HALFSTEP)
		y++;
	u16 voff = (y*VRAM_TILES_H)+x;
	vram[voff++]	= BLACK_TILE+RAM_TILES_COUNT;
	vram[voff]		= BLACK_TILE+RAM_TILES_COUNT;
	voff += VRAM_TILES_H-1;
	vram[voff++]	= BLACK_TILE+RAM_TILES_COUNT;
	vram[voff]		= BLACK_TILE+RAM_TILES_COUNT;
	
}


static void DrawBlockGrid(u8 x, u8 y, u8 i){
	if(y == 0)
		return;
	//TODO NO NEED FOR BOUNDS CHECK??
	u8 b = p[i].well[(y*WELL_WIDTH)+x];
	x <<= 1;
	x += WELL_SCREEN_X(i);
	y <<= 1;
	if(b & HALFSTEP)
		y++;
	
	b &= 0x0F;//strip flags
	
	u16 voff = (y*VRAM_TILES_H)+x;

	if(b){
		b--;
		u8 toff = (b<<2)+RAM_TILES_COUNT;
		vram[voff++]	= toff++;
		vram[voff]		= toff++;
		voff += VRAM_TILES_H-1;
		vram[voff++]	= toff++;
		vram[voff]		= toff;
	}else{
		vram[voff++]	= BLACK_TILE+RAM_TILES_COUNT;
		vram[voff]		= BLACK_TILE+RAM_TILES_COUNT;
		voff += VRAM_TILES_H-1;
		vram[voff++]	= BLACK_TILE+RAM_TILES_COUNT;
		vram[voff]		= BLACK_TILE+RAM_TILES_COUNT;
	}
}


static void DrawBlock(s8 x, s8 y, u8 b){

	if(b & HALFSTEP)
		y++;

	if(x >= SCREEN_TILES_H || y >= SCREEN_TILES_V || y < 1)
		return;
	u16 voff = (y*VRAM_TILES_H)+x;

//	if(voff < VRAM_TILES_H)//the top and bottom are both inside the top two rows we don't want to draw over
	//	return;
	
	b &= 0x0F;//strip flags
	
	if(b){
		b--;
		u8 toff = (b<<2)+RAM_TILES_COUNT;

		if(voff >= VRAM_TILES_H*2){//don't draw piece preview over the border
			vram[voff++] = toff++;
			vram[voff] = toff++;
			voff += VRAM_TILES_H-1;
		}else{
			toff += 2;
			voff += VRAM_TILES_H;
		}
		vram[voff++] = toff++;
		vram[voff] = toff;
	}else{
		if(voff >= VRAM_TILES_H*2){
			vram[voff++] = BLACK_TILE+RAM_TILES_COUNT;
			vram[voff] = BLACK_TILE+RAM_TILES_COUNT;
			voff += VRAM_TILES_H-1;
		}else
			voff += VRAM_TILES_H;
		
		vram[voff++] = BLACK_TILE+RAM_TILES_COUNT;
		vram[voff] = BLACK_TILE+RAM_TILES_COUNT;
	}
}


u8 ProcessGravity(u8 i){
	u8 moved = 0;
	u8 off;

	for(u8 x=0;x<WELL_WIDTH;x++){
		off = (WELL_SIZE-WELL_WIDTH)+x;//start at the lowest left block
		for(u8 y=WELL_HEIGHT-1;y>0;y--){
			u8 t = p[i].well[off];//what piece is here?
			if(!t){//empty, something above could fall here
				t = p[i].well[(off-WELL_WIDTH)];//what is above?
				if(t){//something!
					moved++;

					DrawClearBlockGrid(x,y-1,i);//blank out the old position
					if(t & HALFSTEP){//was half way there already, put it in the open spot
						p[i].well[off] = (p[i].well[off-WELL_WIDTH]&(0x0F|SCORE));//drop the HALFSTEP, since it is taking a new spot. Keep the score in case it is a falling star(which needs to disappear after)
						p[i].well[off-WELL_WIDTH] = 0;
						DrawBlockGrid(x,y+0,i);//draw it in the new position
						
					}else{//this block still has to go through the half step phase before it enters this location
						p[i].well[off-WELL_WIDTH] |= HALFSTEP;
						DrawBlockGrid(x,y-1,i);//draw it in the new position
					}
				//	break;//only drop 1 block per column, per tick. Looks a little nicer, and makes worst case scenarios cheaper.
				}//else an empty space above an empty space, which doesn't mean there isn't something further up
			}
			off -= WELL_WIDTH;
		}
	}
	return moved;
}


static u16 AS_LfsrStep(u16 state){
	/* Match the Uzebox kernel's 16-bit taps, but keep gameplay streams local.
	 * Kernel GetPrngNumber() is intentionally shared by menus, AI variation and
	 * other systems; using a private state here prevents either well's piece
	 * sequence from being perturbed by unrelated random calls. */
	if(!state)
		state = 0xACE1;
	u16 bit = ((state >> 0) ^ (state >> 2) ^ (state >> 3) ^ (state >> 5)) & 1;
	return (state >> 1) | (bit << 15);
}


static u8 AS_RandomBelow(u16 *state, u8 limit){
	*state = AS_LfsrStep(*state);
	/* Mix both bytes before scaling. The 8x8 multiply is cheaper than modulo
	 * and avoids relying on the LFSR's correlated low two bits. */
	u8 mixed = (u8)(*state ^ (*state >> 8));
	return (u8)(((u16)mixed * limit) >> 8);
}


static u8 NextSpawnBlock(u8 i){
	/* Walk the observed 128-block SNES sequence from a round-randomized phase.
	 * Each well owns an identical position, so its Nth falling block is the same
	 * even when the two players lock pieces at different times. */
	u8 block = pgm_read_byte(&spawn_pile[p[i].spawn_pos]);
	p[i].spawn_pos++;
	if(p[i].spawn_pos >= sizeof(spawn_pile))
		p[i].spawn_pos = 0;
	return block;
}

static void SpawnNewPiece(u8 i){
	p[i].x = 2;
	p[i].y = 0;
	p[i].blocks[0] = p[i].next[0];
	p[i].blocks[1] = p[i].next[1];
	p[i].next[0] = NextSpawnBlock(i);
	p[i].next[1] = NextSpawnBlock(i);
	p[i].r = 0;
	DrawPreview(i);
}


static void PrimeOfflineRoundPieces(void){
	if(g_round_seed_locked || NetplayActive())
		return;

	/* The pre-round seed advances once per video frame while the player is in
	 * menus or on READY. Lock it only when the countdown starts, then prime both
	 * the active pair and preview pair from the same seed for fair versus play. */
	u16 seed = g_prng_frame_seed;
	if(!seed)
		seed = 0xACE1;

	for(u8 i=0; i<MAX_PLAYERS; i++){
		p[i].lfsr = seed;
		p[i].spawn_pos = ((u8)(seed ^ (seed >> 8))) & (sizeof(spawn_pile)-1);
		p[i].blocks[0] = 0;
		p[i].blocks[1] = 0;
		p[i].next[0] = 0;
		p[i].next[1] = 0;
		SpawnNewPiece(i); /* fills preview */
		SpawnNewPiece(i); /* moves preview to active pair and fills next preview */
	}

	g_round_seed_locked = 1;
	g_prng_shuffle_enabled = 0;
}

static u8 ProcessScoring(u8 i){
	p[i].iteration_stars = 0;
	u8 off = WELL_WIDTH;//first row is not visible
	u8 left,right,t;
	u8 leftpos=0,rightpos=0;
	s16 numscores = 0;
	u8 icon_x = 255;
	u8 icon_y = 255;

	//scan horizontally
	for(u8 y=1; y<WELL_HEIGHT; y++){
		left = right = 255;//clear the markers for a new row
		for(u8 x=0; x<WELL_WIDTH; x++){
			t = p[i].well[off++]&0x0F;//drop any flags
			if(t || right != 255){
				if(left == 255){//we must find a left score marker first
					if(t <= BLOCK_BLUE && t >= BLOCK_RED){//it is a score marker
						left = t;//store it
						leftpos = x;
					}
				}else if(right == 255){//once we have a left, we must find a right
					if(t <= BLOCK_BLUE && t >= BLOCK_RED){//it is  not a star or anything else, this can make or break the score
						if(t != left){//we found a different color marker, so everything to the left is not a score. start a new scan from here
							left = t;//store the new left marker for the new search
							leftpos = x;
						}else{
							right = t;
							rightpos = x;
							if(x == WELL_WIDTH-1)//need to short circuit, otherwise this score wont process. Would need redundant code without the goto
								goto SCORING_HORIZONTAL_SHORT_CIRCUIT;
						}
					}
				}else{//we have a left and a right so a score did happen, we just need to see how far it goes(more of the same color on the right or side of well?)
SCORING_HORIZONTAL_SHORT_CIRCUIT:
					if(icon_x == 255){//first score we found? set the position for the particle chain counter
						icon_x = leftpos+1;
						icon_y = y;
					}
					if((x == WELL_WIDTH-1) || (t != right && t <= BLOCK_BLUE)){//the score has ended, found the edge of the well or a different color marker or empty spot
						
						if(t == right)//must have found the well edge, don't leave this one behind(not trivial to understand why this is needed..)
							rightpos = x;

						leftpos += (y*WELL_WIDTH);
						rightpos += (y*WELL_WIDTH);
						
						while(leftpos <= rightpos){
							p[i].well[leftpos++] |= SCORE;//mark everything from the left to rightmost marker(there could be more than 1 right marker, but we store the last found)
							numscores++;
						}
						left = right = 255;//clear the markers so we can score more than once per line
					}else if(t == right){//we found another right marker. the score is NOT over, there might be another matching marker to the right of this
						rightpos = x;
					}
					//else we found a star or something, which neither means the score is over, nor means it isn't
				}
			}else{//empty
				left = right = 255;
			}
		}
	}


	u8 up,down;
	u8 uppos=0,downpos=0;
	off = WELL_WIDTH;
	//scan vertically
	for(u8 x=0; x<WELL_WIDTH; x++){
		up = down = 255;//clear the markers for a new column
		off = WELL_WIDTH+x;
		for(u8 y=1; y<WELL_HEIGHT; y++){
			t = p[i].well[off]&0x0F;//drop any flags
			off += WELL_WIDTH;
			if(t || down != 255){
				if(up == 255){//we must find a top score marker first
					if(t <= BLOCK_BLUE && t >= BLOCK_RED){//it is a score marker
						up = t;//store it
						uppos = y;
					}
				}else if(down == 255){//once we have a top, we must find a bottom
					if(t <= BLOCK_BLUE && t >= BLOCK_RED){//it is  not a star or anything else, this can make or break the score
						if(t != up){//we found a different color marker, so everything to the top is not a score. start a new scan from here
							up = t;//store the new top marker for the new search
							uppos = y;
						}else{
							down = t;
							downpos = y;
							if(y == WELL_HEIGHT-1)//need to short circuit, otherwise this score wont process. Would need redundant code without the goto
								goto SCORING_VERTICAL_SHORT_CIRCUIT;
						}
					}
				}else{//we have an up and a down so a score did happen, we just need to see how far it goes(more of the same color on the bottom or edge of well?)
SCORING_VERTICAL_SHORT_CIRCUIT:
					if(icon_y == 255){//first score we found? set the position for the particle chain counter
						icon_y = uppos+1;
						icon_x = x;
					}
					if((y == WELL_HEIGHT-1) || (t != down && t <= BLOCK_BLUE)){//the score has ended, found the edge of the well or a different color marker or empty spot
						
						if(t == down)//must have found the well edge, don't leave this one behind(not trivial to understand why this is needed..)
							downpos = y;

						//THIS IS THE BROKEN PART??!?
						uppos *= WELL_WIDTH;//uppos += (y*WELL_WIDTH);
						downpos *= WELL_WIDTH;//downpos += (y*WELL_WIDTH);
						uppos += x;
						downpos += x;
						
						while(uppos <= downpos){
							p[i].well[uppos] |= SCORE;//mark everything from the top to bottom marker(there could be more than 1 bottom marker, but we store the last found)
							numscores++;
							uppos += WELL_WIDTH;
						}
						up = down = 255;//clear the markers so we can score more than once per line
					}else if(t == down){//we found another bottom marker. the score is NOT over, there might be another matching marker below this
						downpos = y;
					}
					//else we found a star or something, which neither means the score is over, nor means it isn't
				}
			}else{//empty
				up = down = 255;
			}
		}
	}
	
	
	u8 pt = PARTICLE_STAR;
	if(numscores){//a score happened, throw a particle
		if(true){//p[i].chain > 1){//do the chain counter icon
			pt = p[i].chain;
			
		}//else first score, draw a flying star instead of the chain counter
		icon_x <<= 1;//convert to tile coords
		icon_y <<= 1;//convert to tile coords
		icon_x += WELL_SCREEN_X(i);//add border offset
		icon_x <<= 3;//convert to sprite coords
		icon_y <<= 3;//convert to sprite coords
		AddParticle(icon_x,icon_y,pt,PARTICLE_NORMAL_TIME);
	}
	
	if(numscores){
		for(u8 j=WELL_WIDTH;j<WELL_SIZE;j++)
			if(p[i].well[j] & SCORE)
				p[i].iteration_stars++;
	}
	return numscores;
}


static u8 ClearScoredBlocks(u8 i){
	u8 bombs_found = 0;

	for(u8 j=WELL_WIDTH;j<WELL_SIZE;j++){//first row is invisible
		if((p[i].well[j] & SCORE) && ((p[i].well[j]&0x0F) == BLOCK_BOMB)){
			bombs_found++;
			u8 row = (j / WELL_WIDTH) * WELL_WIDTH;
			for(u8 x=0; x<WELL_WIDTH; x++){
				u8 off = row + x;
				if(p[i].well[off])
					p[i].well[off] |= SCORE;
			}
		}
	}

	if(p[i].iteration_stars){
		p[i].iteration_stars = 0;
		for(u8 j=WELL_WIDTH;j<WELL_SIZE;j++)
			if(p[i].well[j] & SCORE)
				p[i].iteration_stars++;
		p[i].total_stars += p[i].iteration_stars;
	}

	u8 vx = WELL_SCREEN_X(i);
	u8 vy = 2;
	for(u8 j=WELL_WIDTH;j<WELL_SIZE;j++){//first row is invisible
		u8 t = p[i].well[j];
		if(t & SCORE){
			if((t&0x0F) == BLOCK_GARBAGE){//special case, this turns into a star
				p[i].well[j] = BLOCK_STAR;
				DrawBlock(vx,vy,BLOCK_STAR);//draw the star
			}else{
				p[i].well[j] = 0;
				DrawBlock(vx,vy,0);
			}
		}
		vx += 2;
		if(vx >= (WELL_WIDTH<<1)+WELL_SCREEN_X(i)){
			vx = WELL_SCREEN_X(i);
			vy += 2;
		}
	}
	return bombs_found;
}

static u8 NetplayActive(void){
	return (g_game_mode == GAME_MODE_UZENET);
}

static u8 NetplayPackPad(u16 buttons){
	u8 packed = 0;
	if((buttons & BTN_B) || (buttons & BTN_SR))
		packed |= 0x01;
	if((buttons & BTN_Y) || (buttons & BTN_SL))
		packed |= 0x02;
	if(buttons & BTN_A)
		packed |= 0x04;
	if(buttons & BTN_START)
		packed |= 0x08;
	if(buttons & BTN_UP)
		packed |= 0x10;
	if(buttons & BTN_DOWN)
		packed |= 0x20;
	if(buttons & BTN_LEFT)
		packed |= 0x40;
	if(buttons & BTN_RIGHT)
		packed |= 0x80;
	return packed;
}

static u8 NetplayUnpackPad(u8 packed){
	u8 pad = 0;
	if(packed & 0x01)
		pad |= BTN_B;
	if(packed & 0x02)
		pad |= BTN_Y;
	if(packed & 0x08)
		pad |= BTN_START;
	if(packed & 0x10)
		pad |= BTN_UP;
	if(packed & 0x20)
		pad |= BTN_DOWN;
	if(packed & 0x40)
		pad |= BTN_LEFT;
	if(packed & 0x80)
		pad |= BTN_RIGHT;
	return pad;
}

static __attribute__((noinline)) u32 NetHashMix(u32 h, u8 b){
	h ^= (u32)b;
	h = (h << 5) | (h >> 27);
	return h + 0x9E3779B9UL;
}

static __attribute__((noinline)) u32 NetHashBytes(u32 h, const u8 *buf, u8 n){
	while(n--)
		h = NetHashMix(h, *buf++);
	return h;
}

static u32 ComputeNetStateHash(void){
	u32 h = 0x811C9DC5UL;
	h = NetHashMix(h, g_round_wins[0]);
	h = NetHashMix(h, g_round_wins[1]);
	h = NetHashMix(h, g_round_awarded);
	h = NetHashMix(h, g_round_result_visible);
	h = NetHashMix(h, g_match_winner);
	h = NetHashMix(h, g_star_anim_offset);
	for(u8 i=0; i<MAX_PLAYERS; i++){
		/* Hash all deterministic gameplay fields (lfsr..well[]), skipping
		 * per-console input_source/network_state/padState below well[]. */
		h = NetHashBytes(h, (const u8 *)&p[i], (u8)offsetof(player_t, input_source));
	}
	return h;
}

static void QueueIncomingGarbage(u8 i, u16 lines){
	/* Pending pressure is an explicit queue, not a difference between two
	 * cumulative counters. Saturate rather than wrapping during pathological
	 * stress tests or very long matches. */
	if(lines > (u16)(0xFFFF - p[i].garbage_pending))
		p[i].garbage_pending = 0xFFFF;
	else
		p[i].garbage_pending += lines;
}

static void CommitGarbageAttack(u8 i, u16 send){
	if(!send)
		return;

	/* Every attack first cancels pressure already queued against its sender.
	 * Keeping that pressure as an explicit per-player queue prevents cumulative
	 * tx/rx bookkeeping from leaving both meters apparently full forever.
	 * In Uzenet lockstep both consoles simulate both seats identically, so the
	 * residual attack queues directly onto the opponent just like offline play. */
	u16 cancel = (send < p[i].garbage_pending) ? send : p[i].garbage_pending;
	p[i].garbage_pending -= cancel;
	send -= cancel;
	if(!send)
		return;

	p[i].garbage_tx += send;
	QueueIncomingGarbage(!i,send);
}

#define PACKET_AWAIT_TYPE	0
#define PACKET_AWAIT_IPD	1
#define PACKET_GET_LENGTH	2
#define PACKET_READ_PAYLOAD	3
#define PACKET_ERROR		255
void SendPadUpdate(){/*
	//first send our tick, so that the other side can make sure they did not lose data(probably not on the TCP side, but perhaps UART?)
	NetSend_u16(p[0].tick);//send our current tick. we are always player 0 in our own mind, so are they
	//make sure the other side always knows what our LFSR is, to make synchronizing them easy across games.
	UartSend_u16(p[0].lfsr);//the remote side can detect desyncs, if the lfsr does not match what it expected
	
	UartSend_u8(p[0].padState);//this is compressed to 1 byte because we do not use all the buttons in this game

	if(++net_last_sync_spot == WELL_SIZE)//every tick, we send the other side an authorative state about 1 grid space of our well. Over the course of about a second, any desyncs will be fixed.
		net_last_sync_spot = WELL_WIDTH;
	UartSend_u8(p[0].net_last_sync_spot);
	UartSend_u8(p[0].well[net_last_sync_spot);
*/
}
/*
void SendFullSync(){//something bad happened, and the other side is requesting an exact replica of our state before play can continue
	
}

u8 packet_digits[4];
u8 packet_digits_pos = 0;
void RecvUpdate(){
	//this NEEDS TO BE FAST, and also needs to eat every single byte sent to get it out of the UART buffer. This takes priority over everything else, even game logic, otherwise we WILL have poor network play!!
	while(UartUnreadcount() && packet_parsing_state != PACKET_ERROR){//run through all bytes we have received from the ESP8266 and update the state machine
		
		if(packet_parsing_state == PACKET_AWAIT_TYPE){//we are awaiting the start of a message type from the ESP8266. This is either "+IPD=.." or something we can't handle ie. an error
			if(UartReadChar() == '+')//hopefully this is "+IPD..", we will call it an error if it contains anything else(probably a disconnect)
				packet_parsing_state = PACKET_AWAIT_IPD;
			else
				packet_parsing_state = PACKET_ERROR;
			continue;
		}
		
		if(packet_parsing_state == PACKET_AWAIT_IPD){
			char c = UartReadChar();
			if(c != 'I' && c != 'P' && c != 'D' && c != '=')
				packet_parsing_state = PACKET_ERROR;
			else{
				packet_parsing_state = PACKET_GET_LENGTH;
				packet_digits_pos = 0;
			}
			continue;
		}
		
		if(packet_parsing_state == PACKET_GET_LENGTH){
			char c = UartReadChar();
			if(c == ':'){//next byte is our data
				//figure out what length it is
			}else
				packet_digits[packet_digit_pos++] = c-'0';
			continue;
		}
		
		if(packet_parsing_state == PACKET_READ_PAYLOAD){
			continue;
		}
	}
}
*/
static u8 WellContainsScore(const u8 *well){
	/* A score exists when two matching colored markers have only non-color,
	 * non-empty blocks between them. Empty cells break the search and a
	 * different colored marker starts a new search. This mirrors ProcessScoring
	 * without setting SCORE flags or creating particles. */
	for(u8 y=1; y<WELL_HEIGHT; y++){
		u8 marker = 0;
		for(u8 x=0; x<WELL_WIDTH; x++){
			u8 t = well[(y*WELL_WIDTH)+x] & 0x0F;
			if(!t){
				marker = 0;
			}else if(t >= BLOCK_RED && t <= BLOCK_BLUE){
				if(t == marker)
					return 1;
				marker = t;
			}
		}
	}
	for(u8 x=0; x<WELL_WIDTH; x++){
		u8 marker = 0;
		for(u8 y=1; y<WELL_HEIGHT; y++){
			u8 t = well[(y*WELL_WIDTH)+x] & 0x0F;
			if(!t){
				marker = 0;
			}else if(t >= BLOCK_RED && t <= BLOCK_BLUE){
				if(t == marker)
					return 1;
				marker = t;
			}
		}
	}
	return 0;
}

static void AddGarbageLine(u8 i){
	u8 off = WELL_WIDTH;
	u16 rng = p[i].rolling_lfsr;

	for(u8 x=0; x<WELL_WIDTH; x++){//move all blocks up one space
		off = WELL_WIDTH+x;
		for(u8 y=1; y<WELL_HEIGHT-1; y++){
			p[i].well[off] = p[i].well[off+WELL_WIDTH];
			DrawBlockGrid(x,y,i);
			off += WELL_WIDTH;
		}
		/* The old bottom cell is not part of the shifted stack. Clear it before
		 * selecting the replacement row so vertical rejection never consults a
		 * stale value from the previous bottom row. */
		p[i].well[WELL_SIZE-WELL_WIDTH+x] = 0;
	}

	/* Restore the original anti-score rule. For each new bottom block, find the
	 * nearest colored scoring marker anywhere above it and anywhere to its left.
	 * Advance the weighted observed stream until the candidate differs from both.
	 * The previous immediate-left-only test allowed STAR-separated matching
	 * markers and could create large chains without player action. */
	do{
		off = WELL_SIZE-WELL_WIDTH;
		for(u8 x=0; x<WELL_WIDTH; x++){
			u8 first_up = 0xFF;
			u8 first_left = 0xFF;

			for(u8 y=WELL_HEIGHT-2; y>0; y--){
				u8 t = p[i].well[(y*WELL_WIDTH)+x] & 0x0F;
				if(t >= BLOCK_RED && t <= BLOCK_BLUE){
					first_up = t;
					break;
				}
			}

			for(s8 xb=(s8)x-1; xb>=0; xb--){
				u8 t = p[i].well[(WELL_SIZE-WELL_WIDTH)+(u8)xb] & 0x0F;
				if(t >= BLOCK_RED && t <= BLOCK_BLUE){
					first_left = t;
					break;
				}
			}

			u8 r;
			do{
				r = pgm_read_byte(&garbage_pile[AS_RandomBelow(&rng,sizeof(garbage_pile))]);
				/* BLOCK_STAR+1/+2 are animation frames in the renderer, not
				 * distinct logical blocks. Preserve their table weighting only. */
				if(r >= BLOCK_STAR && r < BLOCK_SKULL)
					r = BLOCK_STAR;
			}while(r == first_up || r == first_left);

			p[i].well[off++] = r;
		}
		/* The marker checks above should make this pass on the first attempt.
		 * Keep the full-board check as a faithful final guard: if the generated
		 * line still forms any score, consume forward and generate another. */
	}while(WellContainsScore(p[i].well));

	for(u8 x=0; x<WELL_WIDTH; x++)
		DrawBlockGrid(x,WELL_HEIGHT-1,i);

	p[i].rolling_lfsr = rng;
}


static void ClearRoundStartOverlay(u8 i){
	DrawRectangle(WELL_SCREEN_X(i),3,12,5,BLACK_TILE);
	if(NetplayActive())
		DrawRectangle(WELL_SCREEN_X(i),10,12,2,BLACK_TILE);
}


static void DrawReadyOverlay(u8 i){
	ClearRoundStartOverlay(i);
	DrawBigString(WELL_SCREEN_X(i)+1,3,PSTR("READY"));
}


static u8 ProcessLogic(){
	/* Pause is a global gameplay state. Handle it before either well advances so
	 * gravity, AI input and animations cannot continue behind the overlay. */
	if(PauseActive())
		return ProcessPauseMenu();

	/* Detect either player's START edge before the per-well loop. This avoids a
	 * player-2 pause request arriving after player 1 has already advanced once.
	 * Online Uzenet play does not pause locally; SELECT+START quits cleanly. */
	if(!NetplayActive()){
		for(u8 i=0; i<MAX_PLAYERS; i++){
			u8 state = p[i].state;
			if(state == STATE_DISABLED || state == STATE_AWAIT_READY ||
			   state == STATE_COUNT_DOWN || state == STATE_LOST_GAME ||
			   state == STATE_WON_GAME)
				continue;
			if((p[i].padState & BTN_START) && !(p[i].oldPadState & BTN_START)){
				AS_SfxSelect();
				p[i].sub_state = SUBSTATE_PAUSE_MENU_CONTINUE;
				ResetSprites();
				DrawPauseMenu(p[i].sub_state);
				return LOGIC_CONTINUE;
			}
		}
	}

	//GET INPUT STUFF
	for(u8 i=0; i<MAX_PLAYERS; i++){
		if(p[i].state == STATE_DISABLED)
			continue;
//DrawBigChar(0,0,'A'+p[0].state);
LOGIC_TOP:
		if(p[!i].state == STATE_LOST_GAME){
			//p[i].state = STATE_WON_GAME;
			//p[i].state_count = 0;
		}
		
		if(p[i].state == STATE_AWAIT_READY){
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//p[0].oldPadState = 0;p[0].padState=BTN_START;
			if(!p[i].next[0])
				SpawnNewPiece(i);//this also draws the preview

			DrawReadyOverlay(i);
			if(p[!i].state == STATE_COUNT_DOWN){
				p[i].state = STATE_COUNT_DOWN;
				p[i].state_count = p[!i].state_count;
			}
			if((p[i].padState & BTN_START) && !(p[i].oldPadState & BTN_START)){
				AS_SfxReady();
				PrimeOfflineRoundPieces();
				p[i].state = STATE_COUNT_DOWN;
				p[i].state_count = (30*4)-1;
			}
// Do not synthesize or clear ready input here.
// One player pressing START is enough: the other side joins STATE_COUNT_DOWN above.
		}else if(p[i].state == STATE_COUNT_DOWN){
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

			DrawReadyOverlay(i);
			if(NetplayActive() && i == AstroNet_LocalSeat())
				DrawBigString(WELL_SCREEN_X(i)+3,10,as_text_you);
			if(!p[!i].state || (p[!i].state >= STATE_COUNT_DOWN)){
					
					if(i == 0){
						if(p[i].state_count == ((30*4)-1) || p[i].state_count == ((30*3)-1) || p[i].state_count == ((30*2)-1))
							AS_SfxCountdown();
						else if(p[i].state_count == 30)
							AS_SfxGo();
					}
					if(p[i].state_count > 30)
						DrawBigChar((WELL_SCREEN_X(i)+5),6,'0'+(p[i].state_count/30));
					else
						DrawBigString(WELL_SCREEN_X(i)+4,6,PSTR("GO"));
					if(--p[i].state_count == 0){
						if(g_round_seed_locked){
							/* Active and preview pairs were primed before countdown so
							 * CPU planning and Uzenet lockstep start symmetrically. */
							p[i].piece_count = 1;
							p[i].state = STATE_MOVING;
						}else{
							p[i].state = STATE_SPAWN_BLOCKS;
							SpawnNewPiece(i);
						}
						ClearRoundStartOverlay(i);//blank out the round start text
					}
			}
			
		}else if(p[i].state == STATE_LOST_GAME){
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

			if(p[i].state_count < 4){
				p[i].state_count++;
				continue;
			}
			p[i].state_count = 0;
			u8 loff = WELL_WIDTH+2;
			u8 skullplaced = 0;
			for(u8 y=1;y<WELL_HEIGHT;y++){

				if(p[i].well[loff+0] && p[i].well[loff+0] != BLOCK_SKULL){
					p[i].well[loff+0] = BLOCK_SKULL;
					skullplaced = 1;
					for(u8 j=0; j<6; j++){
						if(j == 3 || j == 4)
							continue;
						p[i].well[(loff-2)+j] = 0;
						DrawBlockGrid((loff+j)%WELL_WIDTH,(loff+0)/WELL_WIDTH,i);
					}
					DrawBlockGrid((loff+0)%WELL_WIDTH,(loff+0)/WELL_WIDTH,i);
				}
				if(p[i].well[loff+1] && p[i].well[loff+1] != BLOCK_SKULL){
					p[i].well[loff+1] = BLOCK_SKULL;
					skullplaced = 1;
					DrawBlockGrid((loff+1)%WELL_WIDTH,(loff+1)/WELL_WIDTH,i);
				}
				if(skullplaced){//only do 1 row per tick
					if(loff == WELL_WIDTH+2){//this is the first tick of the losing animation, call the sound effect
						p[i].state_count = 0;
						AS_StopSong();
						AS_SfxLoss();
					}
					break;
				}
				loff += WELL_WIDTH;
			}
			if(!skullplaced){//losing animation is done
				if(!g_round_result_visible)
					DrawResultText();
				if(RoundRestartRequested()){
					AS_SfxSelect();
					return g_match_winner ? LOGIC_RETURN_TITLE : LOGIC_NEXT_ROUND;
				}
			}
			
		}else if(p[i].state == STATE_WON_GAME){//round or match won
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////			
			/* The losing side owns the skull animation and reveals both result
			 * labels only after that animation has finished. */
			if(g_round_result_visible && RoundRestartRequested()){
				AS_SfxSelect();
				return g_match_winner ? LOGIC_RETURN_TITLE : LOGIC_NEXT_ROUND;
			}

		}else{//active playing states, where the in game menu can be brought up
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

			if(p[i].state == STATE_SPAWN_BLOCKS){//possible transitions to: STATE_LOST_GAME, STATE_MOVING
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
				p[i].piece_count++;
				p[i].garbage_turn = 0;
				if(p[i].well[WELL_WIDTH+2] || p[i].well[WELL_WIDTH+3]){//player loses
					p[i].state = STATE_LOST_GAME;
					p[i].state_count = 0;
					p[!i].state = STATE_WON_GAME;
					p[!i].state_count = 0;
					AwardRound(!i);
				}else{
					SpawnNewPiece(i);
					p[i].state = STATE_MOVING;
				}
				//goto LOGIC_TOP;//this state does not last a whole tick, but it is easier to break it up into more states instead of inline

			}else if(p[i].state == STATE_SCORING){//possible transitions to: STATE_SCORE_FLASHING, STATE_CHAIN_END, STATE_GARBAGE
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

				p[i].state_count = 0;
				if(!ProcessScoring(i)){//no score happened
					if(!p[i].added_chain && p[i].chain >= 2)
						p[i].state = STATE_CHAIN_END;//the end of the player controlled chain, now drop stars until scores stop happening
					else if(p[i].chain >= 2 && p[i].added_chain){
						p[i].state = STATE_ADDED_CHAIN_END;//last star drop didn't score. this state exists only to escape the loop!
							ClearScoredBlocks(i);//eliminate any stars that fell
							CommitGarbageAttack(i,(u16)(p[i].chain - 1));//settle garbage only after the full chain is known
					}else{//no chain
						p[i].state = STATE_GARBAGE;
						p[i].chain = 0;
						p[i].added_chain = 0;
					}
				}else{//a score did happen
					p[i].chain++;
					AS_SfxChain(p[i].chain);
					p[i].state = STATE_SCORE_FLASHING;
				}
		
			}else if(p[i].state == STATE_SCORE_FLASHING){//possible transitions to: STATE_BOMB, STATE_GRAVITY
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

				if(++p[i].state_count < 48){
					if(p[i].state_count&4)
						UndrawScored(i);
					else
						DrawScored(i);
				}else{//done flashing
					u8 bombs_cleared = ClearScoredBlocks(i);
					if(bombs_cleared)
						AS_SfxBomb();

					// Apply gravity to fill in any newly opened spaces.
					if(p[i].added_chain)
						p[i].state = STATE_CHAIN_END;//drop more stars
					else
						p[i].state = STATE_GRAVITY;
					p[i].state_count = 0;
				}
				
			}else if(p[i].state == STATE_GRAVITY){//possible transitions to: STATE_SCORING
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
				
				if(p[i].state_count < 5+3){//slow gravity down a bit
					p[i].state_count++;
					continue;
				}
				if(!ProcessGravity(i)){
					p[i].state = STATE_SCORING;
					p[i].state_count = 0;
				}//else continue processing gravity until nothing falls

			}else if(p[i].state == STATE_MOVING){//possible transitions to: STATE_SET_BLOCKS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

				//p[i].blocks[0] |= BLOCK_RED;
				//first blank out the block from last frame, in case it moves due to rotation or falling(avoid repeating code, same cycles in worst case)
				u8 half_step = p[i].blocks[0] & HALFSTEP;//DrawBlock() always takes into account HALFSTEP(which would draw 1 tile lower), stored in the tile value itself(bitwise). Passing 0(to blank) needs special consideration over the actual block value.
				s8 xo = (p[i].x<<1)+WELL_SCREEN_X(i);
				s8 yo = (p[i].y<<1);
				DrawBlock(xo,yo,0|half_step);//blank out "planet block", taking HALFSTEP of piece into account
				DrawBlock(xo+pgm_read_byte(&orbital_vpos_lookup[(p[i].r<<1)+0]),yo+pgm_read_byte(&orbital_vpos_lookup[(p[i].r<<1)+1]),0|half_step);//blank out "orbital block"

				s8 planet_grid_off = (p[i].y*WELL_WIDTH)+p[i].x;//grid position of the planet piece
				s8 orbital_grid_off = planet_grid_off+pgm_read_byte(&orbital_grid_lookup[(p[i].r)]);//grid position of the piece that orbits/rotates around

				
				if((p[i].padState & (BTN_LEFT|BTN_RIGHT)) && !(p[i].oldPadState & (BTN_LEFT|BTN_RIGHT))){

						if((p[i].padState & BTN_LEFT)){
							if(p[i].x && !p[i].well[planet_grid_off-1] && !p[i].well[orbital_grid_off-1] && ((p[i].r != 3) || (p[i].x > 1))){//would either block move into something, or the edge?
								if(!(p[i].blocks[0] & HALFSTEP) || (!p[i].well[planet_grid_off+WELL_WIDTH-1] && !p[i].well[orbital_grid_off+WELL_WIDTH-1])){//are we halfway between 2 grid spaces vertically? If so are we overlapping the top of a block?
									p[i].x--;//no, then do it
									AS_SfxMove(i);
									planet_grid_off--;
									orbital_grid_off--;
								}
							}
						}else if(p[i].x < WELL_WIDTH-1){//BTN_RIGHT was pushed, would it move into the edge?
							if(!p[i].well[planet_grid_off+1] && !p[i].well[orbital_grid_off+1] && ((p[i].r != 1) || (p[i].x < WELL_WIDTH-2))){//would either block move into something?
								if(!(p[i].blocks[0] & HALFSTEP) || (!p[i].well[planet_grid_off+WELL_WIDTH+1] && !p[i].well[orbital_grid_off+WELL_WIDTH+1])){//are we half way between 2 grid spaces vertically? If so are we overlapping the top of a block?
									p[i].x++;
									AS_SfxMove(i);
									planet_grid_off++;
									orbital_grid_off++;
								}
							}
						}
				}
			
				if((p[i].padState & BTN_DOWN) && p[i].state_count > 1)//fall fast
					p[i].state_count = 1;
				else if((p[i].padState & BTN_UP) && !(p[i].oldPadState & BTN_UP)){//instant drop
					AS_SfxDrop(i);
					p[i].blocks[0] |= HALFSTEP;
					p[i].blocks[1] |= HALFSTEP;
					p[i].blocks[0] ^= HALFSTEP;
					p[i].blocks[1] ^= HALFSTEP;
					s8 planet_grid_off = (p[i].y*WELL_WIDTH)+p[i].x;//grid position of the planet piece
					s8 orbital_grid_off = planet_grid_off+pgm_read_byte(&orbital_grid_lookup[(p[i].r)]);//grid position of the piece that orbits/rotates around
					p[i].well[planet_grid_off] = p[i].blocks[0];
					p[i].well[orbital_grid_off] = p[i].blocks[1];
					p[i].state = STATE_GRAVITY;
					p[i].state_count = 0;
					while(ProcessGravity(i));
					continue;
				}

				u8 rr = 255;
				if((p[i].padState & BTN_Y) && !(p[i].oldPadState & BTN_Y)){//try to rotate left(counterclockwise)
					rr = p[i].r-1;
					if(rr > 3)//roll over
						rr = 3;
				}else if((p[i].padState & BTN_B) && !(p[i].oldPadState & BTN_B)){//try to rotate right(clockwise)
					rr = p[i].r+1;
					if(rr > 3)
						rr = 0;
				}
				
				if(rr != 255){//some rotation was requested, see if it is possible
					//we already know for certain that, in it's unmodified position, both blocks are in free spaces

					s8 pgo = (p[i].y*WELL_WIDTH)+p[i].x;//grid position of the planet piece
					s8 ogo = pgo+pgm_read_byte(&orbital_grid_lookup[rr]);//grid position of the piece that orbits/rotates around
					s8 pgo2;//,ogo2;//position in case of HALFSTEP(where basically the block is overlapping 2 grid spaces vertically)

					if(p[i].blocks[0]&HALFSTEP){
						pgo2 = pgo+WELL_WIDTH;
						//ogo2 = ogo+WELL_WIDTH;
					}else{
						pgo2 = pgo;
						//ogo2 = ogo;
					}

					if(rr == 1 && (p[i].x == WELL_WIDTH-1 || p[i].well[pgo+1] || p[i].well[pgo2+1])){//this rotation would be overlapping the well side, or another block to it's side
						if(!p[i].well[pgo-1] && !p[i].well[ogo-1]){//can do this rotation by moving left?
							pgo--;
							ogo--;
						}else
							rr = 2;
					}
					
					if(rr == 2 && (p[i].y == WELL_HEIGHT-1 || p[i].well[pgo+WELL_WIDTH] || p[i].well[pgo2+WELL_WIDTH])){//this rotation would be overlapping the well bottom, or another block below it
						if(!p[i].well[pgo-WELL_WIDTH] && !p[i].well[ogo+WELL_WIDTH]){//can do this rotation by moving up?
							pgo -= WELL_WIDTH;
							ogo -= WELL_WIDTH;
						}else
							rr = 3;
					
					}
					
					if(rr == 3 && (p[i].x == 0 || p[i].well[pgo-1] || p[i].well[pgo2-1])){//this rotation would be overlapping the side, or another block to the left
						if(!p[i].well[pgo+1] && !p[i].well[ogo+1]){//can do this rotation by moving right?
							pgo++;
							ogo++;
						}else
							rr = 0;//a rotation that should always be possible!
					
					}

					
					if(rr != p[i].r){//we requested a new, and valid rotation. So be it!
						AS_SfxRotate(i);
						p[i].state_count += 2;//add some time...a player can stall the piece indefinitely..if they can keep up a button press rate of 30hz! Their opponent wont mind when they can't!(not good tactics in VS)
						p[i].x = pgo%WELL_WIDTH;//we know both blocks are in bounds
						p[i].y = pgo/WELL_WIDTH;
						p[i].r = rr;
						planet_grid_off = pgo;
						orbital_grid_off = ogo;
					}
				}
				
				
				if(!p[i].state_count){//handle piece dropping
					p[i].state_count = 45;
				
					if(half_step){
						//half_step = 0;
						p[i].blocks[0] ^= HALFSTEP;
						p[i].blocks[1] ^= HALFSTEP;
						p[i].y++;//a half step will always pass, because the check is made before this state that there is a point to move into for each block(planet and orbital)
					}else{
						//we need to make sure there is a place open for the planet and orbital piece before we set the flag. Setting the flag indicates going "half into" a spot, which must be open
						if(((planet_grid_off+WELL_WIDTH) < WELL_SIZE) && ((orbital_grid_off+WELL_WIDTH) < WELL_SIZE) &&//not going outside of well boundaries?
							!p[i].well[planet_grid_off+WELL_WIDTH] && !p[i].well[orbital_grid_off+WELL_WIDTH]){//an open spot below each block?
						
							//half_step = 1;
							p[i].blocks[0] |= HALFSTEP;
							p[i].blocks[1] |= HALFSTEP;
						}else{//at least one of the blocks is not free to move, don't start the move into the position. We must lock the pieces and let gravity takes it's course
							p[i].state = STATE_SET_BLOCKS;

						}
					}

				
				}else
					p[i].state_count--;

				//draw the blocks in the new position
				xo = (p[i].x<<1)+WELL_SCREEN_X(i);//recalculate position in case it changed
				yo = (p[i].y<<1);
				DrawBlock(xo,yo,p[i].blocks[0]);//draw the "planet block"
				DrawBlock(xo+pgm_read_byte(&orbital_vpos_lookup[(p[i].r<<1)+0]),yo+pgm_read_byte(&orbital_vpos_lookup[(p[i].r<<1)+1]),p[i].blocks[1]);//draw the "orbital block"
			
			}else if(p[i].state == STATE_SET_BLOCKS){//possible transitions to: STATE_GRAVITY
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

				s8 planet_grid_off = (p[i].y*WELL_WIDTH)+p[i].x;//grid position of the planet piece
				s8 orbital_grid_off = planet_grid_off+pgm_read_byte(&orbital_grid_lookup[(p[i].r)]);//grid position of the piece that orbits/rotates around
				AS_SfxLock(i);
				p[i].well[planet_grid_off] = p[i].blocks[0];
				p[i].well[orbital_grid_off] = p[i].blocks[1];
				p[i].state = STATE_GRAVITY;
				p[i].state_count = 0;
				goto LOGIC_TOP;//this state does not last a whole tick, but it is easier to break it up into more states instead of inline...

			}else if(p[i].state == STATE_BOMB){//possible transitions to: STATE_GRAVITY
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

				p[i].state = STATE_GRAVITY;
				p[i].state_count = 0;

			}else if(p[i].state == STATE_CHAIN_END){//possible transitions to: STATE_GRAVITY
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

				u8 stars = p[i].chain-1;
				stars = pgm_read_byte(&chain_star_count[stars]);//0,2,4,5,6,12,12,12...

				u8 weights[WELL_WIDTH];
				
				for(u8 x=0;x<WELL_WIDTH;x++){//find the height of each column, where lower columns are more desirable
					weights[x] = WELL_HEIGHT;
					
					for(u8 y=1;y<WELL_HEIGHT;y++){
						if(p[i].well[(y*WELL_WIDTH)+x]){
							weights[x] = y;
							break;
						}
					}
				}
				
				for(u8 s=0;s<stars;s++){
					if(stars >= WELL_WIDTH){
						for(u8 x=0;x<WELL_WIDTH;x++)//the top invisible row is only used if more than 6 stars are dropped
							p[i].well[x+0] = BLOCK_STAR|SCORE;
						stars -= WELL_WIDTH;
						continue;
					}

					u8 max = 2;
					u8 mag = 0;
					
					for(u8 x=0;x<WELL_WIDTH;x++){//scan through and find the lowest column available
						if(weights[x] > mag){
							mag = weights[x];
							max = x;
						}
					}
					weights[max] = 0;//don't use this column again
					p[i].well[max+WELL_WIDTH] = BLOCK_STAR|SCORE;
				}

			//	p[i].well[2] = p[i].well[3] = BLOCK_STAR|SCORE;//set SCORE to make sure it goes away at the end
				p[i].added_chain = 1;//we need to keep track of this, to avoid getting stuck in a loop of STATE_CHAIN_END->STATE_GRAVITY->STATE_SCORING->STATE_CHAIN_END->STATE_GRAVITY...
				//seems to always prefer the lowest stacks first
				p[i].state = STATE_GRAVITY;//pull these stars down, then see if they score
				p[i].state_count = 0;
				
			}else if(p[i].state == STATE_ADDED_CHAIN_END){//TODO IS THIS EVEN NECESSARY???!?!
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
				p[i].chain = 0;//break the cycle!
				p[i].state = STATE_GRAVITY;//TODO IS THIS STATE EVEN NECESSARY????!?
				
			}else if(p[i].state == STATE_GARBAGE){//possible transitions: STATE_SPAWN_BLOCKS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////				
				if(p[i].state_count){
					p[i].state_count--;
					continue;
				}
				if((p[i].piece_count & 1) && !p[i].garbage_turn){//baseline auto-rise (no rx increment)
					AddGarbageLine(i);
					p[i].state_count = 15;
					p[i].garbage_turn++;
				}else if(p[i].garbage_pending){//garbage from enemy
					AddGarbageLine(i);
					p[i].state_count = 15;
					p[i].garbage_pending--;
					p[i].garbage_rx++;//track rows actually raised
					if(++p[i].garbage_turn == MAX_TURN_GARBAGE)
						p[i].state = STATE_SPAWN_BLOCKS;
				}else if(p[i].padState & BTN_A){//manual rise
					AddGarbageLine(i);
					p[i].state_count = 30;
				}else{
					p[i].state = STATE_SPAWN_BLOCKS;
				}	
			}//else if(p[i].state == ...
		}//active playing states, where the in game menu can be brought up
	}//for(u8 i=0;i<MAX_PLAYERS;i++)

	////every tick, we send the other side an authorative state about 1 grid space of our well. Over time(about 1 second), this should allow us to fix desyncs automatically
//	if(++p[0].net_last_sync_spot == WELL_SIZE)
//		p[0].net_last_sync_spot = WELL_WIDTH;
//	UartSend_u8(p[0].net_last_sync_spot);
//	UartSend_u8(p[0].well[p[0].net_last_sync_spot]);
	
	return LOGIC_CONTINUE;
}

	
void ResetGame(){
	/* Uzenet derives a deterministic per-round seed from the Room session seed.
	 * Offline rounds use the frame-shuffled PRNG seed. */
	u16 seed;
	if(g_game_mode == GAME_MODE_UZENET){
		u32 nseed = AstroNet_Seed();
		u16 mix = (u16)(nseed ^ (nseed >> 16));
		u8 r = (u8)(g_round_wins[0] + g_round_wins[1]);
		for(u8 k=0; k<r; k++)
			mix = AS_LfsrStep(mix ^ 0x5B3Cu);
		seed = mix ? mix : 0xACE1;
	}else{
		seed = g_prng_frame_seed ? g_prng_frame_seed : 0xACE1;
	}

	g_star_anim_offset = 0;
	global_frame = 0;
	for(u8 i=0; i<MAX_PARTICLES; i++){
		particles[i].x = 0;
		particles[i].y = 0;
		particles[i].time = 0;
		particles[i].type = 0;
	}

	for(u8 i=0;i<MAX_PLAYERS;i++){
		u8 *t = (u8 *)&p[i];
		for(u16 j=0;j<sizeof(player_t);j++)
			*t++ = 0;

		p[i].x = 2;
		p[i].lfsr = seed;
		p[i].spawn_pos = ((u8)(seed ^ (seed >> 8))) & (sizeof(spawn_pile)-1);
		p[i].rolling_lfsr = seed ^ 0xB400;
		if(!p[i].rolling_lfsr)
			p[i].rolling_lfsr = 0x1D0F;
	}
}


static void ResetAIState(){
	for(u8 i=0;i<MAX_AIS;i++){
		u8 *t = (u8 *)&ai[i];
		for(u16 j=0;j<sizeof(ai_t);j++)
			*t++ = 0;
		ai[i].pawn = 1;
		ai[i].difficulty = g_cpu_difficulty;
	}
}


static u16 PendingGarbageFor(u8 i){
	return p[i].garbage_pending;
}

#define INCOMING_METER_TOP       13
#define INCOMING_METER_BOTTOM    24
#define INCOMING_METER_HEIGHT    (INCOMING_METER_BOTTOM-INCOMING_METER_TOP+1)
#define INCOMING_P1_X            15
#define INCOMING_P2_X            16
#define INCOMING_RAM_TILE_BASE   0
#define INCOMING_RAM_TILE_COUNT  8

static u8 IncomingPatternVariant(u8 x, u8 y){
	return (u8)(((y & 3) << 1) | (x & 1));
}

static u8 IncomingPatternRomTile(u8 x, u8 y){
	return FIRST_BORDER_TILE + 8 + IncomingPatternVariant(x,y);
}

static void BuildIncomingMeterTiles(void){
	/* Build eight gameplay-only RAM tiles by copying the exact repeating center
	 * background and compositing a small garbage-pressure jewel into it. The
	 * marker hugs the appropriate well, so the two center columns still read as
	 * one continuous background rather than as raw block/pip graphics. */
	for(u8 variant=0; variant<INCOMING_RAM_TILE_COUNT; variant++){
		u8 base = FIRST_BORDER_TILE + 8 + variant;
		u16 src = (u16)base << 6;
		u16 dst = (u16)(INCOMING_RAM_TILE_BASE + variant) << 6;
		for(u8 n=0; n<64; n++)
			ram_tiles[dst+n] = pgm_read_byte(&rom_tiles[src+n]);

		/* Odd variants are x=15 beside the left well; even variants are x=16
		 * beside the right well. Mirror the four-pixel jewel toward its owner. */
		u8 x0 = (variant & 1) ? 1 : 3;
		ram_tiles[dst+(2*8)+x0+1] = 0xFF;
		ram_tiles[dst+(3*8)+x0+0] = 0x69;
		ram_tiles[dst+(3*8)+x0+1] = 0xBC;
		ram_tiles[dst+(3*8)+x0+2] = 0xBC;
		ram_tiles[dst+(3*8)+x0+3] = 0x69;
		ram_tiles[dst+(4*8)+x0+0] = 0x69;
		ram_tiles[dst+(4*8)+x0+1] = 0xBC;
		ram_tiles[dst+(4*8)+x0+2] = 0x10;
		ram_tiles[dst+(4*8)+x0+3] = 0x69;
		ram_tiles[dst+(5*8)+x0+1] = 0x69;
		ram_tiles[dst+(5*8)+x0+2] = 0x69;
	}
}

static void DrawIncomingGarbage(void){
	/* One composited jewel equals one queued line. Empty positions restore the
	 * exact repeating background tile instead of drawing black, so meter changes
	 * cannot scar the center artwork or appear visually stuck. */
	for(u8 n=0; n<INCOMING_METER_HEIGHT; n++){
		u8 y = INCOMING_METER_BOTTOM-n;
		for(u8 i=0; i<MAX_PLAYERS; i++){
			u8 x = i ? INCOMING_P2_X : INCOMING_P1_X;
			u16 voff = ((u16)y * VRAM_TILES_H) + x;
			u16 pending = PendingGarbageFor(i);
			if(n < pending){
				/* Flash the top jewel when more rows are queued than the visible
				 * channel can represent. This uses the same composite/background
				 * pair and costs no additional tile variants. */
				if(n == INCOMING_METER_HEIGHT-1 && pending > INCOMING_METER_HEIGHT && (global_frame & 8))
					vram[voff] = RAM_TILES_COUNT + IncomingPatternRomTile(x,y);
				else
					vram[voff] = INCOMING_RAM_TILE_BASE + IncomingPatternVariant(x,y);
			}else
				vram[voff] = RAM_TILES_COUNT + IncomingPatternRomTile(x,y);
		}
	}
}

static void DrawMatchHud(){
	/* Both counters sit over straight top-border segments. The left counter was
	 * shifted away from the corner, and the right counter mirrors it around the
	 * 32-tile screen center. */
	DrawHudDigit(11,0,g_round_wins[0]);
	DrawHudDigit(19,0,g_round_wins[1]);
}




static void DrawGameplayHud(){
	/* Keep the outer frame corners untouched. Incoming attacks use the dedicated
	 * two-tile center channel introduced by the 32-tile layout. */
	DrawMatchHud();
	DrawIncomingGarbage();
}


static void DrawResultText(void){
	/* Each outcome belongs inside its player's well. Six-letter WINNER fits
	 * the 12-tile well exactly; the loser gets a centered two-line TRY AGAIN. */
	u8 winner = (p[0].state == STATE_WON_GAME) ? 0 : 1;
	u8 loser = !winner;
	u8 winner_x = WELL_SCREEN_X(winner);
	u8 loser_x = WELL_SCREEN_X(loser);

	DrawRectangle(WELL_LEFT_X,9,12,6,BLACK_TILE);
	DrawRectangle(WELL_RIGHT_X,9,12,6,BLACK_TILE);
	DrawBigString(winner_x,11,PSTR("WINNER"));
	DrawBigString(loser_x+3,10,PSTR("TRY"));
	DrawBigString(loser_x+1,12,PSTR("AGAIN"));
	g_round_result_visible = 1;
}


static u8 RoundRestartRequested(void){
	/* Accept a held START once the result is visible.  The previous edge-only
	 * test ignored presses made during the loss-sound delay and could leave the
	 * result screen apparently stuck. */
	if(g_game_mode == GAME_MODE_UZENET){
		if(g_net_result_frames < 45)
			return 0;
		if(g_net_result_frames >= 240)
			return 1;
		return ((p[0].padState | p[1].padState) & BTN_START) ? 1 : 0;
	}
	if(p[0].padState & BTN_START)
		return 1;
	if(g_game_mode == GAME_MODE_VERSUS && (p[1].padState & BTN_START))
		return 1;
	return 0;
}


static void AwardRound(u8 winner){
	if(g_round_awarded)
		return;
	g_round_awarded = 1;
	g_round_wins[winner]++;
	if(g_round_wins[winner] >= MATCH_WINS_NEEDED)
		g_match_winner = winner + 1;
	DrawMatchHud();
}


static void StartRound(u8 game_mode){
	g_round_awarded = 0;
	g_round_result_visible = 0;
	g_match_winner = 0;
	g_round_seed_locked = 0;
	g_net_result_frames = 0;
	g_prng_shuffle_enabled = (game_mode != GAME_MODE_UZENET);
	ResetGame();
	ResetAIState();

	p[0].state = STATE_AWAIT_READY;
	p[1].state = STATE_AWAIT_READY;

	if(game_mode == GAME_MODE_SINGLE){
		p[0].network_state = 0;
		p[1].network_state = 1;
		p[0].input_source = INPUT_SOURCE_PAD1;
		p[1].input_source = INPUT_SOURCE_CPU;
		ai[0].pawn = 1;
		ai[0].state = AI_WAIT_ROUND_START;
		ai[0].difficulty = g_cpu_difficulty;
	}else if(game_mode == GAME_MODE_VERSUS){
		p[0].network_state = 0;
		p[1].network_state = 0;
		p[0].input_source = INPUT_SOURCE_PAD1;
		p[1].input_source = INPUT_SOURCE_PAD2;
	}else{
		u8 local_seat = AstroNet_LocalSeat();
		p[0].network_state = (local_seat == 0) ? 0 : 1;
		p[1].network_state = (local_seat == 1) ? 0 : 1;
		p[0].input_source = (local_seat == 0) ? INPUT_SOURCE_PAD1 : INPUT_SOURCE_NET;
		p[1].input_source = (local_seat == 1) ? INPUT_SOURCE_PAD1 : INPUT_SOURCE_NET;
		for(u8 i=0; i<MAX_PLAYERS; i++){
			p[i].blocks[0] = 0;
			p[i].blocks[1] = 0;
			p[i].next[0] = 0;
			p[i].next[1] = 0;
			SpawnNewPiece(i);
			SpawnNewPiece(i);
			p[i].state = STATE_COUNT_DOWN;
			p[i].state_count = (30*4)-1;
		}
		g_round_seed_locked = 1;
	}
}


void AnimateStars(){
//return;
	u8 start = g_star_anim_offset;

	for(u8 i=0; i<MAX_PLAYERS; i++){
		if(p[i].state == STATE_LOST_GAME || p[i].state == STATE_WON_GAME)//TODO just remove start from fields?
			continue;
		u8 vxoff = WELL_SCREEN_X(i);
		g_star_anim_offset = start;
		for(u8 k=0;k<WELL_WIDTH/1;k++){
			u8 t = p[i].well[g_star_anim_offset];
			if(!(t & SCORE) && (t & 0x0F) >= BLOCK_STAR && (t & 0x0F) < BLOCK_SKULL){
				if((++t & 0x0F) == BLOCK_SKULL)//roll over
					t = (BLOCK_STAR|(t & HALFSTEP));
				p[i].well[g_star_anim_offset] = t;
				DrawBlock(vxoff+((g_star_anim_offset%WELL_WIDTH)<<1),0+((g_star_anim_offset/WELL_WIDTH)<<1),t);
			}
			g_star_anim_offset++;
		}
	}

	if(g_star_anim_offset >= WELL_WIDTH*WELL_HEIGHT)
		g_star_anim_offset = 0;
}

/*
void DrawBigSpriteChar(u8 x, u8 y, u8 c){
	u16 moff = c*4;
	SetSprite(x+0,y+0,pgm_read_byte(&big_font_maps[moff++]),0);
	SetSprite(x+8,y+0,pgm_read_byte(&big_font_maps[moff++]),0);
	SetSprite(x+0,y+8,pgm_read_byte(&big_font_maps[moff++]),0);
	SetSprite(x+8,y+8,pgm_read_byte(&big_font_maps[moff++]),0);

}


void DrawSpriteString(u8 x, u8 y, const char *str){
	int i=0;
	char c;

	while(1){
		c=pgm_read_byte(str++);//&(str[i++]));		
		if(c!=0){
			if(c == ' '){
				x += 16;
				continue;
			}
			//c&= 127;//c=((c&127)-32);			
			if(c >= '0' && c <= '9')
				c -= '0';
			else if(c >= 'A' && c <= '^')
				c -= '7';

			DrawBigSpriteChar(x,y,c);
			x += 16;
		}else{
			break;
		}
	}
}


void DrawRamTileMap(u8 x, u8 y, const char *map){
	u8 mapWidth=pgm_read_byte(&(map[0]));
	u8 mapHeight=pgm_read_byte(&(map[1]));
		
	for(u8 dy=0;dy<mapHeight;dy++)
		for(u8 dx=0;dx<mapWidth;dx++)
			vram[((y+dy)*VRAM_TILES_H)+(x+dx)] = pgm_read_byte(&map[(dy*mapWidth)+dx+2]);					

}
*/
#define SCORE_DIGIT_ROM_BASE (NUM_BLOCK_TILES + NUM_GRID_TILES + NUM_BIGFONT_TILES + NUM_TITLE_TILES)

static void DrawHudDigit(u8 x, u8 y, u8 digit){
	if(digit > 9)
		digit = 9;

	/* The top half uses the normal big-font tiles. The lower half uses a
	 * dedicated set composited over the straight well-border tile so the score
	 * no longer punches a black rectangle through the frame. */
	u16 map_off = ((u16)digit) * 4;
	u16 voff = ((u16)y * VRAM_TILES_H) + x;
	vram[voff++] = pgm_read_byte(&big_font_maps[map_off++]);
	vram[voff]   = pgm_read_byte(&big_font_maps[map_off]);

	voff += VRAM_TILES_H - 1;
	u8 map_index = digit << 1;
	vram[voff++] = RAM_TILES_COUNT + SCORE_DIGIT_ROM_BASE +
	                pgm_read_byte(&score_digit_bottom_maps[map_index++]);
	vram[voff]   = RAM_TILES_COUNT + SCORE_DIGIT_ROM_BASE +
	                pgm_read_byte(&score_digit_bottom_maps[map_index]);
}


void DrawBigChar(u8 x, u8 y, u8 c){
	if(c >= '0' && c <= '9')
		c -= '0';
	else if(c >= 'A' && c <= '^')
		c -= '7';
	u16 moff = c*4;
	u16 voff = (y*VRAM_TILES_H)+x;
	
	vram[voff++]	= pgm_read_byte(&big_font_maps[moff++]);
	vram[voff]		= pgm_read_byte(&big_font_maps[moff++]);
	
	voff += VRAM_TILES_H-1;
	vram[voff++]	= pgm_read_byte(&big_font_maps[moff++]);
	vram[voff]		= pgm_read_byte(&big_font_maps[moff]);

}

void DrawBigString(u8 x, u8 y, const char *str){
	while(1){
		char c=pgm_read_byte(str++);//&(str[i++]));		
		if(c!=0){
			if(c == ' '){
				x += 2;
				continue;
			}
			//c&= 127;//c=((c&127)-32);			

			DrawBigChar(x,y,c);
			x += 2;
		}else{
			break;
		}
	}
}

static void DrawBigBlank(u8 x, u8 y){
	if(x + 2 > SCREEN_TILES_H || y + 2 > SCREEN_TILES_V)
		return;
	u16 voff = ((u16)y * VRAM_TILES_H) + x;
	vram[voff++] = BLACK_TILE + RAM_TILES_COUNT;
	vram[voff]   = BLACK_TILE + RAM_TILES_COUNT;
	voff += VRAM_TILES_H - 1;
	vram[voff++] = BLACK_TILE + RAM_TILES_COUNT;
	vram[voff]   = BLACK_TILE + RAM_TILES_COUNT;
}

static void DrawBigAsciiChar(u8 x, u8 y, char c){
	if(x + 2 > SCREEN_TILES_H || y + 2 > SCREEN_TILES_V)
		return;
	if(c >= 'a' && c <= 'z')
		c = (char)(c - 32);
	u8 idx;
	if(c >= '0' && c <= '9')
		idx = (u8)(c - '0');
	else if(c >= 'A' && c <= 'Z')
		idx = (u8)(c - 'A' + 10);
	else if(c == '!')
		idx = 36;
	else if(c == '?')
		idx = 38;
	else{
		DrawBigBlank(x, y);
		return;
	}
	u16 moff = (u16)idx * 4U;
	u16 voff = ((u16)y * VRAM_TILES_H) + x;
	vram[voff++] = pgm_read_byte(&big_font_maps[moff++]);
	vram[voff]   = pgm_read_byte(&big_font_maps[moff++]);
	voff += VRAM_TILES_H - 1;
	vram[voff++] = pgm_read_byte(&big_font_maps[moff++]);
	vram[voff]   = pgm_read_byte(&big_font_maps[moff]);
}

static void DrawBigRamLine(u8 x, u8 y, const char *str, u8 max_chars){
	u8 i = 0;
	while(i < max_chars && str[i] && str[i] != '\n'){
		DrawBigAsciiChar((u8)(x + (i << 1)), y, str[i]);
		i++;
	}
	while(i < max_chars){
		DrawBigBlank((u8)(x + (i << 1)), y);
		i++;
	}
}

static void DrawBigRamLines(u8 x, u8 y, const char *str, u8 max_cols, u8 max_rows){
	u8 row = 0;
	const char *pstr = str;
	while(row < max_rows){
		u8 col = 0;
		while(col < max_cols && *pstr && *pstr != '\n'){
			DrawBigAsciiChar((u8)(x + (col << 1)), (u8)(y + (row << 1)), *pstr++);
			col++;
		}
		while(col < max_cols){
			DrawBigBlank((u8)(x + (col << 1)), (u8)(y + (row << 1)));
			col++;
		}
		if(*pstr == '\n')
			pstr++;
		row++;
	}
}

void DrawWell(u8 i){
	u8 woff = WELL_WIDTH;//first row is invisible
	u8 vxoff = WELL_SCREEN_X(i);
	for(u8 y=2; y<26; y+=2){
		for(u8 x=0; x<WELL_WIDTH; x++){
			u8 t = p[i].well[woff++];
			DrawBlock(vxoff+(x<<1),y,t);
		}
	}
}


void DrawScored(u8 i){
	u8 woff = WELL_WIDTH;//first row is invisible
	u8 voff = (i ? WELL_X_DELTA : 0);
	
	for(u8 y=0+2; y<2+24; y+=2){
		for(u8 x=0+2; x<2+12; x+=2){
			u8 t = p[i].well[woff++];
			if(t & SCORE){
				t = 0|(t&HALFSTEP);
				DrawBlock(x+voff,y,t);
			}
		}
	}
}


void UndrawScored(u8 i){
	u8 woff = WELL_WIDTH;//first row is invisible
	u8 voff = (i ? WELL_X_DELTA : 0);
	
	for(u8 y=0+2; y<2+24; y+=2){
		for(u8 x=0+2; x<2+12; x+=2){
			u8 t = p[i].well[woff++];
			if(!(t & SCORE)){
				continue;
			}
			DrawBlock(x+voff,y,t);
		}
	}
}


void DrawPreview(u8 i){
	u16 voff = (1*VRAM_TILES_H)+PREVIEW_SCREEN_X(i);

	if(!p[i].next[0] || !p[i].next[1]){
		vram[voff++] = FIRST_BORDER_TILE;
		vram[voff++] = FIRST_BORDER_TILE;
		vram[voff++] = FIRST_BORDER_TILE;
		vram[voff] = FIRST_BORDER_TILE;
		return;
	}

	u8 toff = ((p[i].next[0]-1)<<2)+RAM_TILES_COUNT+2;

	vram[voff++] = toff++;
	vram[voff++] = toff;
	
	toff = ((p[i].next[1]-1)<<2)+RAM_TILES_COUNT+2;

	vram[voff++] = toff++;
	vram[voff] = toff;
}


void DrawScreen(){
	FillScreenPattern();
	BuildIncomingMeterTiles();

	/* 32-tile extended Mode 3 gives us equal two-tile outer margins and a
	 * two-tile center channel. Each well frame is now placed symmetrically. */
	DrawFrame(5,0,6,2);
	DrawFrame(WELL_FRAME_LEFT_X,1,14,26);

	DrawFrame(21,0,6,2);
	DrawFrame(WELL_FRAME_RIGHT_X,1,14,26);

	for(u8 i=0; i<4; i++){
		SetTile(PREVIEW_LEFT_X+i,1,FIRST_BORDER_TILE);
		SetTile(PREVIEW_RIGHT_X+i,1,FIRST_BORDER_TILE);
	}

	SetTile(5,1,FIRST_BORDER_TILE+4);
	SetTile(10,1,FIRST_BORDER_TILE+3);
	SetTile(21,1,FIRST_BORDER_TILE+4);
	SetTile(26,1,FIRST_BORDER_TILE+3);

	for(u8 i=0; i<MAX_PLAYERS; i++){
		DrawPreview(i);
		DrawWell(i);
	}
	DrawGameplayHud();
}


#if ASTROSTACK_BUILD_EX
static void AS_DrawD3thLogoFrame(u8 frame){
	const u8 *map;
	const u8 *tiles;

	switch(frame){
		default:
		case 0: map=da_logo_map_f0; tiles=da_logo_data_f0; break;
		case 1: map=da_logo_map_f1; tiles=da_logo_data_f1; break;
		case 2: map=da_logo_map_f2; tiles=da_logo_data_f2; break;
		case 3: map=da_logo_map_f3; tiles=da_logo_data_f3; break;
		case 4: map=da_logo_map_f4; tiles=da_logo_data_f4; break;
		case 5: map=da_logo_map_f5; tiles=da_logo_data_f5; break;
		case 6: map=da_logo_map_f6; tiles=da_logo_data_f6; break;
	}

	/* Tile 0 stays a black RAM tile. Logo tiles are read directly from the
	 * temporary flash tile table, so the 20-tile final frame costs no extra
	 * gameplay SRAM beyond Astrostack's existing 16 RAM tiles. */
	for(u8 i=0; i<64; i++)
		ram_tiles[i]=0;
	SetTileTable((const char *)tiles);
	FillVram(0);

	u8 w=pgm_read_byte(&map[0]);
	u8 h=pgm_read_byte(&map[1]);
	u8 x0=(VRAM_TILES_H-w)/2;
	u8 y0=(SCREEN_TILES_V-h)/2;
	for(u8 y=0; y<h; y++){
		for(u8 x=0; x<w; x++){
			u8 t=pgm_read_byte(&map[2U+(u16)y*w+x]);
			vram[(u16)(y0+y)*VRAM_TILES_H+x0+x]=(u8)(RAM_TILES_COUNT+t);
		}
	}
}

static void AS_D3thIntro(void){
	if(!AstroExAudioReady())
		return;

	ResetSprites();
	AstroExStartIntro();
	for(u8 frame=0; frame<18; frame++){
		u8 f;
		if(frame < 7)
			f=frame;
		else if(frame <= 11)
			f=(u8)(5U+((frame&2U)?0U:1U));
		else
			f=(u8)(17U-frame);

		AS_DrawD3thLogoFrame(f);
		/* The SD loader uses ram_tiles as its 512-byte sector buffer. Keep the
		 * display electrically black until the first valid logo frame replaces
		 * that scratch data, then reveal the animation. */
		if(frame == 0)
			FadeIn(2,false);
		if(frame == 11)
			WaitVsync(100);
		WaitVsync(frame > 8 ? 6 : 10);
	}

	FillVram(0);
	WaitVsync(60);
	AstroExStopMusic();

	/* AstroExLoadMusic() uses ram_tiles as its SD sector buffer. Force video
	 * fully off before changing back to Astrostack's tile table and while the
	 * title stream replaces intro.raw, then reassert black after the copy. */
	FadeOut(0,1);
	SetTileTable(rom_tiles);
	FillVram(BLACK_TILE+RAM_TILES_COUNT);
	AstroExStartTitle();
	FadeOut(0,1);
	AstroExStopMusic();
}
#endif

int main(){
	
	AstroNet_Init();
	SetUserPostVsyncCallback(&VsyncHook);
#if ASTROSTACK_BUILD_EX
	/* Audio initialization reads the DAT directory/resources through ram_tiles.
	 * Hide the framebuffer before and after that scratch-buffer activity so no
	 * partially loaded sector can appear as Mode-3 RAM-tile graphics. */
	FadeOut(0,1);
#endif
	AS_InitAudio();
#if ASTROSTACK_BUILD_EX
	FadeOut(0,1);
#endif
	u16 initial_seed = GetTrueRandomSeed();
	if(!initial_seed)
		initial_seed = 0xACE1;
	g_prng_frame_seed = GetPrngNumber(initial_seed);
	g_prng_shuffle_enabled = 1;
	SetSpritesTileBank(0,sprite_tiles);
	SetTileTable(rom_tiles);
#if ASTROSTACK_BUILD_EX
	AS_D3thIntro();
#endif
	
/*
for(u16 i=0; i<VRAM_SIZE; i++){
	vram[i] = i;
}
while(1);
*/
	
TITLE_TOP:
	{
		g_net_in_match = 0;
		g_ui_state = UI_TITLE;
		g_game_mode = TitleScreen();
		g_as_game_track = 0;
		g_round_wins[0] = 0;
		g_round_wins[1] = 0;

		if(g_game_mode == GAME_MODE_UZENET){
			g_net_round_barrier = 1;
			if(!UzenetPrepareRound(g_net_round_barrier, 1))
				goto TITLE_TOP;
			StartRound(g_game_mode);
			g_net_in_match = 1;
			g_ui_state = UI_GAME;
			DrawScreen();
			FadeIn(1,false);
		}else{
			StartRound(g_game_mode);
			AS_RestartGameSong();
			g_ui_state = UI_GAME;
			DrawScreen();
			FadeIn(1,false);
		}
	}

	while(1){
		if(g_game_mode == GAME_MODE_UZENET){
			WaitVsync(1);
			u16 local_raw = ReadJoypad(0);
			if((local_raw & (BTN_SELECT | BTN_START)) == (BTN_SELECT | BTN_START)){
				g_net_in_match = 0;
				ResetSprites();
				AS_StopSong();
				AstroNet_Stop();
				AS_ConsumePadEdges();
				FadeOut(2,true);
				goto TITLE_TOP;
			}
			u8 p0_pad = 0, p1_pad = 0;
			if(AstroNet_Exchange(NetplayPackPad(local_raw), &p0_pad, &p1_pad)){
				p[0].oldPadState = p[0].padState;
				p[0].padState = NetplayUnpackPad(p0_pad);
				p[1].oldPadState = p[1].padState;
				p[1].padState = NetplayUnpackPad(p1_pad);

				u8 logic_result = ProcessLogic();
				DrawGameplayHud();
				if(g_round_result_visible && g_net_result_frames < 0xFFFFu)
					g_net_result_frames++;

				if(logic_result == LOGIC_RETURN_TITLE){
					g_net_in_match = 0;
					ResetSprites();
					AS_StopSong();
					AstroNet_Stop();
					AS_ConsumePadEdges();
					FadeOut(2,true);
					goto TITLE_TOP;
				}
				if(logic_result == LOGIC_NEXT_ROUND){
					g_net_in_match = 0;
					g_as_game_track ^= 1U;
					g_net_round_barrier++;
					if(!UzenetPrepareRound(g_net_round_barrier, 0))
						goto TITLE_TOP;
					StartRound(g_game_mode);
					g_net_in_match = 1;
					g_ui_state = UI_GAME;
					DrawScreen();
					FadeIn(1,false);
					continue;
				}
				AnimateStars();
				ProcessParticles();
				global_frame++;
				AstroNet_CompleteStep(ComputeNetStateHash());
			}
			if(AstroNet_Status() == ASTRO_NET_ERROR){
				g_net_in_match = 0;
				ResetSprites();
				AS_StopSong();
				FadeOut(1,true);
				UzenetErrorScreen();
				goto TITLE_TOP;
			}
			continue;
		}

		u8 logic_result = ProcessLogic();
		u8 paused = PauseActive();
		if(!paused){
			DrawGameplayHud();
		}
		if(logic_result == LOGIC_RETURN_TITLE)
			goto TITLE_TOP;
		if(logic_result == LOGIC_NEXT_ROUND){
			g_as_game_track ^= 1U;
			StartRound(g_game_mode);
			AS_RestartGameSong();
			DrawScreen();
			continue;
		}
		if(!paused){
			ProcessAI();
			AnimateStars();
			ProcessParticles();
			global_frame++;
		}else{
			/* Freeze and hide particles while paused. Their lifetime and positions
			 * resume unchanged after CONTINUE instead of repeatedly climbing through
			 * the menu and wrapping back to the wells. */
			ResetSprites();
		}
		WaitVsync(1);
	}
}



static void AICompactWell(u8 i){
	u8 *well = ai[i].well;

	/* Stable, single-pass gravity. Each column is compacted from the bottom
	 * upward while row 0 remains untouched/invisible. This produces the same
	 * final board as repeated one-row gravity scans, but visits each visible
	 * cell only once.
	 */
	for(u8 x=0; x<WELL_WIDTH; x++){
		u8 write = ((WELL_HEIGHT-1)*WELL_WIDTH) + x;
		u8 read = write;
		for(u8 rows=WELL_HEIGHT-1; rows; rows--){
			u8 t = well[read];
			if(t){
				well[write] = t;
				if(write != read)
					well[read] = 0;
				write -= WELL_WIDTH;
			}
			read -= WELL_WIDTH;
		}
		while(write >= WELL_WIDTH){
			well[write] = 0;
			write -= WELL_WIDTH;
		}
	}
}

static u8 AIApplyAndSettle(u8 i, u8 useNext, u8 column, u8 rotation){
	/* The orbital offsets are {-WELL_WIDTH,+1,+WELL_WIDTH,-1}; these two
	 * checks are sufficient to prevent horizontal wrap. Spawn row 3 keeps
	 * both vertical orientations inside the scratch well.
	 */
	if((rotation == 1 && column == WELL_WIDTH-1) || (rotation == 3 && column == 0))
		return 0;

	const u8 pawn = ai[i].pawn;
	const u8 base = (3*WELL_WIDTH) + column;
	const u8 orb = (u8)((s16)base + (s8)pgm_read_byte(&orbital_grid_lookup[rotation]));

	if(ai[i].well[base] || ai[i].well[orb])
		return 0;

	ai[i].well[base] = (useNext ? p[pawn].next[0] : p[pawn].blocks[0]) & 0x0F;
	ai[i].well[orb] = (useNext ? p[pawn].next[1] : p[pawn].blocks[1]) & 0x0F;
	AICompactWell(i);
	return 1;
}

static inline u8 AIDangerCount(const u8 *w){
	u8 d = 0;
	w += WELL_WIDTH;
	for(u8 n=AI_DANGER_ROWS*WELL_WIDTH; n; n--)
		d += !!*w++;
	return d;
}

static inline u8 AIDangerCheck(u8 pawn){
	return AIDangerCount(p[pawn].well);
}

static inline u8 AIWellDanger(u8 i){
	return AIDangerCount(ai[i].well);
}

static s16 AIShapeScore(u8 i){
	u8 heights[WELL_WIDTH];
	u8 maxh = 0;
	u8 totalh = 0;
	u8 holes = 0;
	u8 rough = 0;
	u8 top = 0;
	u8 bombs = 0;
	u8 stars = 0;

	for(u8 x=0; x<WELL_WIDTH; x++){
		u8 h = 0;
		u8 seen = 0;
		for(u8 y=1; y<WELL_HEIGHT; y++){
			u8 t = ai[i].well[(y*WELL_WIDTH)+x] & 0x0F;
			if(t){
				if(!seen){
					seen = 1;
					h = WELL_HEIGHT - y;
				}
				if(y <= AI_DANGER_ROWS)
					top += (AI_DANGER_ROWS + 1) - y;
				if(t == BLOCK_BOMB)
					bombs++;
				else if(t == BLOCK_STAR)
					stars++;
			}else if(seen){
				holes++;
			}
		}
		heights[x] = h;
		totalh += h;
		if(h > maxh)
			maxh = h;
	}

	for(u8 x=1; x<WELL_WIDTH; x++){
		rough += (heights[x] > heights[x-1]) ? (heights[x] - heights[x-1]) : (heights[x-1] - heights[x]);
	}

	int32_t score = 0;
	score -= (int32_t)maxh * AI_HEIGHT_WEIGHT;
	score -= (int32_t)totalh * AI_TOTAL_WEIGHT;
	score -= (int32_t)holes * AI_HOLE_WEIGHT;
	score -= (int32_t)rough * AI_BUMP_WEIGHT;
	score -= (int32_t)top * AI_TOP_WEIGHT;
	score += (int32_t)bombs * AI_BOMB_BONUS;
	score += (int32_t)stars * AI_STAR_BONUS;

	return clamp_s16(score);
}

static u8 ai_pick_top(const s16 *score, u8 count, u8 *out_idx, u8 limit){
	for(u8 k=0; k<limit; k++)
		out_idx[k] = 0xFF;

	for(u8 j=0; j<count; j++){
		s16 candidate = score[j];
		if(candidate <= AI_NEG_INF)
			continue;

		for(u8 k=0; k<limit; k++){
			u8 previous = out_idx[k];
			if(previous == 0xFF ||
			   candidate > score[previous] ||
			   (candidate == score[previous] && j < previous)){
				for(s8 m=(s8)limit-1; m>(s8)k; m--)
					out_idx[m] = out_idx[m-1];
				out_idx[k] = j;
				break;
			}
		}
	}

	u8 n = 0;
	while(n < limit && out_idx[n] != 0xFF)
		n++;
	return n;
}

static void AINextMove(u8 i){
	ai[i].state = AI_CALCULATE_MOVE;
	ai[i].iteration = 0;
	ai[i].iteration2 = 0;
	ai[i].iteration3 = 0;
	ai[i].padState &= ~BTN_DOWN;
	ai[i].best_n = 0;

	for(u8 j=0; j<WELL_WIDTH*4; j++)
		ai[i].score[j] = AI_NEG_INF;
}


static void ProcessAI(){
    u8 ai_ticks = AI_TICKS_PER_FRAME;
    if(g_cpu_difficulty == AI_DIFFICULTY_EXPERT){
        /* Use the otherwise quiet countdown to finish an exhaustive opening
         * search, then use a lower steady-state budget during active play. */
        ai_ticks = (p[ai[0].pawn].state == STATE_COUNT_DOWN) ?
                   AI_EXPERT_COUNTDOWN_TICKS : AI_EXPERT_TICKS_PER_FRAME;
    }
    static u8 rr = 0;
    u8 start = rr++ % MAX_AIS;

    for(u8 turn=0; turn<MAX_AIS; turn++){
        u8 i = (start+turn)%MAX_AIS;
        if(!ai[i].state) continue;

        const u8 pawn = ai[i].pawn;
        if(p[pawn].state == STATE_LOST_GAME || p[pawn].state == STATE_WON_GAME) continue;

        if(p[pawn].state == STATE_SPAWN_BLOCKS){
            AINextMove(i);
        }

        // ---------- 1) First-ply search ----------
        if(ai[i].state & AI_CALCULATE_MOVE){
            /* Spend the complete per-frame AI budget. The earlier code consumed
             * only one first-ply candidate even when two, four, or eight ticks
             * were available, making Expert wait unnecessarily before its
             * exhaustive second-ply search could begin. */
            while(ai_ticks && ai[i].iteration < AI_EXPERT_MOVES){
                u8 col = ai[i].iteration >> 2;
                // skip columns that are unreachable (row 1 & 2 must be clear)
                if(!p[pawn].well[WELL_WIDTH+col] && !p[pawn].well[(WELL_WIDTH*2)+col]){
                    ai[i].score[ai[i].iteration] = AISimulateMove(i,ai[i].iteration);
                }else{
                    ai[i].score[ai[i].iteration] = AI_NEG_INF;
                }
                ai[i].iteration++;
                ai_ticks--;
            }

            if(ai[i].iteration >= AI_EXPERT_MOVES){
                ai[i].iteration2 = 0;
                ai[i].iteration3 = 0;

                u8 n = ai_pick_top(ai[i].score, AI_EXPERT_MOVES,
                                   ai[i].best, AI_SECONDARY_MOVES);
                ai[i].best_n = n;

                if(n == 0){
                    // nothing legal/viable, just drop where we are
                    ai[i].target_x        = p[pawn].x;
                    ai[i].target_rotation = p[pawn].r;
                    ai[i].state           = AI_IMPLEMENT_MOVE;
                }else if(ai[i].difficulty < AI_DIFFICULTY_EXPERT){
                    /* Shift every non-expert tier down one quality step:
                     * EASY chooses from the lower half of the retained list,
                     * NORMAL takes the second-best candidate, and HARD takes
                     * the best immediate move. Only EXPERT keeps the exhaustive two-ply search over every legal first placement. */
                    u8 rank = 0;
                    if(ai[i].difficulty == AI_DIFFICULTY_EASY){
                        if(n > 2)
                            rank = 2 + (GetPrngNumber(0) % (n-2));
                        else
                            rank = n-1;
                    }else if(ai[i].difficulty == AI_DIFFICULTY_NORMAL && n > 1){
                        rank = 1;
                    }
                    u8 sel = ai[i].best[rank];
                    ai[i].target_x        = sel / 4;
                    ai[i].target_rotation = sel % 4;
                    ai[i].state           = AI_IMPLEMENT_MOVE;
                }else{
                    ai[i].state = AI_REFINE_MOVE;
                }
            }else if(!ai_ticks){
                continue;
            }
        }

        // ---------- 2) Two-ply Expert refinement ----------
        if(ai[i].state & AI_REFINE_MOVE){
            if(!ai_ticks) continue;

            /* On a normal board, Expert evaluates every legal first placement.
             * In immediate danger it limits refinement to the ranked top eight
             * so it can react quickly. The compact best[] list is retained for
             * danger mode and movement fallback; exhaustive mode indexes the
             * 24 score slots directly and therefore costs no extra SRAM. */
            const u8 danger_limited = (AIDangerCheck(ai[i].pawn) >= AI_DANGER_THR);
            u8 refine_limit = danger_limited ? ai[i].best_n : AI_EXPERT_MOVES;
            if(danger_limited && refine_limit > AI_DANGER_SECONDARY_MOVES)
                refine_limit = AI_DANGER_SECONDARY_MOVES;

            while(ai_ticks && ai[i].iteration2 < refine_limit){
                /* Skip illegal first placements only when beginning a new
                 * exhaustive candidate. Once iteration3 is nonzero, score[m1]
                 * contains the best second-ply value accumulated so far. */
                if(!danger_limited && ai[i].iteration3 == 0){
                    while(ai[i].iteration2 < refine_limit &&
                          ai[i].score[ai[i].iteration2] <= AI_NEG_INF)
                        ai[i].iteration2++;
                    if(ai[i].iteration2 >= refine_limit)
                        break;
                }

                u8 m1 = danger_limited ? ai[i].best[ai[i].iteration2] : ai[i].iteration2;
                u8 m2 = ai[i].iteration3;

                if(ai[i].iteration3 == 0)
                    ai[i].score[m1] = AI_NEG_INF;

                s16 score2 = AIScoreTwoPly(i, m1, m2);
                if(score2 > ai[i].score[m1])
                    ai[i].score[m1] = score2;

                ai[i].iteration3++;
                if(ai[i].iteration3 >= AI_EXPERT_MOVES){
                    ai[i].iteration3 = 0;
                    ai[i].iteration2++;
                }
                ai_ticks--;
            }

            if(refine_limit == 0){
                ai[i].target_x        = p[pawn].x;
                ai[i].target_rotation = p[pawn].r;
                ai[i].state           = AI_IMPLEMENT_MOVE;
            }else if(ai[i].iteration2 >= refine_limit){
                s16 best_score = AI_NEG_INF;
                u8 sel = 0xFF;
                u8 scan_limit = danger_limited ? refine_limit : AI_EXPERT_MOVES;
                for(u8 j=0; j<scan_limit; j++){
                    u8 idx = danger_limited ? ai[i].best[j] : j;
                    s16 candidate = ai[i].score[idx];
                    if(candidate >= best_score){
                        best_score = candidate;
                        sel = idx;
                    }
                }

                if(sel == 0xFF){
                    ai[i].target_x        = p[pawn].x;
                    ai[i].target_rotation = p[pawn].r;
                }else{
                    ai[i].target_x        = sel / 4;
                    ai[i].target_rotation = sel % 4;
                }
                ai[i].state = AI_IMPLEMENT_MOVE;
            }
        }

        // ---------- 3) Implement target (rotate/translate/drop) ----------
if(ai[i].state & AI_IMPLEMENT_MOVE){
    ai[i].padState = 0;

    if(ai[i].wait){
        ai[i].wait--;
    }else{
        const u8 step_delay = pgm_read_byte(&AI_STEP_DELAY[ai[i].difficulty]);
        u8 acted = 0;

        // 1) MOVE first
        if(p[pawn].x != ai[i].target_x && !acted){
            const s8 dx = (ai[i].target_x < p[pawn].x) ? -1 : +1;

            // positions now
            s16 pgo = (s16)p[pawn].y * WELL_WIDTH + p[pawn].x;
            s16 ogo = pgo + (s8)pgm_read_byte(&orbital_grid_lookup[p[pawn].r]);
            const u8 half = !!((p[pawn].blocks[0] | p[pawn].blocks[1]) & HALFSTEP);

            // neighbours at current row (top half)
            s16 p_top = pgo + dx;
            s16 o_top = ogo + dx;

            u8 ok = 1;
            if (p_top < 0 || o_top < 0 ||
                p_top >= (s16)WELL_SIZE || o_top >= (s16)WELL_SIZE ||
                (p_top/WELL_WIDTH)!=(pgo/WELL_WIDTH) ||
                (o_top/WELL_WIDTH)!=(ogo/WELL_WIDTH) ||
                p[pawn].well[p_top] || p[pawn].well[o_top]) {
                ok = 0;
            } else if (half) {
                s16 p_bot = p_top + WELL_WIDTH;
                s16 o_bot = o_top + WELL_WIDTH;
                if (p_bot >= (s16)WELL_SIZE || o_bot >= (s16)WELL_SIZE ||
                    p[pawn].well[p_bot] || p[pawn].well[o_bot]) ok = 0;
            }

            if(ok){
                ai[i].padState |= (dx < 0 ? BTN_LEFT : BTN_RIGHT);
                ai[i].wait = step_delay;
                acted = 1;
            }else{
                // blacklist this target & pick next best; if none, drop here
                const u8 cur = (ai[i].target_x*4)+ai[i].target_rotation;
                ai[i].score[cur] = AI_NEG_INF;

                s16 best = AI_NEG_INF; u8 sel = 0xFF;
                for(u8 j=0;j<ai[i].best_n;j++){
                    u8 idx = ai[i].best[j];
                    s16 s  = ai[i].score[idx];
                    if(s > best){ best = s; sel = idx; }
                }
                if(sel != 0xFF){
                    ai[i].target_x        = sel/4;
                    ai[i].target_rotation = sel%4;
                    ai[i].wait = step_delay; // small pause before trying new plan
                    acted = 1;
                }else{
                    ai[i].state    = AI_WAIT_NEXT_MOVE; // no path: just drop
                    ai[i].padState = 0;
                    acted = 1;
                }
            }
        }

        // 2) ROTATE next
        if(!acted && p[pawn].r != ai[i].target_rotation){
            if(ai[i].target_rotation == 0 && p[pawn].r == 3)
                ai[i].padState |= BTN_SR;
            else if(ai[i].target_rotation < p[pawn].r)
                ai[i].padState |= BTN_Y;
            else
                ai[i].padState |= BTN_B;

            ai[i].wait = step_delay;
            acted = 1;
        }

        // 3) Aligned: ask to drop on next state
        if(!acted && p[pawn].x == ai[i].target_x && p[pawn].r == ai[i].target_rotation){
            ai[i].state = AI_WAIT_NEXT_MOVE; // your existing BTN_UP logic will fire
            ai[i].wait  = step_delay;
        }
    }
}
        // ---------- 4) Wait states ----------
        if(ai[i].state & AI_WAIT_NEXT_MOVE){
            if(ai[i].padState) ai[i].padState = 0;
            else               ai[i].padState = BTN_UP; // instant drop
        }else if(ai[i].state & AI_WAIT_ROUND_START){
            /* The piece already exists during the countdown.  Begin planning
             * there so the CPU has a target ready at GO instead of appearing
             * idle for several seconds after play starts.
             */
            if(p[pawn].state != STATE_AWAIT_READY)
                AINextMove(i);
        }
    }
}

static void AIBufferWell(u8 i){
	const u8 *src = p[ai[i].pawn].well;
	u8 *dst = ai[i].well;
	for(u8 n=WELL_SIZE; n; n--)
		*dst++ = *src++ & 0x0F; // drop SCORE/HALFSTEP/etc
}

static void AIAddChainStars(u8 i, u8 chain){
	u8 stars = chain - 1;
	if(stars >= sizeof(chain_star_count))
		stars = sizeof(chain_star_count) - 1;
	stars = pgm_read_byte(&chain_star_count[stars]);

	u8 weights[WELL_WIDTH];
	for(u8 x=0; x<WELL_WIDTH; x++){
		weights[x] = WELL_HEIGHT;
		for(u8 y=1; y<WELL_HEIGHT; y++){
			if(ai[i].well[(y*WELL_WIDTH)+x]){
				weights[x] = y;
				break;
			}
		}
	}

	for(u8 s=0; s<stars; s++){
		if(stars >= WELL_WIDTH){
			for(u8 x=0; x<WELL_WIDTH; x++)
				ai[i].well[x] = BLOCK_STAR|SCORE;
			stars -= WELL_WIDTH;
			continue;
		}

		u8 max = 2;
		u8 mag = 0;
		for(u8 x=0; x<WELL_WIDTH; x++){
			if(weights[x] > mag){
				mag = weights[x];
				max = x;
			}
		}
		weights[max] = 0;
		ai[i].well[max+WELL_WIDTH] = BLOCK_STAR|SCORE;
	}
}

s16 AISimulateScoring(u8 i){
	

	u8 numscores = 0;
	u8 chain = 0;
	u8 didstars = 0;
	u8 firstpass = 0;

AI_SCORING_TOP:
	if(!firstpass){
		firstpass = 1;
		goto AI_SCORING_GRAVITY;//pull the blocks we just placed, down
	}
	u8 off = WELL_WIDTH;//first row is not visible
	u8 left,right,t;
	u8 leftpos=0,rightpos=0;
	u8 iterationscores = 0;

	//scan horizontally
	for(u8 y=1;y<WELL_HEIGHT;y++){
		left = right = 255;//clear the markers for a new row
		for(u8 x=0;x<WELL_WIDTH;x++){
			t = ai[i].well[off++]&0x0F;//drop flags from a previous step(IS THIS NECESSARY, SHOULDN'T EACH WELL FILLL DO THIS ALREADY?)
			if(t || right != 255){
				if(left == 255){//we must find a left score marker first
					if(t <= BLOCK_BLUE && t >= BLOCK_RED){//it is a score marker
						left = t;//store it
						leftpos = x;
					}
				}else if(right == 255){//once we have a left, we must find a right
					if(t <= BLOCK_BLUE && t >= BLOCK_RED){//it is  not a star or anything else, this can make or break the score
						if(t != left){//we found a different color marker, so everything to the left is not a score. start a new scan from here
							left = t;//store the new left marker for the new search
							leftpos = x;
						}else{
							right = t;
							rightpos = x;
							if(x == WELL_WIDTH-1)//need to short circuit, otherwise this score wont process. Would need redundant code without the goto
								goto AI_SCORING_HORIZONTAL_SHORT_CIRCUIT;
						}
					}
				}else{//we have a left and a right so a score did happen, we just need to see how far it goes(more of the same color on the right or side of well?)
AI_SCORING_HORIZONTAL_SHORT_CIRCUIT:

					if((x == WELL_WIDTH-1) || (t != right && t <= BLOCK_BLUE)){//the score has ended, found the edge of the well or a different color marker or empty spot
						
						if(t == right)//must have found the well edge, don't leave this one behind(not trivial to understand why this is needed..)
							rightpos = x;

						leftpos += (y*WELL_WIDTH);
						rightpos += (y*WELL_WIDTH);
						
						while(leftpos <= rightpos){
							ai[i].well[leftpos++] |= SCORE;//mark everything from the left to rightmost marker(there could be more than 1 right marker, but we store the last found)
						}
						left = right = 255;//clear the markers so we can score more than once per line
					}else if(t == right){//we found another right marker. the score is NOT over, there might be another matching marker to the right of this
						rightpos = x;
					}
					//else we found a star or something, which neither means the score is over, nor means it isn't
				}
			}else{//empty
				left = right = 255;
			}
		}
	}


	u8 up,down;
	u8 uppos=0,downpos=0;
	//scan vertically
	for(u8 x=0;x<WELL_WIDTH;x++){
		up = down = 255;//clear the markers for a new column
		off = WELL_WIDTH+x;
		for(u8 y=1;y<WELL_HEIGHT;y++){
			t = ai[i].well[off]&0x0F;//flags are dropped during copy???
			off += WELL_WIDTH;
			if(t || down != 255){
				if(up == 255){//we must find a top score marker first
					if(t <= BLOCK_BLUE && t >= BLOCK_RED){//it is a score marker
						up = t;//store it
						uppos = y;
					}
				}else if(down == 255){//once we have a top, we must find a bottom
					if(t <= BLOCK_BLUE && t >= BLOCK_RED){//it is  not a star or anything else, this can make or break the score
						if(t != up){//we found a different color marker, so everything to the top is not a score. start a new scan from here
							up = t;//store the new top marker for the new search
							uppos = y;
						}else{
							down = t;
							downpos = y;
							if(y == WELL_HEIGHT-1)//need to short circuit, otherwise this score wont process. Would need redundant code without the goto
								goto AI_SCORING_VERTICAL_SHORT_CIRCUIT;
						}
					}
				}else{//we have an up and a down so a score did happen, we just need to see how far it goes(more of the same color on the bottom or edge of well?)
AI_SCORING_VERTICAL_SHORT_CIRCUIT:

					if((y == WELL_HEIGHT-1) || (t != down && t <= BLOCK_BLUE)){//the score has ended, found the edge of the well or a different color marker or empty spot
						
						if(t == down)//must have found the well edge, don't leave this one behind(not trivial to understand why this is needed..)
							downpos = y;

						uppos *= WELL_WIDTH;//uppos += (y*WELL_WIDTH);
						downpos *= WELL_WIDTH;//downpos += (y*WELL_WIDTH);
						uppos += x;
						downpos += x;
						
						while(uppos <= downpos){
							ai[i].well[uppos] |= SCORE;//mark everything from the top to bottom marker(there could be more than 1 bottom marker, but we store the last found)
							uppos += WELL_WIDTH;
						}
						up = down = 255;//clear the markers so we can score more than once per line
					}else if(t == down){//we found another bottom marker. the score is NOT over, there might be another matching marker below this
						downpos = y;
					}
					//else we found a star or something, which neither means the score is over, nor means it isn't
				}
			}else{//empty
				up = down = 255;
			}
		}
	}
	
	

	for(off=WELL_WIDTH; off<WELL_SIZE; off++){//scored bombs clear their full row
		if((ai[i].well[off] & SCORE) && ((ai[i].well[off] & 0x0F) == BLOCK_BOMB)){
			u8 row = (off / WELL_WIDTH) * WELL_WIDTH;
			for(u8 x=0; x<WELL_WIDTH; x++){
				u8 boff = row + x;
				if(ai[i].well[boff])
					ai[i].well[boff] |= SCORE;
			}
		}
	}

	off = WELL_WIDTH;
	while(off < WELL_SIZE){//clear out scored blocks
		if(ai[i].well[off] & SCORE){
			if((ai[i].well[off] & 0x0F) == BLOCK_GARBAGE)
				ai[i].well[off] = BLOCK_STAR;
			else
				ai[i].well[off] = 0;
			iterationscores++;
		}
		off++;
	}
	if(!iterationscores){//no score this time through
		if(chain > 1){//could stars drop?
			if(didstars){//already dropped stars, and there was no score.
				for(off=0; off<WELL_SIZE; off++){//remove temporary chain stars that failed to score
					if(ai[i].well[off] & SCORE)
						ai[i].well[off] = 0;
				}
				return numscores;
			}else{//need to drop stars and see if they score
				didstars = 1;
				AIAddChainStars(i,chain);
			}
		}else//no score, no stars, done.
			return numscores;
	}else{
		chain++;
		numscores += (u16)iterationscores * (u16)chain;
	}
	
AI_SCORING_GRAVITY:
	AICompactWell(i);
	goto AI_SCORING_TOP;//go back through it all until a score fails to happen
}

static inline s16 clamp_s16(int32_t x){
	if(x < AI_NEG_INF)
		return AI_NEG_INF;
	if(x > AI_MAX_SCORE)
		return AI_MAX_SCORE;
	return (s16)x;
}

static void AIRemoveLivePairFromBuffer(u8 i){
	/* p[pawn].well contains the currently falling pair. Hypothetical searches
	 * must remove it before placing that same pair at a candidate destination,
	 * otherwise the two-ply evaluator scores a duplicated current piece. */
	const u8 pawn = ai[i].pawn;
	s16 planet = (s16)p[pawn].y * WELL_WIDTH + p[pawn].x;
	s16 orbital = planet + (s8)pgm_read_byte(&orbital_grid_lookup[p[pawn].r]);
	if((u16)planet < WELL_SIZE)
		ai[i].well[planet] = 0;
	if((u16)orbital < WELL_SIZE)
		ai[i].well[orbital] = 0;
}


static s16 AISimulateMove(u8 i, u8 m) {
	const u8 rotation = m & 3;
	const u8 column = m >> 2;

	AIBufferWell(i);

	AIRemoveLivePairFromBuffer(i);

	if(!AIApplyAndSettle(i, 0, column, rotation))
		return AI_NEG_INF;

	s16 clears = AISimulateScoring(i);
	int32_t score = (int32_t)clears * AI_SCORE_WEIGHT;
	score += AIShapeScore(i);

	const u8 danger = AIWellDanger(i);
	if(danger >= AI_DANGER_THR){
		if(clears > 0)
			score += AI_DANGER_BONUS;
		else
			score -= AI_DANGER_PENALTY;
	}

	return clamp_s16(score);
}

static s16 AIScoreTwoPly(u8 i, u8 m1, u8 m2){
	// m1/m2 are 0..(WELL_WIDTH*4-1) => (col,rot)
	u8 col1 = m1/4, rot1 = m1%4;
	u8 col2 = m2/4, rot2 = m2%4;

	// start from live board, excluding the already drawn falling pair
	AIBufferWell(i);
	AIRemoveLivePairFromBuffer(i);

	// place current piece at (col1,rot1), settle & score
	if(!AIApplyAndSettle(i, 0, col1, rot1))
		return AI_NEG_INF;
	s16 clears1 = AISimulateScoring(i);
	int32_t score = (int32_t)clears1 * AI_SCORE_WEIGHT;

	const u8 danger1 = AIWellDanger(i);
	if(danger1 >= AI_DANGER_THR){
		if(clears1 > 0)
			score += AI_DANGER_BONUS;
		else
			score -= AI_DANGER_PENALTY;
	}

	// place next piece at (col2,rot2), settle & score
	if(!AIApplyAndSettle(i, 1, col2, rot2))
		return AI_NEG_INF;
	s16 clears2 = AISimulateScoring(i);
	score += (int32_t)clears2 * AI_SCORE_WEIGHT;
	score += AIShapeScore(i);

	const u8 danger2 = AIWellDanger(i);
	if(danger2 >= AI_DANGER_THR){
		if((clears1 + clears2) > 0)
			score += AI_DANGER_BONUS;
		else
			score -= AI_DANGER_PENALTY;
	}

	return clamp_s16(score);
}
