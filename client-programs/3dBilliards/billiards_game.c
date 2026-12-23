#include <uzebox.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "billiards_config.h"
#include "uze_billiards.h"
#include "pool_table.h"
#include "pool_math_tables.h"
#include "pool_render_hooks.h"
#include "pool_audio.h"
#include "pool_ball_frames.h"
#include "pool_ball_palette.h"
#include "pool_ball_atlas.h"
#include "pool_net.h"
#include "pool_clock.h"
#include "pool_input.h"

#ifndef BTN_Y
#define BTN_Y		BTN_A
#endif

#define FPS		60
#define ENGLISH_MAX	120
#define ENGLISH_STEP	4
#define ENGLISH_HUD_X	(SCR_W_PX-24)
#define ENGLISH_HUD_Y	8
#define ELEVATION_MAX_DEG	60
#define ELEVATION_STEP_DEG	5
#define JUMP_MIN_ELEV_DEG	15
#define MISCUE_RADIUS		106
#define MISCUE_MIN_POWER	72
#define SCOOP_MIN_ELEV_DEG	20
#define SCOOP_EY_LIMIT		(-52)
#define PUSH_MIN_POWER		18
#define PUSH_GAP_Q8		(1<<6)  /* quarter pixel */
#define PUSH_SOFT_GAP_Q8	(1<<7)  /* half pixel */
#define PUSH_ELEV_RELIEF_DEG	30
#define CPU_THINK_FRAMES	36
#define CPU_MIN_POWER		54
#define CPU_MAX_POWER		205
#define CPU_BANK_SCORE_PENALTY	180
#define CPU_COMBO_SCORE_PENALTY	220
#define SHOT_ANIM_CONTACT_FRAME	6
#define SHOT_ANIM_END_FRAME	7
#define AIM_REPEAT_DELAY	12
#define AIM_REPEAT_INTERVAL	4
#define TITLE_PLAY_COUNT (POOL_UZENET || POOL_CPU_PLAYER ? 3 : 2)
#define TITLE_PRACTICE (TITLE_PLAY_COUNT-1)
#define TITLE_RACE TITLE_PLAY_COUNT
#define TITLE_INSTRUCTIONS (TITLE_PLAY_COUNT+1)
#define TITLE_COUNT (TITLE_PLAY_COUNT+2)
#define INSTRUCTION_PAGES 6

#ifndef POOL_DRAW_CUE_STICK
#define POOL_DRAW_CUE_STICK 1
#endif

#define CPU_PLAN_SAFETY	0
#define CPU_PLAN_DIRECT	1
#define CPU_PLAN_BANK		2
#define CPU_PLAN_COMBO		3

#ifndef POOL_CPU_PLAYER
#define POOL_CPU_PLAYER 0
#endif

#ifndef POOL_CPU_BANK_SHOTS
#define POOL_CPU_BANK_SHOTS 1
#endif

#ifndef POOL_CPU_COMBO_SHOTS
#define POOL_CPU_COMBO_SHOTS 0
#endif

#define SHOT_EVENT_MISCUE	0x01
#define SHOT_EVENT_SCOOP	0x02
#define SHOT_EVENT_PUSH		0x04

typedef enum {
	GS_MENU=0,
	GS_HELP,
	GS_PAUSED,
	GS_PLACE_CUE,
	GS_AIM,
	GS_ENGLISH,
	GS_ELEVATION,
	GS_CALL_POCKET,
	GS_CPU_THINK,
	GS_SHOT_ANIM,
	GS_PHYSICS,
	GS_TURN_END,
	GS_BREAK_OPTION,
	GS_GAME_OVER,
	GS_NET_WAIT,
	GS_PRACTICE_EDIT,
	GS_PRACTICE_REVIEW,
	GS_PRACTICE_OPTIONS
} GameState;

typedef enum {
	GRP_UNKNOWN=0,
	GRP_SOLIDS=1,
	GRP_STRIPES=2
} Group;

typedef enum {
	PLACE_ANY=0,
	PLACE_KITCHEN=1
} PlaceMode;

typedef enum {
	BREAK_OPTION_NONE=0,
	BREAK_OPTION_ILLEGAL,
	BREAK_OPTION_EIGHT,
	BREAK_OPTION_EIGHT_SCRATCH,
	BREAK_OPTION_EIGHT_FOUL
} BreakOption;

typedef enum {
	FOUL_NONE=0,
	FOUL_SCRATCH,
	FOUL_NO_HIT,
	FOUL_WRONG_FIRST,
	FOUL_NO_RAIL,
	FOUL_ILLEGAL_BREAK,
	FOUL_EIGHT_EARLY,
	FOUL_EIGHT_WRONG_POCKET,
	FOUL_SCOOP,
	FOUL_PUSH,
	FOUL_OFF_TABLE,
	FOUL_EIGHT_OFF_TABLE
} FoulReason;

typedef struct {
	u8 player;
	Group group[2];
	u8 break_done;
	u8 cue_ball_idx;
	u16 angle_deg;
	u8 power;
	s8 ex,ey;
	u8 elevation_deg;
	u8 called_pocket;
	u8 turn_hit_any;
	u8 turn_pocket_any;
	u8 ball_in_hand;
	PlaceMode place_mode;
} Match;

static BilliardsParams gP={
	.dt=(fix)((1L<<16)/POOL_PHYSICS_HZ),
	.g=FX_FROM_INT(420),
	.mu_slide=(FX_ONE>>2),
	.mu_roll=(FX_ONE>>7),
	.e_ball=FX_ONE-(FX_ONE>>6),
	.e_rail=FX_ONE-(FX_ONE>>4),
	/* Masse curvature coefficient. Applied only during a short, high-elevation
	 * side-spin envelope; ordinary rolling does not receive this acceleration. */
	.magnus_k=FX_FROM_INT(2)
};

#if !POOL_ROM_ONLY_BALL_RENDERER
static StripeTemplate gTpl;
static Pocket gPk[6];
#endif
static Ball gBall[MAX_BALLS];
static Match gM;
static u8 gState=GS_MENU;
static u16 gPhysicsTicks;
static volatile u16 gPhysicsFirstVideo,gPhysicsLastVideo,gPhysicsWorstLag;
static u8 gResumeState=GS_AIM;
static u16 gPrevJoy=0;
static u8 gAimRepeat;
static u8 gFineQuarter;
#if POOL_SPI_BITMAP
#define PRACTICE_ACTIVE 1
#define PRACTICE_SAVED 2
#define PRACTICE_SELECTED 4
static u8 gPractice,gPracticeBall;
static void PracticeSnapshot(u8 load);
static void PracticeEdit(void);
#endif
static s16 gPlaceX;
static s16 gPlaceY;
#if POOL_UZENET
static u8 gNetSelected, gNetPlaying, gNetFrames, gNetStartHeld, gNetLastCheck;
static u8 gNetRunLeft;
/* 0: none, 1: requested, 2: confirmed, 3: request when transport is idle. */
static u8 gNetAheadState;
static u8 gNetStartLatch;
static u16 gNetAheadPads[2];
static u16 gNetPrevJoy[2];
static u8 gNetChatSlot, gChatEdit, gChatLen, gChatShowTicks, gChatSender, gChatLastClk;
static u8 gKbdState;
static u16 gKbdJoy;
#define KBD_F_PROBED 8u
#endif
#if POOL_DRAW_CUE_STICK
static u8 gShotAnimFrame;
#endif

static void SeedBallVisualOrientation(Ball* b);

#define TURN_POCKET_CUE       0x01
#define TURN_POCKET_EIGHT     0x02
#define TURN_POCKET_SOLID     0x04
#define TURN_POCKET_STRIPE    0x08
#define TURN_OFF_ANY          0x10
#define TURN_OFF_CUE          0x20
#define TURN_OFF_EIGHT        0x40
#define POCKET_NONE           0xff
static u8 gTurnFlags;
static u8 gTurnShotEvents;
static u8 gLastFoul=FOUL_NONE;
static u8 gWinner=0xff;
static u8 gBreakOption=BREAK_OPTION_NONE;
/* Match shell: race-to 1/3/5 with alternating breakers.  Scores remain outside
 * Match because RackStandard() resets per-rack state. */
#define MATCH_FLAG_OVER 0x01
static u8 gRackWins[2];
static u8 gRaceIndex=1; /* default race to 3 */
static u8 gNextBreaker;
static u8 gMatchFlags;
#if POOL_CPU_PLAYER
static u8 gVsCpu;
static u8 gCpuDelay;
static u8 gCpuPlan;
static u8 gCpuTargetBall;
#if POOL_CPU_COMBO_SHOTS
static u8 gCpuComboBall;
#endif
static void CpuEnterThink(void);
static void CpuPlaceCue(PlaceMode pm);
#endif

#if !POOL_ROM_ONLY_BALL_RENDERER
typedef struct {
	u8 frame_key;
	u8 state;
} BallRenderCache;

#define RENDER_CACHE_VALID       0x80
#define RENDER_CACHE_ACTIVE      0x40
#define RENDER_CACHE_SIZE_MASK   0x0f

static BallRenderCache gRenderCache[MAX_BALLS];

static void InvalidateBallRenderCache(void){
	u8 i;
	for(i=0;i<MAX_BALLS;i++) gRenderCache[i].state=0;
}
#else
static u8 gRomFrameKey[MAX_BALLS];
static void InvalidateBallRenderCache(void){
	for(u8 i=0;i<MAX_BALLS;i++)gRomFrameKey[i]=0xff;
}
#endif

static inline u16 joy_press(u16 now, u16 mask){
	return (u16)((now & mask) && !(gPrevJoy & mask));
}

static void UpdateAimAngle(u16 j){
	u16 direction=j&(BTN_LEFT|BTN_RIGHT);
	if(direction!=BTN_LEFT && direction!=BTN_RIGHT){
		gAimRepeat=0;
		return;
	}
	/* One degree immediately, then a 200 ms settling pause and 15 deg/s
	 * repeat at 60 Hz. B restores a fast sweep. Count only accepted input
	 * ticks, so network waits never consume repeat time or button edges. */
	if(j&BTN_B) gAimRepeat=0;
	else if(gAimRepeat && direction==(gPrevJoy&(BTN_LEFT|BTN_RIGHT)) &&
	        !((j^gPrevJoy)&(BTN_A|BTN_B))){
		if(--gAimRepeat) return;
		gAimRepeat=AIM_REPEAT_INTERVAL;
	}else gAimRepeat=AIM_REPEAT_DELAY;
	u16 phase=gM.angle_deg*4+gFineQuarter;
	u8 step=(j&BTN_A) && !(j&BTN_B)?1:4;
	if(direction==BTN_LEFT)phase=phase>=step?phase-step:phase+1440-step;
	else {phase+=step;if(phase>=1440)phase-=1440;}
	gM.angle_deg=phase>>2;gFineQuarter=phase&3;
}

static inline fix fx_from_s8_div128(s8 v){
	return FX_DIV(FX_FROM_INT((s16)v),FX_FROM_INT(128));
}

static u8 BallVisualFrameKey(const Ball* b){
	if(b->kind==BALL_STRIPE) return Pool_StripeFrameKey(b);
	return Pool_SpotFrameKey(b);
}

#if POOL_ROM_ONLY_BALL_RENDERER
static u8 CachedBallVisualFrameKey(u8 i){
	Ball* b=&gBall[i];
	if(b->kind==BALL_CUE)return 0;
#if POOL_BALL_FRAME_COUNT<=128
	/* The high bit marks an active/invalid entry. Recompute once on the
	 * transition to sleep so its final normalized pose is retained. */
	if(!b->active && !(gRomFrameKey[i]&0x80))return gRomFrameKey[i];
	u8 key=BallVisualFrameKey(b);
	gRomFrameKey[i]=key|(b->active?0x80:0);
	return key;
#else
	return BallVisualFrameKey(b);
#endif
}
#endif

static void ResetGameTurnFlags(void){
	Billiards_ResetTurnPhysicsFlags();
	gM.turn_hit_any=0;
	gM.turn_pocket_any=0;
	gTurnFlags=0;
	gTurnShotEvents=0;
}

static u8 count_remaining(BallKind k){
	u8 c=0;
	u8 i;
	for(i=0;i<MAX_BALLS;i++){
		if(gBall[i].kind==k && !gBall[i].pocketed) c++;
	}
	return c;
}

static u8 PlayerOnEight(u8 player){
	Group group=gM.group[player&1];
	if(group==GRP_SOLIDS) return (u8)(count_remaining(BALL_SOLID)==0);
	if(group==GRP_STRIPES) return (u8)(count_remaining(BALL_STRIPE)==0);
	return 0;
}

static u8 CpuTurnActive(void){
#if POOL_CPU_PLAYER
	return (u8)(gVsCpu && gM.player==1);
#else
	return 0;
#endif
}

static void EnterShotSetup(void){
	gFineQuarter=0;
#if POOL_CPU_PLAYER
	if(CpuTurnActive()){
		CpuEnterThink();
	}else
#endif
	if(PlayerOnEight(gM.player)){
		gM.called_pocket=0;
		gState=GS_CALL_POCKET;
	}else{
		gM.called_pocket=POCKET_NONE;
		gState=GS_AIM;
	}
}

/* Clockwise order around the table: top-left, top-middle, top-right,
 * bottom-right, bottom-middle, bottom-left.  This feels more natural than
 * exposing the internal pocket-physics index order.
 */
static const char* NthPstr(const char* list, u8 idx){
	while(idx--){while(pgm_read_byte(list++));}
	return list;
}

static const u8 kNextPocket[6] PROGMEM = {2, 5, 1, 4, 0, 3};
static const u8 kPrevPocket[6] PROGMEM = {4, 2, 0, 5, 3, 1};
static const char kPocketLabels[] PROGMEM =
	"TOP LEFT\0TOP RIGHT\0TOP MID\0BOT MID\0BOT LEFT\0BOT RIGHT\0NONE";
static const char kPocketCodes[] PROGMEM =
	"TL\0TR\0TM\0BM\0BL\0BR\0NO";

static u8 NextCalledPocket(u8 pocket){
	return pocket<6 ? pgm_read_byte(&kNextPocket[pocket]) : 0;
}

static u8 PrevCalledPocket(u8 pocket){
	return pocket<6 ? pgm_read_byte(&kPrevPocket[pocket]) : 0;
}

static const char* CalledPocketLabel(u8 pocket){
	return NthPstr(kPocketLabels, pocket<6 ? pocket : 6);
}

static const char* CalledPocketCode(u8 pocket){
	return NthPstr(kPocketCodes, pocket<6 ? pocket : 6);
}

static u8 PocketedEightPocket(void){
	u8 i;
	for(i=0;i<MAX_BALLS;i++){
		if(gBall[i].kind==BALL_EIGHT && gBall[i].pocketed) return gBall[i].drop_pk;
	}
	return POCKET_NONE;
}

static void RenderCalledPocketMarker(u8 pocket){
	s16 x,y;
	if(pocket>=6)return;
	Billiards_PocketCenter(pocket,&x,&y);
	x+=TABLE_OFF_X;
	y+=TABLE_OFF_Y;
	Pool_DrawAimDot((s16)(x-3),y,4);
	Pool_DrawAimDot((s16)(x+3),y,4);
	Pool_DrawAimDot(x,(s16)(y-3),4);
	Pool_DrawAimDot(x,(s16)(y+3),4);
}

static u8 any_drop_anim(void){
	u8 i;
	for(i=0;i<MAX_BALLS;i++) if(gBall[i].drop_t) return 1;
	return 0;
}

static s16 HeadStringX(void){
	return (s16)HEAD_STRING_X;
}

static s16 RackSpacingX(void){
	return (s16)(((s16)BALL_DIAM*7+4)/8);
}

static s16 FootSpotX(void){
	s16 rack_dx=RackSpacingX();
	return (s16)(TABLE_W-(rack_dx*4+BALL_RADIUS+8));
}

static u8 PositionClearForBall(s16 x, s16 y, u8 ignore_idx){
	const s16 R=BALL_RADIUS;
	u8 i;
	if(x<R || y<R || x>TABLE_W-R || y>TABLE_H-R) return 0;
	for(i=0;i<MAX_BALLS;i++){
		s16 ox,oy,dx,dy;
		if(i==ignore_idx || gBall[i].pocketed || gBall[i].drop_t) continue;
		ox=(s16)FX_TO_INT(gBall[i].x);
		oy=(s16)FX_TO_INT(gBall[i].y);
		dx=x-ox;
		dy=y-oy;
		if((s32)dx*(s32)dx+(s32)dy*(s32)dy < (s32)(2*R)*(s32)(2*R)) return 0;
	}
	return 1;
}

static u8 PositionAllowedForCue(s16 x, s16 y, PlaceMode pm){
	if(pm==PLACE_KITCHEN && x<HeadStringX()+BALL_RADIUS) return 0;
	return PositionClearForBall(x,y,gM.cue_ball_idx);
}

static void PlaceRespottedEight(u8 idx, s16 x, s16 y){
	Billiards_InitBall(&gBall[idx],x,y,0,0,0,0,0);
	gBall[idx].kind=BALL_EIGHT;
	gBall[idx].id=idx;
	gBall[idx].number=8;
	SeedBallVisualOrientation(&gBall[idx]);
	InvalidateBallRenderCache();
}

/* Spot the 8-ball on the foot spot. If occupied, search the long string toward
 * the foot rail first, then toward the head rail, without moving another ball.
 * This is only used after an 8-ball-on-the-break option, so its small linear
 * search has no per-frame cost. */
static u8 RespotEight(void){
	u8 idx=0xff;
	u8 i;
	s16 x0=FootSpotX();
	s16 y=TABLE_H/2;
	for(i=0;i<MAX_BALLS;i++) if(gBall[i].kind==BALL_EIGHT){ idx=i; break; }
	if(idx==0xff) return 0;
	if(PositionClearForBall(x0,y,idx)){
		PlaceRespottedEight(idx,x0,y);
		return 1;
	}
	for(i=1;i<TABLE_W;i++){
		s16 x=(s16)(x0+i);
		if(x<=TABLE_W-BALL_RADIUS && PositionClearForBall(x,y,idx)){
			PlaceRespottedEight(idx,x,y);
			return 1;
		}
	}
	for(i=1;i<TABLE_W;i++){
		s16 x=(s16)(x0-i);
		if(x>=BALL_RADIUS && PositionClearForBall(x,y,idx)){
			PlaceRespottedEight(idx,x,y);
			return 1;
		}
	}
	return 0;
}

static void EnterPlaceCue(PlaceMode pm){
	gM.ball_in_hand=1;
	gM.called_pocket=POCKET_NONE;
	gBall[gM.cue_ball_idx].active=0;
	gBall[gM.cue_ball_idx].pocketed=1;
	gBall[gM.cue_ball_idx].drop_t=0;
	Pool_HideBall(gM.cue_ball_idx);
	gM.place_mode=pm;
	gPlaceX=(pm==PLACE_KITCHEN)?(HeadStringX()+BALL_RADIUS+2):(TABLE_W/2);
	gPlaceY=TABLE_H/2;
	if(!PositionAllowedForCue(gPlaceX,gPlaceY,pm)) gPlaceY=TABLE_H/2+20;
	gState=GS_PLACE_CUE;
#if POOL_CPU_PLAYER
	if(CpuTurnActive()) CpuPlaceCue(pm);
#endif
}

static s16 ClampQ8Velocity(fix v){
	s32 q=(s32)(v>>8);
	if(q>32767L) q=32767L;
	if(q<-32768L) q=-32768L;
	return (s16)q;
}

static u8 ClassifyShotSetup(u8 power, s8 ex, s8 ey, u8 elevation_deg){
	u16 tip_r2=(u16)((s16)ex*(s16)ex+(s16)ey*(s16)ey);
	u8 events=0;
	if(tip_r2>(u16)MISCUE_RADIUS*(u16)MISCUE_RADIUS &&
	   power>=MISCUE_MIN_POWER) events|=SHOT_EVENT_MISCUE;
	if(elevation_deg>=SCOOP_MIN_ELEV_DEG && ey<=SCOOP_EY_LIMIT)
		events|=SHOT_EVENT_SCOOP;
	return events;
}

/* Detect a likely push/double hit before the cue is struck. The actual cue
 * impulse is instantaneous in this compact simulation, so the practical
 * foul envelope is derived from the surface gap along the shot ray. A ball
 * frozen to the cue ball or separated by only a small subpixel gap is risky
 * when struck through its centre. Soft strokes retain the cue tip longer and use a
 * slightly wider envelope; cue elevation reduces it.
 */
static u8 ClassifyPushShot(u16 ang_deg, u8 power, u8 elevation_deg){
	const Ball* cue=&gBall[gM.cue_ball_idx];
	s16 c,sn,c14,sn14;
	s32 gap_limit;
	const s32 diameter_q8=(s32)BALL_DIAM<<8;
	u8 i;
	if(power<PUSH_MIN_POWER || cue->pocketed) return 0;
	c=Pool_CosQuarter(ang_deg%360,gFineQuarter);
	sn=Pool_CosQuarter((ang_deg+90)%360,gFineQuarter);
	/* Q14 direction times Q8.8 position remains safely inside signed 32-bit
	 * over this table, avoiding AVR 64-bit helpers in the per-frame HUD path. */
	c14=(s16)(c>>1);
	sn14=(s16)(sn>>1);
	gap_limit=(power<70)?PUSH_SOFT_GAP_Q8:PUSH_GAP_Q8;
	if(elevation_deg>=PUSH_ELEV_RELIEF_DEG) gap_limit=0;

	for(i=0;i<MAX_BALLS;i++){
		const Ball* obj=&gBall[i];
		s32 dx,dy,along,side,approach,d2;
		if(i==gM.cue_ball_idx || obj->pocketed || obj->drop_t) continue;
		dx=(obj->x-cue->x)>>8;
		dy=(obj->y-cue->y)>>8;
		along=(dx*(s32)c14+dy*(s32)sn14)>>14;
		if(along<=0) continue;
		/* No push is possible if the forward separation already exceeds the
		 * ball diameter plus the finite cue-contact envelope. */
		if(along>diameter_q8+gap_limit) continue;
		side=(-dx*(s32)sn14+dy*(s32)c14)>>14;
		if(side<0) side=-side;
		if(side>=diameter_q8) continue;
		approach=along-gap_limit;
		d2=approach*approach+side*side;
		if(approach<=0 || d2<=diameter_q8*diameter_q8)
			return SHOT_EVENT_PUSH;
	}
	return 0;
}

static u8 ClassifyFullShotSetup(u16 ang_deg, u8 power, s8 ex, s8 ey, u8 elevation_deg){
	return (u8)(ClassifyShotSetup(power,ex,ey,elevation_deg) |
		ClassifyPushShot(ang_deg,power,elevation_deg));
}

static u8 ApplyShot(Ball* cue, u16 ang_deg, u8 power, s8 ex, s8 ey, u8 elevation_deg){
	s16 c=Pool_CosQuarter(ang_deg%360,gFineQuarter);
	s16 sn=Pool_CosQuarter((ang_deg+90)%360,gFineQuarter);
	s16 ce=(s16)pgm_read_word(&pool_cos360_q15[elevation_deg]);
	s16 se=(s16)(-pgm_read_word(&pool_cos360_q15[(elevation_deg+90)%360]));
	fix vxh=((fix)c)<<1;
	fix vyh=((fix)sn)<<1;
	fix upx=-vyh;
	fix upy=vxh;
	fix p=FX_DIV(FX_FROM_INT(power),FX_FROM_INT(255));
	fix vmag=FX_MUL(FX_FROM_INT(220),p);
	/* Retain the established touch-shot range, then reserve the top of the
	 * meter for a full break. CPU potting powers (<=205) remain unchanged. */
	if(power>208){
		u16 extra=(u16)(power-208);
		vmag+=FX_FROM_INT(extra*extra)/5;
	}
	fix exf=fx_from_s8_div128(ex);
	fix eyf=fx_from_s8_div128(ey);
	fix side_mag;
	fix top_mag;
	fix horizontal;
	fix squirt;
	u8 events=ClassifyShotSetup(power,ex,ey,elevation_deg);

	/* Extreme off-centre hits at useful power lose energy and deflect away
	 * from the tip side. This is deterministic rather than random so a player
	 * can learn the edge of the practical cue-tip envelope. */
	if(events&SHOT_EVENT_MISCUE){
		vmag=FX_MUL(vmag,FX_DIV(FX_FROM_INT(3),FX_FROM_INT(5)));
	}

	horizontal=FX_MUL(vmag,((fix)ce)<<1);
	side_mag=FX_MUL(FX_FROM_INT(18),p);
	top_mag=FX_MUL(FX_FROM_INT(22),p);
	if(events&SHOT_EVENT_MISCUE){
		side_mag=FX_MUL(side_mag,FX_ONE>>1);
		top_mag=FX_MUL(top_mag,FX_ONE>>1);
	}
	cue->vx=FX_MUL(vxh,horizontal);
	cue->vy=FX_MUL(vyh,horizontal);

	/* Cue-ball squirt is opposite the side-English tip offset. It is normally
	 * subtle, but becomes more obvious during a miscue. */
	squirt=-FX_MUL(FX_MUL(vmag,exf),
		(events&SHOT_EVENT_MISCUE)?(FX_ONE>>3):(FX_ONE>>5));
	cue->vx+=FX_MUL(upx,squirt);
	cue->vy+=FX_MUL(upy,squirt);

	/* Positive ey means striking above centre (follow/topspin). */
	cue->wx=-FX_MUL(FX_MUL(top_mag,eyf),upx);
	cue->wy=-FX_MUL(FX_MUL(top_mag,eyf),upy);
	cue->wz=FX_MUL(side_mag,exf);
	cue->z_q8=0;
	cue->vz_q8=0;
	cue->masse_strength=0;
	cue->masse_t=0;

	/* Cue elevation turns part of the shot into vertical launch.  The 3/5
	 * factor approximates cloth/compression losses and keeps Q8.8 vertical
	 * velocity within range at maximum power. */
	if(elevation_deg>=JUMP_MIN_ELEV_DEG){
		fix vertical=FX_MUL(vmag,((fix)se)<<1);
		fix launch_scale=FX_DIV(FX_FROM_INT(3),FX_FROM_INT(5));
		/* A low cue-tip strike with an elevated cue is an illegal scoop. The
		 * resulting shot still runs physically, but is marked as a foul and gets
		 * an exaggerated, inefficient launch rather than a clean jump. */
		if(events&SHOT_EVENT_SCOOP){
			launch_scale=FX_DIV(FX_FROM_INT(4),FX_FROM_INT(5));
		}else if(ey<0){
			launch_scale=FX_MUL(launch_scale,
				FX_ONE+FX_MUL(eyf,FX_ONE>>2));
		}
		vertical=FX_MUL(vertical,launch_scale);
		cue->vz_q8=ClampQ8Velocity(vertical);
	}

	/* High cue elevation plus side English creates a decaying masse envelope.
	 * The sign remains in wz; strength only controls how strongly the path bends. */
	if(elevation_deg>=25 && (ex>12 || ex<-12)){
		u16 side=(u16)((ex<0)?-(s16)ex:(s16)ex);
		u16 strength=(u16)(elevation_deg-20U)*side/40U;
		if(strength>127U) strength=127U;
		cue->masse_strength=(u8)strength;
		cue->masse_t=(u8)(35U+elevation_deg/2U);
	}
	cue->active=1;
	return events;
}

static void FireShot(void){
	if(PlayerOnEight(gM.player) && gM.called_pocket==POCKET_NONE){
		EnterShotSetup();
		return;
	}
	gLastFoul=FOUL_NONE;
	ResetGameTurnFlags();
	gTurnShotEvents=ClassifyPushShot(gM.angle_deg,gM.power,gM.elevation_deg);
	gTurnShotEvents|=ApplyShot(&gBall[gM.cue_ball_idx],gM.angle_deg,gM.power,gM.ex,gM.ey,gM.elevation_deg);
	PoolAudio_QueueCue((u8)(96U+((u16)gM.power*159U)/250U));
	gState=GS_PHYSICS;
	gPhysicsTicks=0;
	gPhysicsFirstVideo=gPhysicsLastVideo=gPhysicsWorstLag=0;
}


#if POOL_DRAW_CUE_STICK
static void BeginShotAnimation(void){
#if POOL_SPI_BITMAP
	if(gPractice&PRACTICE_ACTIVE)PracticeSnapshot(0);
#endif
	if(PlayerOnEight(gM.player) && gM.called_pocket==POCKET_NONE){
		EnterShotSetup();
		return;
	}
	gShotAnimFrame=0;
	gState=GS_SHOT_ANIM;
}

static u8 CueIdlePullback(void){
	/* A stronger selected shot visibly rests farther from the cue ball before
	 * the stroke. The range remains small enough to keep both 8x8 segments near
	 * the table when the cue ball is close to a rail.
	 */
	return (u8)(2U+gM.power/36U);
}

static u8 CueAnimationPullback(void){
	u8 rest=CueIdlePullback();
	u8 peak=(u8)(rest+2U);
	if(gShotAnimFrame==0) return rest;
	if(gShotAnimFrame==1) return (u8)(rest+1U);
	if(gShotAnimFrame==2) return peak;
	if(gShotAnimFrame>=SHOT_ANIM_CONTACT_FRAME) return 0;
	return (u8)(((u16)peak*(u16)(SHOT_ANIM_CONTACT_FRAME-gShotAnimFrame))/4U);
}

static void RenderCueStickVisual(u8 animated){
#if POOL_DRAW_CUE_STICK
	const Ball* cue=&gBall[gM.cue_ball_idx];
	if(cue->pocketed || cue->drop_t) return;
	Pool_DrawCueStick((s16)(TABLE_OFF_X+FX_TO_INT(cue->x)),
		(s16)(TABLE_OFF_Y+FX_TO_INT(cue->y)),gM.angle_deg,
		animated?CueAnimationPullback():CueIdlePullback(),animated);
#else
	(void)animated;
#endif
}

#else
static void BeginShotAnimation(void){ FireShot(); }
#define RenderCueStickVisual(animated) ((void)(animated))
#endif

static void AdjustEnglish(s8 dx, s8 dy){
	s16 nx=(s16)gM.ex+dx;
	s16 ny=(s16)gM.ey+dy;
	s32 d2=(s32)nx*(s32)nx+(s32)ny*(s32)ny;
	if(nx<-ENGLISH_MAX || nx>ENGLISH_MAX ||
	   ny<-ENGLISH_MAX || ny>ENGLISH_MAX) return;
	/* Cue-tip offsets live inside a circle, not the square used by the old
	 * selector.  This also prevents unrealistic maximum side+draw combinations.
	 */
	if(d2>(s32)ENGLISH_MAX*(s32)ENGLISH_MAX) return;
	gM.ex=(s8)nx;
	gM.ey=(s8)ny;
}

static void SeedBallVisualOrientation(Ball* b){
	u8 stripe_az=(u8)((b->number*5U+3U)%POOL_BALL_AZ_FRAMES);
	u8 stripe_tilt=(u8)(1U+((b->number*3U+1U)%(POOL_BALL_TILT_FRAMES-2U)));
	u8 spot_az=(u8)((b->number*7U+1U)%POOL_BALL_AZ_FRAMES);
	u8 spot_tilt=(u8)(1U+((b->number*5U+2U)%(POOL_BALL_TILT_FRAMES-2U)));
	u8 stripe_key=(u8)(stripe_tilt*POOL_BALL_AZ_FRAMES+stripe_az);
	u8 spot_key=(u8)(spot_tilt*POOL_BALL_AZ_FRAMES+spot_az);

	/* A perfectly aligned rack makes every stripe rotate from the same pose,
	 * which reads as tiled animation rather than sixteen physical balls.
	 * Deterministic number-based seeds add visual variety without RNG state.
	 */
	if(b->kind==BALL_STRIPE)
		Pool_StripeFrameNormal(stripe_key,&b->nx,&b->ny,&b->nz);
	else
		Pool_SpotFrameNormal(spot_key,&b->nx,&b->ny,&b->nz);
	b->orient_renorm=0;
}

static void RackObjectBall(u8 idx, s16 x, s16 y, BallKind kind, u8 number){
	Billiards_InitBall(&gBall[idx],x,y,0,0,0,0,0);
	gBall[idx].kind=kind;
	gBall[idx].id=idx;
	gBall[idx].number=number;
	SeedBallVisualOrientation(&gBall[idx]);
}

static void RackStandard(void){
	u8 i;
	/* Apex faces the cue ball.  The previous prototype had the triangle reversed,
	 * which made break shots hit the five-ball back row first.
	 */
	const s16 rack_dx=RackSpacingX();
	const s16 ax=FootSpotX();
	const s16 oy=TABLE_H/2;
	for(i=0;i<MAX_BALLS;i++){
		gBall[i].active=0;
		gBall[i].pocketed=0;
		gBall[i].drop_t=0;
		gBall[i].id=i;
		gBall[i].number=i;
	}
	Billiards_InitBall(&gBall[0],32,oy,0,0,0,0,0);
	gBall[0].kind=BALL_CUE;
	gBall[0].id=0;
	gBall[0].number=0;
	SeedBallVisualOrientation(&gBall[0]);

	RackObjectBall( 1,ax,   oy,    BALL_SOLID, 1);
	RackObjectBall( 2,ax+rack_dx,oy-BALL_RADIUS,  BALL_STRIPE,9);
	RackObjectBall( 3,ax+rack_dx,oy+BALL_RADIUS,  BALL_SOLID, 2);
	RackObjectBall( 4,ax+rack_dx*2,oy-BALL_DIAM, BALL_STRIPE,10);
	RackObjectBall( 5,ax+rack_dx*2,oy,           BALL_EIGHT, 8);
	RackObjectBall( 6,ax+rack_dx*2,oy+BALL_DIAM, BALL_SOLID, 3);
	RackObjectBall( 7,ax+rack_dx*3,oy-BALL_RADIUS*3, BALL_SOLID, 4);
	RackObjectBall( 8,ax+rack_dx*3,oy-BALL_RADIUS,   BALL_STRIPE,11);
	RackObjectBall( 9,ax+rack_dx*3,oy+BALL_RADIUS,   BALL_STRIPE,12);
	RackObjectBall(10,ax+rack_dx*3,oy+BALL_RADIUS*3, BALL_SOLID, 5);
	RackObjectBall(11,ax+rack_dx*4,oy-BALL_DIAM*2, BALL_STRIPE,13);
	RackObjectBall(12,ax+rack_dx*4,oy-BALL_DIAM,   BALL_SOLID, 6);
	RackObjectBall(13,ax+rack_dx*4,oy,             BALL_STRIPE,14);
	RackObjectBall(14,ax+rack_dx*4,oy+BALL_DIAM,   BALL_STRIPE,15);
	RackObjectBall(15,ax+rack_dx*4,oy+BALL_DIAM*2, BALL_SOLID, 7);

	InvalidateBallRenderCache();
	gM.player=0;
	gM.group[0]=GRP_UNKNOWN;
	gM.group[1]=GRP_UNKNOWN;
	gM.break_done=0;
	gM.cue_ball_idx=0;
	gM.angle_deg=0;
	gFineQuarter=0;
	gAimRepeat=0;
	gM.power=70;
	gM.ex=0;
	gM.ey=0;
	gM.elevation_deg=0;
	gM.called_pocket=POCKET_NONE;
	gM.ball_in_hand=0;
	gM.place_mode=PLACE_KITCHEN;
	gLastFoul=FOUL_NONE;
	gWinner=0xff;
	gBreakOption=BREAK_OPTION_NONE;
#if POOL_DRAW_CUE_STICK
	gShotAnimFrame=0;
#endif
#if POOL_CPU_PLAYER
	gCpuDelay=0;
	gCpuPlan=CPU_PLAN_SAFETY;
	gCpuTargetBall=0xff;
#if POOL_CPU_COMBO_SHOTS
	gCpuComboBall=0xff;
#endif
#endif
	ResetGameTurnFlags();
}

#if defined(POOL_FLAT3D_DEMO)
/* Rehearse the verified six-shot rack on the title's disposable rack records.
 * turn_hit_any is the script cursor and turn_pocket_any is its pause counter.
 * RackStandard/StartNewMatch reset both before any player game begins. */
static void TitleDemoTick(void){
 static const u16 angles[6] PROGMEM={0,335,57,56,44,47};
 static const u8 powers[6] PROGMEM={250,250,236,236,250,236};
 gPhysicsTicks++;
 if(Billiards_IsActiveAny(gBall,MAX_BALLS) || any_drop_anim()){
  Billiards_StepWithPockets(gBall,MAX_BALLS,&gP,0,6);
  for(u8 i=0;i<MAX_BALLS;i++)if(gBall[i].drop_t)gBall[i].drop_t--;
  gM.turn_pocket_any=0;
 }else{
  if(gM.turn_hit_any==6){
   if(++gM.turn_pocket_any<44)return;
   RackStandard();
  }
  if(!gM.turn_hit_any)gBall[0].x=FX_FROM_INT(50);
  gM.angle_deg=pgm_read_word(angles+gM.turn_hit_any);
  gM.power=pgm_read_byte(powers+gM.turn_hit_any);
  gShotAnimFrame=gM.turn_pocket_any>36?gM.turn_pocket_any-36:0;
  if(++gM.turn_pocket_any==44){
   Billiards_ResetTurnPhysicsFlags();
   ApplyShot(&gBall[0],gM.angle_deg,gM.power,0,0,0);
   gM.turn_hit_any++;gM.turn_pocket_any=0;
  }
 }
}
#endif /* POOL_FLAT3D_DEMO */

#if !POOL_ROM_ONLY_BALL_RENDERER
static void MakeHudCueBall(u8* dst, s8 ex, s8 ey){
	u8 x,y;
	s16 cx,cy;
	Billiards_RenderBallSolidSpot(&gBall[0],&gTpl,dst,POOL_COL_BALL_WHITE,POOL_COL_BALL_WHITE,POOL_COL_BALL_WHITE,Pool_BallWhiteShadeColor(),255,0);
	for(y=0;y<BALL_DIAM;y++){
		for(x=0;x<BALL_DIAM;x++){
			u16 idx=(u16)y*(u16)BALL_DIAM+(u16)x;
			u16 bi=idx>>1;
			u8 col=0xff;
			if(x==BALL_RADIUS || y==BALL_RADIUS) col=3;
			else if(((x%3)==0 && (y==BALL_RADIUS-3 || y==BALL_RADIUS+3)) || ((y%3)==0 && (x==BALL_RADIUS-3 || x==BALL_RADIUS+3))) col=4;
			if(col!=0xff){
				if(idx&1) dst[bi]=(dst[bi]&0xF0)|(col&0x0F);
				else dst[bi]=(dst[bi]&0x0F)|(col<<4);
			}
		}
	}
	cx=BALL_RADIUS+((s16)ex*(BALL_RADIUS-2)/128);
	cy=BALL_RADIUS-((s16)ey*(BALL_RADIUS-2)/128);
	for(y=0;y<3;y++){
		for(x=0;x<3;x++){
			s16 px=cx+(s16)x-1;
			s16 py=cy+(s16)y-1;
			u16 idx,bi;
			if(px<0 || py<0 || px>=BALL_DIAM || py>=BALL_DIAM) continue;
			idx=(u16)py*(u16)BALL_DIAM+(u16)px;
			bi=idx>>1;
			if(idx&1) dst[bi]=(dst[bi]&0xF0)|1;
			else dst[bi]=(dst[bi]&0x0F)|(1<<4);
		}
	}
}
#endif

static void RenderAimDottedCircle(s16 cx, s16 cy, u8 r_px, u8 color_idx){
#if defined(POOL_COMPACT_MODE13) && POOL_COMPACT_MODE13
	const u8 samples=4;
#else
	const u8 samples=32;
#endif
	u8 k;
	for(k=0;k<samples;k++){
		u16 ang=(u16)(((u32)k*360UL)/samples);
		s16 c=(s16)pgm_read_word(&pool_cos360_q15[ang]);
		s16 st=(s16)pgm_read_word(&pool_cos360_q15[(ang+90)%360]);
		s16 x=cx+(s16)(((s32)c*(s32)r_px)>>15);
		s16 y=cy+(s16)(((s32)st*(s32)r_px)>>15);
		Pool_DrawAimDot(x,y,color_idx);
	}
	{
		s16 c=Pool_CosQuarter(gM.angle_deg,gFineQuarter);
		s16 st=Pool_CosQuarter((gM.angle_deg+90)%360,gFineQuarter);
		s16 x=cx+(s16)(((s32)c*(s32)r_px)>>15);
		s16 y=cy+(s16)(((s32)st*(s32)r_px)>>15);
		Pool_DrawAimDot(x,y,15);
	}
}

static u16 AimSqrtU32(u32 x){
	u32 r=0;
	u32 b=1UL<<30;
	while(b>x) b>>=2;
	while(b){
		u32 t=r+b;
		r>>=1;
		if(x>=t){ x-=t; r+=b; }
		b>>=2;
	}
	return (u16)r;
}


#if POOL_CPU_PLAYER
/* Compact deterministic CPU opponent. It scores a legal ball against all six
 * pockets, computes the required ghost-ball contact point, and chooses the
 * shortest practical cut. It intentionally avoids copied table states and
 * multi-shot simulation so it remains viable near the ATmega644 flash limit. */
static void CpuPocketCenter(u8 pocket, s16* x, s16* y){
	Billiards_PocketCenter(pocket,x,y);
}

static u8 CpuBallLegal(u8 index){
	const Ball* b=&gBall[index];
	Group group=gM.group[gM.player];
	if(index==gM.cue_ball_idx || b->pocketed || b->drop_t) return 0;
	if(PlayerOnEight(gM.player)) return (u8)(b->kind==BALL_EIGHT);
	if(group==GRP_SOLIDS) return (u8)(b->kind==BALL_SOLID);
	if(group==GRP_STRIPES) return (u8)(b->kind==BALL_STRIPE);
	return (u8)(b->kind==BALL_SOLID || b->kind==BALL_STRIPE);
}

static u16 CpuAngleFromVector(s16 dx, s16 dy){
	u16 a,best_a=0;
	s32 best=-2147483647L;
	for(a=0;a<360;a++){
		s16 c=(s16)pgm_read_word(&pool_cos360_q15[a]);
		s16 sn=(s16)pgm_read_word(&pool_cos360_q15[(a+90)%360]);
		s32 dot=(s32)dx*c+(s32)dy*sn;
		if(dot>best){ best=dot; best_a=a; }
	}
	return best_a;
}

/* Four samples are enough to reject the obvious blocked lanes without a
 * division-heavy segment/circle test or a copied simulation state. */
static u16 CpuLanePenalty(s16 ax, s16 ay, s16 bx, s16 by,
	u8 ignore_a, u8 ignore_b){
	u8 k,i;
	for(k=1;k<=4;k++){
		s16 sx=(s16)(ax+((s32)(bx-ax)*k)/5);
		s16 sy=(s16)(ay+((s32)(by-ay)*k)/5);
		for(i=0;i<MAX_BALLS;i++){
			s16 dx,dy;
			if(i==ignore_a || i==ignore_b || gBall[i].pocketed || gBall[i].drop_t) continue;
			dx=(s16)(FX_TO_INT(gBall[i].x)-sx);
			dy=(s16)(FX_TO_INT(gBall[i].y)-sy);
			if((s32)dx*dx+(s32)dy*dy<(s32)BALL_DIAM*BALL_DIAM) return 320;
		}
	}
	return 0;
}

#define CPU_RAIL_TOP     0
#define CPU_RAIL_RIGHT   1
#define CPU_RAIL_BOTTOM  2
#define CPU_RAIL_LEFT    3
#define CPU_BANK_CORNER_MARGIN 18
#define CPU_BANK_SIDE_MARGIN   12

typedef struct {
	s16 gx,gy;
	s16 bx,by;
	u16 score;
	u16 travel;
	u8 ball;
#if POOL_CPU_COMBO_SHOTS
	u8 combo;
#endif
	u8 pocket;
} CpuCandidate;

static u16 CpuGhostPoint(s16 tx, s16 ty, s16 dx, s16 dy, s16* gx, s16* gy){
	u16 len=AimSqrtU32((u32)((s32)dx*dx+(s32)dy*dy));
	if(len<(u16)(BALL_DIAM+3)) return 0;
	*gx=(s16)(tx-((s32)dx*BALL_DIAM)/len);
	*gy=(s16)(ty-((s32)dy*BALL_DIAM)/len);
	if(*gx<BALL_RADIUS || *gy<BALL_RADIUS ||
	   *gx>TABLE_W-BALL_RADIUS || *gy>TABLE_H-BALL_RADIUS) return 0;
	return len;
}

static u8 CpuRailPointSafe(u8 rail, s16 x, s16 y){
	if(rail==CPU_RAIL_TOP || rail==CPU_RAIL_BOTTOM){
		if(x<CPU_BANK_CORNER_MARGIN || x>TABLE_W-CPU_BANK_CORNER_MARGIN) return 0;
		if(x>TABLE_W/2-CPU_BANK_SIDE_MARGIN &&
		   x<TABLE_W/2+CPU_BANK_SIDE_MARGIN) return 0;
	}else{
		if(y<CPU_BANK_CORNER_MARGIN || y>TABLE_H-CPU_BANK_CORNER_MARGIN) return 0;
	}
	return 1;
}

/* Reflect the pocket through a cushion line and intersect the object-to-image
 * line with that cushion. This is the standard one-cushion bank construction,
 * with the rail line expressed in ball-centre coordinates. */
static u8 CpuBankPoint(u8 rail, s16 tx, s16 ty, s16 px, s16 py,
	s16* bx, s16* by){
	s16 line,rx=px,ry=py;
	s32 num,den,anum,aden;
	if(rail==CPU_RAIL_TOP || rail==CPU_RAIL_BOTTOM){
		line=(rail==CPU_RAIL_TOP)?BALL_RADIUS:(TABLE_H-BALL_RADIUS);
		ry=(s16)(line+line-py);
		num=(s32)line-ty;
		den=(s32)ry-ty;
		if(!den || ((num<0)!=(den<0))) return 0;
		anum=(num<0)?-num:num; aden=(den<0)?-den:den;
		if(anum>=aden) return 0;
		*bx=(s16)(tx+((s32)(rx-tx)*num)/den);
		*by=line;
	}else{
		line=(rail==CPU_RAIL_LEFT)?BALL_RADIUS:(TABLE_W-BALL_RADIUS);
		rx=(s16)(line+line-px);
		num=(s32)line-tx;
		den=(s32)rx-tx;
		if(!den || ((num<0)!=(den<0))) return 0;
		anum=(num<0)?-num:num; aden=(den<0)?-den:den;
		if(anum>=aden) return 0;
		*bx=line;
		*by=(s16)(ty+((s32)(ry-ty)*num)/den);
	}
	return CpuRailPointSafe(rail,*bx,*by);
}

static u8 CpuNearestPocket(s16 tx, s16 ty){
	u8 p,best=0;
	u32 best_d=0xffffffffUL;
	for(p=0;p<6;p++){
		s16 px,py,dx,dy;
		u32 d;
		CpuPocketCenter(p,&px,&py);
		dx=(s16)(px-tx); dy=(s16)(py-ty);
		d=(u32)((s32)dx*dx+(s32)dy*dy);
		if(d<best_d){ best_d=d; best=p; }
	}
	return best;
}

static u8 CpuFindDirectShot(s16 cx, s16 cy, CpuCandidate* best){
	u8 i,p;
	best->score=0xffff; best->ball=0xff; best->pocket=POCKET_NONE;
#if POOL_CPU_COMBO_SHOTS
	best->combo=0xff;
#endif
	best->bx=-1; best->by=-1;
	for(i=1;i<MAX_BALLS;i++){
		s16 tx,ty;
		if(!CpuBallLegal(i)) continue;
		tx=(s16)FX_TO_INT(gBall[i].x);
		ty=(s16)FX_TO_INT(gBall[i].y);
		for(p=0;p<6;p++){
			s16 px,py,odx,ody,gx,gy,cdx,cdy;
			u16 olen,clen,score;
			s32 cross;
			CpuPocketCenter(p,&px,&py);
			odx=(s16)(px-tx); ody=(s16)(py-ty);
			olen=CpuGhostPoint(tx,ty,odx,ody,&gx,&gy);
			if(!olen) continue;
			cdx=(s16)(gx-cx); cdy=(s16)(gy-cy);
			clen=AimSqrtU32((u32)((s32)cdx*cdx+(s32)cdy*cdy));
			if(!clen) continue;
			if(CpuLanePenalty(cx,cy,gx,gy,gM.cue_ball_idx,i) ||
			   CpuLanePenalty(tx,ty,px,py,i,gM.cue_ball_idx)) continue;
			cross=(s32)cdx*ody-(s32)cdy*odx;
			if(cross<0) cross=-cross;
			score=(u16)(clen+(olen<<1)+(u16)((u32)cross/(u16)(olen+1)));
			if(score<best->score){
				best->score=score; best->ball=i; best->pocket=p;
				best->gx=gx; best->gy=gy;
				best->travel=(u16)(clen+(olen<<1));
			}
		}
	}
	return (u8)(best->ball!=0xff);
}

#if POOL_CPU_COMBO_SHOTS
/* Conservative two-object-ball combination planner. The cue ball must contact
 * a legal first ball; that ball then contacts a second legal ball on the exact
 * line required to send it to a pocket. Restricting both balls to the CPU's
 * legal group avoids planning combinations that would make the wrong first
 * contact or deliberately clear the opponent's balls. */
static u8 CpuFindComboShot(s16 cx, s16 cy, CpuCandidate* best){
	u8 first,second,p;
	best->score=0xffff; best->ball=0xff; best->combo=0xff;
	best->pocket=POCKET_NONE; best->bx=-1; best->by=-1;
	for(second=1;second<MAX_BALLS;second++){
		s16 sx,sy;
		if(!CpuBallLegal(second)) continue;
		sx=(s16)FX_TO_INT(gBall[second].x);
		sy=(s16)FX_TO_INT(gBall[second].y);
		for(p=0;p<6;p++){
			s16 px,py,pdx,pdy,contact_x,contact_y;
			u16 pocket_len;
			CpuPocketCenter(p,&px,&py);
			pdx=(s16)(px-sx); pdy=(s16)(py-sy);
			pocket_len=CpuGhostPoint(sx,sy,pdx,pdy,&contact_x,&contact_y);
			if(!pocket_len) continue;
			for(first=1;first<MAX_BALLS;first++){
				s16 fx,fy,fdx,fdy,gx,gy,cdx,cdy;
				u16 first_len,cue_len,score;
				s32 cue_cross;
				if(first==second || !CpuBallLegal(first)) continue;
				fx=(s16)FX_TO_INT(gBall[first].x);
				fy=(s16)FX_TO_INT(gBall[first].y);
				fdx=(s16)(contact_x-fx); fdy=(s16)(contact_y-fy);
				first_len=CpuGhostPoint(fx,fy,fdx,fdy,&gx,&gy);
				if(!first_len) continue;
				cdx=(s16)(gx-cx); cdy=(s16)(gy-cy);
				cue_len=AimSqrtU32((u32)((s32)cdx*cdx+(s32)cdy*cdy));
				if(!cue_len) continue;
				if(CpuLanePenalty(cx,cy,gx,gy,gM.cue_ball_idx,first) ||
				   CpuLanePenalty(fx,fy,contact_x,contact_y,first,second) ||
				   CpuLanePenalty(sx,sy,px,py,second,first)) continue;
				cue_cross=(s32)cdx*fdy-(s32)cdy*fdx;
				if(cue_cross<0) cue_cross=-cue_cross;
				score=(u16)(cue_len+((first_len+pocket_len)<<1)+
					(u16)((u32)cue_cross/(u16)(first_len+1))+
					CPU_COMBO_SCORE_PENALTY);
				if(score<best->score){
					best->score=score; best->ball=first; best->combo=second;
					best->pocket=p; best->gx=gx; best->gy=gy;
					best->bx=contact_x; best->by=contact_y;
					best->travel=(u16)(cue_len+((first_len+pocket_len)<<1));
				}
			}
		}
	}
	return (u8)(best->ball!=0xff);
}
#endif

#if POOL_CPU_BANK_SHOTS
static u8 CpuFindBankShot(s16 cx, s16 cy, CpuCandidate* best){
	u8 i,p,rail;
	best->score=0xffff; best->ball=0xff; best->pocket=POCKET_NONE;
#if POOL_CPU_COMBO_SHOTS
	best->combo=0xff;
#endif
	best->bx=-1; best->by=-1;
	for(i=1;i<MAX_BALLS;i++){
		s16 tx,ty;
		if(!CpuBallLegal(i)) continue;
		tx=(s16)FX_TO_INT(gBall[i].x);
		ty=(s16)FX_TO_INT(gBall[i].y);
		for(p=0;p<6;p++){
			s16 px,py;
			CpuPocketCenter(p,&px,&py);
			for(rail=0;rail<4;rail++){
				s16 bx,by,odx,ody,gx,gy,cdx,cdy,bdx,bdy;
				u16 olen,outlen,clen,score;
				s32 cross;
				if(!CpuBankPoint(rail,tx,ty,px,py,&bx,&by)) continue;
				odx=(s16)(bx-tx); ody=(s16)(by-ty);
				olen=CpuGhostPoint(tx,ty,odx,ody,&gx,&gy);
				if(!olen) continue;
				bdx=(s16)(px-bx); bdy=(s16)(py-by);
				outlen=AimSqrtU32((u32)((s32)bdx*bdx+(s32)bdy*bdy));
				cdx=(s16)(gx-cx); cdy=(s16)(gy-cy);
				clen=AimSqrtU32((u32)((s32)cdx*cdx+(s32)cdy*cdy));
				if(!clen || !outlen) continue;
				if(CpuLanePenalty(cx,cy,gx,gy,gM.cue_ball_idx,i) ||
				   CpuLanePenalty(tx,ty,bx,by,i,gM.cue_ball_idx) ||
				   CpuLanePenalty(bx,by,px,py,i,gM.cue_ball_idx)) continue;
				cross=(s32)cdx*ody-(s32)cdy*odx;
				if(cross<0) cross=-cross;
				score=(u16)(clen+((olen+outlen)<<1)+
					(u16)((u32)cross/(u16)(olen+1))+CPU_BANK_SCORE_PENALTY);
				if(score<best->score){
					best->score=score; best->ball=i; best->pocket=p;
					best->gx=gx; best->gy=gy; best->bx=bx; best->by=by;
					best->travel=(u16)(clen+((olen+outlen)<<1));
				}
			}
		}
	}
	return (u8)(best->ball!=0xff);
}
#endif

/* A safety candidate is still required to make a legal first contact and send
 * the object ball to a cushion. It is not a multi-shot position search, but it
 * avoids the previous zero-degree fallback and the resulting no-hit fouls. */
static u8 CpuFindSafetyShot(s16 cx, s16 cy, CpuCandidate* best){
	u8 i,rail;
	best->score=0xffff; best->ball=0xff; best->pocket=POCKET_NONE;
#if POOL_CPU_COMBO_SHOTS
	best->combo=0xff;
#endif
	best->bx=-1; best->by=-1;
	for(i=1;i<MAX_BALLS;i++){
		s16 tx,ty;
		if(!CpuBallLegal(i)) continue;
		tx=(s16)FX_TO_INT(gBall[i].x);
		ty=(s16)FX_TO_INT(gBall[i].y);
		for(rail=0;rail<4;rail++){
			s16 rx=tx,ry=ty,odx,ody,gx,gy,cdx,cdy;
			u16 olen,clen,score;
			if(rail==CPU_RAIL_TOP) ry=BALL_RADIUS;
			else if(rail==CPU_RAIL_BOTTOM) ry=TABLE_H-BALL_RADIUS;
			else if(rail==CPU_RAIL_LEFT) rx=BALL_RADIUS;
			else rx=TABLE_W-BALL_RADIUS;
			if(!CpuRailPointSafe(rail,rx,ry)) continue;
			odx=(s16)(rx-tx); ody=(s16)(ry-ty);
			olen=CpuGhostPoint(tx,ty,odx,ody,&gx,&gy);
			if(!olen) continue;
			cdx=(s16)(gx-cx); cdy=(s16)(gy-cy);
			clen=AimSqrtU32((u32)((s32)cdx*cdx+(s32)cdy*cdy));
			if(!clen) continue;
			if(CpuLanePenalty(cx,cy,gx,gy,gM.cue_ball_idx,i) ||
			   CpuLanePenalty(tx,ty,rx,ry,i,gM.cue_ball_idx)) continue;
			score=(u16)(clen+(olen>>1));
			if(score<best->score){
				best->score=score; best->ball=i; best->gx=gx; best->gy=gy;
				best->travel=(u16)(clen+olen);
			}
		}
	}
	if(best->ball!=0xff) return 1;

	/* Last resort: aim at the least-obstructed legal ball instead of firing
	 * horizontally. This can still be imperfect in a snooker, but it always
	 * represents an intentional attempt at a legal first contact. */
	for(i=1;i<MAX_BALLS;i++){
		s16 tx,ty,dx,dy,gx,gy;
		u16 dist,score;
		if(!CpuBallLegal(i)) continue;
		tx=(s16)FX_TO_INT(gBall[i].x);
		ty=(s16)FX_TO_INT(gBall[i].y);
		dx=(s16)(tx-cx); dy=(s16)(ty-cy);
		dist=CpuGhostPoint(tx,ty,dx,dy,&gx,&gy);
		if(!dist) continue;
		score=(u16)(dist+CpuLanePenalty(cx,cy,gx,gy,gM.cue_ball_idx,i));
		if(score<best->score){
			best->score=score; best->ball=i; best->gx=gx; best->gy=gy;
			best->travel=dist;
		}
	}
	return (u8)(best->ball!=0xff);
}

static u8 CpuPowerForCandidate(const CpuCandidate* c, u8 plan){
	u16 shot=(u16)(CPU_MIN_POWER+c->travel/5U);
	if(plan==CPU_PLAN_BANK) shot+=18;
#if POOL_CPU_COMBO_SHOTS
	if(plan==CPU_PLAN_COMBO) shot+=24;
#endif
	if(plan==CPU_PLAN_SAFETY && shot<72) shot=72;
	if(shot>CPU_MAX_POWER) shot=CPU_MAX_POWER;
	return (u8)shot;
}

static void CpuPlanShot(void){
	const Ball* cue=&gBall[gM.cue_ball_idx];
	s16 cx=(s16)FX_TO_INT(cue->x);
	s16 cy=(s16)FX_TO_INT(cue->y);
	CpuCandidate best;
	u8 found=0;
	gM.ex=0; gM.ey=0; gM.elevation_deg=0;
	gM.called_pocket=POCKET_NONE;
	gCpuPlan=CPU_PLAN_SAFETY;
	gCpuTargetBall=0xff;
#if POOL_CPU_COMBO_SHOTS
	gCpuComboBall=0xff;
#endif
	gPlaceX=-1; gPlaceY=-1;

	if(!gM.break_done){
		s16 tx=(s16)FX_TO_INT(gBall[1].x);
		s16 ty=(s16)FX_TO_INT(gBall[1].y);
		gM.angle_deg=CpuAngleFromVector((s16)(tx-cx),(s16)(ty-cy));
		gM.power=220;
		gCpuPlan=CPU_PLAN_DIRECT;
		return;
	}

	if(CpuFindDirectShot(cx,cy,&best)){
		gCpuPlan=CPU_PLAN_DIRECT;
		found=1;
	}
#if POOL_CPU_COMBO_SHOTS
	else if(CpuFindComboShot(cx,cy,&best)){
		gCpuPlan=CPU_PLAN_COMBO;
		found=1;
	}
#endif
#if POOL_CPU_BANK_SHOTS
	else if(CpuFindBankShot(cx,cy,&best)){
		gCpuPlan=CPU_PLAN_BANK;
		found=1;
	}
#endif
	else if(CpuFindSafetyShot(cx,cy,&best)){
		gCpuPlan=CPU_PLAN_SAFETY;
		found=1;
	}

	if(found){
		gCpuTargetBall=best.ball;
#if POOL_CPU_COMBO_SHOTS
		gCpuComboBall=best.combo;
#endif
		gM.angle_deg=CpuAngleFromVector((s16)(best.gx-cx),(s16)(best.gy-cy));
		gM.power=CpuPowerForCandidate(&best,gCpuPlan);
		if(gCpuPlan==CPU_PLAN_BANK){
			gPlaceX=best.bx; gPlaceY=best.by;
			gM.called_pocket=best.pocket;
#if POOL_CPU_COMBO_SHOTS
		}else if(gCpuPlan==CPU_PLAN_COMBO){
			gPlaceX=best.bx; gPlaceY=best.by;
			gM.called_pocket=best.pocket;
#endif
		}else if(gBall[best.ball].kind==BALL_EIGHT){
			gM.called_pocket=(best.pocket!=POCKET_NONE)?best.pocket:
				CpuNearestPocket((s16)FX_TO_INT(gBall[best.ball].x),
				                 (s16)FX_TO_INT(gBall[best.ball].y));
		}
	}else{
		gM.angle_deg=0;
		gM.power=CPU_MIN_POWER;
	}
}

static void CpuEnterThink(void){
	CpuPlanShot();
	gCpuDelay=CPU_THINK_FRAMES;
	gState=GS_CPU_THINK;
}

static void CpuPlaceCue(PlaceMode pm){
	s16 start_x=(pm==PLACE_KITCHEN)?(HeadStringX()+BALL_RADIUS+2):(BALL_RADIUS+6);
	s16 x,y;
	for(x=start_x;x<=TABLE_W-BALL_RADIUS;x+=12){
		for(y=BALL_RADIUS+8;y<=TABLE_H-BALL_RADIUS;y+=12){
			if(PositionAllowedForCue(x,y,pm)) goto found;
		}
	}
	x=gPlaceX; y=gPlaceY;
found:
	gPlaceX=x; gPlaceY=y;
	Billiards_InitBall(&gBall[gM.cue_ball_idx],x,y,0,0,0,0,0);
	gBall[gM.cue_ball_idx].kind=BALL_CUE;
	gBall[gM.cue_ball_idx].id=gM.cue_ball_idx;
	gBall[gM.cue_ball_idx].number=0;
	SeedBallVisualOrientation(&gBall[gM.cue_ball_idx]);
	gM.ball_in_hand=0;
	EnterShotSetup();
}

#endif

static void DrawRaySamples(s16 x0, s16 y0, s16 c, s16 st, s16 length, u8 samples, u8 color){
	u8 k;
	if(length<=0 || !samples) return;
	for(k=1;k<=samples;k++){
		s16 d=(s16)(((s32)length*(s32)k)/(s32)(samples+1));
		s16 x=x0+(s16)(((s32)c*(s32)d)>>15);
		s16 y=y0+(s16)(((s32)st*(s32)d)>>15);
		Pool_DrawAimDot((s16)(TABLE_OFF_X+x),(s16)(TABLE_OFF_Y+y),color);
	}
}

#if POOL_CPU_PLAYER
static void RenderCpuBankGuide(void){
	s16 tx,ty,px,py,dx,dy,c,st;
	u16 len;
	if(gCpuPlan!=CPU_PLAN_BANK || gCpuTargetBall>=MAX_BALLS ||
	   gM.called_pocket==POCKET_NONE || gPlaceX<0 || gPlaceY<0) return;
	tx=(s16)FX_TO_INT(gBall[gCpuTargetBall].x);
	ty=(s16)FX_TO_INT(gBall[gCpuTargetBall].y);
	CpuPocketCenter(gM.called_pocket,&px,&py);
	dx=(s16)(gPlaceX-tx); dy=(s16)(gPlaceY-ty);
	len=AimSqrtU32((u32)((s32)dx*dx+(s32)dy*dy));
	if(len){
		c=(s16)(((s32)dx<<15)/len); st=(s16)(((s32)dy<<15)/len);
		DrawRaySamples(tx,ty,c,st,(s16)len,5,12);
	}
	Pool_DrawAimDot((s16)(TABLE_OFF_X+gPlaceX),(s16)(TABLE_OFF_Y+gPlaceY),14);
	dx=(s16)(px-gPlaceX); dy=(s16)(py-gPlaceY);
	len=AimSqrtU32((u32)((s32)dx*dx+(s32)dy*dy));
	if(len){
		c=(s16)(((s32)dx<<15)/len); st=(s16)(((s32)dy<<15)/len);
		DrawRaySamples(gPlaceX,gPlaceY,c,st,(s16)len,5,12);
	}
}

#if POOL_CPU_COMBO_SHOTS
static void RenderCpuComboGuide(void){
	s16 fx,fy,sx,sy,px,py,dx,dy,c,st;
	u16 len;
	if(gCpuPlan!=CPU_PLAN_COMBO || gCpuTargetBall>=MAX_BALLS ||
	   gCpuComboBall>=MAX_BALLS || gM.called_pocket==POCKET_NONE ||
	   gPlaceX<0 || gPlaceY<0) return;
	fx=(s16)FX_TO_INT(gBall[gCpuTargetBall].x);
	fy=(s16)FX_TO_INT(gBall[gCpuTargetBall].y);
	sx=(s16)FX_TO_INT(gBall[gCpuComboBall].x);
	sy=(s16)FX_TO_INT(gBall[gCpuComboBall].y);
	CpuPocketCenter(gM.called_pocket,&px,&py);

	dx=(s16)(gPlaceX-fx); dy=(s16)(gPlaceY-fy);
	len=AimSqrtU32((u32)((s32)dx*dx+(s32)dy*dy));
	if(len){
		c=(s16)(((s32)dx<<15)/len); st=(s16)(((s32)dy<<15)/len);
		DrawRaySamples(fx,fy,c,st,(s16)len,4,12);
	}
	Pool_DrawAimDot((s16)(TABLE_OFF_X+gPlaceX),(s16)(TABLE_OFF_Y+gPlaceY),14);

	dx=(s16)(px-sx); dy=(s16)(py-sy);
	len=AimSqrtU32((u32)((s32)dx*dx+(s32)dy*dy));
	if(len){
		c=(s16)(((s32)dx<<15)/len); st=(s16)(((s32)dy<<15)/len);
		DrawRaySamples(sx,sy,c,st,(s16)len,5,12);
	}
}
#endif
#endif

static void RenderAimGuide(void){
	s16 cx=(s16)FX_TO_INT(gBall[gM.cue_ball_idx].x);
	s16 cy=(s16)FX_TO_INT(gBall[gM.cue_ball_idx].y);
	s16 c=Pool_CosQuarter(gM.angle_deg,gFineQuarter);
	s16 st=Pool_CosQuarter((gM.angle_deg+90)%360,gFineQuarter);
	s32 best_t=0x7fffffffL;
	u8 best=0xff;
	u8 i;

	/* Ray/circle intersection against an expanded object-ball radius. The old
	 * guide stopped at the object's projected centre, which placed the ghost cue
	 * inside the object ball and made cut-shot prediction visibly inaccurate.
	 */
	for(i=1;i<MAX_BALLS;i++){
		s16 ox,oy,rx,ry;
		s32 proj,dist2,perp2,reach2,t;
		if(gBall[i].pocketed || gBall[i].drop_t) continue;
		ox=(s16)FX_TO_INT(gBall[i].x);
		oy=(s16)FX_TO_INT(gBall[i].y);
		rx=ox-cx;
		ry=oy-cy;
		proj=((s32)rx*(s32)c+(s32)ry*(s32)st)>>15;
		if(proj<=0) continue;
		dist2=(s32)rx*(s32)rx+(s32)ry*(s32)ry;
		perp2=dist2-(proj*proj);
		reach2=(s32)BALL_DIAM*(s32)BALL_DIAM;
		if(perp2>reach2) continue;
		t=proj-(s32)AimSqrtU32((u32)(reach2-perp2));
		if(t<=0) continue;
		if(t<best_t){ best_t=t; best=i; }
	}

	if(best!=0xff){
		s16 hx=cx+(s16)(((s32)c*best_t)>>15);
		s16 hy=cy+(s16)(((s32)st*best_t)>>15);
		s16 ox=(s16)FX_TO_INT(gBall[best].x);
		s16 oy=(s16)FX_TO_INT(gBall[best].y);
		s16 nx=ox-hx;
		s16 ny=oy-hy;
		u16 nlen=AimSqrtU32((u32)((s32)nx*(s32)nx+(s32)ny*(s32)ny));
		u8 k;

		Pool_DrawGhostCue(0,
			(s16)(TABLE_OFF_X+hx-BALL_RADIUS),
			(s16)(TABLE_OFF_Y+hy-BALL_RADIUS),BALL_DIAM);
		DrawRaySamples(cx,cy,c,st,(s16)best_t,6,4);

		if(nlen){
			s16 nc=(s16)(((s32)nx<<15)/nlen);
			s16 ns=(s16)(((s32)ny<<15)/nlen);
			for(k=1;k<=4;k++){
				s16 px=ox+(s16)(((s32)nc*(s32)(k*6))>>15);
				s16 py=oy+(s16)(((s32)ns*(s32)(k*6))>>15);
				Pool_DrawAimDot((s16)(TABLE_OFF_X+px),(s16)(TABLE_OFF_Y+py),15);
			}
		}
	}else{
		const s16 minx=BALL_RADIUS;
		const s16 miny=BALL_RADIUS;
		const s16 maxx=TABLE_W-BALL_RADIUS;
		const s16 maxy=TABLE_H-BALL_RADIUS;
		s32 best_rail=0x7fffffffL;
		u8 hit_vertical=0;
		s16 rc=c,rs=st;
		s16 hx,hy;
		u8 k;

		if(c>0){
			s32 t=((s32)(maxx-cx)<<15)/c;
			if(t>0 && t<best_rail){ best_rail=t; hit_vertical=1; }
		}else if(c<0){
			s32 t=((s32)(minx-cx)<<15)/c;
			if(t>0 && t<best_rail){ best_rail=t; hit_vertical=1; }
		}
		if(st>0){
			s32 t=((s32)(maxy-cy)<<15)/st;
			if(t>0 && t<best_rail){ best_rail=t; hit_vertical=0; }
		}else if(st<0){
			s32 t=((s32)(miny-cy)<<15)/st;
			if(t>0 && t<best_rail){ best_rail=t; hit_vertical=0; }
		}
		if(best_rail==0x7fffffffL) return;
		hx=cx+(s16)(((s32)c*best_rail)>>15);
		hy=cy+(s16)(((s32)st*best_rail)>>15);
		DrawRaySamples(cx,cy,c,st,(s16)best_rail,6,4);
		Pool_DrawAimDot((s16)(TABLE_OFF_X+hx),(s16)(TABLE_OFF_Y+hy),14);
		if(hit_vertical) rc=(s16)-rc;
		else rs=(s16)-rs;
		for(k=1;k<=4;k++){
			s16 px=hx+(s16)(((s32)rc*(s32)(k*7))>>15);
			s16 py=hy+(s16)(((s32)rs*(s32)(k*7))>>15);
			if(px<minx || py<miny || px>maxx || py>maxy) break;
			Pool_DrawAimDot((s16)(TABLE_OFF_X+px),(s16)(TABLE_OFF_Y+py),12);
		}
	}
}


#if !POOL_ROM_ONLY_BALL_RENDERER
static u8 BallRenderDirty(u8 i, u8 sz, u8* out_frame_key){
	BallRenderCache* c=&gRenderCache[i];
	Ball* b=&gBall[i];
	u8 frame_key;
	u8 cached_size=(u8)(c->state&RENDER_CACHE_SIZE_MASK);

	if(!(c->state&RENDER_CACHE_VALID) || cached_size!=sz){
		*out_frame_key=BallVisualFrameKey(b);
		return 1;
	}
	/* Stopped balls do not need frame-key work. They keep the last ROM-frame
	 * selection until physics changes their orientation again.
	 */
	if(!b->active && !(c->state&RENDER_CACHE_ACTIVE)){
		*out_frame_key=c->frame_key;
		return 0;
	}
	frame_key=BallVisualFrameKey(b);
	*out_frame_key=frame_key;
	if(c->frame_key!=frame_key) return 1;
	if(b->active) c->state|=RENDER_CACHE_ACTIVE;
	else c->state&=(u8)~RENDER_CACHE_ACTIVE;
	return 0;
}

static void RememberBallRender(u8 i, u8 sz, u8 frame_key){
	BallRenderCache* c=&gRenderCache[i];
	c->frame_key=frame_key;
	c->state=(u8)(RENDER_CACHE_VALID | (sz&RENDER_CACHE_SIZE_MASK));
	if(gBall[i].active) c->state|=RENDER_CACHE_ACTIVE;
}
#endif

#if !POOL_ROM_ONLY_BALL_RENDERER
static u8 get_packed_px(const u8* src, u8 w, u8 x, u8 y){
	u16 idx=(u16)y*(u16)w+(u16)x;
	u8 v=src[idx>>1];
	return (idx&1)?(u8)(v&0x0f):(u8)(v>>4);
}

static void set_packed_px(u8* dst, u8 w, u8 x, u8 y, u8 col){
	u16 idx=(u16)y*(u16)w+(u16)x;
	u8* p=&dst[idx>>1];
	if(idx&1) *p=(u8)((*p&0xf0)|(col&0x0f));
	else *p=(u8)((*p&0x0f)|((col&0x0f)<<4));
}

static void CopyPackedIntoFrame(u8* dst16, const u8* src, u8 src_px, u8 ox, u8 oy){
	u8 x,y;
	for(y=0;y<src_px;y++){
		for(x=0;x<src_px;x++){
			set_packed_px(dst16,BALL_RENDER_FRAME_PX,(u8)(ox+x),(u8)(oy+y),get_packed_px(src,src_px,x,y));
		}
	}
}

static void RenderBallImageFromFrame(u8 i, u8 frame_key, u8* buf, u8 ball_px){
	Ball tmp=gBall[i];
	u8 small[BALL_TILE_BYTES_16];
	u8 base=Pool_BallBaseColor(tmp.number,(BallKind)tmp.kind);
	u8 shade=Pool_BallShadeColor(tmp.number,(BallKind)tmp.kind);
	u8 white_shade=Pool_BallWhiteShadeColor();
	u8 off=(u8)((BALL_RENDER_FRAME_PX-ball_px)>>1);
	u16 k;

	for(k=0;k<BALL_RENDER_FRAME_BYTES;k++) buf[k]=0;

	/* Render from the frame-center normal, not the raw live normal.  This keeps
	 * the generated fallback visually identical to a ROM atlas addressed by the
	 * same frame_key, which is important when testing stripe continuity.
	 */
	if(tmp.kind==BALL_STRIPE){
		Pool_StripeFrameNormal(frame_key,&tmp.nx,&tmp.ny,&tmp.nz);
		/* Real striped balls are white balls with a colored spherical belt, not
		 * colored balls with a white decal.  Separate white/stripe shading avoids
		 * the flat-oval look common in older pool games.
		 */
		Billiards_RenderBallStripeShaded_Scaled(&tmp,&gTpl,small,
			POOL_COL_BALL_WHITE,base,white_shade,shade,64,ball_px);
	}else{
		Pool_SpotFrameNormal(frame_key,&tmp.nx,&tmp.ny,&tmp.nz);
		if(tmp.kind==BALL_EIGHT){
			Billiards_RenderBallSolidSpot_Scaled(&tmp,&gTpl,small,base,POOL_COL_BALL_WHITE,base,shade,208,0,ball_px);
		}else if(tmp.kind==BALL_CUE){
			Billiards_RenderBallSolidSpot_Scaled(&tmp,&gTpl,small,POOL_COL_BALL_WHITE,POOL_COL_BALL_WHITE,POOL_COL_BALL_WHITE,white_shade,255,0,ball_px);
		}else{
			Billiards_RenderBallSolidSpot_Scaled(&tmp,&gTpl,small,base,POOL_COL_BALL_WHITE,base,shade,208,0,ball_px);
		}
	}

	CopyPackedIntoFrame(buf,small,ball_px,off,off);
}
#endif

static u8 UseStaticRackVisual(void){
#if defined(POOL_FLAT3D_DEMO)
 return 0; /* Faceted balls already render directly; no baked rack is needed. */
#else
 if(gState==GS_NET_WAIT)return 0;
#if POOL_SPI_BITMAP
	if(gState==GS_MENU || gState==GS_HELP || gState==GS_NET_WAIT || gState==GS_PRACTICE_OPTIONS)return 0;
#endif
	if(gM.break_done) return 0;
	if(gState==GS_PHYSICS || gState==GS_TURN_END || gState==GS_BREAK_OPTION ||
	   gState==GS_GAME_OVER) return 0;
	if(gState==GS_PAUSED && gResumeState==GS_PHYSICS) return 0;
	return 1;
#endif /* POOL_FLAT3D_DEMO */
}

static void RenderBalls(u8 static_rack){
 if(gState==GS_NET_WAIT){for(u8 i=0;i<MAX_BALLS;i++)Pool_HideBall(i);return;}
	u8 i;
	for(i=0;i<MAX_BALLS;i++){
		s16 sx,sy;
#if POOL_SPI_BITMAP
		if(gState==GS_GAME_OVER ||
#if !defined(POOL_FLAT3D_DEMO)
     gState==GS_MENU ||
#endif
     gState==GS_HELP || gState==GS_NET_WAIT || gState==GS_PRACTICE_OPTIONS){Pool_HideBall(i);continue;}
		if(gState==GS_PRACTICE_EDIT && i==gPracticeBall){
			Pool_LoadBallFrame4bpp(i,gBall[i].kind,gBall[i].number,0,8,8);
			Pool_StampBallBlock(i,TABLE_OFF_X+gPlaceX-BALL_RADIUS,TABLE_OFF_Y+gPlaceY-BALL_RADIUS,8);
			continue;
		}
#endif
		Pool_SetBallMotionPriority(i,(u8)(gBall[i].active || gBall[i].drop_t || Billiards_IsAirborne(&gBall[i])));
		if(static_rack && i){
			Pool_HideBall(i);
			continue;
		}
		s16 shadow_sy;
		s16 stamp_x,stamp_y;
		u8 sz;
		if(gBall[i].pocketed && !gBall[i].drop_t){
			Pool_HideBall(i);
			continue;
		}
		Billiards_GetRenderXYSize(&gBall[i],
#if POOL_ROM_ONLY_BALL_RENDERER
			0,
#else
			gPk,
#endif
			6,&sx,&sy,&sz);
		sx+=(s16)TABLE_OFF_X;
		sy+=(s16)TABLE_OFF_Y;
		shadow_sy=sy;
		/* Small pseudo-3D lift: collision coordinates remain top-down while the
		 * sprite rises a few scanlines to make jump state visible on hardware. */
		if(gBall[i].z_q8>0) sy-=(s16)(gBall[i].z_q8>>10);
		stamp_x=(s16)(sx-((BALL_RENDER_FRAME_PX-sz)>>1));
		stamp_y=(s16)(sy-((BALL_RENDER_FRAME_PX-sz)>>1));
		{
			u8 frame_key;
#if POOL_ROM_ONLY_BALL_RENDERER
			u8 loaded;
			#if defined(POOL_FLAT3D_TITLE)
            frame_key=0; /* Live facets do not use sprite orientation bins. */
#else
            frame_key=CachedBallVisualFrameKey(i);
#endif
			loaded=Pool_LoadBallFrame4bpp(i,gBall[i].kind,gBall[i].number,
				frame_key,BALL_RENDER_FRAME_PX,sz);
			if(!loaded) Pool_HideBall(i);
#else
			if(BallRenderDirty(i,sz,&frame_key)){
				u8 loaded=Pool_LoadBallFrame4bpp(i,gBall[i].kind,gBall[i].number,
					frame_key,BALL_RENDER_FRAME_PX,sz);
				if(!loaded){
					u8 buf[BALL_RENDER_FRAME_BYTES];
					if(!(sz==BALL_DIAM && Pool_BuildStripeAtlasFrame4bpp(gBall[i].number,(BallKind)gBall[i].kind,frame_key,buf))){
						RenderBallImageFromFrame(i,frame_key,buf,sz);
					}
					Pool_LoadBallRamTiles4bpp(i,buf,BALL_RENDER_FRAME_PX);
				}
				RememberBallRender(i,sz,frame_key);
			}
#endif
		}
		if(!gBall[i].pocketed) Pool_DrawBallShadow((s16)(sx+1),(s16)(shadow_sy+2),sz);
		Pool_StampBallBlock(i,stamp_x,stamp_y,BALL_RENDER_FRAME_PX);
	}
}

static const char* GroupLabel(Group g){
	if(g==GRP_SOLIDS) return PSTR("SOLIDS");
	if(g==GRP_STRIPES) return PSTR("STRIPES");
	return PSTR("OPEN");
}

static const char kFoulLabels[] PROGMEM =
	"\0FOUL SCRATCH\0FOUL NO HIT\0FOUL WRONG FIRST\0FOUL NO RAIL\0ILLEGAL BREAK\0"
	"8 BALL EARLY\0WRONG 8 POCKET\0FOUL SCOOP\0FOUL PUSH\0BALL OFF TABLE\08 BALL OFF TABLE";

static const char* FoulLabel(FoulReason f){
	return NthPstr(kFoulLabels, (u8)f<=FOUL_EIGHT_OFF_TABLE ? (u8)f : 0);
}

static void U8ToThreeDigits(u8 value, char out[4]){
	out[0]=(char)('0'+value/100);
	out[1]=(char)('0'+(value/10)%10);
	out[2]=(char)('0'+value%10);
	out[3]=0;
}

static const char* EnglishVerticalLabel(void){
	if(gM.ey>20) return PSTR("TOP");
	if(gM.ey<-20) return PSTR("DRAW");
	return PSTR("CENTER");
}

static const char* EnglishSideLabel(void){
	if(gM.ex>20) return PSTR("RIGHT");
	if(gM.ex<-20) return PSTR("LEFT");
	return PSTR("NONE");
}

static void U8ToTwoDigits(u8 value, char out[3]){
	if(value>99) value=99;
	out[0]=(char)('0'+value/10);
	out[1]=(char)('0'+value%10);
	out[2]=0;
}

static u8 RaceToValue(void){
	return (gRaceIndex==0)?1:((gRaceIndex==1)?3:5);
}

static void CycleRace(s8 direction){
	if(direction>0) gRaceIndex=(u8)((gRaceIndex+1U)%3U);
	else gRaceIndex=(gRaceIndex==0)?2:(u8)(gRaceIndex-1U);
}

static void DrawRaceLabel(u8 x, u8 y){
	char race[7]={'R','A','C','E',' ','1',0};
	race[5]=(char)('0'+RaceToValue());
	Pool_DrawHudText(x,y,race);
}

static void DrawMatchScoreCompact(u8 x, u8 y){
	char score[4];
	score[0]=(char)('0'+gRackWins[0]);
	score[1]=POOL_SPI_BITMAP?'-':'V';
	score[2]=(char)('0'+gRackWins[1]);
	score[3]=0;
	Pool_DrawHudText(x,y,score);
}

static void DrawShotHud(void){
#if POOL_SPI_BITMAP
	char line[19];
	const char* layout=PSTR("PWR 000 AIM 000.00");
	for(u8 i=0;i<sizeof line;i++)line[i]=pgm_read_byte(layout+i);
	u8 power=(u16)gM.power*2/5;
	U8ToThreeDigits(power,line+4);line[7]=' ';
	line[12]='0'+gM.angle_deg/100;line[13]='0'+(gM.angle_deg/10)%10;line[14]='0'+gM.angle_deg%10;
	u8 fraction=gFineQuarter*25;line[16]='0'+fraction/10;line[17]='0'+fraction%10;
	Pool_DrawHudText(0,3,line);
#else
	char pwr[4];
	char elev[3];
	U8ToThreeDigits(gM.power,pwr);
	U8ToTwoDigits(gM.elevation_deg,elev);
	Pool_DrawHudText_P(0,3,PSTR("PWR"));
	Pool_DrawHudText(4,3,pwr);
	Pool_DrawHudText_P(9,3,PSTR("ELV"));
	Pool_DrawHudText(13,3,elev);
#endif
}

static u8 AnyBallAirborne(void){
	u8 i;
	for(i=0;i<MAX_BALLS;i++) if(Billiards_IsAirborne(&gBall[i])) return 1;
	return 0;
}

#if POOL_ROM_ONLY_BALL_RENDERER && POOL_SHOW_RENDER_STATS
static void DrawRenderStats(void){
	char n[3];
	Pool_DrawHudText_P(0,3,PSTR("RAM"));
	U8ToTwoDigits(Pool_RenderLastRamTiles(),n);
	Pool_DrawHudText(4,3,n);
	Pool_DrawHudText_P(7,3,PSTR("PEAK"));
	U8ToTwoDigits(Pool_RenderPeakRamTiles(),n);
	Pool_DrawHudText(12,3,n);
	Pool_DrawHudText_P(15,3,PSTR("SKIP"));
	U8ToTwoDigits(Pool_RenderRejectedSprites(),n);
	Pool_DrawHudText(20,3,n);
}
#endif

#if POOL_UZENET
/* Compact Uzebus PS/2 Set-2 keyboard reader on Port 2 for online chat. */
#define KBD_F_BREAK  1u
#define KBD_F_EXT    2u
#define KBD_F_X_HELD 4u

/* Set-2 make scancodes 0x15..0x5A mapped to uppercase HUD-safe ASCII. */
static const u8 kKbdSet2[0x5B - 0x15] PROGMEM = {
	'Q','1', 0,  0,  0, 'Z','S','A','W','2', 0,  0, 'C','X','D','E', /* 15..24 */
	'4','3', 0,  0, ' ','V','F','T','R','5', 0,  0, 'N','B','H','G', /* 25..34 */
	'Y','6', 0,  0,  0, 'M','J','U','7','8', 0,  0, ' ','K','I','O', /* 35..44 */
	'0','9', 0,  0, '.',' ','L',' ','P','-', 0,  0,  0,  0,  0,  0,  /* 45..54 */
	 0,  0,  0,  0,  0, '\r'                                          /* 55..5A */
};
/* Non-chat keyboard controls: {scancode|(ext?0x80:0)} parallel to button mask. */
static const u8 kKbdCtrlSc[10] PROGMEM = {0xF5,0xF2,0xEB,0xF4,0x12,0x59,0x14,0x11,0x0D,0x76};
static const u16 kKbdCtrlBtn[10] PROGMEM = {
	BTN_UP,BTN_DOWN,BTN_LEFT,BTN_RIGHT,BTN_Y,BTN_Y,BTN_A,BTN_B,BTN_SELECT,BTN_START
};

#if defined(__AVR__) && POOL_SPI_BITMAP
static u8 PoolKbd_ReadByte(void){
	u8 data=0, cmd=0x01; /* KB_SEND_END */
	JOYPAD_OUT_PORT&=(u8)~_BV(JOYPAD_CLOCK_PIN);
	JOYPAD_OUT_PORT|=_BV(JOYPAD_LATCH_PIN);
	for(u8 d=0;d<5;d++) asm volatile("lpm\n\tlpm\n\t");
	JOYPAD_OUT_PORT&=(u8)~_BV(JOYPAD_LATCH_PIN);
	JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
	for(u8 d=0;d<5;d++) asm volatile("lpm\n\tlpm\n\t");
	for(u8 i=0;i<8;i++){
		data<<=1;
		if(cmd&0x80) JOYPAD_OUT_PORT|=_BV(JOYPAD_LATCH_PIN);
		else JOYPAD_OUT_PORT&=(u8)~_BV(JOYPAD_LATCH_PIN);
		JOYPAD_OUT_PORT&=(u8)~_BV(JOYPAD_CLOCK_PIN);
		cmd<<=1;
		asm volatile("lpm\n\t");
		if(JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN)) data|=1;
		JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
	}
	JOYPAD_OUT_PORT&=(u8)~_BV(JOYPAD_LATCH_PIN);
	return data;
}
#elif defined(POOL_HOST_PREVIEW)
extern u8 PoolKbd_HostRead(void) __attribute__((weak));
static u8 PoolKbd_ReadByte(void){return PoolKbd_HostRead ? PoolKbd_HostRead() : 0;}
#else
static u8 PoolKbd_ReadByte(void){return 0;}
#endif

static void PoolChat_Reset(void){
	gChatEdit=gChatLen=gChatShowTicks=gChatSender=gNetChatSlot=0;
	gKbdState&=KBD_F_PROBED;gKbdJoy=0;gChatTx[0]=gChatRx[0]=0;
}

static void PoolChat_HandleKey(u8 sc, u8 ext, u8 up){
	if(!gChatEdit){
		u8 key=(u8)(sc|(ext?0x80:0));
		for(u8 i=0;i<10;i++){
			if(pgm_read_byte(&kKbdCtrlSc[i])==key){
				u16 btn=pgm_read_word(&kKbdCtrlBtn[i]);
				if(up)gKbdJoy&=(u16)~btn;else gKbdJoy|=btn;
				return;
			}
		}
		if(up)return;
		if(sc==0x5A){
			if(!PoolNet_ChatBusy()){gChatEdit=1;gChatLen=0;gChatTx[0]=0;gKbdJoy=0;}
			return;
		}
	}else{
		if(up)return;
		if(sc==0x76){gChatEdit=gChatLen=0;return;}
		if(sc==0x5A){
			while(gChatLen && gChatTx[gChatLen-1]==' ')gChatLen--;
			gChatTx[gChatLen]=0;
			if(gChatLen && PoolNet_ChatSend(gChatLen)){
				memcpy(gChatRx,gChatTx,gChatLen+1);
				gChatSender=2;gChatShowTicks=90;PoolAudio_QueueMenu();
			}
			gChatEdit=gChatLen=0;return;
		}
		if(!ext && sc==0x66){
			if(gChatLen)gChatTx[--gChatLen]=0;else gChatEdit=0;
			return;
		}
	}
	if(!ext && sc>=0x15 && sc<0x5A && gChatLen<POOL_CHAT_MAX){
		u8 ch=pgm_read_byte(&kKbdSet2[sc-0x15]);
		if(ch && ch!='\r' && (ch!=' ' || gChatLen)){
			if(!gChatEdit){if(PoolNet_ChatBusy())return;gChatEdit=1;gChatLen=0;gKbdJoy=0;}
			gChatTx[gChatLen++]=(char)ch;gChatTx[gChatLen]=0;
		}
	}
}

static void PoolChat_PollKeyboard(void){
	u8 clk=Pool_VideoClock();
	if((u8)(clk-gChatLastClk)>=4){gChatLastClk=clk;if(gChatShowTicks)gChatShowTicks--;}
	u8 sender=0;
	if(PoolNet_ChatTake(&sender)){gChatSender=sender;gChatShowTicks=150;PoolAudio_QueueMenu();}
	gKbdState|=KBD_F_PROBED;
	for(u8 n=0;n<4;n++){
		u8 sc=PoolKbd_ReadByte();
		if(!sc || sc==0xFF)break;
		if(sc==0xE0){gKbdState|=KBD_F_EXT;continue;}
		if(sc==0xF0){gKbdState|=KBD_F_BREAK;continue;}
		u8 st=gKbdState;gKbdState&=(u8)~(KBD_F_EXT|KBD_F_BREAK);
		PoolChat_HandleKey(sc,(st&KBD_F_EXT)!=0,(st&KBD_F_BREAK)!=0);
	}
}

static void PoolChat_DrawBar(void){
#if POOL_SPI_BITMAP
	if(!gChatEdit && !gChatShowTicks)return;
	for(u8 x=3;x<24;x++)vram[PoolVramIndex(x,16)]=POOL_TILE_BASE+POOL_TILE_HUD;
	if(gChatEdit){
		Pool_DrawHudText_P(0,16,PSTR("CHAT-"));
		if(gChatLen)Pool_DrawHudText(5,16,gChatTx);
		if((Pool_VideoClock()&16)==0)Pool_DrawHudText_P((u8)(5+gChatLen),16,PSTR("-"));
	}else{
		Pool_DrawHudText_P(0,16,gChatSender==2?PSTR("ME-"):(gChatSender?PSTR("P2-"):PSTR("P1-")));
		Pool_DrawHudText(4,16,gChatRx);
	}
#endif
}
#endif

#if POOL_SPI_BITMAP
static u8 TitleMode(void){
#if POOL_UZENET
	return gNetSelected;
#else
	if(gPractice&PRACTICE_SELECTED)return TITLE_PRACTICE;
#if POOL_CPU_PLAYER
	return gVsCpu;
#else
	return 0;
#endif
#endif
}

static void ClearMenuPanel(void){
 for(u8 y=4;y<16;y++)for(u8 x=0;x<24;x++)vram[PoolVramIndex(x,y)]=POOL_TILE_BASE+POOL_TILE_HUD;
}
static void EnterInstructions(void){gState=GS_HELP;gPlaceX=gPlaceY=0;}
static const char Instructions[] PROGMEM=
 "8 BALL RULES\0POCKET YOUR GROUP\0SOLIDS OR STRIPES\0THEN CALL THE EIGHT\0EARLY EIGHT LOSES\0FOUL BALL IN HAND\0RACE TO 1 3 OR 5\0"
 "JOYPAD\0DPAD AIM AND POWER\0A FINE  B FAST\0Y SHOOT\0SELECT SPIN THEN ELEV\0DPAD PLACE Y CONFIRM\0START PAUSE B BACK\0"
 "MOUSE\0MOUSE X AIM Y POWER\0LEFT SHOOT OR SELECT\0RIGHT SPIN OR BACK\0BOTH BUTTONS PAUSE\0SOLO USE EITHER PORT\02P P1 PORT1 P2 PORT2\0"
 "PRACTICE\0L R CHOOSE BALL\0DPAD MOVE Y PLACE\0SEL CLEAR B HIDE X GO\0X EDIT L RETRY\0Y RETRY X EDIT A PLAY\0MOUSE RIGHT OPTIONS\0"
 "EXTRA CONTROLS\0B RESET SPIN OR ELEV\0CALL DPAD Y CONFIRM\0MOUSE RIGHT NEXT\0MOUSE LEFT CONFIRM\0PAUSE START RESUME\0PAUSE SELECT TITLE\0"
 "MOUSE PRACTICE\0EDITOR LEFT PLACE\0RIGHT OPTIONS BOTH AIM\0AFTER SHOT LEFT RETRY\0RIGHT EDIT BOTH PLAY\0PAUSED LEFT RESUME\0RIGHT TITLE BOTH RETRY\0";
static const char* NextInstruction(const char* p){while(pgm_read_byte(p++));return p;}
static void DrawInstructions(void){
 const char* p=Instructions;
 for(u8 i=0;i<gPlaceX*7;i++)p=NextInstruction(p);
 ClearMenuPanel();Pool_DrawHudText_P(4,0,p);p=NextInstruction(p);
 for(u8 i=0;i<6;i++){Pool_DrawHudText_P(1,3+i*2,p);p=NextInstruction(p);}
 Pool_DrawHudText_P(0,16,PSTR("LR CLICK NEXT B BACK"));
 char page[2]={'1'+gPlaceX,0};Pool_DrawHudText(20,16,page);
}

#if POOL_UZENET
static const char kNetMsgs[] PROGMEM =
	"LINKING MODULE\0CONNECTING\0WAITING FOR OPPONENT\0"
	"CHECKING STATUS\0LOADING PLAYERS\0NETWORK NOT READY\0"
	"UART LINK ERROR\0NO MODULE REPLY\0TIMED OUT\0"
	"CONNECTION FAILED";
#endif

static void DrawHudStatus(void){
	if(gState==GS_MENU){
#if defined(POOL_FLAT3D_TITLE)
#if defined(POOL_FLAT3D_DEMO)
  TitleDemoTick();
#endif
		Pool_DrawTitleMenu(gPlaceX,gRaceIndex);
#if defined(POOL_FLAT3D_DEMO)
  if(gM.turn_pocket_any)RenderCueStickVisual(gM.turn_pocket_any>36);
#endif
#else
		ClearMenuPanel();
		Pool_DrawHudText_P(4,0,PSTR("UZE 8 BALL"));
		Pool_DrawHudText_P(1,2,PSTR("CHOOSE YOUR GAME"));
		Pool_DrawHudText_P(5,5,PSTR("LOCAL MATCH"));
#if POOL_UZENET
		Pool_DrawHudText_P(5,7,PSTR("ONLINE MATCH"));
#elif POOL_CPU_PLAYER
		Pool_DrawHudText_P(5,7,PSTR("VS CPU"));
#endif
		Pool_DrawHudText_P(5,5+2*TITLE_PRACTICE,PSTR("PRACTICE"));
		DrawRaceLabel(5,5+2*TITLE_RACE);
		Pool_DrawHudText_P(5,5+2*TITLE_INSTRUCTIONS,PSTR("INSTRUCTIONS"));
		Pool_DrawGhostCue(0,24,40+gPlaceX*16,8);
		Pool_DrawHudText_P(1,16,gPlaceX==TITLE_RACE?PSTR("LEFT RIGHT CHANGE"):PSTR("UP DOWN Y SELECT"));
#endif /* POOL_FLAT3D_TITLE */
		return;
	}
	if(gState==GS_HELP){DrawInstructions();return;}

#if POOL_UZENET
	if(gState==GS_NET_WAIT){
  u8 p=PoolNet_Phase();
  char *st=(char*)gBall+42;
  ClearMenuPanel();
  Pool_DrawHudText_P(4,0,PSTR("UZENET 8 BALL"));
  DrawRaceLabel(6,1);
  if(p==PN_FAILED){
   Pool_DrawHudText_P(4,5,PSTR("DISCONNECTED"));
   if(st[0])Pool_DrawHudText(2,7,st);
   else{
    u8 err=PoolNet_Error();
    u8 idx=err==3?5:(err==9?6:(err==10?7:(err==11?8:9)));
    Pool_DrawHudText_P(2,7,NthPstr(kNetMsgs,idx));
   }
   Pool_DrawHudText_P(1,16,PSTR("Y RETRY    B TITLE"));
  }else if(gNetFrames<2){
   if(st[0])Pool_DrawHudText(2,6,st);
   else{
    u8 idx=(p<=PN_BAUD_WAIT)?0:(p==PN_START?1:(p==PN_MATCH?2:(p==PN_FAIL_STATUS?3:4)));
    Pool_DrawHudText_P(1,6,NthPstr(kNetMsgs,idx));
   }
   u8 dots=(u8)((Pool_VideoClock()>>4)&3);
   if(dots)Pool_DrawHudText_P(9,8,PSTR("...")+(3-dots));
   Pool_DrawHudText_P(6,16,PSTR("B CANCEL"));
  }else{
   Pool_DrawHudText_P(5,2,PSTR("MATCH FOUND"));
   Pool_DrawHudText_P(2,5,PoolNet_Seat()==0?PSTR("P1 YOU"):PSTR("P1"));
   if(*(char*)gBall)Pool_DrawHudText(2,6,(char*)gBall);
   else Pool_DrawHudText_P(2,6,PSTR("PLAYER 1"));
   Pool_DrawHudText_P(10,8,PSTR("VS"));
   Pool_DrawHudText_P(2,10,PoolNet_Seat()==1?PSTR("P2 YOU"):PSTR("P2"));
   if(*((char*)gBall+21))Pool_DrawHudText(2,11,(char*)gBall+21);
   else Pool_DrawHudText_P(2,11,PSTR("PLAYER 2"));
   Pool_DrawHudText_P(5,13,PSTR("STARTING..."));
   Pool_DrawHudText_P(6,16,PSTR("B CANCEL"));
  }
  return;
 }
#endif
	if(gState==GS_PAUSED){
		Pool_DrawHudText_P(6,0,PSTR("PAUSED"));
		Pool_DrawHudText_P(3,1,PSTR("START RESUME"));
		Pool_DrawHudText_P(3,2,PSTR("SELECT TITLE"));
		return;
	}
 if(gState==GS_PRACTICE_OPTIONS){
  for(u8 y=5;y<13;y++)for(u8 x=2;x<22;x++)vram[PoolVramIndex(x,y)]=POOL_TILE_BASE+POOL_TILE_HUD;
  Pool_DrawHudText_P(4,5,PSTR("NEXT BALL"));Pool_DrawHudText_P(4,7,PSTR("HIDE BALL"));
  Pool_DrawHudText_P(4,9,PSTR("CLEAR TABLE"));Pool_DrawHudText_P(4,11,PSTR("AIM"));
  Pool_DrawGhostCue(0,16,40+gPlaceX*16,8);return;
 }
	if(gState==GS_PRACTICE_EDIT){
		char number[3];U8ToTwoDigits(gBall[gPracticeBall].number,number);
		Pool_DrawHudText_P(0,0,PSTR("EDIT BALL"));Pool_DrawHudText(10,0,number);
		Pool_DrawHudText_P(13,0,gBall[gPracticeBall].pocketed?PSTR("OUT"):PSTR("IN"));
return;
	}
	if(gState==GS_PRACTICE_REVIEW){
		Pool_DrawHudText_P(0,0,PSTR("SHOT COMPLETE"));
return;
	}
	if(gState==GS_GAME_OVER){
		for(u8 y=7;y<12;y++)for(u8 x=4;x<20;x++)vram[PoolVramIndex(x,y)]=POOL_TILE_BASE+POOL_TILE_HUD;
		Pool_DrawHudText_P(5,8,(gMatchFlags&MATCH_FLAG_OVER)?PSTR("MATCH COMPLETE"):PSTR("RACK COMPLETE"));
		Pool_DrawHudText_P(7,9,gWinner?PSTR("PLAYER TWO"):PSTR("PLAYER ONE"));
		Pool_DrawHudText_P(7,10,(gMatchFlags&MATCH_FLAG_OVER)?PSTR("Y REMATCH"):PSTR("Y NEXT RACK"));
		Pool_DrawHudText_P(0,0,gWinner?PSTR("P2 WINS"):PSTR("P1 WINS"));
		Pool_DrawHudText_P(8,0,(gMatchFlags&MATCH_FLAG_OVER)?PSTR("MATCH"):PSTR("RACK"));
		Pool_DrawHudText_P(0,1,PSTR("SCORE"));DrawMatchScoreCompact(6,1);DrawRaceLabel(11,1);
		Pool_DrawHudText_P(0,2,(gMatchFlags&MATCH_FLAG_OVER)?PSTR("Y REMATCH"):
			(gNextBreaker?PSTR("Y NEXT RACK P2 BREAK"):PSTR("Y NEXT RACK P1 BREAK")));
		Pool_DrawHudText_P(0,3,gLastFoul?FoulLabel(gLastFoul):PSTR("B TITLE"));return;
	}
	if(gState==GS_BREAK_OPTION){
		Pool_DrawHudText_P(0,0,gBreakOption==BREAK_OPTION_ILLEGAL?PSTR("ILLEGAL BREAK"):PSTR("8 BALL ON BREAK"));
		Pool_DrawHudText_P(0,1,PSTR("Y ACCEPT START RERACK"));return;
	}
	if(gPractice&PRACTICE_ACTIVE){
		Pool_DrawHudText_P(0,0,PSTR("PRACTICE"));
	}else{
		Pool_DrawHudText_P(0,0,gM.player?(CpuTurnActive()?PSTR("CPU"):PSTR("P2")):PSTR("P1"));
		Pool_DrawHudText_P(3,0,GroupLabel(gM.group[gM.player]));
		if(gM.group[gM.player]!=GRP_UNKNOWN){
			char left[2];left[1]=0;
			left[0]='0'+count_remaining(gM.group[gM.player]==GRP_SOLIDS?BALL_SOLID:BALL_STRIPE);
			Pool_DrawHudText(11,0,left);Pool_DrawHudText_P(13,0,PSTR("LEFT"));
		}
		Pool_DrawHudText_P(0,1,PSTR("SCORE"));DrawMatchScoreCompact(6,1);DrawRaceLabel(11,1);
	}
	const char* prompt=PSTR("AIM");
	if(gState==GS_PLACE_CUE)prompt=PSTR("PLACE CUE");
	else if(gState==GS_CALL_POCKET)prompt=CalledPocketLabel(gM.called_pocket);
	else if(gState==GS_ENGLISH)prompt=PSTR("SPIN");
	else if(gState==GS_ELEVATION)prompt=PSTR("ELEV");
	else if(gState==GS_PHYSICS)prompt=AnyBallAirborne()?PSTR("AIRBORNE"):PSTR("ROLLING");
	else if(gState==GS_SHOT_ANIM)prompt=PSTR("CUE STRIKE");
	u8 warning=0;
	if(gState==GS_AIM || gState==GS_ENGLISH || gState==GS_ELEVATION){
		warning=ClassifyFullShotSetup(gM.angle_deg,gM.power,gM.ex,gM.ey,gM.elevation_deg);
		if(warning)prompt=warning&SHOT_EVENT_SCOOP?PSTR("SCOOP FOUL"):
			(warning&SHOT_EVENT_PUSH?PSTR("PUSH FOUL"):PSTR("MISCUE RISK"));
		else if(gState==GS_AIM && PlayerOnEight(gM.player))prompt=PSTR("EIGHT CALLED");
	}
	Pool_DrawHudText_P(0,2,prompt);
	if(!warning){
		if(gState==GS_ENGLISH){Pool_DrawHudText_P(5,2,EnglishVerticalLabel());Pool_DrawHudText_P(12,2,EnglishSideLabel());}
		if(gState==GS_ELEVATION){char elev[3];U8ToTwoDigits(gM.elevation_deg,elev);Pool_DrawHudText(5,2,elev);}
		if(gState==GS_AIM && PlayerOnEight(gM.player))Pool_DrawHudText_P(11,2,CalledPocketCode(gM.called_pocket));
	}
	if(gState==GS_AIM || gState==GS_SHOT_ANIM)DrawShotHud();
	if(gLastFoul && gState==GS_PLACE_CUE && !(gPractice&PRACTICE_ACTIVE))Pool_DrawHudText_P(0,3,FoulLabel(gLastFoul));
}
#else
static void DrawHudStatus(void){
#if POOL_UZENET
	if(gState==GS_NET_WAIT){
		u8 phase=PoolNet_Phase();
		Pool_DrawHudText_P(5,0,PSTR("UZENET 8 BALL"));
		Pool_DrawHudText_P(0,1,phase==PN_FAILED?PSTR("CONNECTION FAILED"):
			(phase==PN_CLOSING?PSTR("LEAVING SESSION"):
			(phase==PN_MATCH?PSTR("WAITING FOR PLAYER"):PSTR("CONNECTING"))));
		if(phase==PN_FAILED){
			char code[4];U8ToThreeDigits(PoolNet_Error(),code);
			Pool_DrawHudText_P(0,2,PSTR("ERROR"));Pool_DrawHudText(6,2,code);
		}
		Pool_DrawHudText_P(0,3,PSTR("B RETURN TO TITLE"));
		return;
	}
#endif
	if(gState==GS_MENU){
		Pool_DrawHudText_P(6,0,PSTR("UZE 8 BALL"));
#if POOL_UZENET
		Pool_DrawHudText_P(0,1,gNetSelected?PSTR("LEFT RIGHT  ONLINE"):PSTR("LEFT RIGHT  LOCAL"));
		Pool_DrawHudText_P(0,2,PSTR("START PLAY UP DN RACE"));
#elif POOL_CPU_PLAYER
		Pool_DrawHudText_P(2,1,gVsCpu?PSTR("START Y  1P VS CPU"):PSTR("START Y  TWO PLAYER"));
#else
		Pool_DrawHudText_P(2,1,PSTR("START OR Y  TWO PLAYER"));
#endif
#if !POOL_UZENET
		Pool_DrawHudText_P(0,2,PSTR("UP DOWN RACE SELECT HELP"));
#endif
		Pool_DrawHudText_P(3,3,POOL_SPI_BITMAP?PSTR("8 BALL"):PSTR("MODE 13"));
		DrawRaceLabel(12,3);
		return;
	}
	if(gState==GS_HELP){
		Pool_DrawHudText_P(7,0,PSTR("CONTROLS"));
		Pool_DrawHudText_P(1,1,PSTR("DPAD  AIM AND POWER"));
		Pool_DrawHudText_P(1,2,PSTR("SELECT  SPIN AND ELEV"));
		Pool_DrawHudText_P(1,3,PSTR("Y SHOOT  START PAUSE"));
		return;
	}
	if(gState==GS_PAUSED){
		Pool_DrawHudText_P(8,0,PSTR("PAUSED"));
		Pool_DrawHudText_P(4,1,PSTR("START  RESUME"));
		Pool_DrawHudText_P(4,2,PSTR("SELECT  TITLE"));
		return;
	}
	if(gState==GS_GAME_OVER){
#if POOL_CPU_PLAYER
		if(gVsCpu) Pool_DrawHudText_P(0,0,(gWinner==0)?
			((gMatchFlags&MATCH_FLAG_OVER)?PSTR("YOU WIN MATCH"):PSTR("YOU WIN RACK")):
			((gMatchFlags&MATCH_FLAG_OVER)?PSTR("CPU WINS MATCH"):PSTR("CPU WINS RACK")));
		else Pool_DrawHudText_P(0,0,(gWinner==0)?
			((gMatchFlags&MATCH_FLAG_OVER)?PSTR("P1 WINS MATCH"):PSTR("P1 WINS RACK")):
			((gMatchFlags&MATCH_FLAG_OVER)?PSTR("P2 WINS MATCH"):PSTR("P2 WINS RACK")));
#else
		Pool_DrawHudText_P(0,0,(gWinner==0)?
			((gMatchFlags&MATCH_FLAG_OVER)?PSTR("P1 WINS MATCH"):PSTR("P1 WINS RACK")):
			((gMatchFlags&MATCH_FLAG_OVER)?PSTR("P2 WINS MATCH"):PSTR("P2 WINS RACK")));
#endif
		Pool_DrawHudText_P(0,1,PSTR("SCORE"));
		DrawMatchScoreCompact(6,1);
		DrawRaceLabel(11,1);
		Pool_DrawHudText_P(0,2,(gMatchFlags&MATCH_FLAG_OVER)?PSTR("START NEW MATCH"):PSTR("START NEXT RACK"));
		if(gLastFoul!=FOUL_NONE) Pool_DrawHudText_P(0,3,FoulLabel(gLastFoul));
		return;
	}
	if(gState==GS_BREAK_OPTION){
		if(gBreakOption==BREAK_OPTION_ILLEGAL){
			Pool_DrawHudText_P(0,0,PSTR("ILLEGAL BREAK"));
			Pool_DrawHudText_P(0,1,PSTR("Y ACCEPT START RERACK"));
		}else if(gBreakOption==BREAK_OPTION_EIGHT){
			Pool_DrawHudText_P(0,0,PSTR("8 BALL ON BREAK"));
			Pool_DrawHudText_P(0,1,PSTR("Y SPOT START RERACK"));
		}else if(gBreakOption==BREAK_OPTION_EIGHT_SCRATCH){
			Pool_DrawHudText_P(0,0,PSTR("8 BALL AND SCRATCH"));
			Pool_DrawHudText_P(0,1,PSTR("Y SPOT BIH START RERACK"));
		}else{
			Pool_DrawHudText_P(0,0,PSTR("8 BALL ON FOUL BREAK"));
			Pool_DrawHudText_P(0,1,PSTR("Y SPOT BIH START RERACK"));
		}
		return;
	}
	Pool_DrawHudText_P(0,0,gM.player?(CpuTurnActive()?PSTR("CPU"):PSTR("P2")):PSTR("P1"));
	Pool_DrawHudText_P(3,0,GroupLabel(gM.group[gM.player]));
	DrawMatchScoreCompact(12,0);
	if(gState==GS_AIM || gState==GS_ENGLISH || gState==GS_ELEVATION ||
	   gState==GS_SHOT_ANIM){
		u8 setup=ClassifyFullShotSetup(gM.angle_deg,gM.power,gM.ex,gM.ey,gM.elevation_deg);
		if(setup&SHOT_EVENT_SCOOP) Pool_DrawHudText_P(17,0,PSTR("SCOOP"));
		else if(setup&SHOT_EVENT_PUSH) Pool_DrawHudText_P(17,0,PSTR("PUSH"));
		else if(setup&SHOT_EVENT_MISCUE) Pool_DrawHudText_P(17,0,PSTR("MISCUE"));
	}
	if(gState==GS_PLACE_CUE){
		Pool_DrawHudText_P(0,1,(gM.place_mode==PLACE_KITCHEN)?PSTR("BALL IN HAND KITCHEN"):PSTR("BALL IN HAND ANYWHERE"));
		Pool_DrawHudText_P(0,2,PSTR("Y PLACE"));
	}else if(gState==GS_CALL_POCKET){
		Pool_DrawHudText_P(0,1,PSTR("CALL 8 POCKET"));
		Pool_DrawHudText_P(14,1,CalledPocketLabel(gM.called_pocket));
		Pool_DrawHudText_P(0,2,PSTR("LEFT RIGHT  Y CONFIRM"));
	}else if(gState==GS_AIM){
		Pool_DrawHudText_P(0,1,PSTR("AIM  Y SHOOT B FAST"));
		if(PlayerOnEight(gM.player)){
			Pool_DrawHudText_P(0,2,PSTR("CALL"));
			Pool_DrawHudText_P(5,2,CalledPocketCode(gM.called_pocket));
			Pool_DrawHudText_P(8,2,PSTR("SELECT SPIN"));
		}else Pool_DrawHudText_P(0,2,PSTR("SELECT SPIN ELEV"));
		DrawShotHud();
	}else if(gState==GS_ENGLISH){
		Pool_DrawHudText_P(0,1,PSTR("SPIN"));
		Pool_DrawHudText_P(5,1,EnglishVerticalLabel());
		Pool_DrawHudText_P(12,1,EnglishSideLabel());
		Pool_DrawHudText_P(0,2,PSTR("Y SHOOT B CENTER SEL ELEV"));
		DrawShotHud();
	}else if(gState==GS_ELEVATION){
		Pool_DrawHudText_P(0,1,PSTR("CUE ELEVATION"));
		Pool_DrawHudText_P(0,2,PSTR("UP DOWN  B FLAT SEL AIM"));
		DrawShotHud();
	}else if(gState==GS_SHOT_ANIM){
		Pool_DrawHudText_P(0,1,PSTR("STRIKE"));
		Pool_DrawHudText_P(0,2,PSTR("START PAUSE"));
		DrawShotHud();
#if POOL_CPU_PLAYER
	}else if(gState==GS_CPU_THINK){
#if POOL_CPU_COMBO_SHOTS
		Pool_DrawHudText_P(0,1,(gCpuPlan==CPU_PLAN_DIRECT)?PSTR("CPU DIRECT SHOT"):
			((gCpuPlan==CPU_PLAN_COMBO)?PSTR("CPU COMBO SHOT"):
			((gCpuPlan==CPU_PLAN_BANK)?PSTR("CPU BANK SHOT"):PSTR("CPU SAFETY SHOT"))));
#else
		Pool_DrawHudText_P(0,1,(gCpuPlan==CPU_PLAN_DIRECT)?PSTR("CPU DIRECT SHOT"):
			((gCpuPlan==CPU_PLAN_BANK)?PSTR("CPU BANK SHOT"):PSTR("CPU SAFETY SHOT")));
#endif
		if(PlayerOnEight(gM.player)){
			Pool_DrawHudText_P(0,2,PSTR("CALL"));
			Pool_DrawHudText_P(5,2,CalledPocketCode(gM.called_pocket));
		}else Pool_DrawHudText_P(0,2,PSTR("THINKING"));
		DrawShotHud();
#endif
	}else if(gState==GS_PHYSICS){
		if(gTurnShotEvents&SHOT_EVENT_SCOOP) Pool_DrawHudText_P(0,1,PSTR("FOUL SCOOP"));
		else if(gTurnShotEvents&SHOT_EVENT_PUSH) Pool_DrawHudText_P(0,1,PSTR("FOUL PUSH"));
		else if((gTurnFlags&TURN_OFF_ANY)) Pool_DrawHudText_P(0,1,PSTR("BALL OFF TABLE"));
		else if(gTurnShotEvents&SHOT_EVENT_MISCUE) Pool_DrawHudText_P(0,1,PSTR("MISCUE"));
		else if(AnyBallAirborne()) Pool_DrawHudText_P(0,1,
			PSTR("AIRBORNE"));
		else Pool_DrawHudText_P(0,1,
			PSTR("ROLLING"));
	}else if(gLastFoul!=FOUL_NONE){
		Pool_DrawHudText_P(0,1,FoulLabel(gLastFoul));
	}
}

#endif /* POOL_SPI_BITMAP HUD */

static void UpdatePlaceCue(u16 j){
#if !POOL_ROM_ONLY_BALL_RENDERER
	u8 ghost[BALL_TILE_BYTES_16];
#endif
	if(j&BTN_LEFT) gPlaceX-=2;
	if(j&BTN_RIGHT) gPlaceX+=2;
	if(j&BTN_UP) gPlaceY-=2;
	if(j&BTN_DOWN) gPlaceY+=2;
	if(gPlaceX<BALL_RADIUS) gPlaceX=BALL_RADIUS;
	if(gPlaceX>TABLE_W-BALL_RADIUS) gPlaceX=TABLE_W-BALL_RADIUS;
	if(gPlaceY<BALL_RADIUS) gPlaceY=BALL_RADIUS;
	if(gPlaceY>TABLE_H-BALL_RADIUS) gPlaceY=TABLE_H-BALL_RADIUS;
#if POOL_ROM_ONLY_BALL_RENDERER
	Pool_DrawGhostCue(0,(s16)(TABLE_OFF_X+gPlaceX-BALL_RADIUS),(s16)(TABLE_OFF_Y+gPlaceY-BALL_RADIUS),BALL_DIAM);
#else
	MakeHudCueBall(ghost,0,0);
	Pool_DrawGhostCue(ghost,(s16)(TABLE_OFF_X+gPlaceX-BALL_RADIUS),(s16)(TABLE_OFF_Y+gPlaceY-BALL_RADIUS),BALL_DIAM);
#endif
	if(joy_press(j,BTN_Y) && PositionAllowedForCue(gPlaceX,gPlaceY,gM.place_mode)){
		Billiards_InitBall(&gBall[gM.cue_ball_idx],gPlaceX,gPlaceY,0,0,0,0,0);
		gBall[gM.cue_ball_idx].kind=BALL_CUE;
		gBall[gM.cue_ball_idx].id=gM.cue_ball_idx;
		gBall[gM.cue_ball_idx].number=0;
		gM.ball_in_hand=0;
		EnterShotSetup();
	}
}

static void FinishRack(u8 winner, FoulReason reason){
	gWinner=winner;
	gLastFoul=reason;
	if(winner<2 && gRackWins[winner]<9) gRackWins[winner]++;
	if(winner<2 && gRackWins[winner]>=RaceToValue())
		gMatchFlags|=MATCH_FLAG_OVER;
	else
		gMatchFlags&=(u8)~MATCH_FLAG_OVER;
	PoolAudio_QueueWin();
	gState=GS_GAME_OVER;
}

static void ResolveTurn(void){
	u8 me=gM.player;
	u8 opp=me^1;
	u8 my_group=0xff;
	u8 foul=0;
	u8 pocketed_mine=0;
	u8 remain_my=7;
	u8 on_eight_at_start=0;
	u8 was_break=(u8)(!gM.break_done);
	FoulReason foul_reason=FOUL_NONE;

	/* Driving the 8-ball off the table loses immediately, regardless of whether
	 * the player's group was already cleared. */
	if((gTurnFlags&TURN_OFF_EIGHT)){
		FinishRack(opp,FOUL_EIGHT_OFF_TABLE);
		return;
	}

	/* WPA-style simplification: the table remains open after the break. */
	if(!was_break && gM.group[me]==GRP_UNKNOWN && gM.group[opp]==GRP_UNKNOWN){
		if((gTurnFlags&TURN_POCKET_SOLID) ^ (gTurnFlags&TURN_POCKET_STRIPE)){
			gM.group[me]=(gTurnFlags&TURN_POCKET_SOLID)?GRP_SOLIDS:GRP_STRIPES;
			gM.group[opp]=(gM.group[me]==GRP_SOLIDS)?GRP_STRIPES:GRP_SOLIDS;
		}
	}

	if(!gM.break_done){
		u8 i,uniqRails=0;
		u8 legal_break;
		u8 scratch=(u8)((gTurnFlags&(TURN_POCKET_CUE|TURN_OFF_CUE))!=0);
		u8 other_foul=(u8)((gTurnShotEvents&(SHOT_EVENT_SCOOP|SHOT_EVENT_PUSH)) ||
			((gTurnFlags&TURN_OFF_ANY) && !scratch));
		for(i=1;i<MAX_BALLS;i++) if(_uze_ball_touched_rail_bits&(u16)(1U<<i)) uniqRails++;
		legal_break=(gM.turn_pocket_any || uniqRails>=4);
		gM.break_done=1;

		/* The 8-ball on a break is not an automatic win or loss. The breaker may
		 * spot it and accept the table or rerack. If the break also fouled, the
		 * choice belongs to the incoming player and includes ball in hand. */
		if(gTurnFlags&TURN_POCKET_EIGHT){
			if(scratch || other_foul){
				gM.player^=1;
				if(scratch){
					gLastFoul=FOUL_SCRATCH;
					gBreakOption=BREAK_OPTION_EIGHT_SCRATCH;
				}else{
					gLastFoul=(gTurnShotEvents&SHOT_EVENT_SCOOP)?FOUL_SCOOP:
						((gTurnShotEvents&SHOT_EVENT_PUSH)?FOUL_PUSH:FOUL_OFF_TABLE);
					gBreakOption=BREAK_OPTION_EIGHT_FOUL;
				}
			}else{
				gLastFoul=FOUL_NONE;
				gBreakOption=BREAK_OPTION_EIGHT;
			}
			if(scratch || other_foul) PoolAudio_QueueFoul();
			ResetGameTurnFlags();
#if POOL_CPU_PLAYER
			gCpuDelay=CPU_THINK_FRAMES;
#endif
			gState=GS_BREAK_OPTION;
			return;
		}
		if(scratch){
			gLastFoul=FOUL_SCRATCH;
			PoolAudio_QueueFoul();
			gM.player^=1;
			ResetGameTurnFlags();
			EnterPlaceCue(PLACE_KITCHEN);
			return;
		}
		if(other_foul){
			if(gTurnShotEvents&SHOT_EVENT_SCOOP) gLastFoul=FOUL_SCOOP;
			else if(gTurnShotEvents&SHOT_EVENT_PUSH) gLastFoul=FOUL_PUSH;
			else gLastFoul=FOUL_OFF_TABLE;
			PoolAudio_QueueFoul();
			gM.player^=1;
			ResetGameTurnFlags();
			EnterPlaceCue(PLACE_ANY);
			return;
		}
		if(!legal_break){
			gLastFoul=FOUL_ILLEGAL_BREAK;
			PoolAudio_QueueFoul();
			gM.player^=1;
			gBreakOption=BREAK_OPTION_ILLEGAL;
			ResetGameTurnFlags();
#if POOL_CPU_PLAYER
			gCpuDelay=CPU_THINK_FRAMES;
#endif
			gState=GS_BREAK_OPTION;
			return;
		}
	}

	if(gM.group[me]==GRP_SOLIDS) my_group=BALL_SOLID;
	else if(gM.group[me]==GRP_STRIPES) my_group=BALL_STRIPE;

	if(my_group!=0xff){
		remain_my=count_remaining((BallKind)my_group);
		/* Newly pocketed group balls have already left the table. Include the
		 * shot's pocket flags when deciding whether the 8-ball was legal at
		 * first contact; clearing the final group ball must retain the turn. */
		u8 group_pocket=(my_group==BALL_SOLID)?TURN_POCKET_SOLID:TURN_POCKET_STRIPE;
		on_eight_at_start=(u8)(remain_my==0 && !(gTurnFlags&group_pocket));
	}

	if(gTurnShotEvents&SHOT_EVENT_SCOOP){
		foul=1;
		foul_reason=FOUL_SCOOP;
	}else if(gTurnShotEvents&SHOT_EVENT_PUSH){
		foul=1;
		foul_reason=FOUL_PUSH;
	}else if((gTurnFlags&TURN_POCKET_CUE) || (gTurnFlags&TURN_OFF_CUE)){
		foul=1;
		foul_reason=FOUL_SCRATCH;
	}else if((gTurnFlags&TURN_OFF_ANY)){
		foul=1;
		foul_reason=FOUL_OFF_TABLE;
	}else if(!gM.turn_hit_any){
		foul=1;
		foul_reason=FOUL_NO_HIT;
	}

	if(!foul && my_group==0xff && _uze_turn_first_hit_kind==BALL_EIGHT &&
	   (count_remaining(BALL_SOLID) || count_remaining(BALL_STRIPE))){
		foul=1;
		foul_reason=FOUL_WRONG_FIRST;
	}

	if(!foul && my_group!=0xff && _uze_turn_first_hit_kind){
		if(on_eight_at_start){
			if(_uze_turn_first_hit_kind!=BALL_EIGHT){
				foul=1;
				foul_reason=FOUL_WRONG_FIRST;
			}
		}else{
			if(_uze_turn_first_hit_kind!=my_group){
				foul=1;
				foul_reason=FOUL_WRONG_FIRST;
			}
		}
	}

	if(!foul && !gM.turn_pocket_any && !_uze_turn_rail_after_contact){
		foul=1;
		foul_reason=FOUL_NO_RAIL;
	}

	if((gTurnFlags&TURN_POCKET_EIGHT)){
		u8 actual_pocket=PocketedEightPocket();
		if(my_group!=0xff && on_eight_at_start && !foul &&
		   gM.called_pocket!=POCKET_NONE && actual_pocket==gM.called_pocket){
			FinishRack(me,FOUL_NONE);
			return;
		}
		if(foul) FinishRack(opp,foul_reason);
		else if(my_group!=0xff && on_eight_at_start)
			FinishRack(opp,FOUL_EIGHT_WRONG_POCKET);
		else FinishRack(opp,FOUL_EIGHT_EARLY);
		return;
	}

	if(my_group==BALL_SOLID && (gTurnFlags&TURN_POCKET_SOLID)) pocketed_mine=1;
	else if(my_group==BALL_STRIPE && (gTurnFlags&TURN_POCKET_STRIPE)) pocketed_mine=1;
	else if(my_group==0xff && ((gTurnFlags&TURN_POCKET_SOLID) || (gTurnFlags&TURN_POCKET_STRIPE))) pocketed_mine=1;

	if(foul){
		gLastFoul=foul_reason;
		PoolAudio_QueueFoul();
		gM.player^=1;
		ResetGameTurnFlags();
		EnterPlaceCue(PLACE_ANY);
		return;
	}
	gLastFoul=FOUL_NONE;
	if(!pocketed_mine) gM.player^=1;
	ResetGameTurnFlags();
	EnterShotSetup();
}

static void EnterTitleMenu(void){
#if POOL_SPI_BITMAP
	gPractice=(gPractice&(PRACTICE_ACTIVE|PRACTICE_SELECTED))?PRACTICE_SELECTED:0;
#endif
#if POOL_UZENET
	PoolNet_Close(PoolNet_Now());
	PoolChat_Reset();
	gNetPlaying=0;gNetFrames=0;
#endif
	RackStandard();
	gM.ball_in_hand=0;
	gResumeState=GS_AIM;
	gState=GS_MENU;
#if POOL_SPI_BITMAP
	gPlaceX=TitleMode();gPlaceY=40+gPlaceX*16;
#endif
}

static void StartRackForBreaker(u8 breaker){
	RackStandard();
	gM.player=(u8)(breaker&1U);
	EnterPlaceCue(PLACE_KITCHEN);
}

static void StartNewMatch(void){
#if POOL_SPI_BITMAP
	gPractice=0;
#endif
	gRackWins[0]=0;
	gRackWins[1]=0;
	gMatchFlags=0;
	gNextBreaker=1;
	StartRackForBreaker(0);
}

static void StartNextRack(void){
	u8 breaker=gNextBreaker;
	gNextBreaker^=1U;
	StartRackForBreaker(breaker);
}

static void RerackForCurrentPlayer(void){
	u8 breaker=gM.player;
	StartRackForBreaker(breaker);
}

#if POOL_SPI_BITMAP
static void PracticeSnapshot(u8 load){
	if(load && !(gPractice&PRACTICE_SAVED))return;
	Pool_PracticeTransfer(gBall,sizeof gBall,0,load);
	Pool_PracticeTransfer(&gM,sizeof gM,sizeof gBall,load);
	Pool_PracticeTransfer(&gFineQuarter,1,sizeof gBall+sizeof gM,load);
	gPractice|=PRACTICE_SAVED;
	if(load){
		ResetGameTurnFlags();InvalidateBallRenderCache();
		gAimRepeat=0;gLastFoul=0;gState=GS_AIM;
	}
}

static void PracticeEdit(void){
	gPracticeBall=0;gState=GS_PRACTICE_EDIT;
	gPlaceX=FX_TO_INT(gBall[0].x);gPlaceY=FX_TO_INT(gBall[0].y);
}

static void StartPractice(void){
	StartNewMatch();gPractice=PRACTICE_ACTIVE;
	gM.break_done=1;gM.ball_in_hand=0;
	Billiards_InitBall(&gBall[0],44,TABLE_H/2,0,0,0,0,0);
	gBall[0].kind=BALL_CUE;gBall[0].id=0;gBall[0].number=0;
	PracticeEdit();
}

static void UpdatePracticeEdit(u16 j){
 if(joy_press(j,BTN_A)){gState=GS_PRACTICE_OPTIONS;gPlaceX=0;gPlaceY=40;return;}
	if(joy_press(j,BTN_SELECT)){
		for(u8 i=1;i<MAX_BALLS;i++){gBall[i].pocketed=1;gBall[i].drop_t=0;gBall[i].active=0;}
	}
	if(joy_press(j,BTN_SL) || joy_press(j,BTN_SR)){
		gPracticeBall=(gPracticeBall+((j&BTN_SL)?15:1))&15;
		gPlaceX=FX_TO_INT(gBall[gPracticeBall].x);gPlaceY=FX_TO_INT(gBall[gPracticeBall].y);
	}
	if(j&BTN_LEFT)gPlaceX--;
	if(j&BTN_RIGHT)gPlaceX++;
	if(j&BTN_UP)gPlaceY--;
	if(j&BTN_DOWN)gPlaceY++;
	if(gPlaceX<BALL_RADIUS)gPlaceX=BALL_RADIUS;
	if(gPlaceX>TABLE_W-BALL_RADIUS)gPlaceX=TABLE_W-BALL_RADIUS;
	if(gPlaceY<BALL_RADIUS)gPlaceY=BALL_RADIUS;
	if(gPlaceY>TABLE_H-BALL_RADIUS)gPlaceY=TABLE_H-BALL_RADIUS;
	Ball* b=gBall+gPracticeBall;
	if(joy_press(j,BTN_B) && gPracticeBall){b->pocketed=1;b->drop_t=0;b->active=0;}
	if(joy_press(j,BTN_Y)){
		if(PositionClearForBall(gPlaceX,gPlaceY,gPracticeBall)){
			u8 kind=b->kind,number=b->number;
			Billiards_InitBall(b,gPlaceX,gPlaceY,0,0,0,0,0);
			b->kind=kind;b->number=number;b->id=gPracticeBall;
			SeedBallVisualOrientation(b);InvalidateBallRenderCache();PoolAudio_QueueMenu();
		}else PoolAudio_QueueFoul();
	}
	if(joy_press(j,BTN_X) && !gBall[0].pocketed)gState=GS_AIM;
}

static void UpdateTitle(u16 j){
	if(joy_press(j,BTN_UP) || joy_press(j,BTN_DOWN) || joy_press(j,BTN_LEFT) || joy_press(j,BTN_RIGHT))PoolAudio_QueueMenu();
	if(joy_press(j,BTN_UP))gPlaceX=gPlaceX?gPlaceX-1:TITLE_COUNT-1;
	if(joy_press(j,BTN_DOWN))gPlaceX=(gPlaceX+1)%TITLE_COUNT;
	if(joy_press(j,BTN_LEFT) || joy_press(j,BTN_RIGHT)){
		s8 direction=(j&BTN_LEFT)?-1:1;
		if(gPlaceX==TITLE_RACE)CycleRace(direction);
		else if(gPlaceX<TITLE_PLAY_COUNT)gPlaceX=(gPlaceX+TITLE_PLAY_COUNT+direction)%TITLE_PLAY_COUNT;
	}
	if(j&(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT))gPlaceY=40+gPlaceX*16;
	if(gPlaceX<TITLE_PLAY_COUNT){
#if POOL_UZENET
		gNetSelected=gPlaceX;
#else
		gPractice=gPlaceX==TITLE_PRACTICE?PRACTICE_SELECTED:0;
#if POOL_CPU_PLAYER
		gVsCpu=gPlaceX==1;
#endif
#endif
	}
	if(joy_press(j,BTN_A) || joy_press(j,BTN_SELECT))EnterInstructions();
	else if(joy_press(j,BTN_Y) || joy_press(j,BTN_START)){
		PoolAudio_QueueMenu();
		if(gPlaceX==TITLE_INSTRUCTIONS)EnterInstructions();
		else if(gPlaceX==TITLE_RACE)CycleRace(1);
		else if(gPlaceX==TITLE_PRACTICE)StartPractice();
#if POOL_UZENET
		else if(gPlaceX==1){
			if(PoolNet_Phase()==PN_OFF)PoolNet_Start(PoolNet_Now(),gRaceIndex);
			gState=GS_NET_WAIT;
		}
#endif
		else StartNewMatch();
	}
}
#endif

static void AcceptBreakOption(void){
	u8 option=gBreakOption;
	gBreakOption=BREAK_OPTION_NONE;
	if(option==BREAK_OPTION_ILLEGAL){
		/* Incoming player accepts the balls exactly where they stopped. */
		EnterShotSetup();
		return;
	}
	if(!RespotEight()){
		/* A completely blocked long string is exceptionally unlikely. Reracking
		 * is safer than leaving the rack without an 8-ball. */
		RerackForCurrentPlayer();
		return;
	}
	if(option==BREAK_OPTION_EIGHT){
		gLastFoul=FOUL_NONE;
		EnterShotSetup();
	}else if(option==BREAK_OPTION_EIGHT_SCRATCH){
		EnterPlaceCue(PLACE_KITCHEN);
	}else{
		EnterPlaceCue(PLACE_ANY);
	}
}

static u8 StateCanPause(GameState state){
	return (u8)(state==GS_PLACE_CUE || state==GS_AIM ||
		state==GS_ENGLISH || state==GS_ELEVATION ||
		state==GS_CALL_POCKET || state==GS_CPU_THINK ||
#if POOL_DRAW_CUE_STICK
		state==GS_SHOT_ANIM ||
#endif
		state==GS_PHYSICS || state==GS_PRACTICE_EDIT || state==GS_PRACTICE_REVIEW);
}

static u8 HandleShellInput(u16 j){
	if(gState==GS_PAUSED){
#if POOL_SPI_BITMAP
		if((gPractice&3)==3 && joy_press(j,BTN_Y)){PracticeSnapshot(1);return 1;}
#endif
		if(joy_press(j,BTN_START)){
			PoolAudio_QueueMenu();
			gState=gResumeState;
			return 1;
		}
		if(joy_press(j,BTN_SELECT)){
			PoolAudio_QueueMenu();
			EnterTitleMenu();
			return 1;
		}
	}else if(joy_press(j,BTN_START) && StateCanPause(gState)){
		PoolAudio_QueueMenu();
		gResumeState=gState;
		gState=GS_PAUSED;
		return 1;
	}
	return 0;
}

void GameInit(void){
#if !POOL_ROM_ONLY_BALL_RENDERER
	Billiards_InitTemplate(&gTpl);
	BuildPocketsWPA(gPk);
#endif
	Pool_RenderInit();
	PoolAudio_Init();
#if !POOL_SPI_BITMAP
	SetTileTable((const char*)PoolTableTiles);
	Screen.overlayHeight=0;
#endif
#if SCROLLING == 1
	/* These members and SetScrolling() only exist in scrolling Mode 13. */
	Screen.tileBank=0;
	Screen.scrollHeight=VRAM_TILES_V;
	SetScrolling(0,0);
#endif
	Pool_DrawTable();
	Pool_InputInit();
	PoolNet_Init();
#if POOL_UZENET
	PoolNet_SetStatusBuf((char*)gBall+42);
	PoolChat_Reset();
#endif
	EnterTitleMenu();
}

#if POOL_UZENET
/* Both peers run the same AVR image. These objects are statically initialized;
 * their padding is never used as scratch. Exclude renderer/audio/network time. */
static u32 NetHashBytes(u32 h,const void* object,u16 size){
	const u8* p=object;
	while(size--)h=(h^*p++)*16777619UL;
	return h;
}
static u32 NetGameHash(void){
	u32 h=2166136261UL;
#define NET_HASH(x) h=NetHashBytes(h,&(x),sizeof(x))
	NET_HASH(gBall);NET_HASH(gM);NET_HASH(gState);NET_HASH(gResumeState);
	NET_HASH(gPlaceX);NET_HASH(gPlaceY);NET_HASH(gTurnFlags);
	NET_HASH(gTurnShotEvents);NET_HASH(gLastFoul);NET_HASH(gWinner);
	NET_HASH(gBreakOption);NET_HASH(gRackWins);NET_HASH(gRaceIndex);
	NET_HASH(gNextBreaker);NET_HASH(gMatchFlags);NET_HASH(gNetPrevJoy);
	NET_HASH(gAimRepeat);
	NET_HASH(gFineQuarter);
	NET_HASH(gNetRunLeft);NET_HASH(gNetAheadState);NET_HASH(gNetLastCheck);
#if POOL_DRAW_CUE_STICK
	NET_HASH(gShotAnimFrame);
#endif
	/* Copy volatile rule latches before hashing them. */
	u8 rule[4]={_uze_turn_hit_any,_uze_turn_first_hit_kind,
		_uze_contact_started,_uze_turn_rail_after_contact};
	u16 rails=_uze_ball_touched_rail_bits;
	NET_HASH(rule);NET_HASH(rails);
#undef NET_HASH
	return h;
}
#endif

/* Relative mouse motion is applied only to a consumed local/confirmed online
 * frame. Raw button history survives context changes, so a held click cannot
 * confirm placement and fire the next shot. */
static u16 ApplyMouse(u32 input){
 u16 j=input,pressed=(j&~gPrevJoy)&POOL_MOUSE_BUTTONS;
 s16 dx=(s8)(input>>16),dy=(s8)(input>>24);
#if POOL_SPI_BITMAP
 if(gState==GS_HELP && dy){
  gPlaceY+=dy;if(gPlaceY<0)gPlaceY=0;if(gPlaceY>INSTRUCTION_PAGES*16-1)gPlaceY=INSTRUCTION_PAGES*16-1;gPlaceX=gPlaceY/16;
 }else if((gState==GS_MENU || gState==GS_PRACTICE_OPTIONS) && dy){
  u8 count=gState==GS_MENU?TITLE_COUNT:4;
  gPlaceY+=dy;
  if(gPlaceY<40)gPlaceY=40;
  if(gPlaceY>40+(count-1)*16)gPlaceY=40+(count-1)*16;
  gPlaceX=(gPlaceY-40+8)/16;
 }else
#endif
 if(gState==GS_PLACE_CUE || gState==GS_PRACTICE_EDIT){gPlaceX+=dx;gPlaceY+=dy;}
 else if(gState==GS_AIM){
  s16 phase=gM.angle_deg*4+gFineQuarter+dx;
  if(phase<0)phase+=1440;else if(phase>=1440)phase-=1440;
  gM.angle_deg=phase>>2;gFineQuarter=phase&3;
  s16 power=gM.power-dy;
  gM.power=power<2?2:power>250?250:power;
 }else if(gState==GS_ENGLISH)AdjustEnglish(dx,-dy);
 else if(gState==GS_ELEVATION){
  s16 elev=gM.elevation_deg-dy;
  gM.elevation_deg=elev<0?0:elev>60?60:elev;
 }
 if(!pressed)return j;
 u16 action=0;
 if((j&POOL_MOUSE_BUTTONS)==POOL_MOUSE_BUTTONS){
  if(gState==GS_PRACTICE_EDIT)action=BTN_X;
  else if(gState==GS_PRACTICE_REVIEW)action=BTN_A;
  else if(gState==GS_PAUSED)action=BTN_Y;
  else action=BTN_START;
 }else if(gState==GS_HELP)action=pressed&POOL_MOUSE_LEFT?BTN_Y:BTN_B;
 else if(gState==GS_PAUSED)action=pressed&POOL_MOUSE_LEFT?BTN_START:BTN_SELECT;
 else if(gState==GS_GAME_OVER || gState==GS_NET_WAIT)action=pressed&POOL_MOUSE_LEFT?BTN_Y:BTN_B;
 else if(gState==GS_BREAK_OPTION)action=pressed&POOL_MOUSE_LEFT?BTN_Y:BTN_START;
 else if(gState==GS_PRACTICE_REVIEW)action=pressed&POOL_MOUSE_LEFT?BTN_Y:BTN_X;
 else if(gState==GS_PRACTICE_OPTIONS)action=pressed&POOL_MOUSE_LEFT?BTN_Y:BTN_B;
 else if(gState==GS_PRACTICE_EDIT)action=pressed&POOL_MOUSE_LEFT?BTN_Y:BTN_A;
 else if(gState==GS_CALL_POCKET)action=pressed&POOL_MOUSE_LEFT?BTN_Y:BTN_RIGHT;
 else action=pressed&POOL_MOUSE_LEFT?BTN_Y:BTN_SELECT;
 return j|action;
}

void GameTick(void){
 u8 single=(gState==GS_MENU || gState==GS_HELP || gState==GS_NET_WAIT || gState==GS_GAME_OVER);
#if POOL_SPI_BITMAP
 single|=(gPractice&PRACTICE_ACTIVE)!=0;
#endif
#if POOL_CPU_PLAYER
 single|=gVsCpu;
#endif
#if POOL_UZENET
 /* Once Port 2 is probed for keyboard chat, never merge Port 2 into menus or online pads. */
 u32 input=(gNetPlaying || ((gKbdState&KBD_F_PROBED) && single)) ? Pool_InputRead(0,0) : Pool_InputRead(single,gM.player);
#else
 u32 input=Pool_InputRead(single,gM.player);
#endif
 u16 j=input;
 PoolAudio_BeginFrame();
#if POOL_UZENET
 if(!gNetPlaying){j=ApplyMouse(input);Pool_InputConsume();}
#else
 j=ApplyMouse(input);Pool_InputConsume();
#endif
	u8 advance=1;
#if POOL_UZENET
	u16 now=PoolNet_Now();
	u8 net_step=0;
	PoolNet_Pump(now);
	if(gState==GS_NET_WAIT){
		advance=0;
		if(joy_press(j,BTN_B))EnterTitleMenu();
		else if(PoolNet_Phase()==PN_FAILED){
			if(joy_press(j,BTN_Y) || joy_press(j,BTN_START)){
				PoolAudio_QueueMenu();gNetFrames=0;
				PoolNet_Start(now,gRaceIndex);
			}
		}else if(PoolNet_Phase()==PN_OFF)PoolNet_Start(now,gRaceIndex);
  /* Rack records are hidden scratch until both names are displayed. */
  else if(gNetFrames<2){
   if(PoolNet_Name(now,gNetFrames,(char*)gBall+gNetFrames*21)){
    gNetFrames++;gPhysicsFirstVideo=Pool_VideoClock();
   }
  }else if((u16)(Pool_VideoClock()-gPhysicsFirstVideo)>=180 && PoolNet_Begin(now)){
   gNetPlaying=1;gNetFrames=gNetLastCheck=0;gNetRunLeft=0;gNetAheadState=0;gNetStartLatch=0;
   gNetStartHeld=1;gNetPrevJoy[0]=gNetPrevJoy[1]=0;
   PoolChat_Reset();
   gResumeState=GS_AIM;gPlaceX=gPlaceY=0;StartNewMatch();
  }
	}else if(gNetPlaying){
		u32 pads[2];
		PoolChat_PollKeyboard();
		if(!gChatEdit){
			input|=gKbdJoy;
			j=(u16)input;
		}
		u8 x_down=(j&BTN_X)!=0;
		if(x_down && !(gKbdState&KBD_F_X_HELD)){
			if(gChatEdit){gChatEdit=gChatLen=0;}
			else if(!PoolNet_ChatBusy()){gChatEdit=1;gChatLen=0;gChatTx[0]=0;gKbdJoy=0;}
		}
		if(x_down)gKbdState|=KBD_F_X_HELD;else gKbdState&=(u8)~KBD_F_X_HELD;
		/* Starting matchmaking must not immediately place/shoot/pause when
		 * a quick match is found while the menu confirmation is still held. */
		if(gNetStartHeld){
			if(!(j&(BTN_START|BTN_Y|POOL_MOUSE_BUTTONS)))gNetStartHeld=0;
			j&=(u16)~(BTN_START|BTN_Y|POOL_MOUSE_BUTTONS);
            input=(input&0xffff0000UL)|j;
		}
		u32 requested=input;
		if(gState==GS_PHYSICS){
			u8 held=(j&BTN_START)!=0 || (j&POOL_MOUSE_BUTTONS)==POOL_MOUSE_BUTTONS;
			if(held && !(gNetStartLatch&1))gNetStartLatch|=2;
			gNetStartLatch=(gNetStartLatch&2)|held;
			if(gNetStartLatch&2)requested|=BTN_START;
		}else gNetStartLatch=0;
		advance=0;
		if((j&(BTN_B|BTN_SELECT))==(BTN_B|BTN_SELECT)){
			EnterTitleMenu();
		}else if(PoolNet_Phase()==PN_FAILED || PoolNet_Phase()==PN_FAIL_STATUS){
			PoolChat_Reset();
			gNetPlaying=0;gNetFrames=0;gState=GS_NET_WAIT;
		}else{
			/* Request the NEXT confirmed block while the current block runs.
			 * Never use its input before the current block is exhausted. */
			if(gNetAheadState==3 && PoolNet_Phase()==PN_READY){
				if(!PoolNet_ChatPump(now)){
					PoolNet_Input(now,requested,pads);
					if(PoolNet_Phase()==PN_WAIT){gNetAheadState=1;gNetStartLatch&=1;Pool_InputConsume();}
				}
			}
			if(gNetAheadState==1 && PoolNet_Phase()==PN_RUN &&
			   PoolNet_Input(now,input,pads)){
                gNetAheadPads[0]=pads[0];gNetAheadPads[1]=pads[1];gNetAheadState=2;
            }
			if(gNetRunLeft && gState==GS_PHYSICS){
				/* Existing agreed ticks may run while an input exchange or
				 * checksum is pending. No prediction or repeated button edges. */
				gPrevJoy=j=gNetPrevJoy[gM.player];input=j;gNetRunLeft--;
				advance=net_step=1;
			}else{
				u8 granted=0;
				if(gNetAheadState==2){
					pads[0]=gNetAheadPads[0];pads[1]=gNetAheadPads[1];
					gNetAheadState=0;granted=1;
				}else if(!gNetAheadState){
					if(gNetChatSlot && PoolNet_Phase()==PN_READY && PoolNet_ChatPump(now)){
						gNetChatSlot=0;
					}else{
						u8 requesting=PoolNet_Phase()==PN_READY;
						granted=PoolNet_Input(now,requested,pads);
						if(requesting && PoolNet_Phase()==PN_WAIT){gNetStartLatch&=1;Pool_InputConsume();}
					}
				}
				if(granted){
					gNetChatSlot=1;
					gPrevJoy=gNetPrevJoy[gM.player];input=pads[gM.player];j=ApplyMouse(input);
					gNetPrevJoy[0]=pads[0];gNetPrevJoy[1]=pads[1];
					if(gState==GS_PHYSICS){
						gNetRunLeft=POOL_NET_PHYSICS_BLOCK-1;gNetAheadState=3;
					}
					advance=net_step=1;
				}
			}
		}
	}
	/* Retain the complete last presentation, including cue and aim overlays,
	 * while transport waits. Still refresh the chat bar for instant typing. */
	if(gNetPlaying && !advance){PoolChat_DrawBar();PoolAudio_Flush();return;}
#endif
	u8 shell_consumed=advance?HandleShellInput(j):1;
	u8 static_rack;
	Pool_RenderBegin();
	Pool_DrawTable();
	DrawHudStatus();
#if POOL_UZENET
	if(gNetPlaying){
		Pool_DrawHudText_P(0,SCREEN_TILES_V-1,PoolNet_Seat()?PSTR("YOU P2"):PSTR("YOU P1"));
		if(gState!=GS_AIM)Pool_DrawHudText_P(9,SCREEN_TILES_V-1,PSTR("ENTER CHAT"));
	}
#endif
#if POOL_ROM_ONLY_BALL_RENDERER && POOL_SHOW_RENDER_STATS
	if(gState!=GS_MENU && gState!=GS_HELP && gState!=GS_PAUSED &&
	   gState!=GS_AIM && gState!=GS_ENGLISH &&
	   gState!=GS_ELEVATION && gState!=GS_CALL_POCKET &&
	   gState!=GS_CPU_THINK)
		DrawRenderStats();
#endif

	if(!shell_consumed) switch(gState){
	case GS_MENU:
#if POOL_SPI_BITMAP
		UpdateTitle(j);
		if(gState!=GS_MENU){Pool_RenderBegin();Pool_DrawTable();DrawHudStatus();}
#else
#if POOL_UZENET
		if(joy_press(j,BTN_LEFT) || joy_press(j,BTN_RIGHT)){
			gNetSelected^=1;PoolAudio_QueueMenu();
		}else
#elif POOL_CPU_PLAYER
		if(joy_press(j,BTN_LEFT) || joy_press(j,BTN_RIGHT)){
			gVsCpu^=1; PoolAudio_QueueMenu();
		}else
#endif
		if(joy_press(j,BTN_A)){gState=GS_HELP;break;}
		if(joy_press(j,BTN_UP)){
			CycleRace(1); PoolAudio_QueueMenu();
		}else if(joy_press(j,BTN_DOWN)){
			CycleRace(-1); PoolAudio_QueueMenu();
		}else if(joy_press(j,BTN_START) || joy_press(j,BTN_Y)){
			PoolAudio_QueueMenu();
#if POOL_UZENET
			if(gNetSelected==1){
				if(PoolNet_Phase()==PN_OFF)PoolNet_Start(now,gRaceIndex);
				gState=GS_NET_WAIT;
			}else
#endif
			StartNewMatch();
		}else if(joy_press(j,BTN_SELECT)){ PoolAudio_QueueMenu(); gState=GS_HELP; }
#endif
		break;

	case GS_HELP:
#if POOL_SPI_BITMAP
  if(joy_press(j,BTN_LEFT))gPlaceX=(gPlaceX+INSTRUCTION_PAGES-1)%INSTRUCTION_PAGES;
  if(joy_press(j,BTN_RIGHT) || joy_press(j,BTN_Y))gPlaceX=(gPlaceX+1)%INSTRUCTION_PAGES;
  if(j&(BTN_LEFT|BTN_RIGHT|BTN_Y))gPlaceY=gPlaceX*16;
#endif
  if(joy_press(j,BTN_SELECT) || joy_press(j,BTN_B) || joy_press(j,BTN_START)){
   PoolAudio_QueueMenu();gState=GS_MENU;
#if POOL_SPI_BITMAP
   gPlaceX=TITLE_INSTRUCTIONS;gPlaceY=40+gPlaceX*16;
   Pool_RenderBegin();Pool_DrawTable();DrawHudStatus();
#endif
  }
  break;

	case GS_PAUSED:
		/* HandleShellInput() owns pause/resume so game logic stays frozen. */
		break;
	case GS_NET_WAIT:
		break;

	case GS_PLACE_CUE:
		Pool_DrawKitchenLine();
		UpdatePlaceCue(j);
		break;

	case GS_CALL_POCKET:
		RenderCueStickVisual(0);
		if(joy_press(j,BTN_LEFT)){ gM.called_pocket=PrevCalledPocket(gM.called_pocket); PoolAudio_QueueMenu(); }
		if(joy_press(j,BTN_RIGHT)){ gM.called_pocket=NextCalledPocket(gM.called_pocket); PoolAudio_QueueMenu(); }
		if(joy_press(j,BTN_UP)){ gM.called_pocket=PrevCalledPocket(gM.called_pocket); PoolAudio_QueueMenu(); }
		if(joy_press(j,BTN_DOWN)){ gM.called_pocket=NextCalledPocket(gM.called_pocket); PoolAudio_QueueMenu(); }
		RenderCalledPocketMarker(gM.called_pocket);
		if(joy_press(j,BTN_Y)){ PoolAudio_QueueMenu(); gState=GS_AIM; }
		break;

	case GS_ENGLISH:{
		RenderCueStickVisual(0);
#if !POOL_ROM_ONLY_BALL_RENDERER
		u8 hud[BALL_TILE_BYTES_16];
#endif
		if(joy_press(j,BTN_SELECT)){
			gState=GS_ELEVATION;
			break;
		}
		if(j&BTN_LEFT) AdjustEnglish(-ENGLISH_STEP,0);
		if(j&BTN_RIGHT) AdjustEnglish(ENGLISH_STEP,0);
		if(j&BTN_UP) AdjustEnglish(0,ENGLISH_STEP);
		if(j&BTN_DOWN) AdjustEnglish(0,-ENGLISH_STEP);
		if(joy_press(j,BTN_B)){ gM.ex=0; gM.ey=0; }
		Pool_DrawPowerBar(gM.power);
#if POOL_ROM_ONLY_BALL_RENDERER
		Pool_DrawGhostCue(0,ENGLISH_HUD_X,ENGLISH_HUD_Y,BALL_DIAM);
		Pool_DrawAimDot((s16)(ENGLISH_HUD_X+BALL_RADIUS+((s16)gM.ex*(BALL_RADIUS-1)/128)),
			(s16)(ENGLISH_HUD_Y+BALL_RADIUS-((s16)gM.ey*(BALL_RADIUS-1)/128)),4);
#else
		MakeHudCueBall(hud,gM.ex,gM.ey);
		Pool_DrawGhostCue(hud,ENGLISH_HUD_X,ENGLISH_HUD_Y,BALL_DIAM);
#endif
		if(joy_press(j,BTN_Y)) BeginShotAnimation();
	} break;

	case GS_ELEVATION:
		RenderCueStickVisual(0);
		if(joy_press(j,BTN_SELECT)){
			gState=GS_AIM;
			break;
		}
		if(joy_press(j,BTN_UP)){
			if(gM.elevation_deg<=ELEVATION_MAX_DEG-ELEVATION_STEP_DEG)
				gM.elevation_deg+=ELEVATION_STEP_DEG;
		}
		if(joy_press(j,BTN_DOWN)){
			if(gM.elevation_deg>=ELEVATION_STEP_DEG)
				gM.elevation_deg-=ELEVATION_STEP_DEG;
		}
		if(joy_press(j,BTN_B)) gM.elevation_deg=0;
		Pool_DrawPowerBar(gM.power);
		RenderAimGuide();
		if(joy_press(j,BTN_Y)) BeginShotAnimation();
		break;

	case GS_AIM:
#if POOL_SPI_BITMAP
		if(gPractice&PRACTICE_ACTIVE){
			if(joy_press(j,BTN_X)){PracticeEdit();break;}
			if(joy_press(j,BTN_SL)){PracticeSnapshot(1);break;}
		}
#endif
		RenderCueStickVisual(0);
		if(joy_press(j,BTN_SELECT)){
			gState=GS_ENGLISH;
			break;
		}
		UpdateAimAngle(j);
		if(j&BTN_UP){
			if(gM.power<=248) gM.power+=2;
			else gM.power=250;
		}
		if(j&BTN_DOWN){
			if(gM.power>=4) gM.power-=2;
			else gM.power=2;
		}
		Pool_DrawPowerBar(gM.power);
		RenderAimGuide();
		RenderAimDottedCircle((s16)(TABLE_OFF_X+FX_TO_INT(gBall[gM.cue_ball_idx].x)),(s16)(TABLE_OFF_Y+FX_TO_INT(gBall[gM.cue_ball_idx].y)),BALL_RADIUS+10,4);
		if(!gM.break_done) Pool_DrawKitchenLine();
		if(joy_press(j,BTN_Y)) BeginShotAnimation();
		break;

#if POOL_CPU_PLAYER
	case GS_CPU_THINK:
		RenderCueStickVisual(0);
		Pool_DrawPowerBar(gM.power);
		RenderAimGuide();
		RenderCpuBankGuide();
#if POOL_CPU_COMBO_SHOTS
		RenderCpuComboGuide();
#endif
		if(PlayerOnEight(gM.player)) RenderCalledPocketMarker(gM.called_pocket);
		if(gCpuDelay) gCpuDelay--;
		else BeginShotAnimation();
		break;
#else
	case GS_CPU_THINK:
		break;
#endif
	case GS_SHOT_ANIM:
#if POOL_DRAW_CUE_STICK
		RenderCueStickVisual(1);
		if(gShotAnimFrame<SHOT_ANIM_END_FRAME) gShotAnimFrame++;
		else FireShot();
#else
		FireShot();
#endif
		break;

	case GS_PHYSICS:{
		u8 i;
		Billiards_StepWithPockets(gBall,MAX_BALLS,&gP,
#if POOL_ROM_ONLY_BALL_RENDERER
			0,
#else
			gPk,
#endif
			6);
		u16 video_now=Pool_VideoClock();
		if(!gPhysicsTicks)gPhysicsFirstVideo=video_now;
		gPhysicsLastVideo=video_now;
		s16 lag=(s16)(video_now-gPhysicsFirstVideo)-(s16)(((u32)gPhysicsTicks*POOL_FIELDS_NUM)/POOL_FIELDS_DEN);
		if(lag>(s16)gPhysicsWorstLag)gPhysicsWorstLag=(u16)lag;
		gPhysicsTicks++;
		for(i=0;i<MAX_BALLS;i++){
			if(gBall[i].pocketed==BALL_OFF_TABLE_EVENT){
				gTurnFlags|=TURN_OFF_ANY;
				if(gBall[i].kind==BALL_CUE) gTurnFlags|=TURN_OFF_CUE;
				else if(gBall[i].kind==BALL_EIGHT) gTurnFlags|=TURN_OFF_EIGHT;
				/* off_table is an event latch; pocketed remains set so the ball
				 * stays out of later turns without re-reporting the foul. */
				gBall[i].pocketed=BALL_POCKETED;
			}
			if(gBall[i].pocketed && gBall[i].drop_t==18){
				gM.turn_pocket_any=1;
				if(gBall[i].kind==BALL_CUE) gTurnFlags|=TURN_POCKET_CUE;
				else if(gBall[i].kind==BALL_EIGHT) gTurnFlags|=TURN_POCKET_EIGHT;
				else if(gBall[i].kind==BALL_SOLID) gTurnFlags|=TURN_POCKET_SOLID;
				else if(gBall[i].kind==BALL_STRIPE) gTurnFlags|=TURN_POCKET_STRIPE;
			}
			if(gBall[i].drop_t) gBall[i].drop_t--;
		}
		if(_uze_turn_hit_any) gM.turn_hit_any=1;
		if(!Billiards_IsActiveAny(gBall,MAX_BALLS) && !any_drop_anim()) gState=GS_TURN_END;
	} break;

	case GS_TURN_END:
#if POOL_SPI_BITMAP
		if(gPractice&PRACTICE_ACTIVE){gState=GS_PRACTICE_REVIEW;break;}
#endif
		ResolveTurn();
		break;

#if POOL_SPI_BITMAP
 case GS_PRACTICE_OPTIONS:
  if(joy_press(j,BTN_UP))gPlaceX=(gPlaceX+3)&3;
  if(joy_press(j,BTN_DOWN))gPlaceX=(gPlaceX+1)&3;
  if(j&(BTN_UP|BTN_DOWN))gPlaceY=40+gPlaceX*16;
  if(joy_press(j,BTN_Y) || joy_press(j,BTN_B)){
   u8 option=gPlaceX;
   gState=GS_PRACTICE_EDIT;
   gPlaceX=FX_TO_INT(gBall[gPracticeBall].x);gPlaceY=FX_TO_INT(gBall[gPracticeBall].y);
   if(j&BTN_Y)UpdatePracticeEdit(option==0?BTN_SR:option==1?BTN_B:option==2?BTN_SELECT:BTN_X);
   Pool_RenderBegin();Pool_DrawTable();DrawHudStatus();
  }
  break;
	case GS_PRACTICE_EDIT:UpdatePracticeEdit(j);break;
	case GS_PRACTICE_REVIEW:
		if(joy_press(j,BTN_Y))PracticeSnapshot(1);
		else if(joy_press(j,BTN_X))PracticeEdit();
		else if(joy_press(j,BTN_A)){
			if(gBall[0].pocketed)PracticeEdit();else gState=GS_AIM;
		}
		break;
#else
	case GS_PRACTICE_EDIT:case GS_PRACTICE_REVIEW:break;
#endif

	case GS_BREAK_OPTION:
#if POOL_CPU_PLAYER
		if(CpuTurnActive()){
			if(gCpuDelay) gCpuDelay--;
			else AcceptBreakOption();
		}else
#endif
		if(joy_press(j,BTN_Y)) AcceptBreakOption();
		else if(joy_press(j,BTN_START)) RerackForCurrentPlayer();
		break;

	case GS_GAME_OVER:
		if(joy_press(j,BTN_START) || joy_press(j,BTN_Y)){
			if(gMatchFlags&MATCH_FLAG_OVER) StartNewMatch();
			else StartNextRack();
		}
		if(joy_press(j,BTN_SELECT) || joy_press(j,BTN_B)) EnterTitleMenu();
		break;
	}

	if(gState!=GS_AIM || shell_consumed)gAimRepeat=0;
	static_rack=UseStaticRackVisual();
#if POOL_UZENET
	if(gState==GS_NET_WAIT){
		for(u8 i=0;i<MAX_BALLS;i++)Pool_HideBall(i);
	}else{
		if(static_rack) Pool_DrawStaticRack();
		RenderBalls(static_rack);
	}
#else
	if(static_rack) Pool_DrawStaticRack();
	RenderBalls(static_rack);
#endif
#if POOL_SPI_BITMAP
	Pool_BitmapPhysicsBackground(gState==GS_PHYSICS
#if defined(POOL_FLAT3D_DEMO)
  || gState==GS_MENU /* The title also has a clean, immutable table map. */
#endif
 );
#endif
#if POOL_UZENET
	if(gNetPlaying)PoolChat_DrawBar();
#endif
	Pool_RenderEnd();
	Pool_RenderProcess();
#if POOL_UZENET
	if(gState==GS_NET_WAIT)PoolNet_Pump(PoolNet_Now());
#endif
	PoolAudio_Flush();
#if POOL_UZENET
	if(gState!=GS_PHYSICS){
		gNetRunLeft=0;
		if(gNetAheadState==3)gNetAheadState=0;
	}
	if(net_step && gNetPlaying){
		gNetFrames++;
		/* Check after at least 64 ticks, at the start of a fresh agreed block.
		 * Shortening a preceding block to hit an exact modulo-64 boundary
		 * starved its next input round trip and caused visible WAN stalls.
		 * A fresh block leaves eleven confirmed ticks covering the check.
		 * Both peers choose the same boundary; no input is predicted. */
		if((u8)(gNetFrames-gNetLastCheck)>=64 && PoolNet_Phase()==PN_READY &&
		   ((gState==GS_PHYSICS && gNetAheadState==3 &&
		     gNetRunLeft==POOL_NET_PHYSICS_BLOCK-1) ||
		    (gState!=GS_PHYSICS && !gNetAheadState))){
			gNetLastCheck=gNetFrames;PoolNet_Check(now,NetGameHash());
		}
	}
	/* Missing grants must not consume button edges. Network pads retain their
	 * own history; local menus continue to use the physical controller. */
	if(!gNetPlaying)gPrevJoy=(u16)input;
#else
	gPrevJoy=(u16)input;
#endif
}

#if defined(POOL_HOST_PREVIEW) && POOL_CPU_PLAYER
void PoolPreview_SetCpuTurn(void){
	u8 i;
	RackStandard();
	gVsCpu=1;
	gM.break_done=1;
	gM.player=1;
	gM.group[0]=GRP_STRIPES;
	gM.group[1]=GRP_SOLIDS;
	for(i=1;i<MAX_BALLS;i++) if(i!=1 && i!=3 && i!=5 && i!=8){
		gBall[i].pocketed=BALL_POCKETED; gBall[i].active=0;
	}
	Billiards_InitBall(&gBall[0],44,48,0,0,0,0,0);
	gBall[0].kind=BALL_CUE; gBall[0].id=0; gBall[0].number=0;
	RackObjectBall(1,104,42,BALL_SOLID,1);
	RackObjectBall(3,132,62,BALL_SOLID,2);
	RackObjectBall(5,142,38,BALL_EIGHT,8);
	RackObjectBall(8,86,68,BALL_STRIPE,11);
	CpuEnterThink();
}

#if POOL_CPU_BANK_SHOTS
void PoolPreview_SetCpuBankTurn(void){
	u8 i;
	CpuCandidate best;
	RackStandard();
	gVsCpu=1;
	gM.break_done=1;
	gM.player=1;
	gM.group[0]=GRP_STRIPES;
	gM.group[1]=GRP_SOLIDS;
	for(i=1;i<MAX_BALLS;i++){
		gBall[i].pocketed=BALL_POCKETED; gBall[i].active=0; gBall[i].drop_t=0;
	}
	Billiards_InitBall(&gBall[0],42,60,0,0,0,0,0);
	gBall[0].kind=BALL_CUE; gBall[0].id=0; gBall[0].number=0;
	RackObjectBall(1,92,42,BALL_SOLID,1);
	if(CpuFindBankShot(42,60,&best)){
		gCpuPlan=CPU_PLAN_BANK;
		gCpuTargetBall=best.ball;
#if POOL_CPU_COMBO_SHOTS
		gCpuComboBall=0xff;
#endif
		gPlaceX=best.bx; gPlaceY=best.by;
		gM.called_pocket=best.pocket;
		gM.angle_deg=CpuAngleFromVector((s16)(best.gx-42),(s16)(best.gy-60));
		gM.power=CpuPowerForCandidate(&best,CPU_PLAN_BANK);
		gCpuDelay=CPU_THINK_FRAMES;
		gState=GS_CPU_THINK;
	}
}
#endif

#if POOL_CPU_COMBO_SHOTS
void PoolPreview_SetCpuComboTurn(void){
	u8 i;
	CpuCandidate best;
	RackStandard();
	gVsCpu=1;
	gM.break_done=1;
	gM.player=1;
	gM.group[0]=GRP_STRIPES;
	gM.group[1]=GRP_SOLIDS;
	for(i=1;i<MAX_BALLS;i++){
		gBall[i].pocketed=BALL_POCKETED; gBall[i].active=0; gBall[i].drop_t=0;
	}
	Billiards_InitBall(&gBall[0],96,52,0,0,0,0,0);
	gBall[0].kind=BALL_CUE; gBall[0].id=0; gBall[0].number=0;
	RackObjectBall(1,35,20,BALL_SOLID,1);
	RackObjectBall(3,65,16,BALL_SOLID,2);
	RackObjectBall(8,87,39,BALL_STRIPE,9);
	RackObjectBall(9,146,46,BALL_STRIPE,10);
	RackObjectBall(10,87,81,BALL_STRIPE,11);
	RackObjectBall(5,126,36,BALL_EIGHT,8);
	if(CpuFindComboShot(96,52,&best)){
		gCpuPlan=CPU_PLAN_COMBO;
		gCpuTargetBall=best.ball;
		gCpuComboBall=best.combo;
		gPlaceX=best.bx; gPlaceY=best.by;
		gM.called_pocket=best.pocket;
		gM.angle_deg=CpuAngleFromVector((s16)(best.gx-96),(s16)(best.gy-52));
		gM.power=CpuPowerForCandidate(&best,CPU_PLAN_COMBO);
		gCpuDelay=CPU_THINK_FRAMES;
		gState=GS_CPU_THINK;
	}
}
#endif
#endif

int main(void){
	GameInit();
	u16 physics_deadline=0;
	u8 physics_paced=0,physics_fraction=0;
	while(1){
		u16 video=Pool_VideoClock(),physics=gPhysicsTicks;
		u8 was_physics=(gState==GS_PHYSICS
#if defined(POOL_FLAT3D_DEMO)
        || gState==GS_MENU
#endif
        );
		GameTick();
		/* Account for video fields already spent computing the update. A
		 * stopped network wait continues polling at video rate; only actual
		 * physics steps use the fixed-rate deadline. Counter deadlines are at the
		 * START of VSync. WaitVsync waits for the END of scanout and would
		 * discard the following computation window; poll with IRQs enabled. */
		if(was_physics && gPhysicsTicks!=physics){
			if(!physics_paced){physics_deadline=video;physics_fraction=0;}
			physics_deadline+=60/POOL_PHYSICS_HZ;
			physics_fraction+=60%POOL_PHYSICS_HZ;
			if(physics_fraction>=POOL_PHYSICS_HZ){
				physics_fraction-=POOL_PHYSICS_HZ;physics_deadline++;
			}
			physics_paced=1;
			while((s16)(Pool_VideoClock()-physics_deadline)<0){
                Pool_InputPoll();
#if POOL_UZENET
				PoolNet_Pump(PoolNet_Now());
#endif
			}
		}else{
			/* A brief input wait does not move the simulation clock origin.
			 * Menus and actual pauses start a new pacing interval. */
			if(!was_physics || gState!=GS_PHYSICS)physics_paced=0;
			while((u16)(Pool_VideoClock()-video)<1){
                Pool_InputPoll();
#if POOL_UZENET
				PoolNet_Pump(PoolNet_Now());
#endif
			}
		}
	}
	return 0;
}
