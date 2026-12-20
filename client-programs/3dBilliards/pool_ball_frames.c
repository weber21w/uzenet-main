#include <avr/pgmspace.h>
#include "pool_ball_frames.h"
#include "pool_math_tables.h"

static fix abs_fx(fix v){
	return (v<0)?-v:v;
}

static void canonicalize_stripe(fix* nx, fix* ny, fix* nz){
	/* A stripe band is abs(n dot r) <= width, so n and -n are identical.
	 * Pick one hemisphere so the atlas does not waste half its frames.
	 */
	if((*nz<0) || ((*nz==0) && (*ny<0)) || ((*nz==0) && (*ny==0) && (*nx<0))){
		*nx=-*nx;
		*ny=-*ny;
		*nz=-*nz;
	}
}

static u16 frame_az_deg(u8 az_bin){
	/* Use bin centers, not bin edges, so the C quantizer matches
	 * tools/gen_ball_frame_atlas.py exactly.  With 16 bins this yields
	 * approximately 11, 34, 56, ... degrees.
	 */
	const u16 denom=(u16)(2U*POOL_BALL_AZ_FRAMES);
	az_bin%=POOL_BALL_AZ_FRAMES;
	u32 num=(u32)(2U*(u16)az_bin+1U)*360UL + (u32)(denom/2U);
	return (u16)(num/denom); /* normalized bin already guarantees 0..359 */
}

static s16 unit_fx_to_q15(fix v){
	/* Normal components are nominally in [-1,1].  Clamp +1 because Q0.15
	 * cannot represent +32768 in a signed 16-bit value.
	 */
	if(v>=FX_ONE) return 32767;
	if(v<=-FX_ONE) return -32767;
	return (s16)(v>>1);
}

static u8 best_az_bin(fix nx, fix ny){
	u8 best=0;
	s32 best_dot=-2147483647L;
	s16 qx,qy;
	u8 i;
	if(abs_fx(nx)<(FX_ONE>>8) && abs_fx(ny)<(FX_ONE>>8)) return 0;

	/* Only ordering matters here.  Convert the unit normal to Q0.15 once and
	 * use ordinary 16x16->32 products instead of sixteen 32x16->64 products.
	 * This is substantially cheaper on the AVR; differences are limited to
	 * exact/near-exact ties at frame boundaries.
	 */
	qx=unit_fx_to_q15(nx);
	qy=unit_fx_to_q15(ny);
	for(i=0;i<POOL_BALL_AZ_FRAMES;i++){
		u16 ang=frame_az_deg(i);
		u16 quarter=ang+90;if(quarter>=360)quarter-=360;
		s16 cx=(s16)pgm_read_word(&pool_cos360_q15[ang]);
		s16 cy=(s16)pgm_read_word(&pool_cos360_q15[quarter]);
		s32 d=(s32)qx*(s32)cx + (s32)qy*(s32)cy;
		if(d>best_dot){
			best_dot=d;
			best=i;
		}
	}
	return best;
}

static u8 quant_tilt_positive_z(fix nz){
	s32 z=(s32)abs_fx(nz);
	s32 q=(z*(POOL_BALL_TILT_FRAMES-1) + (FX_ONE>>1)) >> 16;
	if(q<0) q=0;
	if(q>=POOL_BALL_TILT_FRAMES) q=POOL_BALL_TILT_FRAMES-1;
	return (u8)q;
}

static u8 quant_tilt_signed_z(fix nz){
	s32 z=(s32)nz + (s32)FX_ONE;
	s32 q=(z*(POOL_BALL_TILT_FRAMES-1) + (s32)FX_ONE) >> 17;
	if(q<0) q=0;
	if(q>=POOL_BALL_TILT_FRAMES) q=POOL_BALL_TILT_FRAMES-1;
	return (u8)q;
}

u8 Pool_StripeFrameKey(const Ball* b){
	fix nx=b->nx;
	fix ny=b->ny;
	fix nz=b->nz;
	u8 az;
	u8 tilt;
	canonicalize_stripe(&nx,&ny,&nz);
	az=best_az_bin(nx,ny);
	tilt=quant_tilt_positive_z(nz);
	return (u8)(tilt*POOL_BALL_AZ_FRAMES + az);
}

u8 Pool_SpotFrameKey(const Ball* b){
	u8 az=best_az_bin(b->nx,b->ny);
	u8 tilt=quant_tilt_signed_z(b->nz);
	return (u8)(tilt*POOL_BALL_AZ_FRAMES + az);
}

static fix fx_from_q15(s16 v){
	return ((fix)v)<<1;
}

static u32 isqrt_u32_local(u32 x){
	u32 op=x;
	u32 res=0;
	u32 one=1UL<<30;
	while(one>op) one>>=2;
	while(one!=0){
		if(op>=res+one){
			op-=res+one;
			res+=one<<1;
		}
		res>>=1;
		one>>=2;
	}
	return res;
}

static fix sqrt_unit_fx(fix v){
	if(v<=0) return 0;
	if(v>=FX_ONE) return FX_ONE;
	return (fix)(isqrt_u32_local(((u32)v)<<14)<<1);
}

static void frame_normal_common(u8 key, u8 signed_z, fix* nx, fix* ny, fix* nz){
	u8 az=(u8)(key % POOL_BALL_AZ_FRAMES);
	u8 tilt=(u8)(key / POOL_BALL_AZ_FRAMES);
	u16 ang=frame_az_deg(az);
	u16 quarter=ang+90;if(quarter>=360)quarter-=360;
	s16 cx=(s16)pgm_read_word(&pool_cos360_q15[ang]);
	s16 cy=(s16)pgm_read_word(&pool_cos360_q15[quarter]);
	fix z;
	fix xy;
	if(tilt>=POOL_BALL_TILT_FRAMES) tilt=POOL_BALL_TILT_FRAMES-1;
	if(signed_z){
		z=FX_DIV(FX_FROM_INT(((s16)tilt*2)-(POOL_BALL_TILT_FRAMES-1)),FX_FROM_INT(POOL_BALL_TILT_FRAMES-1));
	}else{
		z=FX_DIV(FX_FROM_INT(tilt),FX_FROM_INT(POOL_BALL_TILT_FRAMES-1));
	}
	xy=sqrt_unit_fx(FX_ONE-FX_MUL(z,z));
	*nx=FX_MUL(fx_from_q15(cx),xy);
	*ny=FX_MUL(fx_from_q15(cy),xy);
	*nz=z;
}

void Pool_StripeFrameNormal(u8 key, fix* nx, fix* ny, fix* nz){
	frame_normal_common(key,0,nx,ny,nz);
}

void Pool_SpotFrameNormal(u8 key, fix* nx, fix* ny, fix* nz){
	frame_normal_common(key,1,nx,ny,nz);
}
