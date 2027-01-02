#include "Flight.h"
#include "Assets.h"
static int16_t abs16(int16_t n){return n<0?-n:n;}
static int16_t clamp(int16_t n,int16_t a,int16_t b){return n<a?a:n>b?b:n;}
static void canonical(WFlight b,uint8_t p,int32_t *x,int32_t *y,int16_t *vx,int16_t *vy){
 if(wl_arena==WL_CLASSIC){*x=p&1?208L*256-b.x:b.x;*y=p&2?208L*256-b.y:b.y;*vx=p&1?-b.vx:b.vx;*vy=p&2?-b.vy:b.vy;return;}
 if(p==0){*x=b.x;*y=b.y;*vx=b.vx;*vy=b.vy;}
 else if(p==1){*x=208L*256-b.y;*y=b.x;*vx=-b.vy;*vy=b.vx;}
 else if(p==2){*x=b.y;*y=208L*256-b.x;*vx=b.vy;*vy=-b.vx;}
 else{*x=208L*256-b.x;*y=208L*256-b.y;*vx=-b.vx;*vy=-b.vy;}
}
uint8_t Flight_Zone(WFlight b,uint8_t enabled,uint8_t ahead){
 int32_t xx=(int32_t)b.x+(int32_t)b.vx*ahead,yy=(int32_t)b.y+(int32_t)b.vy*ahead;
 if(xx<0 || yy<0 || xx>208L*256 || yy>208L*256)return 255;
 b.x=xx;b.y=yy;
 for(uint8_t p=0;p<4;p++)if(enabled&(1u<<p)){
  int32_t fx,fy;int16_t vx,vy;canonical(b,p,&fx,&fy,&vx,&vy);int16_t x=fx>>8,y=fy>>8,s;
  if(wl_arena==WL_CLASSIC){
   if(vx<0 && abs16(x-92)<10 && abs16(y-clamp(y,12,76))<10)return p;
   if(vx+vy<0){s=clamp((y-x+16)/2,0,16);if(abs16(x-92+s)<10 && abs16(y-76-s)<10)return p;}
   if(vy<0 && abs16(y-92)<10 && abs16(x-clamp(x,12,76))<10)return p;
   continue;
  }
  if(vx>0 && abs16(x-60)<10 && abs16(y-clamp(y,16,44))<10)return p;
  if(vx-vy>0){s=clamp((x+y-104)/2,0,28);if(abs16(x-60-s)<10 && abs16(y-44-s)<10)return p;}
  if(vy<0 && abs16(y-72)<10 && abs16(x-clamp(x,88,120))<10)return p;
  if(vx+vy<0){s=clamp((x-y-48)/2,0,28);if(abs16(x-120-s)<10 && abs16(y-72+s)<10)return p;}
  if(vx<0 && abs16(x-148)<10 && abs16(y-clamp(y,16,44))<10)return p;
 }
 return 255;
}
static uint8_t obstacle(int16_t x,int16_t y){
 int16_t x0=(x-4)>>3,x1=(x+3)>>3,y0=(y-4)>>3,y1=(y+3)>>3;
 if(x0<0 || y0<0 || x1>=26 || y1>=26)return 254;
 for(int16_t ty=y0;ty<=y1;ty++)for(int16_t tx=x0;tx<=x1;tx++){
  uint8_t tile=WL_Background(tx,ty),owner=WL_TileOwner(tile);
  if(tile!=68 && (owner>=4 || (tile>=93 && !(wl.alive&(1u<<owner)))))continue;
  int16_t dx=x-clamp(x,tx*8,tx*8+7),dy=y-clamp(y,ty*8,ty*8+7);
  if(dx*dx+dy*dy<16)return tile==68?254:owner;
 }
 return 255;
}
/* Trace the current flight through the actual damaged field. A white wall
 * defers retargeting until its bounce; a remaining brick belongs to its fort.
 * Newly removed bricks invalidate these forecasts in the authority layer. */
static uint8_t before(WFlight b,uint16_t time,uint16_t *ticks){
 int32_t dx=(int32_t)b.vx*time/256,dy=(int32_t)b.vy*time/256;
 uint32_t span=(dx<0?-dx:dx)>(dy<0?-dy:dy)?(dx<0?-dx:dx):(dy<0?-dy:dy);
 uint16_t steps=(span+1023)/1024;if(!steps)return 255;if(steps>64)steps=64;
 dx/=steps;dy/=steps;int32_t x=b.x,y=b.y;
 for(uint8_t i=0;i<steps;i++){x+=dx;y+=dy;uint8_t p=obstacle(x>>8,y>>8);if(p!=255){if(ticks)*ticks=((uint32_t)time*(i+1)/steps+255)/256;return p;}}
 return 255;
}
/* Reject planes outside their segment before the costly fixed-point divide.
 * A one-pixel margin includes every result of the truncated exact test below. */
static uint8_t may_intersect(int32_t c,int16_t speed,int32_t d,int16_t normal,int16_t low,int16_t high){
 int32_t n=(c-(int32_t)(low-1)*256)*normal+(int32_t)speed*d;
 int32_t width=(int32_t)(high-low+2)*256*normal;
 if(normal<0){n=-n;width=-width;}return n>=0 && n<=width;
}
uint8_t Flight_Arrival(WFlight b,uint8_t enabled,uint16_t *ticks){
 uint16_t best=65535;uint8_t target=255;if(!b.vx && !b.vy)return 255;
 uint8_t now=Flight_Zone(b,enabled,0);if(now<4){if(ticks)*ticks=0;return now;}
 for(uint8_t p=0;p<4;p++)if(enabled&(1u<<p)){
  int32_t x,y;int16_t vx,vy;canonical(b,p,&x,&y,&vx,&vy);
  for(uint8_t side=0;side<(wl_arena==WL_CLASSIC?3:5);side++){
   int32_t d;int16_t v;
   if(wl_arena==WL_CLASSIC){
    if(side==0){if(vx>=0)continue;d=102L*256-x;v=vx;}
    else if(side==1){if(vx+vy>=0)continue;d=184L*256-x-y;v=vx+vy;}
    else{if(vy>=0)continue;d=102L*256-y;v=vy;}
   }
   else if(side==0){if(vx<=0)continue;d=52L*256-x;v=vx;}
   else if(side==1){if(vy-vx>=0)continue;d=x-y;v=vy-vx;}
   else if(side==2){if(vy>=0)continue;d=80L*256-y;v=vy;}
   else if(side==3){if(vx+vy>=0)continue;d=208L*256-x-y;v=vx+vy;}
   else{if(vx>=0)continue;d=156L*256-x;v=vx;}
   if((d<0)!=(v<0) && d)continue;
   if(wl_arena==WL_CLASSIC){
    if(!may_intersect(side==0?y:x,side==0?vy:vx,d,v,side==1?66:0,side==1?102:86))continue;
   }else{
    int16_t low=side==0 || side==4?8:side==1?52:side==2?80:128;
    int16_t high=side==0 || side==4?52:side==1?80:side==2?128:156;
    if(!may_intersect(side==0 || side==4?y:x,side==0 || side==4?vy:vx,d,v,low,high))continue;
   }
   int32_t t=d*256/v;if(t<0 || t>=best || t>65534)continue;
   int32_t xx=x+(int32_t)vx*t/256,yy=y+(int32_t)vy*t/256;
   uint8_t valid=wl_arena==WL_CLASSIC?(side==0?(yy>=0 && yy<=86L*256):side==1?(xx>=66L*256 && xx<=102L*256 && yy>=66L*256 && yy<=102L*256):(xx>=0 && xx<=86L*256)):side==0 || side==4?(yy>=8L*256 && yy<=52L*256):side==1?(xx>=52L*256 && xx<=80L*256):side==2?(xx>=80L*256 && xx<=128L*256):(xx>=128L*256 && xx<=156L*256);
   if(valid){best=t;target=p;}
  }
 }
 uint16_t travel=target<4?((uint32_t)best+255u)/256u:36;
 uint8_t blocked=before(b,target<4?best:32768,&travel);if(blocked!=255)target=blocked==254?255:blocked;
 if(ticks)*ticks=target<4?travel:36;
 return target;
}
