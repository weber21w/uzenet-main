#include "draw_requests.h"

static int visible(const nhl_draw_view *v,unsigned obj,unsigned height){
    uint16_t x,y,h;
    x=v->horizontal?(uint16_t)-v->y[obj]:(uint16_t)(v->x[obj]-v->camera_x);
    y=v->horizontal?(uint16_t)(v->x[obj]-0xc5):(uint16_t)(v->y[obj]-v->camera_y);
    if((uint16_t)(x-0xff6f)&0x8000)return 0;
    if(!((uint16_t)(x-0x91)&0x8000))return 0;
    h=(uint16_t)(3*height);h=(uint16_t)((h&0x8000)|(h>>1));y=(uint16_t)(y+h);
    return !((uint16_t)(y-0xff6f)&0x8000)&&((uint16_t)(y-0x91)&0x8000);
}
static int add(uint16_t *f,unsigned cap,unsigned *n,unsigned frame){
    if(frame>=976||*n>=cap)return 0;
    f[(*n)++]=(uint16_t)frame;return 1;
}
static int addframe(uint16_t *f,unsigned cap,unsigned *n,uint16_t frame){
    if(frame>=977)return 1;
    return add(f,cap,n,frame?frame-1:0);
}
int nhl_draw_requests(const nhl_draw_view *v,const nhl_draw_tables *t,
                      uint16_t *f,unsigned cap,unsigned *n){
    if(!v||!t||!f||!n)return 0;
    *n=0;
    if(!v->horizontal&&!v->penalty_shot&&(v->flags&0x100)&&!(v->flags&0x800))
        for(unsigned i=0;i<3;i++)if(!addframe(f,cap,n,(uint16_t)(v->faceoff[i]+422)))return 0;
    if(!v->pregame_pause&&!(v->flags&0x800))for(unsigned i=0;i<5;i++){
        unsigned o=v->controller[i],bits=0;uint16_t x,y;
        if(o&0x8000)continue;
        if((o&1)||o>32)return 0;
        o>>=1;
        x=v->horizontal?(uint16_t)-v->y[o]:(uint16_t)(v->x[o]-v->camera_x);
        y=v->horizontal?(uint16_t)(v->x[o]-0xc5):(uint16_t)(v->y[o]-v->camera_y);
        if(!((uint16_t)(x-0x74)&0x8000))bits=8;
        if((uint16_t)(x-0xff8d)&0x8000)bits|=4;
        if(!((uint16_t)(y-0x64)&0x8000))bits++;
        if((uint16_t)(y-0xff9d)&0x8000)bits+=2;
        if(bits&&!add(f,cap,n,373+3*i+t->arrow_delta[bits]))return 0;
    }
    if(!(v->bench&0x8000)&&!v->horizontal){
        unsigned row=v->bench>>3;
        if(row<2||row>8||(row&1))return 0;
        if(!add(f,cap,n,(v->bench&7)+t->bench_base[(row-2)/2]))return 0;
    }
    for(unsigned i=0;i<16;i++){
        unsigned off=v->order[i],o=off>>1,height=0,frame;
        if((off&1)||o>=16)return 0;
        if(o==14)height=v->puck_height;
        if(o==15)height=v->shadow_height;
        frame=v->frame[o];
        if(o<12){
            if(v->play_mode==4&&(v->position[o]&0x8000))continue;
            if(frame==368||frame==369)frame=v->horizontal?368:369;
        }
        if(!visible(v,o,height)||(!frame&&o>=12))continue;
        if(!addframe(f,cap,n,(uint16_t)frame))return 0;
        if(frame>=217&&frame<233&&!add(f,cap,n,frame+7))return 0;
    }
    for(int i=6;i>=0;i--){
        unsigned o=v->marker[i],jersey,pos;
        if(o==15)continue;
        if(o>=17)return 0;
        if(!visible(v,o,0)||(v->position[o]&0x8000))continue;
        if(!add(f,cap,n,t->marker_frame[i]))return 0;
        if(o==16)continue;
        jersey=v->jersey[o];pos=v->position[o]&7;
        if((jersey&0xf0)&&!add(f,cap,n,432+(jersey>>4&15)))return 0;
        if(!add(f,cap,n,432+(jersey&15)))return 0;
        if(!v->shootout&&pos){
            if(pos>6||!add(f,cap,n,432+t->button_char[pos-1]))return 0;
        }
    }
    /* showclock leaves C=0, except replay preserves it and horizontal period4
       leaves C=1. In a replay+intermission the inherited C is not in this view. */
    if(v->intermission&&v->horizontal){
        if(v->flags&0x800)return 0;
        unsigned carry=v->period==4;
        uint32_t now=v->vcount[0]|(uint32_t)v->vcount[1]<<16;
        uint32_t mark=v->mark[0]|(uint32_t)v->mark[1]<<16;
        if(((now-mark-!carry)>>16)==0&&!addframe(f,cap,n,448))return 0;
    }
    return 1;
}
