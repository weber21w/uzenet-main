#include "Flight.h"
#include <limits.h>
typedef struct {int16_t x0,y0,x1,y1;} Rect;
static int32_t ratio(int32_t d,int16_t v){return d*256/v;}
static int32_t minimum(int32_t a,int32_t b){return a<b?a:b;}
static int32_t maximum(int32_t a,int32_t b){return a>b?a:b;}
static uint8_t hit(QFlight b,Rect r,int32_t *time,uint8_t *axes){
    int32_t ex=INT32_MIN/2,ey=ex,lx=INT32_MAX/2,ly=lx;
    int32_t x0=(int32_t)(r.x0-8)*256,x1=(int32_t)r.x1*256;
    int32_t y0=(int32_t)(r.y0-8)*256,y1=(int32_t)r.y1*256;
    if(!b.vx){if(b.x<=x0 || b.x>=x1)return 0;}
    else{int32_t a=ratio(x0-b.x,b.vx),c=ratio(x1-b.x,b.vx);ex=minimum(a,c);lx=maximum(a,c);}
    if(!b.vy){if(b.y<=y0 || b.y>=y1)return 0;}
    else{int32_t a=ratio(y0-b.y,b.vy),c=ratio(y1-b.y,b.vy);ey=minimum(a,c);ly=maximum(a,c);}
    int32_t entry=maximum(ex,ey),exit=minimum(lx,ly);
    if(entry<0 || entry>exit || entry>=*time)return 0;
    *time=entry;*axes=(ex>=ey?1:0)|(ey>=ex?2:0);return 1;
}
uint8_t Flight_Arrival(QFlight b,uint8_t enabled,uint16_t *ticks){
    int32_t elapsed=0;
    if(!b.vx && !b.vy)return 255;
    /* Look through one future wall bounce. Further actual bounces change the
     * velocity and trigger a fresh forecast, keeping one ray within a field. */
    for(uint8_t bounce=0;bounce<2;bounce++){
        int32_t best=INT32_MAX/2;uint8_t target=255,axes=0;
        for(uint8_t p=0;p<4;p++)if(enabled&(1u<<p)){
            int16_t v=p<2?b.vx:b.vy;
            if((p==0||p==2)?v>=0:v<=0)continue;
            int32_t plane=(p==0||p==2)?24*256L:(p==1?224*256L:160*256L);
            int32_t t=ratio(plane-(p<2?b.x:b.y),v);if(t<0)t=0;
            int32_t cross=(p<2?b.y:b.x)+(int32_t)(p<2?b.vy:b.vx)*t/256;
            int16_t lo=(p<2?QP_GOAL_Y_MIN:QP_GOAL_X_MIN)-8,hi=p<2?QP_GOAL_Y_END:QP_GOAL_X_END;
            if(cross>lo*256L && cross<hi*256L && t<best){best=t;target=p;}
        }
        /* Corner blocks plus each closed goal. Iterate rectangles on the
         * stack so no rectangle table consumes scarce AVR SRAM. */
        for(uint8_t r=0;r<12;r++){
            Rect wall;
            if(r<4){uint8_t right=r&1,bottom=r&2;
                wall.x0=right?240:0;wall.x1=wall.x0+16;
                wall.y0=bottom?QP_GOAL_Y_END:0;wall.y1=bottom?192:QP_GOAL_Y_MIN;
            }else if(r<8){uint8_t right=r&1,bottom=r&2;
                wall.x0=right?QP_GOAL_X_END:0;wall.x1=right?256:QP_GOAL_X_MIN;
                wall.y0=bottom?176:0;wall.y1=wall.y0+16;
            }else{
                uint8_t p=r-8;if(enabled&(1u<<p))continue;
                wall.x0=p==0?0:p==1?240:QP_GOAL_X_MIN;wall.x1=p<2?wall.x0+16:QP_GOAL_X_END;
                wall.y0=p==2?0:p==3?176:QP_GOAL_Y_MIN;wall.y1=p<2?QP_GOAL_Y_END:wall.y0+16;
            }
            uint8_t a;if(hit(b,wall,&best,&a)){axes=a;target=255;}
        }
        if(target!=255){if(ticks)*ticks=(uint16_t)((elapsed+best+255)/256);return target;}
        if(!axes || best>65535)return 255;
        int32_t x=b.x+(int32_t)b.vx*best/256,y=b.y+(int32_t)b.vy*best/256;
        if(axes&1){b.vx=-b.vx;x+=b.vx>0?1:-1;}
        if(axes&2){b.vy=-b.vy;y+=b.vy>0?1:-1;}
        if(x<0 || x>65535 || y<0 || y>49151)return 255;
        b.x=x;b.y=y;
        elapsed+=best;
    }
    return 255;
}
uint8_t Flight_Threat(QFlight b,uint8_t enabled){return Flight_Arrival(b,enabled,0);}
