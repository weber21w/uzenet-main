/* Independent transparent actors anchored to live roots; retain arena/music. */
#include "fatal_cache_assets.h"
#include "pit_fixes.h"
#define FATAL_SLOT (63UL*65536+32768)
static u32 fatal_tiles,fatal_cached[2];
static u8 fatal_flip,fatal_origin[2];
typedef struct {u32 address;s16 x;u8 y,width,height;} FatalSprite;
static FatalSprite fatal_sprite[2];
static u8 PitWinner(u8 i){return fatal_pit&&i==mk_round_winner&&mk_fatal_tick<pgm_read_byte(&mk_pit_camera_fields[mk_fighter[1-i]]);}
static u8 __attribute__((noinline)) FatalityInput(u8 i,u16 keys,u16 edge){
    if(mk_roster[0]>=7||mk_roster[1]>=7)return 0;
    if(mk_round_state!=5||i!=mk_round_winner)return 0;
    u8 f=mk_fighter[i],p=!!(edge&(BTN_A|BTN_SL)),trigger=0;
    u16 m=motion_history[i];u8 d=Gap();
    if(f==0)trigger=(m&4095)==0x111&&p;
    if(f==1)trigger=((m&4095)==0x333||(m&4095)==0x321)&&p;
    if(f==2)trigger=(m&4095)==0x121&&p;
    if(f==3)trigger=m==0x1133&&(edge&BTN_X);
    if(f==4)trigger=m==0x1333&&p;
    if(f==5)trigger=(m==0x2341||m==0x3412)&&motion_edge[i]&&(keys&BTN_X);
    if(f==6)trigger=(m&255)==0x44&&motion_edge[i]&&(keys&BTN_X);
    u8 pit=mk_stage==2&&(keys&BTN_DOWN)&&p&&d<=32;
    if(!pit&&(!trigger||((f<3||f==4)&&d>28)||(f==6&&(d<28||d>64))))return 0;
    fatal_pit=pit;
    mk_fatality=1;mk_fatal_tick=0;mk_round_state=8;mk_round_tick=0;
    BloodReset();
    for(u8 k=0;k<2;k++)mk_action[k]=mk_stance[k]=mk_jump_height[k]=mk_launch_height[k]=mk_projectile[k]=0;
    return 1;
}
static void FatalCacheRead(u32 source,void *destination,u16 bytes){
    u8 *p=destination;
    while(bytes){
        u16 sector;AudioRead(MK_FATAL_CACHE_MAP+(source>>9)*2,&sector,2);
        u16 n=512-(source&511);if(n>bytes)n=bytes;
        AudioRead((u32)sector*512+(source&511),p,n);p+=n;source+=n;bytes-=n;
    }
}
static u8 FatalityRead(u32 source,u32 destination,u16 bytes){
    /* Fatalities redraw every row and do not use collision bounds. Borrow
     * that storage for one sector, avoiding repeated partial-sector reads. */
    u8 *buf=(u8 *)bounds;
    while(bytes){
        u16 n=512-(source&511);if(n>bytes)n=bytes;
        AudioService();
        FatalCacheRead(source,buf,n);
        CommercialWrite(destination,buf,n);source+=n;destination+=n;bytes-=n;
    }
    return 0;
}
static u8 FatalityLoad(void){
    if(!fatal_pit){
        /* Cache only scenery, once. Actors and banners keep their own colors. */
        WorldPrepare();
        for(line=0;line<128;line++){
            while(!TimeForRow())AudioService();
            WorldRow(0,160);FatalityDarken(80);
            CommercialWrite(FATAL_SCENE_SLOT+(u16)line*80,row,80);
        }
    }
    u8 id=(fatal_pit?49:mk_fighter[mk_round_winner]*7)+mk_fighter[1-mk_round_winner];
    u32 address;FatalCacheRead((u16)id*4,&address,4);
    FatalCacheRead(224,&fatal_tiles,4);
    fatal_flip=mk_x[mk_round_winner]>mk_x[1-mk_round_winner];fatal_cached[0]=fatal_cached[1]=0xffffffffUL;
    for(u8 i=0;i<2;i++)fatal_origin[i]=mk_x[i?1-mk_round_winner:mk_round_winner];
    if(fatal_pit){u8 i=mk_round_winner;StartAction(i,ACT_UPPER);mk_strike_kind[i]=4;}
    return FatalityRead(address,FATAL_SLOT,fatal_pit?1700:1800);
}
static void FatalityStep(void){
    if(mk_fatality!=2)return;
    if(fatal_pit){u8 i=mk_round_winner;pose[i]=mk_action[i]?StrikePose(i):IdlePose(mk_fighter[i],0);}
    if(++mk_fatal_tick==240)AudioEffect(MK_FATALITY_SFX);
    if(mk_fatal_tick==60)AudioHit(7,1);
    if(mk_fatal_tick>=400){
        /* Commit the final actor image to both buffers, then retain it. */
        buffer_stage[0]=buffer_stage[1]=255;
        mk_fatality=3;mk_round_state=2;mk_round_tick=0;
        mk_round_wins[mk_round_winner]++;mk_flawless=mk_damage[mk_round_winner]==0;
        mk_ending_done[0]=mk_ending_done[1]=1;
        AudioEffect(MK_WINS_SFX_BASE+mk_fighter[mk_round_winner]);
    }
}
static void __attribute__((noinline)) FatalityPrepare(void){
    u8 index=mk_fatal_tick/4;if(index>99)index=99;
    for(u8 i=0;i<2;i++){
        FatalSprite *p=&fatal_sprite[i];
        if(fatal_pit&&!i){
            struct {u32 address;u8 x,y,width,height;} frame;
            AudioRead(FATAL_SLOT+(u16)index*8,&frame,8);
            p->address=frame.address;p->x=frame.x;p->y=frame.y;p->width=frame.width;p->height=frame.height;
        }else{
            AudioRead(FATAL_SLOT+(fatal_pit?800+(u16)index*9:((u16)index*2+i)*9),p,9);
            p->x=(fatal_origin[i]+(fatal_flip?48-p->x-p->width:p->x))&~1;
        }
        u16 bytes=(u16)(p->width/2)*p->height;
        u32 source=p->address+(fatal_flip&&(!fatal_pit||i)?bytes:0);
        p->address=FATAL_SLOT+2048+(u16)i*10240;
        if(source!=fatal_cached[i]){
            if(fatal_pit&&!i){
                u16 *tiles=(u16 *)bounds;u8 *strip=(u8 *)bounds+640,*pixels=(u8 *)bounds+1280;
                FatalCacheRead(source,tiles,640);
                for(u8 block=0;block<16;block++){
                    for(u8 x=0;x<20;x++)FatalCacheRead(fatal_tiles+(u32)tiles[(u16)block*20+x]*32,strip+(u16)x*32,32);
                    for(u8 y=0;y<8;y++){
                        AudioService();
                        for(u8 x=0;x<20;x++)memcpy(pixels+x*4,strip+(u16)x*32+y*4,4);
                        CommercialWrite(p->address+(u16)block*640+y*80,pixels,80);
                    }
                }
            }else walk_error=FatalityRead(source,p->address,bytes);
            fatal_cached[i]=source;
        }
    }
}
static void FatalityBlit(u8 lo,u8 hi){
    if(fatal_pit){
        u8 n=(hi-lo)/2;u32 a=fatal_sprite[0].address+(u16)line*80;
        Read(a+(fatal_flip?(160-hi)/2:lo/2),row,n);
        if(fatal_flip)for(u8 i=0;i<(n+1)/2;i++){
            u8 a=row[i],b=row[n-1-i];row[i]=(b<<4)|(b>>4);row[n-1-i]=(a<<4)|(a>>4);
        }
        FatalityDarken(n);
    }
    for(u8 i=fatal_pit?1:0;i<2;i++){
        FatalSprite *p=&fatal_sprite[i];
        if(line<p->y||line>=p->y+p->height)continue;
        s16 l=p->x>lo?p->x:lo,r=p->x+p->width<hi?p->x+p->width:hi;
        if(r<=l)continue;
        u32 a=p->address+(u16)(line-p->y)*(p->width/2)+(l-p->x)/2;
        WalkSpiBlit(a>>16,(u16)a,row+(l-lo)/2,(r-l)/2);
    }
}
