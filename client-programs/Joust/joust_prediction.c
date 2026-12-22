/* Disposable local movement only. No writes to game RAM or audio.
 * Collision arithmetic mirrors the original point probes; undefined scratch
 * results suppress the preview instead of borrowing mutable game scratch. */
#define JOUST_RAM_FAST_ACCESS 1
#include "joust_prediction.h"
#include "joust_net.h"
#include "joust_frontend.h"
#include "joust_uzebox_input.h"
#include "joust7800_game.h"
#include "joust7800_consts.h"
#include "joust7800_ram.h"
#include "joust7800_tables.h"
#include "joust7800_flash.h"

#if !defined(__AVR__) || defined(JOUST_C_PREDICTION_REFERENCE)
static void clear_skid(JoustPreviewMotion *v){
 if(v->skid){v->y--;v->skid=0;v->foot=0;}
}
#if !defined(__AVR__) || defined(JOUST_C_PREDICTION_REFERENCE)
void JoustPreview_Load(JoustPreviewMotion *v,u8 slot){
#define LOAD(field,address) v->field=R8Array(address,slot)
 LOAD(xlo,GameObjectXCoordLo);LOAD(x,GameObjectXCoordHi);
 LOAD(ylo,GameObjectYCoordLo);LOAD(y,GameObjectYCoordHi);
 LOAD(xv,GameObjectXVelocity);LOAD(yvlo,GameObjectYVelocityLo);LOAD(yvhi,GameObjectYVelocityHi);
 LOAD(direction,GameObjectDirection);LOAD(air,GameObjectInAir);
 LOAD(fire,P0FireDebounce);LOAD(last_fire,P0LastFire);LOAD(current_fire,P0CurrentFire);
 LOAD(joydelay,P0JoyDelay);LOAD(skid,GameObjectSkidDirection);
 LOAD(charge,GameObjectChargingTimer);LOAD(foot_timer,GameObjectFootstepAnimTimer);
 LOAD(foot,GameObjectFootstepAnimIndex);LOAD(animation,GameObjectAnimationFrame);
 LOAD(skip,GameObjectPlatformSkipState);
#undef LOAD
}
#endif
#if !defined(__AVR__) || defined(JOUST_C_PREDICTION_REFERENCE)
void JoustPreview_Input(JoustPreviewMotion *v,u8 pad){
 u8 sample=pad&4u?0:128,flap=0;
 /* Frame's first NMI delays a new release; its trailing NMI completes it. */
 if(sample==v->last_fire || !sample)v->current_fire=sample;
 v->last_fire=sample;
 if(v->current_fire!=v->fire){
  v->fire=v->current_fire;
  if(!v->fire){
   u16 velocity=((u16)v->yvhi<<8)|v->yvlo;
   velocity-=((u16)JOUST_READ_BYTE(BirdFlapLiftFactorHiLUT,3)<<8)|JOUST_READ_BYTE(BirdFlapLiftFactorLoLUT,3);
   v->yvlo=velocity;v->yvhi=velocity>>8;
   if(!v->air)v->y--;
   v->animation=1;v->air=1;v->skip=0;flap=1;clear_skid(v);
  }else v->animation=0;
 }
 if(!v->air){if(v->joydelay){v->joydelay--;return;}v->joydelay=4;}
 u8 right=pad&2u,left=pad&1u;
 if(!right && !left)return;
 u8 direction=right?Direction_Right:Direction_Left;
 if(v->air){v->direction=direction;if(flap)v->xv+=right?1:-1;return;}
 if((right && (v->xv&128u) && v->xv<SKID_VELOCITY_THRESHOLD_LEFT) ||
    (!right && !(v->xv&128u) && v->xv>=SKID_VELOCITY_THRESHOLD_RIGHT)){
  if(!v->skid){v->y++;v->skid=right?Direction_Left:Direction_Right;v->foot=SKID_ANIMATION_FRAME;}
  return;
 }
 if(!v->xv && v->direction!=direction){v->direction=direction;return;}
 if(v->skid){
  if((right && (v->skid&128u)) || (!right && !(v->skid&128u)))return;
  clear_skid(v);
 }
 v->xv+=right?1:-1;
}
#endif
#if !defined(__AVR__) || defined(JOUST_C_PREDICTION_REFERENCE)
u8 JoustPreview_Probe(const JoustPreviewMotion *v,u8 point,JoustPreviewCollision *c){
 c->flags=0;c->x=v->x;c->y=v->y;c->overlap=0;c->uncertain=1;

	u8 temp60;
	u8 d;
	u8 r;
	u8 overlap;
	u8 mask;
	c->px = GetPlatformCollisionPointX(point, v->x);
	c->py = GetPlatformCollisionPointY(point, v->y);
	mask = R8(PlatformPresentBitmask);

	for(s8 sy = 6; sy >= 0; sy--){
		u8 y = (u8)sy;
		bool present = (mask & 0x01u) != 0u;
		mask >>= 1u;
		if(!present){
			continue;
		}

		if(c->py < JOUST_READ_BYTE(PlatformYTop, y)){
			c->flags=0; c->uncertain=0;
			return 0u;
		}
		if(v->y >= JOUST_READ_BYTE(PlatformYBottom, y)){
			continue;
		}
		if(c->px <= JOUST_READ_BYTE(PlatformXLeftEdge, y)){
			continue;
		}
		if(v->x >= JOUST_READ_BYTE(PlatformXRightEdge, y)){
			continue;
		}

		temp60 = (u8)((u8)(c->py + 0x04u) >> 3u);

		r = (u8)(c->px - JOUST_READ_BYTE(PlatformXLeftBounce, y));
		if((r&128u)){
			overlap = 0x64u;
		}else{
			d = (u8)(r - temp60);
			if(r < temp60){
				continue;
			}
			overlap = (u8)(d+1u);
			c->overlap = overlap;
			c->uncertain=0; c->flags = 0x01u;
			c->x = (u8)(v->x - overlap);
			c->y = v->y;
		}

		r = (u8)(JOUST_READ_BYTE(PlatformXRightBounce, y) - v->x);
		if(!(r&128u)){
			d = (u8)(r - temp60);
			if(r < temp60){
				continue;
			}
			d = (u8)(d+1u);
			if(d < overlap){
				overlap = d;
				c->overlap = overlap;
				c->x = (u8)(v->x + overlap);
				c->y = v->y;
				c->uncertain=0; c->flags = 0x08u;
			}else{
				c->overlap = overlap;
			}
		}else{
			c->overlap = overlap;
		}

		r = (u8)(v->y - JOUST_READ_BYTE(PlatformYBottomForBounceCheckLUT, y));
		if(!(r&128u)){
			temp60 = r;
			d = (u8)(((u8)(c->px + 0x02u) >> 2u) - temp60);
			if(((u8)(c->px + 0x02u) >> 2u) >= temp60){
				d = (u8)(d+1u);
				if(d < c->overlap){
					c->overlap = d;
					c->y = (u8)(v->y + d);
					c->x = v->x;
					c->uncertain=0; c->flags = 0x02u;
				}
			}else{
				continue;
			}
		}

		temp60 = (u8)((u8)(v->x + 0x02u) >> 2u);
		r = (u8)(JOUST_READ_BYTE(PlatformYTopForBounceCheckLUT, y) - v->y);
		if(!(r&128u)){
			d = (u8)(r - temp60);
			if(r >= temp60){
				d = (u8)(d+1u);
				if(d < c->overlap){
					c->overlap = d;
					c->y = (u8)(v->y + d);
					c->x = v->x;
					c->uncertain=0; c->flags = 0x04u;
				}
			}else{
				continue;
			}
		}

		d = (u8)((u8)(c->py - JOUST_READ_BYTE(PlatformYTop, y)) + 0x02u);
		if(d <= c->overlap){
			if((u8)(c->px - 0x03u) < JOUST_READ_BYTE(PlatformXLeftEdge, y)){
				continue;
			}
			if((u8)(JOUST_READ_BYTE(PlatformXRightEdge, y) - 0x03u) < v->x){
				continue;
			}
			c->uncertain=0; c->flags = 0xFFu;
			c->x = v->x;
			c->y = (u8)(v->y - d + 1u);
		}
		return c->flags;
	}

	d = (u8)(c->py - 0xAFu);
	if((d&128u)){
		c->flags=0; c->uncertain=0;
		return 0u;
	}
	temp60 = d;
	overlap = (u8)(c->px - R8(BridgeBurningWidth) + 1u);
	c->overlap = overlap;
	c->uncertain=0; c->flags = 0x01u;
	c->x = (u8)(v->x - overlap);
	c->y = v->y;

	d = (u8)(0xE0u - R8(BridgeBurningWidth) - v->x);
	if(d < c->overlap){
		overlap = (u8)(d + 1u);
		c->overlap = overlap;
		c->uncertain=0; c->flags = 0x08u;
		c->x = (u8)(v->x + overlap);
		c->y = v->y;
	}

	if(temp60 >= c->overlap){
		return c->flags;
	}
	if((u8)(c->px - 0x03u) < R8(BridgeBurningWidth)){
		c->flags=0; c->uncertain=0;
		return 0u;
	}
	if((u8)(0xE0u - R8(BridgeBurningWidth) - 0x03u) < v->x){
		c->flags=0; c->uncertain=0;
		return 0u;
	}
	c->uncertain=0; c->flags = 0xFFu;
	c->x = v->x;
	c->y = (u8)(v->y - temp60);
	return c->flags;

}
#endif
#if !defined(__AVR__) || defined(JOUST_C_PREDICTION_REFERENCE)
bool JoustPreview_Supported(const JoustPreviewMotion *v){
 u8 point=v->skid?10:0;
 u8 px=GetPlatformCollisionPointX(point,v->x),py=GetPlatformEdgeCheckY(point,v->y);
 u8 mask=R8(PlatformPresentBitmask);
 for(s8 i=6;i>=0;i--,mask>>=1){
  if(!(mask&1))continue;
  u8 top=JOUST_READ_BYTE(PlatformYTop,i);
  if(py==top && PlatformEdgeXInBounds(px,v->x,JOUST_READ_BYTE(PlatformXLeftEdge,i),JOUST_READ_BYTE(PlatformXRightEdge,i)))return true;
  if(py<top)return false;
 }
 return py==0xb0 && LavaBridgeEdgeXInBounds(px,v->x,R8(BridgeBurningWidth));
}
u8 JoustPreview_Shallow(const JoustPreviewMotion *v,u8 slot,JoustPreviewCollision *c){
 if(BirdShallowBridgeCollisionApplies(v->x,v->y,v->xv)){
  c->uncertain=0;c->x=0xaa;c->y=0x73;return 2;
 }
 return JoustPreview_Probe(v,slot?8:2,c);
}
#endif
static void correction(JoustPreviewMotion *v,const JoustPreviewCollision *c){v->x=c->x;v->y=c->y;}
#if !defined(__AVR__) || defined(JOUST_C_PREDICTION_REFERENCE)
void JoustPreview_Bounce(JoustPreviewMotion *v,u8 hit,const JoustPreviewCollision *c){
 if(hit&128u){v->yvlo=0x80;v->yvhi=255;correction(v,c);return;}
 if(hit&1u){
  if(!v->xv || (v->xv&128u)){correction(v,c);return;}
  v->xv=((u8)(0-v->xv)>>1)|128u;
 }else if(hit&6u){v->yvlo=0x50;v->yvhi=0;correction(v,c);}
 else if(!(v->xv&128u))correction(v,c);
 else v->xv=(u8)(0-v->xv)>>1;
}
#endif
static bool platforms(JoustPreviewMotion *v,u8 slot){
 JoustPreviewCollision c;u8 hit;
 if(!v->air){
  if(!JoustPreview_Supported(v))clear_skid(v);
  else{
   hit=JoustPreview_Probe(v,v->skid?10:0,&c);if(c.uncertain)return false;
   if(hit==8){v->x++;v->xv=0-v->xv;v->direction=0-v->direction;v->skid=0-v->skid;}
   return true;
  }
 }
 if(v->air){
  hit=JoustPreview_Probe(v,v->skid?10:0,&c);if(c.uncertain)return false;
  if(!hit)v->skip=0;
  else if(hit&128u){
   if(!v->skip){
    v->animation=2;v->air=0;v->yvlo=v->yvhi=0;
    if(v->xv)v->direction=v->xv&128u?Direction_Left:Direction_Right;
    correction(v,&c);return true;
   }
  }else if(hit&9u){
   hit=JoustPreview_Shallow(v,slot,&c);if(c.uncertain)return false;
   if(hit){JoustPreview_Bounce(v,hit,&c);return true;}
   if(v->y<0x92)v->skip=1;
  }
 }
 v->air=1;
 if(v->y<TOP_SCREEN_Y_BOUNDARY){
  if(v->yvhi&128u){v->yvhi=~v->yvhi;v->yvlo=0-v->yvlo;}
  return true;
 }
 hit=JoustPreview_Shallow(v,slot,&c);if(c.uncertain)return false;
 if(hit)JoustPreview_Bounce(v,hit,&c);
 return true;
}
#if !defined(__AVR__) || defined(JOUST_C_PREDICTION_REFERENCE)
void JoustPreview_Ground(JoustPreviewMotion *v){
 if(v->air)return;
 if(v->skid){
  if(v->charge){v->charge--;return;}
  v->xv+=v->xv&128u?1:-1;
  if(!v->xv)clear_skid(v);else v->charge=4;
 }else if(v->xv){
  if(v->foot_timer){v->foot_timer--;return;}
  u8 rate=(u8)((v->xv&128u?v->xv:(u8)(0-v->xv))+2);
  if(!(rate&128u)){v->foot_timer=rate;v->foot++;}
  else{
   v->foot_timer=0;
   if(rate==255){if(++v->foot==2)v->foot++;}else v->foot+=2;
  }
  if(v->foot>=4)v->foot=0;
 }else v->foot=0;
}
#endif
#if !defined(__AVR__) || defined(JOUST_C_PREDICTION_REFERENCE)
bool JoustPreview_Advance(JoustPreviewMotion *v,u8 slot){
 u8 index=ClampPhysicsXVelocityLutIndex((u8)(v->xv+5),RP(BirdPhysicsIndexMinByType)[3],RP(BirdPhysicsIndexMaxByType)[3]);
 if(index>10)return false;
 v->xv=index-5;
 u16 position=((u16)v->x<<8)|v->xlo;
 position+=((u16)JOUST_READ_BYTE(XPositionIncrementTableHiLUT,index)<<8)|JOUST_READ_BYTE(XPositionIncrementTableLoLUT,index);
 v->xlo=position;v->x=position>>8;
 if(v->x>0xbe)v->x=0x1a;else if(v->x<0x1a)v->x=0xbe;
 u16 velocity=((u16)v->yvhi<<8)|v->yvlo;
 if(v->air)velocity=ApplyGravityAndClampYVelocity(v->yvlo,v->yvhi,JOUST_READ_BYTE(BirdWeightByTypeLUT,3),4,0xfc);
 v->yvlo=velocity;v->yvhi=velocity>>8;
 position=(((u16)v->y<<8)|v->ylo)+velocity;v->ylo=position;v->y=position>>8;
 if(v->y<16){
  if(v->yvhi&128u){velocity=GetTopBoundaryBounceVelocity(v->yvlo,v->yvhi);v->yvlo=velocity;v->yvhi=velocity>>8;}
  v->y=16;
 }else if(v->y>=JOUST_READ_BYTE(TrollGrabHeight,slot))return false;
 return true;
}
#endif
bool JoustPreview_Step(JoustPreviewMotion *v,u8 pad,u8 slot){
 if((pad&8u) || slot>1)return false;
 JoustPreview_Input(v,pad);
 if(!platforms(v,slot))return false;
 if(!JoustPreview_Advance(v,slot))return false;
 JoustPreview_Ground(v);
 v->last_fire=v->current_fire=(pad&4u)?0:128;
 return true;
}
/* Keep disposable motion off the sprite visitor's deeper stack, even with LTO. */
__attribute__((noinline,used,externally_visible)) void JoustPreview_Build(JoustPreviewPose *pose){
 pose->slot=255;
#if WITH_UZENET
 if(joust_frontend_mode!=JGAME || !JoustNet_Playing() || R8(GameActiveFlag) || R8(DemoMode))return;
 u8 slot=JoustNet_Seat();
 if(slot>1 || RP(GameObjectState)[slot]!=State_Normal || !JoustObjectFlag(GameObjectAlive,slot) ||
    (RP(P0Lives)[slot]&128u) || RP(ObjectBirdLevelAndType)[slot]!=3)return;
 UzeboxRawInput live=UzeboxInput_ReadRaw();u8 inputs[2];
 u8 steps=JoustNet_Preview((u8)live.p0_buttons,inputs);if(!steps)return;
 JoustPreviewMotion motion;JoustPreview_Load(&motion,slot);
 for(u8 i=0;i<steps;i++){
  if(!JoustPreview_Step(&motion,inputs[i],slot))break;
  pose->slot=slot;pose->x=motion.x;pose->y=motion.y;pose->direction=motion.direction;
  pose->tile=0x20+(slot<<3)+(motion.air?motion.animation%3:3+motion.foot%5);
#ifdef __AVR__
  __asm__ volatile(".global joust_preview_applied\njoust_preview_applied:\nnop":::"memory");
#endif
 }
#endif
}

#endif
#if defined(__AVR__)
typedef char preview_build_pose_abi[(sizeof(JoustPreviewPose)==5 && offsetof(JoustPreviewPose,slot)==0 && offsetof(JoustPreviewPose,x)==1 && offsetof(JoustPreviewPose,y)==2 && offsetof(JoustPreviewPose,direction)==3 && offsetof(JoustPreviewPose,tile)==4 && sizeof(JoustPreviewMotion)==19 && sizeof(JoustPreviewCollision)==7 && JOUST_PREVIEW_DELAY==2 && State_Normal==4 && TOP_SCREEN_Y_BOUNDARY==16)?1:-1];
#endif
