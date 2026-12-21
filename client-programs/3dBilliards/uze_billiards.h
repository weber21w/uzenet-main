#ifndef UZE_BILLIARDS_H
#define UZE_BILLIARDS_H

#include <uzebox.h>
#include <stdint.h>
#include "billiards_config.h"

typedef s32 fix;
typedef int64_t fix64;
typedef uint64_t ufix64;

#define FX_ONE			((fix)0x00010000L)
#define FX_FROM_INT(a)		((fix)((s32)(a)*65536L))
#define FX_TO_INT(a)		((s32)((a)>>16))
#define FX_ABS(a)		((a)<0?-(a):(a))
#define FX_MUL_WIDE(a,b) ((fix)(((fix64)(a)*(fix64)(b))>>16))
#ifdef __AVR__
/* Exact 48-bit product with arithmetic Q16 truncation; AVR ABI helper. */
extern fix Pool_MulQ16U16(fix value,u16 coefficient,u8 negate);
#endif
/* Dynamic unit coefficients occur throughout collision/cloth normalization.
 * Keep constant folding for literal factors and use exact native products for
 * signed Q0.16 coefficients. General products retain their 64-bit path. */
static fix fx_mul_dynamic(fix value,fix coefficient) __attribute__((noinline,unused));
static fix fx_mul_dynamic(fix value,fix coefficient){
 if(coefficient>FX_ONE || coefficient<-FX_ONE){
  if(value>FX_ONE || value<-FX_ONE)return FX_MUL_WIDE(value,coefficient);
  fix swap=value;value=coefficient;coefficient=swap;
 }
 if(coefficient==FX_ONE)return value;
 if(coefficient==-FX_ONE)return (fix)(0UL-(u32)value);
 u16 magnitude=(u16)(coefficient<0?-coefficient:coefficient);
#ifdef __AVR__
 return Pool_MulQ16U16(value,magnitude,coefficient<0);
#else
 u32 low=(u32)(u16)value*magnitude;
 fix result=(fix)((s32)(s16)(value>>16)*magnitude)+(fix)(low>>16);
 return coefficient<0?(fix)(0UL-(u32)result-((u16)low!=0)):result;
#endif
}
#define FX_MUL(a,b) ((__builtin_constant_p(a)||__builtin_constant_p(b))?FX_MUL_WIDE(a,b):fx_mul_dynamic((a),(b)))
#define FX_DIV(a,b)		((fix)(((fix64)(a)<<16)/(fix64)(b)))

#define BALL_TILE_BYTES_16	((16*16)>>1)
#define BALL_TILE_BYTES		((BALL_DIAM*BALL_DIAM)>>1)
#define BALL_BLOCK_TILES	4

#define BALL_ON_TABLE		0
#define BALL_POCKETED		1
#define BALL_OFF_TABLE_EVENT	2

#ifndef SFX_HIT
#define SFX_HIT			0
#endif
#ifndef SFX_POCKET
#define SFX_POCKET		1
#endif

typedef enum {
	BALL_CUE=0,
	BALL_SOLID=1,
	BALL_STRIPE=2,
	BALL_EIGHT=3
} BallKind;

typedef struct {
	fix x,y;
	fix vx,vy;
	fix wx,wy,wz;

	/* Visible surface normal in world coordinates.  Striped balls interpret
	 * it as the stripe-plane normal; solids/cue/8-ball interpret it as the
	 * number/spot normal.  A ball never needs both representations at once.
	 */
	fix nx,ny,nz;

	u8 active;
	/* 0: on table; 1: pocketed/removed; 2: transient off-table event.
	 * Boolean tests still work, and the game converts 2 to 1 after consuming
	 * the foul event, avoiding another byte in every Ball.
	 */
	u8 pocketed;
	u8 kind;
	u8 drop_t;
	u8 drop_pk;
	/* id is the live array/index id used by physics/rule bookkeeping.
	 * number is the visible billiard-ball number/color identity.
	 */
	u8 id;
	u8 number;

	/* Per-ball visual-orientation maintenance.  This must not be shared
	 * globally: during a break many balls rotate in one physics frame, and a
	 * shared phase repeatedly renormalizes only the same array slots.
	 */
	u8 orient_renorm;

	/* Compact vertical/jump state in Q8.8 pixels and pixels/second. */
	s16 z_q8;
	s16 vz_q8;

	/* Simplified masse envelope. Strength is 0..127; time is frames. */
	u8 masse_strength;
	u8 masse_t;
} Ball;

typedef struct {
	fix dt;
	fix g;
	fix mu_slide;
	fix mu_roll;
	fix e_ball;
	fix e_rail;
	fix magnus_k;
} BilliardsParams;

typedef struct {
	u8 w,h;
	s16 px[BALL_DIAM*BALL_DIAM];
	s16 py[BALL_DIAM*BALL_DIAM];
	s16 pz[BALL_DIAM*BALL_DIAM];
	u8 mask[BALL_DIAM*BALL_DIAM];
} StripeTemplate;

typedef struct {
	fix a1x,a1y,b1x,b1y;
	fix a2x,a2y,b2x,b2y;
	fix cx,cy;
	fix r_cap;
	fix e_jaw;
	fix t_damp;
} Pocket;

extern volatile u8 _uze_turn_hit_any;
extern volatile u8 _uze_turn_first_hit_kind;
extern volatile u8 _uze_contact_started;
extern volatile u8 _uze_turn_rail_after_contact;
extern volatile u16 _uze_ball_touched_rail_bits;
extern volatile u8 _uze_last_physics_substeps;
#ifdef POOL_HOST_PHYSICS_PROFILE
extern volatile u16 _uze_expensive_pair_tests;
extern volatile u16 _uze_pocket_geometry_builds;
#endif

void Billiards_ResetTurnPhysicsFlags(void);
void Billiards_InitTemplate(StripeTemplate* T);
void Billiards_InitBall(Ball* b, s16 px, s16 py, s16 vx, s16 vy, s16 sx, s16 sy, s16 sz);
void Billiards_Step(Ball* balls, u8 count, const BilliardsParams* P);
void Billiards_StepWithPockets(Ball* balls, u8 count, const BilliardsParams* P, const Pocket* pockets, u8 npockets);

void Billiards_RenderBallStripe(const Ball* b, const StripeTemplate* T, u8* dst, u8 base_col, u8 stripe_col, u8 shade_col, u8 stripe_halfwidth_256);
void Billiards_RenderBallStripeShaded(const Ball* b, const StripeTemplate* T, u8* dst, u8 base_col, u8 stripe_col, u8 base_shade_col, u8 stripe_shade_col, u8 stripe_halfwidth_256);
void Billiards_RenderBallSolidSpot(const Ball* b, const StripeTemplate* T, u8* dst, u8 base_col, u8 spot_col, u8 ring_col, u8 shade_col, u8 spot_cos_256, u8 ring_thick_256);

void Billiards_RenderBallStripe_Scaled(const Ball* b, const StripeTemplate* T, u8* dst, u8 base_col, u8 stripe_col, u8 shade_col, u8 stripe_halfwidth_256, u8 size_px);
void Billiards_RenderBallStripeShaded_Scaled(const Ball* b, const StripeTemplate* T, u8* dst, u8 base_col, u8 stripe_col, u8 base_shade_col, u8 stripe_shade_col, u8 stripe_halfwidth_256, u8 size_px);
void Billiards_RenderBallSolidSpot_Scaled(const Ball* b, const StripeTemplate* T, u8* dst, u8 base_col, u8 spot_col, u8 ring_col, u8 shade_col, u8 spot_cos_256, u8 ring_thick_256, u8 size_px);

void Billiards_GetRenderXYSize(const Ball* b, const Pocket* pockets, u8 npockets, s16* out_x, s16* out_y, u8* out_size_px);
void BuildPocketWPA(Pocket* p, u8 index);
void BuildPocketsWPA(Pocket* P6);
void Billiards_PocketCenter(u8 index,s16* x,s16* y);

static inline u8 Billiards_IsAirborne(const Ball* b){
	return (u8)(b->z_q8>0 || b->vz_q8!=0);
}

static inline u8 Billiards_IsActiveAny(const Ball* balls, u8 count){
	u8 i;
	for(i=0;i<count;i++){
		if(balls[i].active) return 1;
	}
	return 0;
}

#endif
