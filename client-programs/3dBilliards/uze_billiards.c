#include <uzebox.h>
#include <avr/pgmspace.h>
#include "uze_billiards.h"
#include "pool_audio.h"

volatile u8 _uze_turn_hit_any=0;
volatile u8 _uze_turn_first_hit_kind=0;
volatile u8 _uze_contact_started=0;
volatile u8 _uze_turn_rail_after_contact=0;
volatile u16 _uze_ball_touched_rail_bits=0;
volatile u8 _uze_last_physics_substeps=1;
#ifdef POOL_HOST_PHYSICS_PROFILE
volatile u16 _uze_expensive_pair_tests=0;
volatile u16 _uze_pocket_geometry_builds=0;
#endif

static inline fix dot2(fix ax, fix ay, fix bx, fix by){
	return FX_MUL(ax,bx)+FX_MUL(ay,by);
}

/* Exact Q16 division for vector normalization. Its magnitude is normally
 * <=1, so sixteen 32-bit fractional steps replace a general 64-bit divide.
 * Keep the general operation for unusual inputs outside that bound. */
static fix unit_div(fix numerator,fix denominator){
	u32 n=numerator<0?-(u32)numerator:(u32)numerator;
	u32 d=(u32)denominator,integer=0;
	u16 fraction=0;
	u8 bits=16;
	if(!n)return 0;
	if(denominator<=0)return 0;
	if(n>=d){n-=d;integer=FX_ONE;if(n>=d)return FX_DIV(numerator,denominator);}
	do{
		n<<=1;fraction<<=1;
		if(n>=d){n-=d;fraction|=1;}
	}while(--bits);
	fix value=(fix)(integer|fraction);
	return numerator<0?-value:value;
}

static u32 isqrt_u32(u32 x){
	u32 r=0;
	u32 b=1UL<<30;
	while(b>x) b>>=2;
	while(b){
		u32 t=r+b;
		r>>=1;
		if(x>=t){
			x-=t;
			r+=b;
		}
		b>>=2;
	}
	return r;
}

static fix isqrt_fx_wide(fix a){
	u32 input,remainder=0,root;
	u16 whole=0;
	u8 pairs=16;
	if(a<=0) return 0;
	/* Integer digits need only a 16-bit root. Skip leading zero pairs, then
	 * append eight fractional digits for exact floor(sqrt(a << 16)). */
	input=(u32)a;
	if(!(input>>16)){input<<=16;pairs-=8;}
	if(!(input>>24)){input<<=8;pairs-=4;}
	if(!(input>>28)){input<<=4;pairs-=2;}
	if(!(input>>30)){input<<=2;pairs--;}
	do{
		u32 trial;
		remainder=(remainder<<2)|(input>>30);input<<=2;
		whole<<=1;trial=((u32)whole<<1)|1;
		if(remainder>=trial){remainder-=trial;whole++;}
	}while(--pairs);
	root=whole;pairs=8;
	do{
		u32 trial;
		remainder<<=2;root<<=1;trial=(root<<1)|1;
		if(remainder>=trial){remainder-=trial;root++;}
	}while(--pairs);
	return (fix)root;
}

static fix isqrt_fx(fix a){
	u32 input;
#ifdef __AVR__
 __uint24 remainder=0,root;
#else
 u32 remainder=0,root;
#endif
	u16 whole=0;
	u8 pairs=16;
	if(a<=0) return 0;
 if((u32)a>=0x40000000UL)return isqrt_fx_wide(a);
	/* Integer digits need only a 16-bit root. Skip leading zero pairs, then
	 * append eight fractional digits for exact floor(sqrt(a << 16)). */
	input=(u32)a;
	if(!(input>>16)){input<<=16;pairs-=8;}
	if(!(input>>24)){input<<=8;pairs-=4;}
	if(!(input>>28)){input<<=4;pairs-=2;}
	if(!(input>>30)){input<<=2;pairs--;}
	do{
		#ifdef __AVR__
  __uint24 trial;
#else
  u32 trial;
#endif
		remainder=(remainder<<2)|(input>>30);input<<=2;
		whole<<=1;trial=((u32)whole<<1)|1;
		if(remainder>=trial){remainder-=trial;whole++;}
	}while(--pairs);
	root=whole;pairs=8;
	do{
		#ifdef __AVR__
  __uint24 trial;
#else
  u32 trial;
#endif
		remainder<<=2;root<<=1;trial=(root<<1)|1;
		if(remainder>=trial){remainder-=trial;root++;}
	}while(--pairs);
	return (fix)root;
}

/* An ordinary timestep is a positive Q0.16 fraction. Splitting the signed
 * multiplicand at bit 16 gives exactly the general 64-bit result, using two
 * native 16x16 products. Unusual caller timesteps retain the general path. */
static fix mul_dt(fix value,fix dt){
	if((u32)dt>65535UL)return FX_MUL(value,dt);
#ifdef __AVR__
 return Pool_MulQ16U16(value,(u16)dt,0);
#else
	return (fix)((s32)(s16)(value>>16)*(u16)dt)+
		(fix)(((u32)(u16)value*(u16)dt)>>16);
#endif
}

static fix inv_len3_fx(fix x, fix y, fix z){
	fix s2=FX_MUL(x,x)+FX_MUL(y,y)+FX_MUL(z,z);
	fix s;
	if(s2<=0) return 0;
	s=isqrt_fx(s2);
	if(!s) return 0;
	return unit_div(FX_ONE,s);
}

static void norm3_fx(fix* x, fix* y, fix* z){
#if POOL_FAST_VISUALS
 /* This routine normalizes texture normals only. Near unit length, one
  * Newton inverse-length step in Q13 replaces a square root and division;
  * unusual/high-spin vectors retain exact normalization below. */
 if(FX_ABS(*x)<FX_ONE*2 && FX_ABS(*y)<FX_ONE*2 && FX_ABS(*z)<FX_ONE*2){
  s16 qx=(s16)(*x>>3),qy=(s16)(*y>>3),qz=(s16)(*z>>3);
  s32 length2=(s32)qx*qx+(s32)qy*qy+(s32)qz*qz;
  if(length2>=(1L<<26)-(1L<<22) && length2<=(1L<<26)+(1L<<22)){
   s16 gain=(24576L-(length2>>13))/2;
   *x=((s32)qx*gain)>>10;*y=((s32)qy*gain)>>10;*z=((s32)qz*gain)>>10;
   return;
  }
 }
#endif
	fix k=inv_len3_fx(*x,*y,*z);
	if(k){
		*x=FX_MUL(*x,k);
		*y=FX_MUL(*y,k);
		*z=FX_MUL(*z,k);
	}
}

/* Advance a unit vector by the same angular displacement as the ball.
 *
 * Rodrigues rotation can be written without normalizing the angular axis:
 *
 *   v' = v + A(d x v) + B(d x (d x v))
 *
 * where d=omega*dt, A=sin(theta)/theta and
 * B=(1-cos(theta))/theta^2.  A short even-power approximation is accurate
 * over the spin range used by the game and avoids trigonometry/square roots:
 *
 *   A ~= 1 - theta^2/6  + theta^4/120
 *   B ~= 1/2 - theta^2/24 + theta^4/720
 */
static void rotate_unit_vector_step(fix* x, fix* y, fix* z,
                                    fix dx, fix dy, fix dz, fix A, fix B){
	fix vx=*x,vy=*y,vz=*z;
	fix c1x=FX_MUL(dy,vz)-FX_MUL(dz,vy);
	fix c1y=FX_MUL(dz,vx)-FX_MUL(dx,vz);
	fix c1z=FX_MUL(dx,vy)-FX_MUL(dy,vx);
	fix c2x=FX_MUL(dy,c1z)-FX_MUL(dz,c1y);
	fix c2y=FX_MUL(dz,c1x)-FX_MUL(dx,c1z);
	fix c2z=FX_MUL(dx,c1y)-FX_MUL(dy,c1x);
	*x=vx+FX_MUL(A,c1x)+FX_MUL(B,c2x);
	*y=vy+FX_MUL(A,c1y)+FX_MUL(B,c2y);
	*z=vz+FX_MUL(A,c1z)+FX_MUL(B,c2z);
}

void Billiards_ResetTurnPhysicsFlags(void){
	_uze_turn_hit_any=0;
	_uze_turn_first_hit_kind=0;
	_uze_contact_started=0;
	_uze_turn_rail_after_contact=0;
	_uze_ball_touched_rail_bits=0;
}

void Billiards_InitTemplate(StripeTemplate* T){
	const s16 R=BALL_RADIUS;
	const s16 W=BALL_DIAM;
	u8 i,j;
	T->w=W;
	T->h=W;
	for(j=0;j<W;j++){
		for(i=0;i<W;i++){
			s16 cx=(s16)i - (s16)(W/2);
			s16 cy=(s16)j - (s16)(W/2);
			u16 idx=(u16)j*(u16)W+(u16)i;
			u32 r2=(u32)((s32)cx*(s32)cx + (s32)cy*(s32)cy);
			if(r2 <= (u32)R*(u32)R){
				s32 sx=((s32)cx<<15)/R;
				s32 sy=((s32)cy<<15)/R;
				s32 x2=(sx*sx)>>15;
				s32 y2=(sy*sy)>>15;
				s32 zz=(1L<<15)-x2-y2;
				if(zz<0) zz=0;
				T->mask[idx]=1;
				T->px[idx]=(s16)sx;
				T->py[idx]=(s16)sy;
				T->pz[idx]=(s16)isqrt_u32((u32)zz<<15);
			}else{
				T->mask[idx]=0;
				T->px[idx]=0;
				T->py[idx]=0;
				T->pz[idx]=0;
			}
		}
	}
}

void Billiards_InitBall(Ball* b, s16 px, s16 py, s16 vx, s16 vy, s16 sx, s16 sy, s16 sz){
	b->x=FX_FROM_INT(px);
	b->y=FX_FROM_INT(py);
	b->vx=FX_FROM_INT(vx);
	b->vy=FX_FROM_INT(vy);
	b->wx=FX_FROM_INT(sx);
	b->wy=FX_FROM_INT(sy);
	b->wz=FX_FROM_INT(sz);
	b->nx=FX_ONE;
	b->ny=0;
	b->nz=0;
	b->active=(vx||vy||sx||sy||sz)?1:0;
	b->pocketed=0;
	b->drop_t=0;
	b->drop_pk=0;
	b->number=0;
	b->orient_renorm=0;
	b->z_q8=0;
	b->vz_q8=0;
	b->masse_strength=0;
	b->masse_t=0;
}

#ifndef HIT_V0
#define HIT_V0		4
#endif
#ifndef HIT_VMAX
#define HIT_VMAX	160
#endif

/* Tangential contact friction is what makes side English affect object-ball
 * throw and cushion rebound. Values are deliberately modest for an arcade
 * scale table and can be tuned without changing the state layout.
 */
#ifndef BALL_CONTACT_MU
#define BALL_CONTACT_MU	(FX_ONE>>4)
#endif
#ifndef RAIL_CONTACT_MU
#define RAIL_CONTACT_MU	(FX_ONE>>3)
#endif

static u8 impact_volume_from_vrel(fix vrel_abs_q16){
	s32 s=FX_TO_INT(vrel_abs_q16);
	if(s<=HIT_V0) return 0;
	if(s>=HIT_VMAX) return 255;
	return (u8)(((s-HIT_V0)*255L)/(HIT_VMAX-HIT_V0));
}

static s16 clamp_s16(s32 v){
	if(v>32767L) return 32767;
	if(v<-32768L) return -32768;
	return (s16)v;
}

static void add_vz_q8(Ball* b, fix dv_q16){
	b->vz_q8=clamp_s16((s32)b->vz_q8+(s32)(dv_q16>>8));
}

/* Keep the broad phase at the pair loop: most pairs on a spread table
 * cannot touch and must not pay the collision solver's register-save cost.
 * The solver retains its own guard for direct callers and test fixtures. */
static inline __attribute__((always_inline)) u8 ball_pair_may_touch(const Ball* a,const Ball* b){
 if(a->pocketed || b->pocketed || (!a->active && !b->active))return 0;
 s16 dx=(s16)(FX_TO_INT(b->x)-FX_TO_INT(a->x));
 if(dx>BALL_DIAM+1 || dx<-(BALL_DIAM+1))return 0;
 s16 dy=(s16)(FX_TO_INT(b->y)-FX_TO_INT(a->y));
 if(dy>BALL_DIAM+1 || dy<-(BALL_DIAM+1))return 0;
 s16 dz=(s16)((b->z_q8-a->z_q8)>>8);
 return dz<=BALL_DIAM+1 && dz>=-(BALL_DIAM+1);
}

static void collide_ball_ball(Ball* a, Ball* b, const BilliardsParams* P){
	fix dx,dy,dz,dist2,minD,dist,nx,ny,nz,rvx,rvy,rvz,vrel,J,jx,jy,jz,pen,corr;
	fix tx,ty,vt,jt,jt_max,spin_delta;
	s16 coarse_dx,coarse_dy,coarse_dz;
	u8 vol;
	if(a->pocketed || b->pocketed) return;
	if(!a->active && !b->active) return;

	/* Reject distant pairs before any 32x32 fixed-point multiply or square root.
	 * A full rack has 120 pair tests per substep, but only a small fraction can
	 * overlap.  The extra one-pixel margin keeps this conservative around signed
	 * fixed-point truncation. */
	coarse_dx=(s16)(FX_TO_INT(b->x)-FX_TO_INT(a->x));
	if(coarse_dx>(BALL_DIAM+1) || coarse_dx<-(BALL_DIAM+1)) return;
	coarse_dy=(s16)(FX_TO_INT(b->y)-FX_TO_INT(a->y));
	if(coarse_dy>(BALL_DIAM+1) || coarse_dy<-(BALL_DIAM+1)) return;
	coarse_dz=(s16)((b->z_q8-a->z_q8)>>8);
	if(coarse_dz>(BALL_DIAM+1) || coarse_dz<-(BALL_DIAM+1)) return;
#ifdef POOL_HOST_PHYSICS_PROFILE
	_uze_expensive_pair_tests++;
#endif

	dx=b->x-a->x;
	dy=b->y-a->y;
	dz=((fix)((s32)b->z_q8-(s32)a->z_q8))<<8;
	dist2=FX_MUL(dx,dx)+FX_MUL(dy,dy);
	/* Grounded play is still the common case. Avoid an extra 64-bit fixed-point
	 * multiply in all 120 pair tests unless the balls differ in height. */
	if(dz) dist2+=FX_MUL(dz,dz);
	minD=FX_FROM_INT(BALL_DIAM);
	if(dist2>=FX_MUL(minD,minD)) return;
	dist=isqrt_fx(dist2);
	if(!dist){
		dx=FX_ONE;
		dy=0;
		dz=0;
		dist=FX_ONE;
	}
	nx=unit_div(dx,dist);
	ny=unit_div(dy,dist);
	nz=unit_div(dz,dist);
	/* Remove penetration even when an overlapping pair is separating. */
	pen=minD-dist;corr=pen>>1;
	a->x-=FX_MUL(corr,nx);a->y-=FX_MUL(corr,ny);
	b->x+=FX_MUL(corr,nx);b->y+=FX_MUL(corr,ny);
	a->z_q8=clamp_s16((s32)a->z_q8-(s32)(FX_MUL(corr,nz)>>8));
	b->z_q8=clamp_s16((s32)b->z_q8+(s32)(FX_MUL(corr,nz)>>8));
	if(a->z_q8<0)a->z_q8=0;
	if(b->z_q8<0)b->z_q8=0;
	rvx=b->vx-a->vx;
	rvy=b->vy-a->vy;
	rvz=((fix)((s32)b->vz_q8-(s32)a->vz_q8))<<8;
	vrel=FX_MUL(rvx,nx)+FX_MUL(rvy,ny);
	if(nz && rvz) vrel+=FX_MUL(rvz,nz);
	if(vrel>=0) return;

	/* A jumped cue ball only counts as a hit when the spheres truly overlap in
	 * 3D.  This lets a sufficiently high jump clear an object ball rather than
	 * triggering the old 2D collision circle underneath it. */
	if(a->kind==BALL_CUE && b->kind!=BALL_CUE){
		_uze_turn_hit_any=1;
		if(!_uze_turn_first_hit_kind){
			_uze_turn_first_hit_kind=b->kind;
			_uze_contact_started=1;
		}
	}else if(b->kind==BALL_CUE && a->kind!=BALL_CUE){
		_uze_turn_hit_any=1;
		if(!_uze_turn_first_hit_kind){
			_uze_turn_first_hit_kind=a->kind;
			_uze_contact_started=1;
		}
	}

	vol=impact_volume_from_vrel(-vrel);
	if(vol) PoolAudio_QueueBallHit(vol);

	J=FX_MUL(FX_ONE+P->e_ball,-vrel);
	J>>=1;
	jx=FX_MUL(J,nx);
	jy=FX_MUL(J,ny);
	jz=FX_MUL(J,nz);
	a->vx-=jx;
	a->vy-=jy;
	b->vx+=jx;
	b->vy+=jy;
	add_vz_q8(a,-jz);
	add_vz_q8(b,jz);

	/* Keep the established side-spin throw model for near-horizontal contacts.
	 * Strongly vertical jump contacts use the normal impulse only; applying the
	 * old 2D tangent there would add energy in the wrong plane. */
	if(FX_ABS(nz)<(FX_ONE>>2)){
		tx=-ny;
		ty=nx;
		vt=dot2(rvx,rvy,tx,ty)-FX_MUL(FX_FROM_INT(BALL_RADIUS),a->wz+b->wz);
		jt=-(vt/7);
		jt_max=FX_MUL(BALL_CONTACT_MU,J);
		if(jt>jt_max) jt=jt_max;
		else if(jt<-jt_max) jt=-jt_max;
		if(jt){
			a->vx-=FX_MUL(jt,tx);
			a->vy-=FX_MUL(jt,ty);
			b->vx+=FX_MUL(jt,tx);
			b->vy+=FX_MUL(jt,ty);
			spin_delta=FX_MUL(
				FX_DIV(FX_FROM_INT(5),FX_FROM_INT(2*BALL_RADIUS)),jt);
			a->wz-=spin_delta;
			b->wz-=spin_delta;
		}
	}
	a->active=1;
	b->active=1;

}

static void mark_rail_touch(Ball* a){
	if(_uze_contact_started) _uze_turn_rail_after_contact=1;
	if(a->id<UZE_MAX_BALLS) _uze_ball_touched_rail_bits|=(u16)(1U<<a->id);
}

#ifndef CUSHION_CLEARANCE_Q8
/* z_q8 is the height of the bottom of the ball above the cloth. A standard
 * cushion nose is a little over half a ball diameter above the cloth. */
#define CUSHION_CLEARANCE_Q8 ((BALL_RADIUS+1)<<8)
#endif
#ifndef CUSHION_LIFT_THRESHOLD
#define CUSHION_LIFT_THRESHOLD FX_FROM_INT(95)
#endif
#ifndef CUSHION_LIFT_GAIN
#define CUSHION_LIFT_GAIN (FX_ONE>>3)
#endif

static void collide_rail(Ball* a, fix nx, fix ny, const BilliardsParams* P){
	fix vn=dot2(a->vx,a->vy,nx,ny);
	fix inbound,J,tx,ty,vt,jt,jt_max,spin_delta;
	if(vn>=0) return;
	inbound=-vn;
	{
		u8 vol=impact_volume_from_vrel(inbound);
		if(vol) PoolAudio_QueueRail((u8)((vol>>1)+(vol>>2)));
	}

	J=FX_MUL(FX_ONE+P->e_rail,inbound);
	a->vx+=FX_MUL(J,nx);
	a->vy+=FX_MUL(J,ny);

	/* The cushion contact point is at -R*n.  Its tangential slip combines
	 * linear speed and side spin.  A wall/sphere contact has effective mass
	 * 7m/2, hence the 2/7 factor before the Coulomb clamp.
	 */
	tx=-ny;
	ty=nx;
	vt=dot2(a->vx,a->vy,tx,ty)-
		FX_MUL(FX_FROM_INT(BALL_RADIUS),a->wz);
	jt=-FX_MUL(FX_DIV(FX_FROM_INT(2),FX_FROM_INT(7)),vt);
	jt_max=FX_MUL(RAIL_CONTACT_MU,J);
	if(jt>jt_max) jt=jt_max;
	else if(jt<-jt_max) jt=-jt_max;
	if(jt){
		a->vx+=FX_MUL(jt,tx);
		a->vy+=FX_MUL(jt,ty);
		spin_delta=FX_MUL(
			FX_DIV(FX_FROM_INT(5),FX_FROM_INT(2*BALL_RADIUS)),jt);
		a->wz-=spin_delta;
	}

	/* A fast hit on the sloped cushion nose can lift the ball. Existing
	 * airborne height lowers the threshold, allowing a low jump to glance up
	 * from the rail instead of behaving as if the cushion were vertical. */
	if(inbound>CUSHION_LIFT_THRESHOLD || a->z_q8>(BALL_RADIUS<<7)){
		fix excess=(inbound>CUSHION_LIFT_THRESHOLD)?
			(inbound-CUSHION_LIFT_THRESHOLD):(inbound>>2);
		add_vz_q8(a,FX_MUL(excess,CUSHION_LIFT_GAIN));
	}
	mark_rail_touch(a);
}

static void mark_off_table(Ball* a){
	a->active=0;
	a->pocketed=BALL_OFF_TABLE_EVENT;
	a->drop_t=0;
	a->z_q8=0;
	a->vz_q8=0;
	a->vx=0; a->vy=0;
	a->wx=0; a->wy=0; a->wz=0;
	a->masse_strength=0;
	a->masse_t=0;
}

static u8 ball_clears_cushion(const Ball* a){
	return (u8)(a->z_q8>=CUSHION_CLEARANCE_Q8);
}

/* Return nonzero when the ball has left the table. The felt coordinates end
 * at x/y 0 and TABLE_W/H; RAIL_PX provides a short visible flight over the
 * wooden rail before the off-table event is committed. */
static u8 handle_table_edges(Ball* a, const BilliardsParams* P,u8 openings){
	fix R=FX_FROM_INT(BALL_RADIUS);
	fix maxx=FX_FROM_INT(TABLE_W)-R;
	fix maxy=FX_FROM_INT(TABLE_H)-R;
	fix outer=FX_FROM_INT(RAIL_PX);
	u8 clears=ball_clears_cushion(a);
	/* Most balls are on open cloth. Avoid all mouth/rail work there. */
	if(a->x>=R && a->x<=maxx && a->y>=R && a->y<=maxy)return 0;

	if(a->x<-outer || a->x>FX_FROM_INT(TABLE_W)+outer ||
	   a->y<-outer || a->y>FX_FROM_INT(TABLE_H)+outer){
		mark_off_table(a);
		return 1;
	}
	if(clears){
		/* While high enough, do not clamp against the cushion plane. */
		return 0;
	}
	s16 x=(s16)FX_TO_INT(a->x),y=(s16)FX_TO_INT(a->y);
	u8 left=((openings&1) && y<POCKET_MOUTH_HALF) ||
	        ((openings&16) && y>TABLE_H-POCKET_MOUTH_HALF);
	u8 right=((openings&2) && y<POCKET_MOUTH_HALF) ||
	         ((openings&32) && y>TABLE_H-POCKET_MOUTH_HALF);
	u8 top=((openings&1) && x<POCKET_MOUTH_HALF) ||
	       ((openings&2) && x>TABLE_W-POCKET_MOUTH_HALF) ||
	       ((openings&4) && x>TABLE_W/2-POCKET_MOUTH_HALF && x<TABLE_W/2+POCKET_MOUTH_HALF);
	u8 bottom=((openings&16) && x<POCKET_MOUTH_HALF) ||
	          ((openings&32) && x>TABLE_W-POCKET_MOUTH_HALF) ||
	          ((openings&8) && x>TABLE_W/2-POCKET_MOUTH_HALF && x<TABLE_W/2+POCKET_MOUTH_HALF);

	if(a->x<R && !left){
		a->x=R;
		collide_rail(a,FX_ONE,0,P);
	}
	if(a->x>maxx && !right){
		a->x=maxx;
		collide_rail(a,-FX_ONE,0,P);
	}
	if(a->y<R && !top){
		a->y=R;
		collide_rail(a,0,FX_ONE,P);
	}
	if(a->y>maxy && !bottom){
		a->y=maxy;
		collide_rail(a,0,-FX_ONE,P);
	}
	return 0;
}

#ifndef BALL_LAND_RESTITUTION
#define BALL_LAND_RESTITUTION (FX_ONE>>2)
#endif
#ifndef BALL_LAND_SETTLE_Q8
#define BALL_LAND_SETTLE_Q8 (8<<8)
#endif

#ifdef __AVR__
extern s16 Pool_MulQ13(s16 a,s16 b);
#endif
static void advance_orientation(Ball* a, const BilliardsParams* P){
#if POOL_FAST_VISUALS
	/* Surface animation is sampled once per game frame. Bound its apparent
	 * angular step so hard breaks remain readable and never feed huge angles
	 * into the polynomial rotation. Physical spin/cloth/contact is untouched. */
	if(P->dt<=2979){
		fix spin=FX_ABS(a->wx)+FX_ABS(a->wy)+FX_ABS(a->wz);
		fix limit=FX_FROM_INT(P->dt>2731?40:(P->dt>2185?44:(P->dt>1093?55:70)));
		u8 shift=8;
		while(spin>limit){spin>>=1;shift++;}
#ifdef __AVR__
#define RMUL(x,y) Pool_MulQ13((s16)(x),(s16)(y))
#else
#define RMUL(x,y) ((s16)(((s32)(x)*(s32)(y))>>13))
#endif
		s16 dx=(s16)(((s32)(a->wx>>shift)*(s16)P->dt)>>11);
		s16 dy=(s16)(((s32)(a->wy>>shift)*(s16)P->dt)>>11);
		s16 dz=(s16)(((s32)(a->wz>>shift)*(s16)P->dt)>>11);
		s16 x=(s16)(a->nx>>3),y=(s16)(a->ny>>3),z=(s16)(a->nz>>3);
		s16 t2=RMUL(dx,dx)+RMUL(dy,dy)+RMUL(dz,dz);
		s32 t4=((s32)t2*t2)>>13;
		/* Q16 reciprocals avoid four software divisions per moving ball.
		 * In the bounded texture path each term differs by at most one Q13
		 * unit; collision/velocity arithmetic remains exact Q16. */
		s16 A=8192-(((u32)(u16)t2*10923UL)>>16)+(((u32)t4*546UL)>>16);
		s16 B=4096-(((u32)(u16)t2*2731UL)>>16)+(((u32)t4*91UL)>>16);
		s16 cx=RMUL(dy,z)-RMUL(dz,y),cy=RMUL(dz,x)-RMUL(dx,z),cz=RMUL(dx,y)-RMUL(dy,x);
		a->nx=(fix)(x+RMUL(A,cx)+RMUL(B,RMUL(dy,cz)-RMUL(dz,cy)))*8;
		a->ny=(fix)(y+RMUL(A,cy)+RMUL(B,RMUL(dz,cx)-RMUL(dx,cz)))*8;
		a->nz=(fix)(z+RMUL(A,cz)+RMUL(B,RMUL(dx,cy)-RMUL(dy,cx)))*8;
#undef RMUL
	}else
#endif
	{
	fix dx=mul_dt(a->wx,P->dt);
	fix dy=mul_dt(a->wy,P->dt);
	fix dz=mul_dt(a->wz,P->dt);
	fix theta2=FX_MUL(dx,dx)+FX_MUL(dy,dy)+FX_MUL(dz,dz);
	fix theta4=FX_MUL(theta2,theta2);
	fix A=FX_ONE-(theta2/6)+(theta4/120);
	fix B=(FX_ONE>>1)-(theta2/24)+(theta4/720);
	rotate_unit_vector_step(&a->nx,&a->ny,&a->nz,dx,dy,dz,A,B);
	}
	a->orient_renorm++;
	if(a->orient_renorm>=BALL_ORIENTATION_RENORM_STEPS){
		norm3_fx(&a->nx,&a->ny,&a->nz);
		a->orient_renorm=0;
	}
}

static fix cloth_direction(fix x,fix y,fix* ux,fix* uy);
static void apply_masse_curve(Ball* a, const BilliardsParams* P){
	fix v,ux,uy,scale,curve;
	if(!a->masse_t || !a->masse_strength || !a->wz) return;
	/* Reuse the overflow-safe direction calculation: full-power velocities
	 * cannot be squared into a signed Q16.16 intermediate. */
	v=cloth_direction(a->vx,a->vy,&ux,&uy);
	if(v<FX_FROM_INT(3)) return;
	scale=FX_DIV(FX_FROM_INT(a->masse_strength),FX_FROM_INT(127));
	curve=FX_MUL(FX_MUL(P->magnus_k,a->wz),scale);
	a->vx+=mul_dt(FX_MUL(-uy,curve),P->dt);
	a->vy+=mul_dt(FX_MUL( ux,curve),P->dt);
}

/* Cloth forces need vector direction and speed, not an exact contact normal.
 * Linearly interpolated reciprocal/hypotenuse tables have <0.02% relative
 * error over an octant. Collision normals retain the exact square root.
 * Work with magnitudes directly: squaring a >181 px/s Q16 speed would overflow
 * a signed Q16 intermediate at the strongest cue settings. */
static const u16 cloth_inverse[33] PROGMEM={65535,65504,65408,65250,65030,64750,64414,64022,63579,63088,62553,61977,61363,60717,60041,59340,58617,57876,57120,56351,55574,54791,54004,53216,52429,51644,50863,50089,49321,48561,47811,47071,46341};
static const u16 cloth_hypotenuse[33] PROGMEM={32768,32784,32832,32912,33023,33166,33339,33543,33776,34039,34331,34650,34996,35369,35767,36189,36636,37105,37596,38109,38642,39194,39765,40354,40960,41582,42221,42874,43541,44222,44916,45623,46341};
static u16 cloth_lerp(const u16* table,u8 index,u16 fraction){
 u16 first=pgm_read_word(table+index);
 if(index==32)return first;
 s16 delta=(s16)(pgm_read_word(table+index+1)-first);
 return first+(s16)(((s32)delta*fraction)>>11);
}
static fix cloth_direction(fix x,fix y,fix* ux,fix* uy){
 fix ax=FX_ABS(x),ay=FX_ABS(y),hi=ax>ay?ax:ay,lo=ax>ay?ay:ax;
 if(!hi){*ux=0;*uy=0;return 0;}
 fix ratio=unit_div(lo,hi);
 u8 index=(u8)((u32)ratio>>11);u16 fraction=(u16)ratio&2047;
 fix major=cloth_lerp(cloth_inverse,index,fraction);
 fix minor=mul_dt(ratio,major);
 fix nx=ax>=ay?major:minor,ny=ax>=ay?minor:major;
 *ux=x<0?-nx:nx;*uy=y<0?-ny:ny;
 return mul_dt(hi,cloth_lerp(cloth_hypotenuse,index,fraction))*2;
}

static void advance_ground_motion(Ball* a, const BilliardsParams* P){
	const fix R=FX_FROM_INT(BALL_RADIUS);
	const fix dt=P->dt;
	fix sx,sy,ux,uy,slip;
	fix eps=FX_ONE>>6;

	apply_masse_curve(a,P);
	sx=a->vx+FX_MUL(R,a->wy);
	sy=a->vy-FX_MUL(R,a->wx);
	slip=cloth_direction(sx,sy,&ux,&uy);
	if(slip>eps){
		fix dv,max_dv,dvx,dvy,K;
		/* Contact slip changes by 7/2 times the linear impulse for a solid
		 * sphere. Stop at rolling contact instead of overshooting through it:
		 * the old fixed acceleration reversed small slip every frame forever. */
		dv=mul_dt(FX_MUL(P->mu_slide,P->g),dt);
		max_dv=FX_MUL(slip,(FX_ONE*2)/7);
		if(dv>max_dv)dv=max_dv;
		dvx=-FX_MUL(dv,ux);
		dvy=-FX_MUL(dv,uy);
		a->vx+=dvx;
		a->vy+=dvy;
		K=FX_DIV(FX_FROM_INT(5),FX_FROM_INT(2*BALL_RADIUS));
		a->wx+=FX_MUL(K,-dvy);
		a->wy+=FX_MUL(K,dvx);
	}else{
		if(a->vx || a->vy){
			fix v=cloth_direction(a->vx,a->vy,&ux,&uy);
			fix dv;
			if(v){
				dv=mul_dt(FX_MUL(P->mu_roll,P->g),dt);
				if(dv>=v){a->vx=0;a->vy=0;}
				else{
					a->vx-=FX_MUL(dv,ux);
					a->vy-=FX_MUL(dv,uy);
				}
				/* Rolling resistance preserves the no-slip relationship. Using
				 * sliding-contact angular acceleration here reintroduced slip. */
				a->wx=a->vy/BALL_RADIUS;
				a->wy=-(a->vx/BALL_RADIUS);
			}
		}
	}
}

static void advance_airborne(Ball* a, const BilliardsParams* P){
	fix dv=mul_dt(P->g,P->dt);
	s32 dz;
	a->vz_q8=clamp_s16((s32)a->vz_q8-(s32)(dv>>8));
	dz=((s32)a->vz_q8*(s32)P->dt)>>16;
	a->z_q8=clamp_s16((s32)a->z_q8+dz);
	if(a->z_q8<=0){
		a->z_q8=0;
		if(a->vz_q8<0 && -(s32)a->vz_q8>BALL_LAND_SETTLE_Q8){
			fix vz=((fix)(-(s32)a->vz_q8))<<8;
			a->vz_q8=(s16)(FX_MUL(vz,BALL_LAND_RESTITUTION)>>8);
			a->vx=FX_MUL(a->vx,FX_ONE-(FX_ONE>>5));
			a->vy=FX_MUL(a->vy,FX_ONE-(FX_ONE>>5));
		}else{
			a->vz_q8=0;
		}
	}
}

static void finish_frame_damping(Ball* b, const BilliardsParams* P){
	if(b->pocketed || !b->active) return;
	/* Orientation is visual state and only needs one update per displayed game
	 * frame.  Updating it in both half-steps doubled a large set of 64-bit
	 * multiplies during every break without improving collision accuracy. */
	#if POOL_ROM_ONLY_BALL_RENDERER
	/* This profile's cue frame is always plain white. Its surface normal is
	 * invisible; angular velocity still participates fully in the physics. */
	if(b->active && b->kind!=BALL_CUE)advance_orientation(b,P);
#else
	if(b->active)advance_orientation(b,P);
#endif
	if(Billiards_IsAirborne(b))
		b->wz=FX_MUL(b->wz,FX_ONE-(FX_ONE>>13));
	else{
		/* Dry cloth friction must also bring a stationary spinning ball to
		 * rest in finite time, so residual side spin cannot block turn end. */
		fix spin_step=FX_MUL(FX_DIV(FX_FROM_INT(5),FX_FROM_INT(2*BALL_RADIUS)),
			mul_dt(FX_MUL(P->mu_roll,P->g),P->dt));
		if(FX_ABS(b->wz)<=spin_step)b->wz=0;
		else if(b->wz>0)b->wz-=spin_step;
		else b->wz+=spin_step;
	}
	if(b->masse_t && b->masse_strength && b->wz) b->masse_t--;
}

static void sleep_if_still(Ball* b){
	if((FX_ABS(b->vx)<(FX_ONE>>8)) &&
	   (FX_ABS(b->vy)<(FX_ONE>>8)) &&
	   (FX_ABS(b->wx)<(FX_ONE>>8)) &&
	   (FX_ABS(b->wy)<(FX_ONE>>8)) &&
	   (FX_ABS(b->wz)<(FX_ONE>>8)) &&
	   b->z_q8==0 && FX_ABS(b->vz_q8)<(1<<7)){
		b->vx=0;
		b->vy=0;
		b->wx=0;
		b->wy=0;
		b->wz=0;
		b->vz_q8=0;
		b->masse_strength=0;
		b->masse_t=0;
		/* Finish on a true unit normal so a stopped cached frame cannot depend
		 * on residual integration drift.  This runs once when the ball sleeps.
		 */
		if(b->orient_renorm){
			norm3_fx(&b->nx,&b->ny,&b->nz);
			b->orient_renorm=0;
		}
		b->active=0;
	}
}

/* Two half-steps are used only when a ball can move far enough in one video
 * frame to create a deep sphere overlap. This improves break shots, very
 * close combinations, rail hops, and pocket-jaw contact without permanently
 * doubling the 120 pair checks used by a full rack.
 */
#ifndef PHYSICS_SUBSTEP_TRIGGER_DIV
#define PHYSICS_SUBSTEP_TRIGGER_DIV 2
#endif
#ifndef PHYSICS_MAX_SUBSTEPS
#define PHYSICS_MAX_SUBSTEPS 4
#endif

static u8 choose_physics_substeps(const Ball* balls, u8 count, const BilliardsParams* P){
	const fix trigger=FX_FROM_INT((BALL_RADIUS/PHYSICS_SUBSTEP_TRIGGER_DIV)>0?
		(BALL_RADIUS/PHYSICS_SUBSTEP_TRIGGER_DIV):1);
	u8 i;
	u8 steps=1;
	fix fastest=0,second=0;
	if(PHYSICS_MAX_SUBSTEPS<2) return 1;
	for(i=0;i<count;i++){
		const Ball* b=&balls[i];
		fix planar;
		s32 vertical;
		if(!b->active || b->pocketed) continue;
		/* abs(vx)+abs(vy) is a conservative, square-root-free speed bound. */
		planar=mul_dt(FX_ABS(b->vx)+FX_ABS(b->vy),P->dt);
		fix speed=FX_ABS(b->vx)+FX_ABS(b->vy);
		if(speed>fastest){second=fastest;fastest=speed;}
		else if(speed>second)second=speed;
		vertical=((s32)FX_ABS(b->vz_q8)*(s32)P->dt)>>16;
		if((planar>trigger || vertical>((BALL_RADIUS<<8)/PHYSICS_SUBSTEP_TRIGGER_DIV)) && steps<2)
			steps=2;
		/* A hard shot also needs shorter steps near a rail or pocket jaw,
		 * even if no other ball is nearby. Keep open-table travel cheap. */
		if(PHYSICS_MAX_SUBSTEPS>2 && planar>FX_FROM_INT(2*(BALL_DIAM-1))){
			u16 pixels=(u16)(((u32)planar+65535UL)>>16);
			s16 margin=(s16)pixels+BALL_RADIUS+1;
			s16 x=(s16)FX_TO_INT(b->x),y=(s16)FX_TO_INT(b->y);
			if(x<margin || x>TABLE_W-margin || y<margin || y>TABLE_H-margin){
				u16 required=(pixels+BALL_DIAM-2)/(BALL_DIAM-1);
				if(required>PHYSICS_MAX_SUBSTEPS)required=PHYSICS_MAX_SUBSTEPS;
				if(required>steps)steps=(u8)required;
			}
		}
	}
	/* Two opposing fast balls can cross within the old two half-steps at
	 * 22 Hz. Increase only for nearby closing pairs that need the extra work. */
	if(PHYSICS_MAX_SUBSTEPS>2 &&
	   mul_dt(fastest+second,P->dt)>FX_FROM_INT(2*(BALL_DIAM-1))){
		for(i=0;i<count;i++)for(u8 j=i+1;j<count;j++){
			const Ball *a=&balls[i],*b=&balls[j];
			if(a->pocketed || b->pocketed || (!a->active && !b->active))continue;
			fix vx=b->vx-a->vx,vy=b->vy-a->vy;
			/* A rounded-up speed gives a conservative travel bound with
			 * one native product; ordinary pairs need no position/dot work. */
			u16 speed=(u16)(((u32)FX_ABS(vx)+(u32)FX_ABS(vy)+65535UL)>>16);
			u32 travel=(u32)speed*(u16)P->dt;
			if(travel<=(u32)FX_FROM_INT(2*(BALL_DIAM-1)))continue;
			s16 dx=(s16)(FX_TO_INT(b->x)-FX_TO_INT(a->x));
			s16 dy=(s16)(FX_TO_INT(b->y)-FX_TO_INT(a->y));
			if(dx>40 || dx<-40 || dy>40 || dy<-40)continue;
			if((s32)dx*FX_TO_INT(vx)+(s32)dy*FX_TO_INT(vy)>=0)continue;
			u16 pixels=(u16)((travel+FX_ONE-1)>>16);
			u16 required=(pixels+BALL_DIAM-2)/(BALL_DIAM-1);
			if(required>PHYSICS_MAX_SUBSTEPS)required=PHYSICS_MAX_SUBSTEPS;
			if(required>steps)steps=(u8)required;
		}
	}
	return steps;
}

static void step_no_pockets_once(Ball* balls, u8 count, const BilliardsParams* P,const BilliardsParams* cloth){
	u8 i,j;
	for(i=0;i<count;i++){
		Ball* b=&balls[i];
		if(!b->active || b->pocketed) continue;
		if(Billiards_IsAirborne(b)) advance_airborne(b,P);
		else if(cloth)advance_ground_motion(b,cloth);
		b->x+=mul_dt(b->vx,P->dt);
		b->y+=mul_dt(b->vy,P->dt);
	}
	for(i=0;i<count;i++)for(j=i+1;j<count;j++)
  if(ball_pair_may_touch(&balls[i],&balls[j]))collide_ball_ball(&balls[i],&balls[j],P);
	for(i=0;i<count;i++){
		Ball* b=&balls[i];
		if(!b->active || b->pocketed)continue;
		if(handle_table_edges(b,P,0)) continue;
		sleep_if_still(b);
	}
}

void Billiards_Step(Ball* balls, u8 count, const BilliardsParams* P){
	BilliardsParams subP=*P;
	u8 steps=choose_physics_substeps(balls,count,P);
	u8 s,i;
	_uze_last_physics_substeps=steps;
	subP.dt=P->dt/steps;
	/* Cloth forces integrate once per simulation tick. Collision/position
	 * substeps still prevent tunnelling; they do not need to duplicate the
	 * square roots and normalizations used by the fixed-rate cloth model. */
	for(s=0;s<steps;s++) step_no_pockets_once(balls,count,&subP,s?0:P);
	for(i=0;i<count;i++) finish_frame_damping(&balls[i],P);
}

static fix closest_on_segment(fix ax, fix ay, fix bx, fix by, fix px, fix py, fix* cx, fix* cy){
	fix abx=bx-ax;
	fix aby=by-ay;
	fix apx=px-ax;
	fix apy=py-ay;
	fix ab2=FX_MUL(abx,abx)+FX_MUL(aby,aby);
	fix t;
	if(ab2<=0){
		*cx=ax;
		*cy=ay;
		return 0;
	}
	t=FX_DIV(dot2(apx,apy,abx,aby),ab2);
	if(t<0) t=0;
	if(t>FX_ONE) t=FX_ONE;
	*cx=ax+FX_MUL(abx,t);
	*cy=ay+FX_MUL(aby,t);
	return t;
}

static void reflect_velocity(Ball* a, fix nx, fix ny, fix e, fix t_damp){
	fix vdotn=dot2(a->vx,a->vy,nx,ny);
	if(vdotn>=0)return;
	fix J=FX_MUL(FX_ONE+e,vdotn);
	fix tn,tx,ty;
	a->vx-=FX_MUL(J,nx);
	a->vy-=FX_MUL(J,ny);
	tn=dot2(a->vx,a->vy,nx,ny);
	tx=a->vx-FX_MUL(tn,nx);
	ty=a->vy-FX_MUL(tn,ny);
	a->vx-=FX_MUL(t_damp,tx);
	a->vy-=FX_MUL(t_damp,ty);
}

static void start_drop(Ball* b, u8 pk_idx){
	b->z_q8=0;
	b->vz_q8=0;
	b->masse_strength=0;
	b->masse_t=0;
	b->drop_pk=pk_idx;
	b->drop_t=18;
}

static u8 handle_pocket_for_ball(Ball* b, const Pocket* pk, u8 pk_index){
	u8 s;
	/* A ball above the pocket jaws is still over the table, not captured. */
	if(b->z_q8>((s16)BALL_RADIUS<<8)) return 0;
	for(s=0;s<2;s++){
		fix ax=(s==0)?pk->a1x:pk->a2x;
		fix ay=(s==0)?pk->a1y:pk->a2y;
		fix bx=(s==0)?pk->b1x:pk->b2x;
		fix by=(s==0)?pk->b1y:pk->b2y;
		fix cx,cy,dx,dy,d2,R;
		(void)closest_on_segment(ax,ay,bx,by,b->x,b->y,&cx,&cy);
		dx=b->x-cx;
		dy=b->y-cy;
		d2=FX_MUL(dx,dx)+FX_MUL(dy,dy);
		R=FX_FROM_INT(BALL_RADIUS);
		if(d2<FX_MUL(R,R)){
			fix d=isqrt_fx(d2);
			fix nx,ny,pen;
			if(!d){
				nx=FX_ONE;
				ny=0;
			}else{
				nx=FX_DIV(dx,d);
				ny=FX_DIV(dy,d);
			}
			pen=R-d;
			b->x+=FX_MUL(pen,nx);
			b->y+=FX_MUL(pen,ny);
			reflect_velocity(b,nx,ny,pk->e_jaw,pk->t_damp);
			b->wz=FX_MUL(b->wz,FX_ONE-(FX_ONE>>8));
			mark_rail_touch(b);
		}
	}

	{
		fix ux=pk->cx-b->x;
		fix uy=pk->cy-b->y;
		fix r2=FX_MUL(ux,ux)+FX_MUL(uy,uy);
		/* Commit only after crossing the visible mouth, never over open felt.
		 * Once over the well, even a very slow ball falls under gravity. */
		fix mouth;
		switch(pk_index){
		case 0:mouth=b->x+b->y;break;
		case 1:mouth=FX_FROM_INT(TABLE_W)-b->x+b->y;break;
		case 2:mouth=b->y;break;
		case 3:mouth=FX_FROM_INT(TABLE_H)-b->y;break;
		case 4:mouth=b->x+FX_FROM_INT(TABLE_H)-b->y;break;
		default:mouth=FX_FROM_INT(TABLE_W+TABLE_H)-b->x-b->y;break;
		}
		if(mouth<=0 && r2<=FX_MUL(pk->r_cap,pk->r_cap)){
				b->pocketed=1;
				b->active=0;
				b->vx=0;
				b->vy=0;
				b->wx=0;
				b->wy=0;
				b->wz=0;
				start_drop(b,pk_index);
				PoolAudio_QueuePocket();
				return 1;
		}
	}
	return 0;
}

static u8 pocket_candidate_mask(const Ball* b){
	/* Jaws now end at the rail mouth, rather than sixteen pixels inboard. */
	const s16 margin=POCKET_MOUTH_HALF+BALL_RADIUS+2;
	const s16 mid=(s16)(TABLE_W/2);
	s16 x=(s16)FX_TO_INT(b->x);
	s16 y=(s16)FX_TO_INT(b->y);
	u8 mask=0;
	if(y<margin){
		if(x<margin) mask|=(u8)(1U<<0);
		if(x>(TABLE_W-margin)) mask|=(u8)(1U<<1);
		if(x>(mid-margin) && x<(mid+margin)) mask|=(u8)(1U<<2);
	}
	if(y>(TABLE_H-margin)){
		if(x>(mid-margin) && x<(mid+margin)) mask|=(u8)(1U<<3);
		if(x<margin) mask|=(u8)(1U<<4);
		if(x>(TABLE_W-margin)) mask|=(u8)(1U<<5);
	}
	return mask;
}

static void step_with_pockets_once(Ball* balls, u8 count, const BilliardsParams* P, const Pocket* pockets, u8 npockets,const BilliardsParams* cloth){
	u8 i,j,p;
	u8 openings=npockets>=6?63:(u8)((1U<<npockets)-1);
	for(i=0;i<count;i++){
		Ball* b=&balls[i];
		if(!b->active || b->pocketed) continue;
		if(Billiards_IsAirborne(b)) advance_airborne(b,P);
		else if(cloth)advance_ground_motion(b,cloth);
		b->x+=mul_dt(b->vx,P->dt);
		b->y+=mul_dt(b->vy,P->dt);
	}
	for(i=0;i<count;i++)for(j=i+1;j<count;j++)
  if(ball_pair_may_touch(&balls[i],&balls[j]))collide_ball_ball(&balls[i],&balls[j],P);
	for(i=0;i<count;i++){
		Ball* b=&balls[i];
		if(!b->active || b->pocketed)continue;
		{
			u8 candidates=pocket_candidate_mask(b);
			for(p=0;p<npockets;p++){
				Pocket generated;
				const Pocket* pk;
				if(!(candidates&(u8)(1U<<p))) continue;
				if(pockets){
					pk=&pockets[p];
				}else{
#ifdef POOL_HOST_PHYSICS_PROFILE
					_uze_pocket_geometry_builds++;
#endif
					BuildPocketWPA(&generated,p);
					pk=&generated;
				}
				if(handle_pocket_for_ball(b,pk,p)) break;
			}
		}
		if(!b->pocketed && !handle_table_edges(b,P,openings))sleep_if_still(b);
	}
}

void Billiards_StepWithPockets(Ball* balls, u8 count, const BilliardsParams* P, const Pocket* pockets, u8 npockets){
	BilliardsParams subP=*P;
	u8 steps=choose_physics_substeps(balls,count,P);
	u8 s,i;
	_uze_last_physics_substeps=steps;
	subP.dt=P->dt/steps;
	for(s=0;s<steps;s++) step_with_pockets_once(balls,count,&subP,pockets,npockets,s?0:P);
	for(i=0;i<count;i++) finish_frame_damping(&balls[i],P);
}

void Billiards_RenderBallStripeShaded(const Ball* b, const StripeTemplate* T, u8* dst, u8 base_col, u8 stripe_col, u8 base_shade_col, u8 stripe_shade_col, u8 stripe_halfwidth_256){
	const u16 N=(u16)T->w*(u16)T->h;
	fix w=FX_DIV(FX_FROM_INT(stripe_halfwidth_256),FX_FROM_INT(256));
	u16 idx;
	for(idx=0;idx<(N>>1);idx++) dst[idx]=0;
	for(idx=0;idx<N;idx++){
		u8 color=0;
		if(T->mask[idx]){
			s32 x=T->px[idx];
			s32 y=T->py[idx];
			s32 z=T->pz[idx];
			u8 dim;
			fix s=(fix)((((fix64)b->nx*(fix64)x)>>15)+(((fix64)b->ny*(fix64)y)>>15)+(((fix64)b->nz*(fix64)z)>>15));
			dim=(((u8)((z>>7)&0x7F))>80)?1:0;
			if(FX_ABS(s)<=w) color=dim?stripe_shade_col:stripe_col;
			else color=dim?base_shade_col:base_col;
		}
		if((idx&1)==0) dst[idx>>1]=(dst[idx>>1]&0x0F)|(color<<4);
		else dst[idx>>1]=(dst[idx>>1]&0xF0)|(color&0x0F);
	}
}

void Billiards_RenderBallStripe(const Ball* b, const StripeTemplate* T, u8* dst, u8 base_col, u8 stripe_col, u8 shade_col, u8 stripe_halfwidth_256){
	Billiards_RenderBallStripeShaded(b,T,dst,base_col,stripe_col,shade_col,shade_col,stripe_halfwidth_256);
}

void Billiards_RenderBallSolidSpot(const Ball* b, const StripeTemplate* T, u8* dst, u8 base_col, u8 spot_col, u8 ring_col, u8 shade_col, u8 spot_cos_256, u8 ring_thick_256){
	const u16 N=(u16)T->w*(u16)T->h;
	fix c=FX_DIV(FX_FROM_INT(spot_cos_256),FX_FROM_INT(256));
	fix t=FX_DIV(FX_FROM_INT(ring_thick_256),FX_FROM_INT(256));
	u16 idx;
	for(idx=0;idx<(N>>1);idx++) dst[idx]=0;
	for(idx=0;idx<N;idx++){
		u8 color=0;
		if(T->mask[idx]){
			s32 x=T->px[idx];
			s32 y=T->py[idx];
			s32 z=T->pz[idx];
			fix s=(fix)((((fix64)b->nx*(fix64)x)>>15)+(((fix64)b->ny*(fix64)y)>>15)+(((fix64)b->nz*(fix64)z)>>15));
			if(s>=c+t) color=spot_col;
			else if(ring_thick_256 && FX_ABS(s-c)<=t) color=ring_col;
			else color=(((u8)((z>>7)&0x7F))>80)?shade_col:base_col;
		}
		if((idx&1)==0) dst[idx>>1]=(dst[idx>>1]&0x0F)|(color<<4);
		else dst[idx>>1]=(dst[idx>>1]&0xF0)|(color&0x0F);
	}
}

static u16 map_small_to_big(u8 size_px, u8 i, u8 j){
	u16 si=(u16)i*(u16)BALL_DIAM+(size_px>>1);
	u16 sj=(u16)j*(u16)BALL_DIAM+(size_px>>1);
	u8 bi=(u8)(si/size_px);
	u8 bj=(u8)(sj/size_px);
	if(bi>=BALL_DIAM) bi=BALL_DIAM-1;
	if(bj>=BALL_DIAM) bj=BALL_DIAM-1;
	return (u16)bj*(u16)BALL_DIAM+(u16)bi;
}

void Billiards_RenderBallStripeShaded_Scaled(const Ball* b, const StripeTemplate* T, u8* dst, u8 base_col, u8 stripe_col, u8 base_shade_col, u8 stripe_shade_col, u8 stripe_halfwidth_256, u8 size_px){
	u16 N=(u16)size_px*(u16)size_px;
	u16 idx;
	fix w=FX_DIV(FX_FROM_INT(stripe_halfwidth_256),FX_FROM_INT(256));
	for(idx=0;idx<((N+1)>>1);idx++) dst[idx]=0;
	for(idx=0;idx<N;idx++){
		u8 i=(u8)(idx%size_px);
		u8 j=(u8)(idx/size_px);
		u16 sidx=map_small_to_big(size_px,i,j);
		u8 color=0;
		if(T->mask[sidx]){
			s32 x=T->px[sidx];
			s32 y=T->py[sidx];
			s32 z=T->pz[sidx];
			u8 dim;
			fix s=(fix)((((fix64)b->nx*(fix64)x)>>15)+(((fix64)b->ny*(fix64)y)>>15)+(((fix64)b->nz*(fix64)z)>>15));
			dim=(((u8)((z>>7)&0x7F))>80)?1:0;
			if(FX_ABS(s)<=w) color=dim?stripe_shade_col:stripe_col;
			else color=dim?base_shade_col:base_col;
		}
		if((idx&1)==0) dst[idx>>1]=(dst[idx>>1]&0x0F)|(color<<4);
		else dst[idx>>1]=(dst[idx>>1]&0xF0)|(color&0x0F);
	}
}

void Billiards_RenderBallStripe_Scaled(const Ball* b, const StripeTemplate* T, u8* dst, u8 base_col, u8 stripe_col, u8 shade_col, u8 stripe_halfwidth_256, u8 size_px){
	Billiards_RenderBallStripeShaded_Scaled(b,T,dst,base_col,stripe_col,shade_col,shade_col,stripe_halfwidth_256,size_px);
}

void Billiards_RenderBallSolidSpot_Scaled(const Ball* b, const StripeTemplate* T, u8* dst, u8 base_col, u8 spot_col, u8 ring_col, u8 shade_col, u8 spot_cos_256, u8 ring_thick_256, u8 size_px){
	u16 N=(u16)size_px*(u16)size_px;
	u16 idx;
	fix c=FX_DIV(FX_FROM_INT(spot_cos_256),FX_FROM_INT(256));
	fix t=FX_DIV(FX_FROM_INT(ring_thick_256),FX_FROM_INT(256));
	for(idx=0;idx<((N+1)>>1);idx++) dst[idx]=0;
	for(idx=0;idx<N;idx++){
		u8 i=(u8)(idx%size_px);
		u8 j=(u8)(idx/size_px);
		u16 sidx=map_small_to_big(size_px,i,j);
		u8 color=0;
		if(T->mask[sidx]){
			s32 x=T->px[sidx];
			s32 y=T->py[sidx];
			s32 z=T->pz[sidx];
			fix s=(fix)((((fix64)b->nx*(fix64)x)>>15)+(((fix64)b->ny*(fix64)y)>>15)+(((fix64)b->nz*(fix64)z)>>15));
			if(s>=c+t) color=spot_col;
			else if(ring_thick_256 && FX_ABS(s-c)<=t) color=ring_col;
			else color=(((u8)((z>>7)&0x7F))>80)?shade_col:base_col;
		}
		if((idx&1)==0) dst[idx>>1]=(dst[idx>>1]&0x0F)|(color<<4);
		else dst[idx>>1]=(dst[idx>>1]&0xF0)|(color&0x0F);
	}
}

void Billiards_GetRenderXYSize(const Ball* b, const Pocket* pockets, u8 npockets, s16* out_x, s16* out_y, u8* out_size_px){
	if(!b->drop_t){
		*out_x=(s16)FX_TO_INT(b->x)-(s16)BALL_RADIUS;
		*out_y=(s16)FX_TO_INT(b->y)-(s16)BALL_RADIUS;
		*out_size_px=BALL_DIAM;
		return;
	}
	{
		Pocket generated;
		const Pocket* pk=0;
		u8 t=b->drop_t;
		if(b->drop_pk<npockets){
			if(pockets) pk=&pockets[b->drop_pk];
			else { BuildPocketWPA(&generated,b->drop_pk); pk=&generated; }
		}
		fix cx=pk?pk->cx:b->x;
		fix cy=pk?pk->cy:b->y;
		fix f=FX_DIV(FX_FROM_INT(18-t),FX_FROM_INT(18));
		fix nx=b->x+FX_MUL(cx-b->x,f);
		fix ny=b->y+FX_MUL(cy-b->y,f);
#if BALL_DIAM <= 8
		u8 sz=(t>13)?BALL_DIAM:((t>9)?6:((t>5)?4:2));
#else
		u8 sz=(t>12)?BALL_DIAM:((t>8)?10:((t>4)?8:6));
		if(sz>BALL_DIAM) sz=BALL_DIAM;
#endif
		*out_x=(s16)FX_TO_INT(nx)-(s16)(sz>>1);
		*out_y=(s16)FX_TO_INT(ny)-(s16)(sz>>1);
		*out_size_px=sz;
	}
}

void Billiards_PocketCenter(u8 index,s16* x,s16* y){
 const s16 out=POCKET_WELL_OFFSET;
 switch(index){
 default:case 0:*x=-out;*y=-out;break;
 case 1:*x=TABLE_W+out;*y=-out;break;
 case 2:*x=TABLE_W/2;*y=-out;break;
 case 3:*x=TABLE_W/2;*y=TABLE_H+out;break;
 case 4:*x=-out;*y=TABLE_H+out;break;
 case 5:*x=TABLE_W+out;*y=TABLE_H+out;break;
 }
}

void BuildPocketWPA(Pocket* p, u8 index){
 const fix mouth=FX_FROM_INT(POCKET_MOUTH_HALF);
 const fix out=FX_FROM_INT(POCKET_WELL_OFFSET);
 s16 x,y;Billiards_PocketCenter(index,&x,&y);
 p->cx=FX_FROM_INT(x);p->cy=FX_FROM_INT(y);
 p->r_cap=FX_FROM_INT(BALL_RADIUS+2);
 p->e_jaw=FX_ONE-(FX_ONE>>3);p->t_damp=FX_ONE>>4;
 if(index==2 || index==3){
  const fix mid=FX_FROM_INT(TABLE_W/2);
  p->a1x=mid-mouth;p->a1y=0;
  p->b1x=mid-mouth+FX_FROM_INT(3);p->b1y=-out;
  p->a2x=mid+mouth;p->a2y=0;
  p->b2x=mid+mouth-FX_FROM_INT(3);p->b2y=-out;
 }else{
  /* Cushion end faces live in the rail; no phantom jaws cross the felt. */
  p->a1x=mouth;p->a1y=0;p->b1x=mouth-out;p->b1y=-out;
  p->a2x=0;p->a2y=mouth;p->b2x=-out;p->b2y=mouth-out;
  if(index==1 || index==5){
   p->a1x=FX_FROM_INT(TABLE_W)-p->a1x;p->b1x=FX_FROM_INT(TABLE_W)-p->b1x;
   p->a2x=FX_FROM_INT(TABLE_W)-p->a2x;p->b2x=FX_FROM_INT(TABLE_W)-p->b2x;
  }
 }
 if(index>=3){
  p->a1y=FX_FROM_INT(TABLE_H)-p->a1y;p->b1y=FX_FROM_INT(TABLE_H)-p->b1y;
  p->a2y=FX_FROM_INT(TABLE_H)-p->a2y;p->b2y=FX_FROM_INT(TABLE_H)-p->b2y;
 }
}

void BuildPocketsWPA(Pocket* P){
	u8 i;
	for(i=0;i<6;i++) BuildPocketWPA(&P[i],i);
}
