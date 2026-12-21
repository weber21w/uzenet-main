/* Focused host fixtures for cache reuse, overflow ordering and cooldowns.
 * Include world.c to seed private disposable SPI state without production
 * test hooks. Link with function/data sections and --gc-sections. */
#define MEGALEMMINGS_HOST
#include <assert.h>
#include <stdio.h>
#include "../world.c"

static unsigned cases;
static void setup(u8 n,const u8 *kinds,const u8 *meta,u8 missFirst){
    u8 h[8]={'G','R','3','4',0,0,3,n};
    static const u8 behavior[16]={3,252,0,0,254,5,0,0,0,0,0,5,7,248,1,6};
    u16 base=UL_GADGET_DATA_ADDR+8u,tail; u8 i;
    memset(hostSpi,0,sizeof(hostSpi)); memset(loadChunk,0,sizeof(loadChunk));
    loadChunk[0]=96;loadChunk[1]=2;loadChunk[2]=200;loadChunk[5]=255;
    memcpy(hostSpi[0]+UL_GADGET_DATA_ADDR,h,8);
    for(i=0;i<n;i++){
        u32 v=(u32)100u|((u32)80u<<10)|((u32)3u<<18)|((u32)3u<<23)|((u32)kinds[i]<<28);
        if(missFirst && !i) v=(u32)103u|((u32)83u<<10)|((u32)kinds[i]<<28);
        hostSpi[0][base+i*5u]=(u8)v;hostSpi[0][base+i*5u+1]=(u8)(v>>8);
        hostSpi[0][base+i*5u+2]=(u8)(v>>16);hostSpi[0][base+i*5u+3]=(u8)(v>>24);
        hostSpi[0][base+i*5u+4]=meta[i];
    }
    tail=base+n*5u;hostSpi[0][tail]=4;hostSpi[0][tail+1]=2;
    memcpy(hostSpi[0]+tail+2u,behavior,16);memset(hostSpi[0]+tail+18u,255,4);
    triggerHashBuild(h);World_HostSetTrigger(100,80,3);World_HostResetPerf();
}
static void check(u16 tick,s8 dir,u8 result,s8 x,s8 y){
    s8 fx=77,fy=77;
    assert(World_TriggeredAt(100,80,tick,dir,&fx,&fy)==result);
    assert(fx==x && fy==y);cases++;
}
int main(void){
    const u8 steam2[]={1,1},steam3[]={1,1,1},mixed[]={1,2,0},cat2[]={2,1},muncher[]={0};
    const u8 twoMeta[]={0,1},threeMeta[]={0,1,0},mixedMeta[]={0,0x13,2},catMeta[]={0x13,0},munchMeta[]={2};
    setup(2,steam2,twoMeta,0);check(100,1,WORLD_TRIGGERED_FLINGER,1,1);
    assert(World_HostTriggeredOccurrenceReads()==2);
    setup(2,steam2,twoMeta,1);check(100,1,WORLD_TRIGGERED_FLINGER,-2,5);
    assert(World_HostTriggeredOccurrenceReads()==2);
    setup(3,steam3,threeMeta,0);check(100,1,WORLD_TRIGGERED_FLINGER,4,-3);
    assert(World_HostTriggeredOccurrenceReads()==6);
    setup(3,mixed,mixedMeta,0);
    check(100,1,WORLD_TRIGGERED_MUNCHER,0,0);
    check(101,1,WORLD_TRIGGERED_FLINGER,10,-12);
    check(102,1,WORLD_TRIGGERED_FLINGER,3,-4);
    check(105,1,WORLD_TRIGGERED_MUNCHER,0,0);
    setup(2,cat2,catMeta,0);
    check(300,-1,WORLD_TRIGGERED_FLINGER,-4,-12);
    check(301,-1,WORLD_TRIGGERED_FLINGER,3,-4);
    check(306,-1,WORLD_TRIGGERED_FLINGER,-4,-12);
    setup(1,muncher,munchMeta,0);
    check(65534u,1,WORLD_TRIGGERED_MUNCHER,0,0);
    check(1,1,WORLD_TRIGGERED_NONE,0,0);
    check(3,1,WORLD_TRIGGERED_MUNCHER,0,0);
    printf("PASS: %u gadget contacts, including overflow, rejected first candidate, priority and wrapped cooldowns\n",cases);
    return 0;
}
