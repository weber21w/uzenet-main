#include <string.h>
#include "world.h"
#include "levels.h"
#include "hud.h"

#ifndef MEGALEMMINGS_HOST
#include <spiram.h>
#include <avr/pgmspace.h>
#else
static u8 hostSpi[2][65536];
static u32 hostSolidTileReads;
static u32 hostTriggerReads;
static u32 hostTriggerOccupancyReads;
static u32 hostTriggeredOccurrenceReads;
#ifndef PROGMEM
#define PROGMEM
#endif
#define pgm_read_byte(p) (*(const u8 *)(p))
#endif

enum {
    C_BLACK=0,C_DARKBLUE=1,C_PURPLE=2,C_GREEN=3,
    C_BROWN=4,C_DARKGRAY=5,C_GRAY=6,C_WHITE=7,
    C_RED=8,C_ORANGE=9,C_YELLOW=10,C_LIGHTGREEN=11,
    C_LIGHTBLUE=12,C_BLUE=13,C_PINK=14,C_BEIGE=15
};

typedef struct RleReader {
    u8 left,repeat,value,error;
    u8 *input;
    u8 inputPos,inputCount,inputBytes;
} RleReader;

/* Loading borrows the inactive render union. Keep the decompressor's live
 * context there too: it used to be spread over several nested AVR frames. */
typedef struct LoadWork {
    RleReader r;
    const u8 *table;
    u16 width,height,addr,total,done;
    u8 wrap,stream,bank;
    u8 header[8];
} LoadWork;

/* Eight bytes are enough for both the one-time decompressor transfer and the
 * resident descriptor after loading: width, height, wrap flags. */
#ifdef MEGALEMMINGS_HOST
static u8 loadChunk[8];
#else
/* Shared with world_critical.s; descriptor bytes 0..3 are width/height. */
u8 loadChunk[8] __attribute__((used,externally_visible));
#endif
static u8 worldLoadDiag;
u8 World_LoadDiagnostic(void){ return worldLoadDiag; }
#define DESC_WRAP_X 0x01u
#define DESC_WRAP_Y 0x02u
#define DESC_TRIGGER_CACHE_MASK 0x3cu
#define DESC_HAS_HAZARDS       0x40u

static void spiRead(u8 bank,u16 addr,u8 *dst,u16 len){
#ifdef MEGALEMMINGS_HOST
    memcpy(dst,&hostSpi[bank][addr],len);
#else
    SpiRamReadInto(bank,addr,dst,len);
#endif
}
static void spiWrite(u8 bank,u16 addr,const u8 *src,u16 len){
#ifdef MEGALEMMINGS_HOST
    memcpy(&hostSpi[bank][addr],src,len);
#else
    SpiRamWriteFrom(bank,addr,(void *)src,len);
#endif
}

/* Pass 50: the visible hazard overlay is consumed as one continuous SPI-RAM
 * read. Pass 14a already established that adding dozens of independent SPI
 * transactions to the normal 64-row viewport copy can produce occasional bad
 * horizontal lines on real hardware. Keep host behavior equivalent without
 * requiring the Uzebox sequential-read implementation. */
#ifdef MEGALEMMINGS_HOST
static u8 hazardSeqBank;
static u16 hazardSeqAddr;
static void hazardSeqStart(u8 bank,u16 addr){ hazardSeqBank=bank; hazardSeqAddr=addr; }
static void hazardSeqInto(u8 *dst,u16 len){
    memcpy(dst,&hostSpi[hazardSeqBank][hazardSeqAddr],len);
    hazardSeqAddr=(u16)(hazardSeqAddr+len);
}
static void hazardSeqEnd(void){ }
#else
static void hazardSeqStart(u8 bank,u16 addr){ SpiRamSeqReadStart(bank,addr); }
static void hazardSeqInto(u8 *dst,u16 len){ SpiRamSeqReadInto(dst,len); }
static void hazardSeqEnd(void){ SpiRamSeqReadEnd(); }
#endif
static u16 rd16(const u8 *p){ return (u16)p[0]|((u16)p[1]<<8); }
#ifdef MEGALEMMINGS_HOST
static u32 rd32(const u8 *p){ return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24); }
#endif
static u16 worldW(void){ return rd16(loadChunk); }
static u16 worldH(void){ return rd16(loadChunk+2u); }
static u8 worldWrapX(void){ return (u8)(loadChunk[4]&DESC_WRAP_X); }
static u8 worldWrapY(void){ return (u8)(loadChunk[4]&DESC_WRAP_Y); }

static u8 rleInput(RleReader *r,u8 *out){
    if(r->inputPos>=r->inputCount){
        u8 got=0;
        if(!Levels_StreamRead(r->input,r->inputBytes,&got) || !got) return 0;
        r->inputPos=0; r->inputCount=got;
    }
    *out=r->input[r->inputPos++];
    return 1;
}

static u8 rleNext(RleReader *r){
    u8 c,v;
    if(r->error) return 0;
    if(!r->left){
        if(!rleInput(r,&c)){ r->error=1; return 0; }
        if(c<128u){ r->left=(u8)(c+1u); r->repeat=0; }
        else{
            r->left=(u8)(c-127u); r->repeat=1;
            if(!rleInput(r,&r->value)){ r->error=1; return 0; }
        }
    }
    r->left--;
    if(r->repeat) return r->value;
    if(!rleInput(r,&v)){ r->error=1; return 0; }
    return v;
}

static u8 loadCompressed(LoadWork *w){
    u8 seekDiag=(u8)(WORLD_LOAD_DIAG_VIS_SEEK+w->stream*3u);
    w->done=0u;
    w->r.left=w->r.repeat=w->r.value=w->r.error=w->r.inputPos=w->r.inputCount=0u;
    if(!Levels_BeginStreamTable(w->table,w->stream,0)){ worldLoadDiag=seekDiag; return 0; }
    while(w->done<w->total){
        u16 remain=(u16)(w->total-w->done);
        u8 n=(u8)(remain>(u16)sizeof(loadChunk)?(u16)sizeof(loadChunk):remain);
        u8 i;
        for(i=0;i<n;i++) loadChunk[i]=rleNext(&w->r);
        if(w->r.error){
            worldLoadDiag=Levels_StreamRemaining()?(u8)(seekDiag+1u):(u8)(seekDiag+2u);
            return 0;
        }
        spiWrite(w->bank,(u16)(w->addr+w->done),loadChunk,n);
        w->done=(u16)(w->done+n);
    }
    return 1;
}

static u16 tileIndexFor(u16 x,u16 y){
    return (u16)((y>>3)*UL_WORLD_TILES_X+(x>>3));
}
static void solidReadTile(u16 ti,u8 *rows){
#ifdef MEGALEMMINGS_HOST
    hostSolidTileReads++;
#endif
    spiRead(UL_WORLD_SOLID_BANK,(u16)(UL_WORLD_SOLID_ADDR+ti*8u),rows,8u);
}
static void solidWriteTile(u16 ti,const u8 *rows){
    spiWrite(UL_WORLD_SOLID_BANK,(u16)(UL_WORLD_SOLID_ADDR+ti*8u),rows,8u);
}
static void steelReadTile(u16 ti,u8 *rows){
    spiRead(UL_WORLD_STEEL_BANK,(u16)(UL_WORLD_STEEL_ADDR+ti*8u),rows,8u);
}

void World_ProbeInit(WorldSolidProbe *p){ if(p) p->tileIndex=0xffffu; }
#ifdef MEGALEMMINGS_HOST
u8 World_ProbeSolid(WorldSolidProbe *p,u16 x,s16 y){
    u16 ti;
    if(!p || y<0 || x>=worldW() || (u16)y>=worldH()) return 0;
    ti=tileIndexFor(x,(u16)y);
    if(p->tileIndex!=ti){ solidReadTile(ti,p->rows); p->tileIndex=ti; }
    return (p->rows[(u16)y&7u]&(u8)(0x80u>>(x&7u)))!=0;
}
#else
typedef char AssemblyProbeLayout[(sizeof(WorldSolidProbe)==10u)?1:-1];
#endif
#ifdef MEGALEMMINGS_HOST
void World_SolidCacheInit(WorldSolidCache *c){
    u8 i;
    if(!c) return;
    for(i=0;i<4u;i++) c->entry[i].tileIndex=0xffffu;
}
u8 World_CacheSolid(WorldSolidCache *c,u16 x,s16 y){
    u16 ti;
    WorldSolidCacheEntry *e;
    if(!c || y<0 || x>=worldW() || (u16)y>=worldH()) return 0;
    ti=tileIndexFor(x,(u16)y);
    e=&c->entry[ti&3u];
    if(e->tileIndex!=ti){ solidReadTile(ti,e->rows); e->tileIndex=ti; }
    return (e->rows[(u16)y&7u]&(u8)(0x80u>>(x&7u)))!=0;
}
#else
typedef char AssemblyCacheLayout[(sizeof(WorldSolidCacheEntry)==10u &&
    sizeof(WorldSolidCache)==40u && UL_WORLD_TILES_X==76u &&
    UL_WORLD_SOLID_BANK==0u && UL_WORLD_SOLID_ADDR==0x0c00u)?1:-1];
#endif
u8 World_SolidAt(u16 x,s16 y){
    WorldSolidProbe p;
    World_ProbeInit(&p);
    return World_ProbeSolid(&p,x,y);
}

/* Pass 37 coarse trigger occupancy. Eight 8x8 tiles share one occupancy
 * byte, so a run of ordinary terrain needs one SPI read for as many as 64
 * horizontal pixels. The three descriptor scratch bytes cache that byte. */
static u8 triggerTileOccupied(u16 ti){
    u8 oi=(u8)(ti>>3),v;
    if(loadChunk[5]==oi) v=loadChunk[6];
    else{
#ifdef MEGALEMMINGS_HOST
        hostTriggerOccupancyReads++;
#endif
        spiRead(UL_TRIGGER_OCC_BANK,(u16)(UL_TRIGGER_OCC_ADDR+oi),&v,1u);
        loadChunk[5]=oi;
        loadChunk[6]=v;
        /* Exact trigger cache is relative to this eight-tile occupancy group. */
        loadChunk[4]&=(u8)~DESC_TRIGGER_CACHE_MASK;
        loadChunk[7]=0;
    }
    return (u8)(v&(u8)(1u<<(ti&7u)));
}

/* Full resident 2bpp trigger tile: 0 none, 1 water, 2 fire, 3 exit.
 * Bits 2..5 of descriptor byte 4 plus byte 7 retain one exact decoded trigger
 * result. This restores the useful exit->hazard/same-crowd hit without giving
 * back the three bytes now used by the coarse occupancy cache. */
#ifdef MEGALEMMINGS_HOST
static u8 triggerAt(u16 x,u16 y){
    u16 ti,addr,key,want;
    u8 v,result;
    if(x>=worldW() || y>=worldH()) return 0;
    ti=tileIndexFor(x,y);
    if(!triggerTileOccupied(ti)) return 0;
    key=(u16)loadChunk[7]|((u16)(loadChunk[4]&DESC_TRIGGER_CACHE_MASK)<<6);
    want=(u16)(0x0800u|((u16)(ti&7u)<<8)|((u16)(y&7u)<<5)|((u16)(x&7u)<<2));
    if((key&0x0ffcu)==want) return (u8)(key&3u);
    addr=(u16)(UL_WORLD_TRIGGER_ADDR+ti*16u+(u16)(y&7u)*2u+((x&7u)>>2));
#ifdef MEGALEMMINGS_HOST
    hostTriggerReads++;
#endif
    spiRead(UL_WORLD_TRIGGER_BANK,addr,&v,1u);
    result=(u8)((v>>(6u-((x&3u)<<1)))&3u);
    key=(u16)(want|result);
    loadChunk[7]=(u8)key;
    loadChunk[4]=(u8)((loadChunk[4]&~DESC_TRIGGER_CACHE_MASK)|((key>>6)&DESC_TRIGGER_CACHE_MASK));
    return result;
}
#else
extern u8 World_TriggerAt(u16 x,u16 y);
#define triggerAt World_TriggerAt
typedef char AssemblyTriggerLayout[(UL_WORLD_TILES_X==76u && UL_WORLD_MAX_HEIGHT==200u &&
    UL_TRIGGER_OCC_BANK==1u && UL_TRIGGER_OCC_ADDR==0xf7e8u &&
    UL_WORLD_TRIGGER_BANK==0u && UL_WORLD_TRIGGER_ADDR==0x82c0u &&
    DESC_TRIGGER_CACHE_MASK==0x3cu)?1:-1];
#endif
u8 World_HazardAt(u16 x,u16 y){
    u8 v=triggerAt(x,y);
    return v<=WORLD_HAZARD_FIRE?v:WORLD_HAZARD_NONE;
}

static u8 gadgetHeader(u8 *h){
    u16 used;
    spiRead(UL_GADGET_DATA_BANK,UL_GADGET_DATA_ADDR,h,8u);
    if(h[0]!='G' || h[1]!='R' || h[2]!='3' || h[3]!='4' ||
       (h[6]!=1u && h[6]!=2u && h[6]!=3u)) return 0u;
    if(h[6]==1u && h[7]) return 0u;
    used=(u16)(8u+(u16)h[4]*5u+(u16)h[5]*4u);
    if(h[6]==2u) used=(u16)(used+(u16)h[7]*6u);
    else if(h[6]>=3u){
        u8 counts[2];
        used=(u16)(used+(u16)h[7]*5u+2u);
        if(used>UL_GADGET_DATA_BYTES) return 0u;
        spiRead(UL_GADGET_DATA_BANK,(u16)(UL_GADGET_DATA_ADDR+used-2u),counts,2u);
        if(counts[0]>16u || counts[1]>16u) return 0u;
        used=(u16)(used+(u16)counts[0]*4u+(u16)counts[1]*2u);
    }
    return (u8)(used<=UL_GADGET_DATA_BYTES);
}
u8 World_GetHatch(u8 index,WorldHatch *out){
    u8 h[8],b[5];
    if(!out || !gadgetHeader(h) || index>=h[4]) return 0;
    spiRead(UL_GADGET_DATA_BANK,(u16)(UL_GADGET_DATA_ADDR+8u+(u16)index*5u),b,5u);
    out->x=rd16(b); out->y=rd16(b+2u); out->dir=(s8)b[4];
    return 1;
}

static s16 wrappedDelta(u16 a,u16 b,u16 span,u8 wrap){
    s16 d=(s16)a-(s16)b;
    if(wrap && span){
        s16 half=(s16)(span>>1);
        if(d>half) d=(s16)(d-(s16)span);
        else if(d<-half) d=(s16)(d+(s16)span);
    }
    return d;
}
#ifdef MEGALEMMINGS_HOST
static u8 exitAtFromHeader(u16 x,u16 y,const u8 *h){
    u8 b[4],i,hc=h[4],ec=h[5];
    u16 base=(u16)(UL_GADGET_DATA_ADDR+8u+(u16)hc*5u);
    for(i=0;i<ec;i++){
        s16 dx,dy;
        spiRead(UL_GADGET_DATA_BANK,(u16)(base+(u16)i*4u),b,4u);
        dx=wrappedDelta(x,rd16(b),worldW(),worldWrapX());
        dy=wrappedDelta(y,rd16(b+2u),worldH(),worldWrapY());
        /* Lix goals have a centered 12x12 source trigger: [-6,6).
         * At half scale its resident interval is [-3,3), not the old
         * oversized [-3,5) by [-4,9) gameplay convenience box. */
        if(dx>=-3 && dx<3 && dy>=-3 && dy<3) return i<2u?(u8)(i+1u):3u;
    }
    return 0u;
}
#else
/* All callers validated h already; bytes 0..3 are now disposable SPI scratch.
 * Counts/version in h[4..7] remain intact for subsequent gadget operations. */
extern u8 World_ExitFromHeader(u16 x,u16 y,u8 *h);
#define exitAtFromHeader World_ExitFromHeader
#endif

u8 World_ExitAt(u16 x,u16 y){
    u8 h[8];
    if(triggerAt(x,y)!=3u) return 0;
    if(!gadgetHeader(h)) return 1u;
    /* Valid GR34 headers contain every exit center, including v1. The broad
     * trigger plane is only a prefilter; an unmatched pixel is not an exit. */
    return exitAtFromHeader(x,y,h);
}

/* v3 exact triggered-gadget records. Geometry is packed into 32 bits:
 * x:10, y:8, width-1:5, height-1:5, kind:2. Meta is cooldown for a
 * Muncher; for flingers it contains behavior index and Catapult state index. */
typedef struct TriggerOccurrence {
    u16 x; u8 y,width,height,kind,meta;
} TriggerOccurrence;

static u16 v3OccurrenceBase(const u8 *h){
    return (u16)(UL_GADGET_DATA_ADDR+8u+(u16)h[4]*5u+(u16)h[5]*4u);
}
#ifdef MEGALEMMINGS_HOST
static u8 v3ReadOccurrence(const u8 *h,u8 index,TriggerOccurrence *o){
    u8 b[5]; u32 v;
    if(!o || h[6]<3u || index>=h[7]) return 0u;
#ifdef MEGALEMMINGS_HOST
    hostTriggeredOccurrenceReads++;
#endif
    spiRead(UL_GADGET_DATA_BANK,(u16)(v3OccurrenceBase(h)+(u16)index*5u),b,5u);
    v=rd32(b);
    o->x=(u16)(v&0x3ffu); o->y=(u8)((v>>10)&0xffu);
    o->width=(u8)(((v>>18)&31u)+1u); o->height=(u8)(((v>>23)&31u)+1u);
    o->kind=(u8)((v>>28)&3u); o->meta=b[4];
    return o->kind<=2u;
}
#else
typedef char AssemblyOccurrenceLayout[(sizeof(TriggerOccurrence)==7u &&
    UL_GADGET_DATA_BANK==0u && UL_GADGET_DATA_ADDR==0xf980u)?1:-1];
extern u8 World_ReadOccurrence(const u8 *h,u8 index,TriggerOccurrence *o);
#define v3ReadOccurrence World_ReadOccurrence
#endif
#ifdef MEGALEMMINGS_HOST
static u8 v3Contains(const TriggerOccurrence *o,u16 x,u16 y){
    u16 dx,dy,w=worldW(),h=worldH();
    if(worldWrapX()) dx=(u16)((x+w-o->x)%w);
    else { if(x<o->x) return 0u; dx=(u16)(x-o->x); }
    if(worldWrapY()) dy=(u16)((y+h-o->y)%h);
    else { if(y<o->y) return 0u; dy=(u16)(y-o->y); }
    return (u8)(dx<o->width && dy<o->height);
}
#else
extern u8 World_OccurrenceContains(const TriggerOccurrence *o,u16 x,u16 y);
#define v3Contains World_OccurrenceContains
#endif

/* Three bytes per hash slot are enough for the resident world's 1,900 tiles
 * and the v3 gadget trailer's practical <=63 occurrences:
 *   bits  0..10  tile index + 1 (zero means empty)
 *   bits 11..16  first occurrence
 *   bits 17..22  second occurrence, 63 means absent
 *   bit      23  more than two occurrences touch this tile
 * Most contacts therefore resolve to one or two exact occurrence reads. */
#define TRIGGER_HASH_NONE  0xffu
#define TRIGGER_HASH_NO_SECOND 63u
typedef struct TriggerHashHit {
    u8 first,second,overflow;
} TriggerHashHit;
static u8 triggerHashSlot(u16 ti){ return (u8)(((u16)(ti*37u)^(ti>>3))&255u); }
static u32 hashRead24(const u8 *b){ return (u32)b[0]|((u32)b[1]<<8)|((u32)b[2]<<16); }
static void hashWrite24(u8 *b,u32 v){ b[0]=(u8)v; b[1]=(u8)(v>>8); b[2]=(u8)(v>>16); }
static void triggerHashClear(void){
    u8 zero[16],i; u16 off=0;
    memset(zero,0,sizeof(zero));
    while(off<UL_FLINGER_HASH_BYTES){
        u16 n=(u16)(UL_FLINGER_HASH_BYTES-off); if(n>sizeof(zero)) n=sizeof(zero);
        spiWrite(UL_FLINGER_HASH_BANK,(u16)(UL_FLINGER_HASH_ADDR+off),zero,n); off=(u16)(off+n);
    }
    (void)i;
}
static void triggerHashInsert(u16 ti,u8 occurrence){
    u16 key=(u16)(ti+1u),probe; u8 slot=triggerHashSlot(ti),b[3];
    for(probe=0;probe<UL_FLINGER_HASH_SLOTS;probe++,slot++){
        u16 addr=(u16)(UL_FLINGER_HASH_ADDR+(u16)slot*3u);
        u32 v; u16 old; u8 first,second;
        spiRead(UL_FLINGER_HASH_BANK,addr,b,3u); v=hashRead24(b); old=(u16)(v&0x7ffu);
        if(!old){
            v=(u32)key|((u32)(occurrence&63u)<<11)|((u32)TRIGGER_HASH_NO_SECOND<<17);
            hashWrite24(b,v); spiWrite(UL_FLINGER_HASH_BANK,addr,b,3u); return;
        }
        if(old==key){
            first=(u8)((v>>11)&63u); second=(u8)((v>>17)&63u);
            if(first==occurrence || second==occurrence) return;
            if(second==TRIGGER_HASH_NO_SECOND){
                v=(v&~((u32)63u<<17))|((u32)(occurrence&63u)<<17);
            }else v|=0x800000UL;
            hashWrite24(b,v); spiWrite(UL_FLINGER_HASH_BANK,addr,b,3u);
            return;
        }
    }
}
#ifdef MEGALEMMINGS_HOST
static u8 triggerHashFind(u16 ti,TriggerHashHit *hit){
    u16 key=(u16)(ti+1u),probe; u8 slot=triggerHashSlot(ti),b[3];
    if(hit){ hit->first=TRIGGER_HASH_NONE; hit->second=TRIGGER_HASH_NONE; hit->overflow=0u; }
    for(probe=0;probe<UL_FLINGER_HASH_SLOTS;probe++,slot++){
        u32 v; u16 old;
        spiRead(UL_FLINGER_HASH_BANK,(u16)(UL_FLINGER_HASH_ADDR+(u16)slot*3u),b,3u);
        v=hashRead24(b); old=(u16)(v&0x7ffu);
        if(!old) return 0u;
        if(old==key){
            if(hit){
                hit->first=(u8)((v>>11)&63u);
                hit->second=(u8)((v>>17)&63u);
                if(hit->second==TRIGGER_HASH_NO_SECOND) hit->second=TRIGGER_HASH_NONE;
                hit->overflow=(u8)((v>>23)&1u);
            }
            return 1u;
        }
    }
    return 0u;
}
#else
typedef char AssemblyTriggerHashLayout[(sizeof(TriggerHashHit)==3u &&
    UL_FLINGER_HASH_BANK==1u && UL_FLINGER_HASH_ADDR==0xf8d6u &&
    UL_FLINGER_HASH_SLOTS==256u)?1:-1];
/* Private lookup always receives &hit. Its three bytes double as SPI input. */
extern u8 World_FindTriggerHash(u16 ti,TriggerHashHit *hit);
#define triggerHashFind World_FindTriggerHash
#endif
static void __attribute__((noinline)) triggerHashBuild(const u8 *h){
    u8 i;
    /* v1/v2 runtime never consults the flinger hash, so leave its old bytes
     * alone and avoid a pointless 768-byte load-time clear on the 561 legacy
     * levels. v3 clears before inserting its current exact occurrences. */
    if(h[6]<3u) return;
    triggerHashClear();
    for(i=0;i<h[7];i++){
        TriggerOccurrence o; u8 yy=0;
        if(!v3ReadOccurrence(h,i,&o)) continue;
        while(yy<o.height){
            u16 py=(u16)o.y+yy; u8 ystep;
            if(worldWrapY()) py%=worldH(); else if(py>=worldH()) break;
            ystep=(u8)(8u-(py&7u)); if(ystep>(u8)(o.height-yy)) ystep=(u8)(o.height-yy);
            { u8 xx=0; while(xx<o.width){
                u16 px=(u16)o.x+xx; u8 xstep;
                if(worldWrapX()) px%=worldW(); else if(px>=worldW()) break;
                xstep=(u8)(8u-(px&7u)); if(xstep>(u8)(o.width-xx)) xstep=(u8)(o.width-xx);
                triggerHashInsert(tileIndexFor(px,py),i); xx=(u8)(xx+xstep);
            }}
            yy=(u8)(yy+ystep);
        }
    }
}

static u16 v3BehaviorBase(const u8 *h,u8 *behaviorCount,u8 *stateCount){
    u16 base=(u16)(v3OccurrenceBase(h)+(u16)h[7]*5u); u8 counts[2]={0,0};
    spiRead(UL_GADGET_DATA_BANK,base,counts,2u);
    if(behaviorCount) *behaviorCount=counts[0];
    if(stateCount) *stateCount=counts[1];
    return (u16)(base+2u);
}

/* Apply all exact v3 contacts in source order. Closed Munchers/Catapults are
 * skipped; an open Muncher consumes before any flinger can act. Launch speeds
 * are stored in source pixels/phyu; game.c keeps them as half-pixel fixed point
 * so odd speeds such as +3 or -1 remain meaningful at resident resolution. */
static u8 __attribute__((noinline)) triggeredAtGadget(u16 x,u16 y,u16 tick,s8 dir,s8 *flingX,s8 *flingY){
    u8 h[8],i,candidateCount=0u,behaviorCount=0,stateCount=0;
    s16 sumX=0,sumY=0; u16 behaviorBase,stateBase; TriggerOccurrence cached[2]; TriggerHashHit hit;
    if(!gadgetHeader(h) || h[6]<3u || exitAtFromHeader(x,y,h)) return WORLD_TRIGGERED_NONE;
    if(!triggerHashFind(tileIndexFor(x,y),&hit)) return WORLD_TRIGGERED_NONE;
    behaviorBase=v3BehaviorBase(h,&behaviorCount,&stateCount);
    stateBase=(u16)(behaviorBase+(u16)behaviorCount*4u);

    /* The normal hash case names one or two exact occurrences. Read them once
     * and reuse them for both priority passes. Only a >2-overlap tile falls
     * back to scanning the compact occurrence table. */
    if(!hit.overflow){
        if(hit.first!=TRIGGER_HASH_NONE && v3ReadOccurrence(h,hit.first,&cached[candidateCount]) &&
           v3Contains(&cached[candidateCount],x,y)) candidateCount++;
        if(hit.second!=TRIGGER_HASH_NONE && v3ReadOccurrence(h,hit.second,&cached[candidateCount]) &&
           v3Contains(&cached[candidateCount],x,y)) candidateCount++;
        if(!candidateCount) return WORLD_TRIGGERED_NONE;
    }else candidateCount=h[7];

    /* Munchers have priority over flingers exactly as in Lix performUseGadgets. */
    for(i=0;i<candidateCount;i++){
        /* Header magic is dead after validation. Keep counts in h[4..7]
         * for overflow reads and reuse h[0..3] for behavior bytes. */
        u8 *beh=h,bi,si,lastb[2]; u16 last,addr;
        TriggerOccurrence *o=&cached[hit.overflow?0u:i];
        if(hit.overflow){ if(!v3ReadOccurrence(h,i,o) || !v3Contains(o,x,y)) continue; }
        if(o->kind!=0u) continue;
        bi=(u8)(o->meta&15u); si=(u8)(o->meta>>4);
        if(bi>=behaviorCount || si>=stateCount) continue;
        spiRead(UL_GADGET_DATA_BANK,(u16)(behaviorBase+(u16)bi*4u),beh,4u);
        addr=(u16)(stateBase+(u16)si*2u); spiRead(UL_GADGET_DATA_BANK,addr,lastb,2u); last=rd16(lastb);
        if(last!=0xffffu && (u16)(tick-last)<(u16)beh[3]) continue;
        lastb[0]=(u8)tick; lastb[1]=(u8)(tick>>8); spiWrite(UL_GADGET_DATA_BANK,addr,lastb,2u);
        return WORLD_TRIGGERED_MUNCHER;
    }
    for(i=0;i<candidateCount;i++){
        u8 *beh=h,bi;
        TriggerOccurrence *o=&cached[hit.overflow?0u:i];
        if(hit.overflow){ if(!v3ReadOccurrence(h,i,o) || !v3Contains(o,x,y)) continue; }
        if(o->kind==0u) continue;
        bi=(u8)(o->meta&15u); if(bi>=behaviorCount) continue;
        spiRead(UL_GADGET_DATA_BANK,(u16)(behaviorBase+(u16)bi*4u),beh,4u);
        if(o->kind==2u){
            u8 si=(u8)(o->meta>>4),lastb[2]; u16 addr,last;
            if(si>=stateCount) continue;
            addr=(u16)(stateBase+(u16)si*2u); spiRead(UL_GADGET_DATA_BANK,addr,lastb,2u); last=rd16(lastb);
            if(last!=0xffffu && (u16)(tick-last)<(u16)beh[3]) continue;
            lastb[0]=(u8)tick; lastb[1]=(u8)(tick>>8); spiWrite(UL_GADGET_DATA_BANK,addr,lastb,2u);
        }
        sumX=(s16)(sumX+((beh[2]&1u)?(s16)(s8)beh[0]*dir:(s16)(s8)beh[0]));
        sumY=(s16)(sumY+(s8)beh[1]);
    }
    if(sumX || sumY){
        if(sumX>127) sumX=127; else if(sumX<-127) sumX=-127;
        if(sumY>127) sumY=127; else if(sumY<-127) sumY=-127;
        if(flingX) *flingX=(s8)sumX;
        if(flingY) *flingY=(s8)sumY;
        return WORLD_TRIGGERED_FLINGER;
    }
    return WORLD_TRIGGERED_NONE;
}

u8 World_TriggeredAt(u16 x,u16 y,u16 tick,s8 dir,s8 *flingX,s8 *flingY){
    if(flingX) *flingX=0;
    if(flingY) *flingY=0;
    if(triggerAt(x,y)!=3u) return WORLD_TRIGGERED_NONE;
    return triggeredAtGadget(x,y,tick,dir,flingX,flingY);
}

u8 World_TrapAt(u16 x,u16 y,u16 tick){
    u8 h[8],b[6],i,best=0xffu,cooldown=0u;
    u16 base,bestAddr=0u,bestDist=0xffffu,lastFed;
    if(triggerAt(x,y)!=3u) return 0u;
    if(!gadgetHeader(h) || h[6]<2u || !h[7] || exitAtFromHeader(x,y,h)) return 0u;
    if(h[6]>=3u){ s8 fx,fy; return World_TriggeredAt(x,y,tick,1,&fx,&fy)==WORLD_TRIGGERED_MUNCHER; }
    base=(u16)(UL_GADGET_DATA_ADDR+8u+(u16)h[4]*5u+(u16)h[5]*4u);
    for(i=0;i<h[7];i++){
        s16 dx,dy; u16 dist,addr=(u16)(base+(u16)i*6u);
        spiRead(UL_GADGET_DATA_BANK,addr,b,6u);
        dx=wrappedDelta(x,rd16(b),worldW(),worldWrapX());
        dy=wrappedDelta(y,(u16)b[2],worldH(),worldWrapY());
        dist=(u16)((dx<0?-dx:dx)+(dy<0?-dy:dy));
        if(dist<bestDist){ bestDist=dist; best=i; bestAddr=addr; cooldown=b[3]; lastFed=rd16(b+4u); }
    }
    if(best==0xffu) return 0u;
    if(lastFed!=0xffffu && (u16)(tick-lastFed)<(u16)cooldown) return 0u;
    b[0]=(u8)tick; b[1]=(u8)(tick>>8); spiWrite(UL_GADGET_DATA_BANK,(u16)(bestAddr+4u),b,2u);
    return 1u;
}

#ifdef MEGALEMMINGS_HOST
static u8 packedTriggerByteHasHazard(u8 v){
    u8 i;
    for(i=0;i<4u;i++){
        u8 t=(u8)((v>>(i*2u))&3u);
        if(t==WORLD_HAZARD_WATER || t==WORLD_HAZARD_FIRE) return 1u;
    }
    return 0u;
}

static u8 __attribute__((noinline)) buildTriggerOccupancy(void){
    u16 ti;
    u8 out=0,hasHazards=0;
    for(ti=0;ti<UL_WORLD_TILE_COUNT;ti++){
        u8 occupied=0,i;
        u16 base=(u16)(UL_WORLD_TRIGGER_ADDR+ti*16u);
        /* Pass 51 inspects both halves even when the first already contains an
         * exit trigger. This is level-load-only work and gives runtime a free
         * global water/fire flag, so exit-only levels never start the animated
         * hazard cache builder at all. */
        spiRead(UL_WORLD_TRIGGER_BANK,base,loadChunk,8u);
        for(i=0;i<8u;i++){
            if(loadChunk[i]) occupied=1u;
            if(packedTriggerByteHasHazard(loadChunk[i])) hasHazards=1u;
        }
        spiRead(UL_WORLD_TRIGGER_BANK,(u16)(base+8u),loadChunk,8u);
        for(i=0;i<8u;i++){
            if(loadChunk[i]) occupied=1u;
            if(packedTriggerByteHasHazard(loadChunk[i])) hasHazards=1u;
        }
        if(occupied) out|=(u8)(1u<<(ti&7u));
        if((ti&7u)==7u || ti==(UL_WORLD_TILE_COUNT-1u)){
            spiWrite(UL_TRIGGER_OCC_BANK,(u16)(UL_TRIGGER_OCC_ADDR+(ti>>3)),&out,1u);
            out=0;
        }
    }
    return hasHazards;
}
#else
typedef char AssemblyOccupancyLayout[(UL_WORLD_TILE_COUNT==1900u &&
    UL_WORLD_TRIGGER_BANK==0u && UL_WORLD_TRIGGER_ADDR==0x82c0u &&
    UL_TRIGGER_OCC_BANK==1u && UL_TRIGGER_OCC_ADDR==0xf7e8u &&
    WORLD_HAZARD_WATER==1u && WORLD_HAZARD_FIRE==2u)?1:-1];
/* Loading owns loadChunk; the assembly worker restores its last read contents
 * after borrowing byte zero for each occupancy write. */
extern u8 World_BuildTriggerOccupancy(void);
#define buildTriggerOccupancy World_BuildTriggerOccupancy
#endif

u8 World_HasHazards(void){ return (u8)((loadChunk[4]&DESC_HAS_HAZARDS)!=0u); }

/* Pass 48 camera-local animated-hazard cache. Pass 47 borrowed the live
 * framebuffer as a 1.5 KiB trigger-mask scratch area. That was unsafe with the
 * no-SPI scanout reservation: if the preparation crossed a field boundary,
 * the video renderer could legitimately scan those scratch bytes as a frame.
 *
 * Build the same compact run list directly, one visible trigger row at a time.
 * Each occupied 8x8 tile contributes only the two trigger bytes for the current
 * row, so preparation needs only the small local record/header buffers below
 * and never writes displayBuffer. The SPI reservation may therefore repeat the
 * previous completed SRAM frame safely if preparation is pre-empted by video. */
#define HAZARD_ANIM_MAGIC       0xA7u

#ifdef MEGALEMMINGS_HOST
static void hazardFlushRun(u8 type,u8 start,u8 len,
                           u8 *out,u8 *outCount,u16 *count,u16 *writeAddr,u8 *overflow){
    if(type!=WORLD_HAZARD_WATER && type!=WORLD_HAZARD_FIRE) return;
    if(*count>=UL_HAZARD_ANIM_MAX_RUNS){ *overflow=1u; return; }
    out[(u8)(*outCount*2u)]=(u8)(start|(type==WORLD_HAZARD_FIRE?0x80u:0u));
    out[(u8)(*outCount*2u+1u)]=len;
    (*outCount)++; (*count)++;
    if(*outCount==8u){
        spiWrite(UL_HAZARD_ANIM_BANK,*writeAddr,out,16u);
        *writeAddr=(u16)(*writeAddr+16u); *outCount=0u;
    }
}
#else
typedef char AssemblyHazardBatchLayout[(UL_HAZARD_ANIM_BANK==1u &&
    UL_HAZARD_ANIM_MAX_RUNS==497u && WORLD_HAZARD_WATER==1u && WORLD_HAZARD_FIRE==2u)?1:-1];
/* Private caller passes distinct valid buffers/counters, with outCount 0..7. */
extern void World_HazardFlushRun(u8 type,u8 start,u8 len,
    u8 *out,u8 *outCount,u16 *count,u16 *writeAddr,u8 *overflow);
#define hazardFlushRun World_HazardFlushRun
#endif

#define HAZARD_ANIM_BUILD       0xA6u
#define HAZARD_ANIM_FAILED      0xA5u
#define HAZARD_PREP_MAX_ROWS       8u
#define HAZARD_PREP_EXACT_BUDGET  20u

typedef struct HazardRunBuild {
    u8 out[16];
    u16 count,writeAddr;
    u8 outCount,overflow,runType,runStart,runLen;
} HazardRunBuild;
typedef struct HazardBuildScratch {
    HazardRunBuild run;
    u8 hdr[UL_HAZARD_ANIM_HEADER],pair[2];
} HazardBuildScratch;
#ifdef MEGALEMMINGS_HOST
static void hazardScanChunk(HazardRunBuild *r,u16 pair,u8 rx,u8 n,u8 sx){
    u8 j;
    for(j=0;j<n;j++){
        u8 px=(u8)(rx+j),type=0;
        if(px<8u){
            u8 v=px<4u?(u8)pair:(u8)(pair>>8);
            type=(u8)((v>>(6u-((px&3u)<<1)))&3u);
            if(type==3u) type=0;
        }
        if(type==r->runType){ if(type) r->runLen++; }
        else{
            if(r->runType) hazardFlushRun(r->runType,r->runStart,r->runLen,
                r->out,&r->outCount,&r->count,&r->writeAddr,&r->overflow);
            r->runType=type;
            if(type){ r->runStart=(u8)(sx+j); r->runLen=1u; }
            else r->runLen=0;
        }
    }
}
#else
typedef char AssemblyHazardScanLayout[(sizeof(HazardRunBuild)==25u &&
    sizeof(HazardBuildScratch)==34u && sizeof(HazardBuildScratch)<=HUD_PAGE_BYTES)?1:-1];
extern void World_HazardScanChunk(HazardRunBuild *r,u16 pair,u8 rx,u8 n,u8 sx);
#define hazardScanChunk World_HazardScanChunk
#endif

u8 __attribute__((noinline)) World_PrepareHazardAnimationStep(u16 cameraX,u16 cameraY){
    HazardBuildScratch *b;
    u8 *hdr,*pair;
    u16 w=worldW(),h=worldH();
    u8 sy,rowsDone=0,exactReads=0;
    if(!w || !h || !World_HasHazards()) return 1u;
    /* Post-publish only: the front HUD remains scanned, and this back page is
     * neither published nor used by another foreground worker until return.
     * Physics rebuilds its collision cache before its next use. */
    b=(HazardBuildScratch *)HUD_BackScratch();
    hdr=b->hdr; pair=b->pair;
    b->run.outCount=0; b->run.overflow=0;
    cameraX&=(u16)~1u;
    spiRead(UL_HAZARD_ANIM_BANK,UL_HAZARD_ANIM_ADDR,hdr,UL_HAZARD_ANIM_HEADER);
    if((hdr[0]==HAZARD_ANIM_MAGIC || hdr[0]==HAZARD_ANIM_FAILED) &&
       rd16(hdr+1u)==cameraX && hdr[3]==(u8)cameraY) return 1u;

    if(hdr[0]!=HAZARD_ANIM_BUILD || rd16(hdr+1u)!=cameraX || hdr[3]!=(u8)cameraY){
        /* A build-in-progress is never drawable. Start with the camera identity
         * already installed so an interrupted slice cannot expose an old cache. */
        hdr[0]=HAZARD_ANIM_BUILD; hdr[1]=(u8)cameraX; hdr[2]=(u8)(cameraX>>8);
        hdr[3]=(u8)cameraY; hdr[4]=hdr[5]=0u; hdr[6]=0u;
        spiWrite(UL_HAZARD_ANIM_BANK,UL_HAZARD_ANIM_ADDR,hdr,UL_HAZARD_ANIM_HEADER);
    }

    b->run.count=rd16(hdr+4u); sy=hdr[6];
    if(b->run.count>UL_HAZARD_ANIM_MAX_RUNS || sy>UL_SCREEN_HEIGHT){
        hdr[0]=HAZARD_ANIM_FAILED;
        spiWrite(UL_HAZARD_ANIM_BANK,UL_HAZARD_ANIM_ADDR,hdr,UL_HAZARD_ANIM_HEADER);
        return 1u;
    }
    b->run.writeAddr=(u16)(UL_HAZARD_ANIM_ADDR+UL_HAZARD_ANIM_HEADER+(u16)sy+b->run.count*2u);

    /* Pass 51 deliberately limits each post-publish slice. The old one-shot
     * 96x64 scan could add hundreds of small SPI transactions on the exact
     * field scrolling stopped. Exit triggers made this visible even on levels
     * with no animated water/fire. Up to eight rows are attempted, but occupied
     * rows stop the slice after roughly twenty exact trigger-tile reads. */
    while(sy<UL_SCREEN_HEIGHT && rowsDone<HAZARD_PREP_MAX_ROWS && !b->run.overflow){
        u16 wy=(u16)(cameraY+sy),rowCountAddr=b->run.writeAddr,rowStartCount=b->run.count;
        u8 sx=0,rowCountByte;
        b->run.runType=0; b->run.runStart=0; b->run.runLen=0;
        /* Row count precedes this row's compact run records. Backpatch it
         * after the row is complete so the drawable cache stays sequential. */
        b->run.writeAddr++;
        if(worldWrapY()) while(wy>=h) wy=(u16)(wy-h);
        if(wy<h){
            while(sx<UL_SCREEN_WIDTH && !b->run.overflow){
                u16 wx=(u16)(cameraX+sx),ti,base;
                u8 rx,n,occupied;
                if(worldWrapX()) while(wx>=w) wx=(u16)(wx-w);
                if(wx>=w){
                    n=(u8)(UL_SCREEN_WIDTH-sx); occupied=0u; rx=0u;
                }else{
                    u16 worldRemain=(u16)(w-wx);
                    rx=(u8)(wx&7u); n=(u8)(8u-rx);
                    if(n>(u8)(UL_SCREEN_WIDTH-sx)) n=(u8)(UL_SCREEN_WIDTH-sx);
                    if((u16)n>worldRemain) n=(u8)worldRemain;
                    ti=(u16)((wy>>3)*UL_WORLD_TILES_X+(wx>>3));
                    occupied=triggerTileOccupied(ti)?1u:0u;
                    if(occupied){
                        base=(u16)(UL_WORLD_TRIGGER_ADDR+ti*16u+(u16)(wy&7u)*2u);
                        spiRead(UL_WORLD_TRIGGER_BANK,base,pair,2u);
                        exactReads++;
                    }
                }
                hazardScanChunk(&b->run,occupied?rd16(pair):0u,rx,n,sx);
                sx=(u8)(sx+n);
            }
            if(!b->run.overflow && b->run.runType)
                hazardFlushRun(b->run.runType,b->run.runStart,b->run.runLen,b->run.out,
                    &b->run.outCount,&b->run.count,&b->run.writeAddr,&b->run.overflow);
        }
        if(b->run.outCount){
            spiWrite(UL_HAZARD_ANIM_BANK,b->run.writeAddr,b->run.out,(u16)b->run.outCount*2u);
            b->run.writeAddr=(u16)(b->run.writeAddr+(u16)b->run.outCount*2u); b->run.outCount=0u;
        }
        rowCountByte=(u8)(b->run.count-rowStartCount);
        spiWrite(UL_HAZARD_ANIM_BANK,rowCountAddr,&rowCountByte,1u);
        sy++; rowsDone++;
        if(exactReads>=HAZARD_PREP_EXACT_BUDGET) break;
    }

    if(b->run.overflow){
        hdr[0]=HAZARD_ANIM_FAILED;
        spiWrite(UL_HAZARD_ANIM_BANK,UL_HAZARD_ANIM_ADDR,hdr,UL_HAZARD_ANIM_HEADER);
        return 1u;
    }
    hdr[4]=(u8)b->run.count; hdr[5]=(u8)(b->run.count>>8); hdr[6]=sy;
    hdr[0]=(sy>=UL_SCREEN_HEIGHT)?HAZARD_ANIM_MAGIC:HAZARD_ANIM_BUILD;
    spiWrite(UL_HAZARD_ANIM_BANK,UL_HAZARD_ANIM_ADDR,hdr,UL_HAZARD_ANIM_HEADER);
    return (u8)(hdr[0]==HAZARD_ANIM_MAGIC);
}

u16 World_PrepareHazardAnimation(u16 cameraX,u16 cameraY){
    u8 hdr[UL_HAZARD_ANIM_HEADER],guard=0;
    if(!World_HasHazards()) return 0u;
    while(!World_PrepareHazardAnimationStep(cameraX,cameraY) && guard++<UL_SCREEN_HEIGHT) { }
    cameraX&=(u16)~1u;
    spiRead(UL_HAZARD_ANIM_BANK,UL_HAZARD_ANIM_ADDR,hdr,UL_HAZARD_ANIM_HEADER);
    if(hdr[0]!=HAZARD_ANIM_MAGIC || rd16(hdr+1u)!=cameraX || hdr[3]!=(u8)cameraY) return 0u;
    return rd16(hdr+4u);
}

#ifdef MEGALEMMINGS_HOST
static u8 framebufferPixel(const u8 *dst,u8 x,u8 y){
    u8 v=dst[(u16)y*(UL_SCREEN_WIDTH/2u)+(x>>1)];
    return (x&1u)?(u8)(v&15u):(u8)(v>>4);
}
static void framebufferPixelSet(u8 *dst,u8 x,u8 y,u8 color){
    u8 *p=&dst[(u16)y*(UL_SCREEN_WIDTH/2u)+(x>>1)],v=*p;
    color&=15u;
    *p=(x&1u)?(u8)((v&0xf0u)|color):(u8)((v&0x0fu)|(color<<4));
}
#else
typedef char AssemblyHazardPixelLayout[(UL_SCREEN_WIDTH==96u && C_DARKBLUE==1 &&
    C_LIGHTBLUE==12 && C_WHITE==7 && C_YELLOW==10 && C_RED==8)?1:-1];
extern void World_AnimateHazardRuns(u8 *row,u8 y,u8 phase,const u8 *rec,u8 n);
#endif

void World_DrawHazardAnimation(u16 cameraX,u16 cameraY,u8 *dst,u8 phase){
    /* Pass 71 keeps the one-transaction Pass-50 consumer, but stores Y once
     * per screen row instead of once per run. Each row begins with a run count
     * followed by compact {x/type,len} pairs. */
    u8 rec[16],y;
    u16 count,done=0;
    if(!dst) return;
    cameraX&=(u16)~1u; phase&=3u;
    hazardSeqStart(UL_HAZARD_ANIM_BANK,UL_HAZARD_ANIM_ADDR);
    hazardSeqInto(rec,UL_HAZARD_ANIM_HEADER);
    if(rec[0]!=HAZARD_ANIM_MAGIC || rd16(rec+1u)!=cameraX || rec[3]!=(u8)cameraY){
        hazardSeqEnd();
        return;
    }
    count=rd16(rec+4u);
    if(count>UL_HAZARD_ANIM_MAX_RUNS){
        hazardSeqEnd();
        return;
    }
    for(y=0u;y<UL_SCREEN_HEIGHT && done<count;y++){
        u8 rowCount;
        hazardSeqInto(&rowCount,1u);
        while(rowCount){
            u8 n=(u8)(rowCount>8u?8u:rowCount);
            hazardSeqInto(rec,(u16)n*2u);
#ifdef MEGALEMMINGS_HOST
            u8 i;
            for(i=0;i<n;i++){
                u8 x=(u8)(rec[i*2u]&0x7fu);
                u8 type=(rec[i*2u]&0x80u)?WORLD_HAZARD_FIRE:WORLD_HAZARD_WATER;
                u8 len=rec[i*2u+1u],k;
                u8 off=(type==WORLD_HAZARD_FIRE)?(u8)((phase+(y<<1))&7u):(u8)(((phase<<1)+y)&7u);
                u8 color=(type==WORLD_HAZARD_FIRE)?((phase&1u)?C_RED:C_YELLOW):((phase&1u)?C_WHITE:C_LIGHTBLUE);
                if(x<UL_SCREEN_WIDTH && len){
                    if((u16)x+len>UL_SCREEN_WIDTH) len=(u8)(UL_SCREEN_WIDTH-x);
                    for(k=off;k<len;k=(u8)(k+8u)){
                        u8 px=(u8)(x+k);
                        if(framebufferPixel(dst,px,y)!=C_DARKBLUE) framebufferPixelSet(dst,px,y,color);
                    }
                }
            }
#else
            World_AnimateHazardRuns(dst+(u16)y*(UL_SCREEN_WIDTH/2u),y,phase,rec,n);
#endif
            done=(u16)(done+n); rowCount=(u8)(rowCount-n);
        }
    }
    /* A valid cache always contains row count bytes through row 63, even when
     * the trailing rows have no runs. Consume them to keep host sequential-read
     * accounting identical to hardware behavior. */
    while(y<UL_SCREEN_HEIGHT){ u8 rowCount; hazardSeqInto(&rowCount,1u); y++; }
    hazardSeqEnd();
}


u8 __attribute__((noinline)) World_LoadLevelBuffered(u16 level,u16 width,u16 height,u8 wrapFlags,u8 *scratch,u8 scratchBytes){
    LoadWork *w;
    worldLoadDiag=WORLD_LOAD_DIAG_NONE;
    if(!width || !height || width>UL_WORLD_WIDTH || height>UL_WORLD_HEIGHT) return 0;
    /* Read all four descriptors while the file cursor is still near the level
     * directory. Keeping this 32-byte table prevents four expensive backwards
     * seeks/FAT walks during the resident world load. */
    if(!scratch || scratchBytes<(u8)(LEVEL_STREAM_TABLE_BYTES+sizeof(LoadWork)+16u)) return 0;
    if(!Levels_GetStreamTable(level,scratch)){ worldLoadDiag=WORLD_LOAD_DIAG_TABLE; return 0; }
    w=(LoadWork *)(scratch+LEVEL_STREAM_TABLE_BYTES);
    memset(w,0,sizeof(*w));
    w->width=width;w->height=height;w->wrap=wrapFlags;w->table=scratch;
    w->r.input=scratch+LEVEL_STREAM_TABLE_BYTES+sizeof(*w);
    w->r.inputBytes=(u8)(scratchBytes-LEVEL_STREAM_TABLE_BYTES-sizeof(*w));
    /* The selector directory deliberately borrows these same SPI regions. Once
     * gameplay loading begins it is no longer valid. */
    Levels_InvalidateSelectorCache();
    w->stream=LEVEL_STREAM_VISUAL_4BPP;w->bank=UL_WORLD_PIXELS_BANK;
    w->addr=UL_WORLD_PIXELS_ADDR;w->total=(u16)UL_WORLD_PIXELS_BYTES;
    if(!loadCompressed(w)) return 0;
    __asm__ volatile(".global load_visual_done\nload_visual_done:");
    w->stream=LEVEL_STREAM_SOLID_TILES;w->bank=UL_WORLD_SOLID_BANK;
    w->addr=UL_WORLD_SOLID_ADDR;w->total=(u16)UL_SOLID_BYTES;
    if(!loadCompressed(w)) return 0;
    __asm__ volatile(".global load_solid_done\nload_solid_done:");
    w->stream=LEVEL_STREAM_STEEL_TILES;w->bank=UL_WORLD_STEEL_BANK;
    w->addr=UL_WORLD_STEEL_ADDR;
    if(!loadCompressed(w)) return 0;
    __asm__ volatile(".global load_steel_done\nload_steel_done:");
    w->stream=LEVEL_STREAM_TRIGGER_GADGET;w->addr=UL_WORLD_TRIGGER_ADDR;
    w->total=(u16)(UL_TRIGGER_BYTES+UL_GADGET_DATA_BYTES);
    if(!loadCompressed(w)) return 0;
    __asm__ volatile(".global load_trigger_done\nload_trigger_done:");
    { u8 hasHazards=buildTriggerOccupancy();
    /* Any previous camera-local hazard cache belongs to the prior level. */
    w->header[0]=0;
    spiWrite(UL_HAZARD_ANIM_BANK,UL_HAZARD_ANIM_ADDR,w->header,1u);
    if(!gadgetHeader(w->header)) return 0;
    loadChunk[0]=(u8)w->width; loadChunk[1]=(u8)(w->width>>8);
    loadChunk[2]=(u8)w->height; loadChunk[3]=(u8)(w->height>>8);
    loadChunk[4]=(u8)(((w->wrap&WORLD_WRAP_X)?DESC_WRAP_X:0u)|((w->wrap&WORLD_WRAP_Y)?DESC_WRAP_Y:0u)|
                      (hasHazards?DESC_HAS_HAZARDS:0u));
    loadChunk[5]=0xffu; loadChunk[6]=loadChunk[7]=0;
    triggerHashBuild(w->header);
    }
    return 1;
}

u8 World_LoadLevel(u16 level,u16 width,u16 height,u8 wrapFlags){
    u8 scratch[128];
    return World_LoadLevelBuffered(level,width,height,wrapFlags,scratch,sizeof(scratch));
}

u8 World_ViewportCached(u16 cameraX,u16 cameraY){
    (void)cameraX; (void)cameraY;
    return worldW()!=0u;
}
u8 World_EnsureViewport(u16 level,u16 cameraX,u16 cameraY){
    (void)level; (void)cameraX; (void)cameraY;
    return worldW()!=0u;
}

static void readVisualBytes(u16 off,u8 *dst,u8 len){
    spiRead(UL_WORLD_PIXELS_BANK,(u16)(UL_WORLD_PIXELS_ADDR+off),dst,len);
}
#ifdef MEGALEMMINGS_HOST
static void writeVisualBytes(u16 off,const u8 *src,u8 len){
    spiWrite(UL_WORLD_PIXELS_BANK,(u16)(UL_WORLD_PIXELS_ADDR+off),src,len);
}
#endif
static u8 visualPixel(u16 x,u16 y){
    u8 b;
    u16 off=(u16)(y*UL_WORLD_STRIDE+(x>>1));
    readVisualBytes(off,&b,1u);
    return (x&1u)?(u8)(b&15u):(u8)(b>>4);
}

void World_ReadViewport(u16 cameraX,u16 cameraY,u8 *dst){
    u8 sy;
    u16 w=worldW(),h=worldH();
    cameraX&=(u16)~1u;
    for(sy=0;sy<UL_SCREEN_HEIGHT;sy++){
        u8 *row=&dst[(u16)sy*(UL_SCREEN_WIDTH/2u)];
        u16 y=(u16)(cameraY+sy);
        if(worldWrapY()){
            while(y>=h) y=(u16)(y-h);
        }
        if(!worldWrapX()){
            u16 off=(u16)(y*UL_WORLD_STRIDE+(cameraX>>1));
            readVisualBytes(off,row,UL_SCREEN_WIDTH/2u);
        }else{
            u16 x=cameraX;
            while(x>=w) x=(u16)(x-w);
            if((u16)(x+UL_SCREEN_WIDTH)<=w){
                readVisualBytes((u16)(y*UL_WORLD_STRIDE+(x>>1)),row,UL_SCREEN_WIDTH/2u);
            }else if(((w|x)&1u)==0u){
                u16 firstPixels=(u16)(w-x);
                u8 firstBytes=(u8)(firstPixels>>1);
                readVisualBytes((u16)(y*UL_WORLD_STRIDE+(x>>1)),row,firstBytes);
                readVisualBytes((u16)(y*UL_WORLD_STRIDE),row+firstBytes,(u8)(UL_SCREEN_WIDTH/2u-firstBytes));
            }else{
                /* No bundled torus map needs this odd-width case, but keep the
                 * generic format correct without complicating the fast path. */
                u8 sx;
                memset(row,0x11,UL_SCREEN_WIDTH/2u);
                for(sx=0;sx<UL_SCREEN_WIDTH;sx++){
                    u16 wx=(u16)(x+sx); u8 c,bi=(u8)(sx>>1);
                    while(wx>=w) wx=(u16)(wx-w);
                    c=visualPixel(wx,y);
                    if(sx&1u) row[bi]=(u8)((row[bi]&0xf0u)|c);
                    else row[bi]=(u8)((row[bi]&0x0fu)|(c<<4));
                }
            }
        }
    }
}

static u8 readMaskRow(const u8 *rows,u8 y){ return pgm_read_byte(rows+y); }
static u8 maskPixel(u8 row,u8 x,u8 width,u8 mirror){
    u8 mx=mirror?(u8)(width-1u-x):x;
    return (row&(u8)(0x80u>>mx))!=0;
}
static s16 wrapEditCoord(s16 v,u16 span,u8 wrap){
    if(!wrap) return v;
    while(v<0) v=(s16)(v+(s16)span);
    while(v>=(s16)span) v=(s16)(v-(s16)span);
    return v;
}

static u8 *editScratch(void){ return HUD_BackScratch()+WORLD_EDIT_SCRATCH_OFF; }

#ifdef MEGALEMMINGS_HOST
static void paintChangedTile(u8 tx,u8 ty,const u8 *changed,u8 color,u8 preserveTriggers){
    u8 ry,rx,*pix=editScratch()+24u,*triggers=pix+4u;
    u16 x0=(u16)(tx*8u),y0=(u16)(ty*8u);
    for(ry=0;ry<8u;ry++) if(changed[ry]){
        u16 y=(u16)(y0+ry);
        u16 off;
        /* Every changed bit was clipped by the edit caller. */
        off=(u16)(y*UL_WORLD_STRIDE+(x0>>1));
        readVisualBytes(off,pix,4u);
        /* Fetch the two packed trigger bytes once per row, avoiding a deep
         * per-pixel collision-cache lookup while the edit frame is live. */
        if(preserveTriggers) spiRead(UL_WORLD_TRIGGER_BANK,
            (u16)(UL_WORLD_TRIGGER_ADDR+(ty*UL_WORLD_TILES_X+tx)*16u+ry*2u),triggers,2u);
        for(rx=0;rx<8u;rx++) if(changed[ry]&(u8)(0x80u>>rx)){
            u8 bi=(u8)(rx>>1);
            if(preserveTriggers && ((triggers[rx>>2]>>(6u-((rx&3u)<<1)))&3u)) continue;
            if(rx&1u) pix[bi]=(u8)((pix[bi]&0xf0u)|(color&15u));
            else pix[bi]=(u8)((pix[bi]&0x0fu)|((color&15u)<<4));
        }
        writeVisualBytes(off,pix,4u);
    }
}
#else
extern void World_PaintChangedTile(u8 tx,u8 ty,const u8 *changed,u8 color,u8 preserveTriggers);
#define paintChangedTile World_PaintChangedTile
typedef char AssemblyPaintLayout[(UL_WORLD_STRIDE==304u && UL_WORLD_TRIGGER_ADDR==0x82c0u &&
    UL_WORLD_PIXELS_BANK==1u && UL_WORLD_PIXELS_ADDR==0u &&
    WORLD_EDIT_SCRATCH_OFF==10u && WORLD_EDIT_SCRATCH_BYTES>=30u)?1:-1];
#endif

static u8 erasePixelActualChecked(u16 x,u16 y,u8 *hitSteel){
    u16 ti=tileIndexFor(x,y),tx=(u16)(x>>3),ty=(u16)(y>>3);
    u8 *solid=editScratch(),*steel=solid+8u,*changed=solid+16u;
    memset(changed,0,8u);
    u8 bit=(u8)(0x80u>>(x&7u));
    solidReadTile(ti,solid);
    if(!(solid[y&7u]&bit)) return 0;
    steelReadTile(ti,steel);
    if(steel[y&7u]&bit){ if(hitSteel) *hitSteel=1u; return 0; }
    solid[y&7u]&=(u8)~bit; changed[y&7u]=bit; solidWriteTile(ti,solid);
    paintChangedTile(tx,ty,changed,C_DARKBLUE,1u);
    return 1;
}
static u8 erasePixelActual(u16 x,u16 y){ return erasePixelActualChecked(x,y,0); }
static u8 addPixelActual(u16 x,u16 y,u8 color){
    u16 ti=tileIndexFor(x,y),tx=(u16)(x>>3),ty=(u16)(y>>3);
    u8 *solid=editScratch(),*changed=solid+16u;
    memset(changed,0,8u);
    u8 bit=(u8)(0x80u>>(x&7u));
    solidReadTile(ti,solid);
    if(solid[y&7u]&bit) return 0;
    solid[y&7u]|=bit; changed[y&7u]=bit; solidWriteTile(ti,solid);
    paintChangedTile(tx,ty,changed,color,0u);
    return 1;
}
static u8 maskCrossesWrap(s16 left,s16 top,u8 width,u8 height){
    return (u8)((worldWrapX() && (left<0 || (s16)(left+width)>(s16)worldW())) ||
                (worldWrapY() && (top<0 || (s16)(top+height)>(s16)worldH())));
}
#ifndef MEGALEMMINGS_HOST
/* Return changed-pixel count in bits 0..6 and masked solid steel in bit 7.
 * dx/dy place the source mask relative to this tile. valid packs the clipped
 * tile width/height into its low/high nibbles. Flags: mirror=1, add=2. */
extern u8 World_ApplyMaskTile(u8 *solid,const u8 *rows,s8 dx,s8 dy,
                            u8 width,u8 height,u8 flags,u8 valid);
extern u8 World_ApplyCircleTile(u8 *solid,s8 cx,s8 cy,u8 radius,u8 valid);
static u8 tileValidSize(u8 tx,u8 ty){
    u16 w=(u16)(worldW()-(u16)tx*8u),h=(u16)(worldH()-(u16)ty*8u);
    return (u8)((w<8u?w:8u)|((h<8u?h:8u)<<4));
}
#endif
static u8 __attribute__((noinline)) eraseMaskWrappedChecked(s16 left,s16 top,const u8 *rows,u8 width,u8 height,u8 mirror,u8 *hitSteel){
    u8 mx,my,removed=0;
    for(my=0;my<height;my++){
        u8 row=readMaskRow(rows,my);
        for(mx=0;mx<width;mx++) if(maskPixel(row,mx,width,mirror)){
            s16 x=wrapEditCoord((s16)(left+mx),worldW(),worldWrapX());
            s16 y=wrapEditCoord((s16)(top+my),worldH(),worldWrapY());
            if(x<0||y<0||x>=(s16)worldW()||y>=(s16)worldH()) continue;
            if(erasePixelActualChecked((u16)x,(u16)y,hitSteel) && removed<255u) removed++;
        }
    }
    return removed;
}
static u8 __attribute__((noinline)) addMaskWrapped(s16 left,s16 top,const u8 *rows,u8 width,u8 height,u8 mirror,u8 color){
    u8 mx,my,added=0;
    for(my=0;my<height;my++){
        u8 row=readMaskRow(rows,my);
        for(mx=0;mx<width;mx++) if(maskPixel(row,mx,width,mirror)){
            s16 x=wrapEditCoord((s16)(left+mx),worldW(),worldWrapX());
            s16 y=wrapEditCoord((s16)(top+my),worldH(),worldWrapY());
            if(x<0||y<0||x>=(s16)worldW()||y>=(s16)worldH()) continue;
            if(addPixelActual((u16)x,(u16)y,color) && added<255u) added++;
        }
    }
    return added;
}

u8 World_EraseMaskChecked(s16 left,s16 top,const u8 *rows,u8 width,u8 height,u8 mirror,u8 *hitSteel){
    s16 x0,y0,x1,y1; u8 tx0,tx1,ty0,ty1,tx,ty,removed=0;
    if(hitSteel) *hitSteel=0u;
    if(!width||!height||width>8u||height>8u) return 0;
    if(maskCrossesWrap(left,top,width,height)) return eraseMaskWrappedChecked(left,top,rows,width,height,mirror,hitSteel);
    x0=left<0?0:left; y0=top<0?0:top; x1=(s16)(left+width-1); y1=(s16)(top+height-1);
    if(x1>=(s16)worldW()) x1=(s16)(worldW()-1u);
    if(y1>=(s16)worldH()) y1=(s16)(worldH()-1u);
    if(x0>x1||y0>y1) return 0;
    tx0=(u16)x0>>3; tx1=(u16)x1>>3; ty0=(u16)y0>>3; ty1=(u16)y1>>3;
    for(ty=ty0;ty<=ty1;ty++) for(tx=tx0;tx<=tx1;tx++){
        u8 *solid=editScratch(),*steel=solid+8u,*changed=solid+16u; u8 dirty=0;
#ifdef MEGALEMMINGS_HOST
        u8 ry,rx;
        memset(changed,0,8u);
#endif
        u16 ti=(u16)(ty*UL_WORLD_TILES_X+tx); solidReadTile(ti,solid); steelReadTile(ti,steel);
#ifdef MEGALEMMINGS_HOST
        for(ry=0;ry<8u;ry++){
            s16 wy=(s16)(ty*8u+ry); u8 my,m;
            if(wy<y0||wy>y1) continue;
            my=(u8)(wy-top);
            m=readMaskRow(rows,my);
            for(rx=0;rx<8u;rx++){
                s16 wx=(s16)(tx*8u+rx); u8 bit,mx;
                if(wx<x0||wx>x1) continue;
                mx=(u8)(wx-left);
                if(!maskPixel(m,mx,width,mirror)) continue;
                bit=(u8)(0x80u>>rx);
                if(solid[ry]&bit){
                    if(steel[ry]&bit){ if(hitSteel) *hitSteel=1u; }
                    else{ solid[ry]&=(u8)~bit; changed[ry]|=bit; dirty=1; if(removed<255u) removed++; }
                }
            }
        }
#else
        u8 result=World_ApplyMaskTile(solid,rows,(s8)(left-(s16)tx*8),
            (s8)(top-(s16)ty*8),width,height,mirror?1u:0u,tileValidSize(tx,ty));
        if((result&128u) && hitSteel) *hitSteel=1u;
        dirty=(u8)(result&127u); removed=(u8)(removed+dirty);
#endif
        if(dirty){ solidWriteTile(ti,solid); paintChangedTile(tx,ty,changed,C_DARKBLUE,1u); }
    }
    return removed;
}

u8 World_EraseMask(s16 left,s16 top,const u8 *rows,u8 width,u8 height,u8 mirror){
    return World_EraseMaskChecked(left,top,rows,width,height,mirror,0);
}

u8 World_AddMask(s16 left,s16 top,const u8 *rows,u8 width,u8 height,u8 mirror,u8 color){
    s16 x0,y0,x1,y1; u8 tx0,tx1,ty0,ty1,tx,ty,added=0;
    if(!width||!height||width>8u||height>8u) return 0;
    if(maskCrossesWrap(left,top,width,height)) return addMaskWrapped(left,top,rows,width,height,mirror,color);
    x0=left<0?0:left; y0=top<0?0:top; x1=(s16)(left+width-1); y1=(s16)(top+height-1);
    if(x1>=(s16)worldW()) x1=(s16)(worldW()-1u);
    if(y1>=(s16)worldH()) y1=(s16)(worldH()-1u);
    if(x0>x1||y0>y1) return 0;
    tx0=(u16)x0>>3; tx1=(u16)x1>>3; ty0=(u16)y0>>3; ty1=(u16)y1>>3;
    for(ty=ty0;ty<=ty1;ty++) for(tx=tx0;tx<=tx1;tx++){
        u8 *solid=editScratch(),*changed=solid+16u; u8 dirty=0;
#ifdef MEGALEMMINGS_HOST
        u8 ry,rx;
        memset(changed,0,8u);
#endif
        u16 ti=(u16)(ty*UL_WORLD_TILES_X+tx); solidReadTile(ti,solid);
#ifdef MEGALEMMINGS_HOST
        for(ry=0;ry<8u;ry++){
            s16 wy=(s16)(ty*8u+ry); u8 my,m;
            if(wy<y0||wy>y1) continue;
            my=(u8)(wy-top);
            m=readMaskRow(rows,my);
            for(rx=0;rx<8u;rx++){
                s16 wx=(s16)(tx*8u+rx); u8 bit,mx;
                if(wx<x0||wx>x1) continue;
                mx=(u8)(wx-left);
                if(!maskPixel(m,mx,width,mirror)) continue;
                bit=(u8)(0x80u>>rx);
                if(!(solid[ry]&bit)){ solid[ry]|=bit; changed[ry]|=bit; dirty=1; if(added<255u) added++; }
            }
        }
#else
        dirty=World_ApplyMaskTile(solid,rows,(s8)(left-(s16)tx*8),
            (s8)(top-(s16)ty*8),width,height,(u8)(2u|(mirror?1u:0u)),tileValidSize(tx,ty));
        added=(u8)(added+dirty);
#endif
        if(dirty){ solidWriteTile(ti,solid); paintChangedTile(tx,ty,changed,color,0u); }
    }
    return added;
}

static u8 __attribute__((noinline)) eraseCircleWrapped(s16 cx,s16 cy,u8 radius){
    s16 dx,dy; u16 r2=(u16)radius*(u16)radius; u8 removed=0;
    for(dy=(s16)-radius;dy<=(s16)radius;dy++) for(dx=(s16)-radius;dx<=(s16)radius;dx++){
        s16 x,y;
        if((u16)(dx*dx+dy*dy)>r2) continue;
        x=wrapEditCoord((s16)(cx+dx),worldW(),worldWrapX());
        y=wrapEditCoord((s16)(cy+dy),worldH(),worldWrapY());
        if(x<0||y<0||x>=(s16)worldW()||y>=(s16)worldH()) continue;
        if(erasePixelActual((u16)x,(u16)y) && removed<255u) removed++;
    }
    return removed;
}

u8 World_EraseCircle(s16 cx,s16 cy,u8 radius){
    s16 x0,y0,x1,y1; u8 tx0,tx1,ty0,ty1,tx,ty,removed=0;
#ifdef MEGALEMMINGS_HOST
    u16 r2;
#endif
    if(!radius) return 0;
    if(radius>11u) radius=11u;
    x0=(s16)(cx-radius); y0=(s16)(cy-radius); x1=(s16)(cx+radius); y1=(s16)(cy+radius);
    if((worldWrapX() && (x0<0 || x1>=(s16)worldW())) ||
       (worldWrapY() && (y0<0 || y1>=(s16)worldH()))) return eraseCircleWrapped(cx,cy,radius);
    if(x0<0) x0=0;
    if(y0<0) y0=0;
    if(x1>=(s16)worldW()) x1=(s16)(worldW()-1u);
    if(y1>=(s16)worldH()) y1=(s16)(worldH()-1u);
    if(x0>x1||y0>y1) return 0;
#ifdef MEGALEMMINGS_HOST
    r2=(u16)radius*(u16)radius;
#endif
    tx0=(u16)x0>>3; tx1=(u16)x1>>3; ty0=(u16)y0>>3; ty1=(u16)y1>>3;
    for(ty=ty0;ty<=ty1;ty++) for(tx=tx0;tx<=tx1;tx++){
        u8 *solid=editScratch(),*steel=solid+8u,*changed=solid+16u; u8 dirty=0;
#ifdef MEGALEMMINGS_HOST
        u8 ry,rx;
        memset(changed,0,8u);
#endif
        u16 ti=(u16)(ty*UL_WORLD_TILES_X+tx); solidReadTile(ti,solid); steelReadTile(ti,steel);
#ifdef MEGALEMMINGS_HOST
        for(ry=0;ry<8u;ry++) for(rx=0;rx<8u;rx++){
            s16 wx=(s16)(tx*8u+rx),wy=(s16)(ty*8u+ry),dx,dy; u8 bit;
            if(wx<x0||wx>x1||wy<y0||wy>y1) continue;
            dx=(s16)(wx-cx); dy=(s16)(wy-cy);
            if((u16)(dx*dx+dy*dy)>r2) continue;
            bit=(u8)(0x80u>>rx);
            if((solid[ry]&bit)&&!(steel[ry]&bit)){
                solid[ry]&=(u8)~bit; changed[ry]|=bit; dirty=1; if(removed<255u) removed++;
            }
        }
#else
        dirty=World_ApplyCircleTile(solid,(s8)(cx-(s16)tx*8),(s8)(cy-(s16)ty*8),
            radius,tileValidSize(tx,ty));
        { u16 total=(u16)removed+(u16)dirty;
          removed=total>255u?255u:(u8)total; }
#endif
        if(dirty){ solidWriteTile(ti,solid); paintChangedTile(tx,ty,changed,C_DARKBLUE,1u); }
    }
    return removed;
}

#ifdef MEGALEMMINGS_HOST
u8 World_HostPixel(u16 x,u16 y){
    if(x>=worldW()||y>=worldH()) return C_DARKBLUE;
    return visualPixel(x,y);
}
u8 World_HostSolid(u16 x,u16 y){ return World_SolidAt(x,(s16)y); }
u8 World_HostSteel(u16 x,u16 y){
    u8 rows[8]; u16 ti;
    if(x>=worldW()||y>=worldH()) return 0;
    ti=tileIndexFor(x,y); steelReadTile(ti,rows);
    return (rows[y&7u]&(u8)(0x80u>>(x&7u)))!=0;
}
u8 World_HostHazard(u16 x,u16 y){ return World_HazardAt(x,y); }
void World_HostSetTrigger(u16 x,u16 y,u8 type){
    u16 ti,addr,occAddr; u8 v,sh,occ;
    if(x>=worldW() || y>=worldH()) return;
    ti=tileIndexFor(x,y);
    addr=(u16)(UL_WORLD_TRIGGER_ADDR+ti*16u+(u16)(y&7u)*2u+((x&7u)>>2));
    v=hostSpi[UL_WORLD_TRIGGER_BANK][addr];
    sh=(u8)(6u-((x&3u)<<1));
    v=(u8)((v&~(u8)(3u<<sh))|((type&3u)<<sh));
    hostSpi[UL_WORLD_TRIGGER_BANK][addr]=v;
    occAddr=(u16)(UL_TRIGGER_OCC_ADDR+(ti>>3));
    occ=hostSpi[UL_TRIGGER_OCC_BANK][occAddr];
    if(type) occ|=(u8)(1u<<(ti&7u));
    else{
        /* Tests only need exact clearing when no other trigger remains in this
         * tile; conservatively keep occupancy set otherwise. */
        u8 any=0u,i;
        for(i=0;i<16u;i++) if(hostSpi[UL_WORLD_TRIGGER_BANK][UL_WORLD_TRIGGER_ADDR+ti*16u+i]){ any=1u; break; }
        if(!any) occ&=(u8)~(1u<<(ti&7u));
    }
    hostSpi[UL_TRIGGER_OCC_BANK][occAddr]=occ;
    loadChunk[5]=0xffu; loadChunk[6]=0u; loadChunk[7]=0u;
    loadChunk[4]&=(u8)~DESC_TRIGGER_CACHE_MASK;
}
void World_HostSetGadgetFormat(u8 version,u8 trapCount){
    hostSpi[UL_GADGET_DATA_BANK][UL_GADGET_DATA_ADDR+6u]=version;
    hostSpi[UL_GADGET_DATA_BANK][UL_GADGET_DATA_ADDR+7u]=trapCount;
}
void World_HostSetTrapRecord(u8 index,u16 x,u8 y,u8 cooldown,u16 lastFed){
    u8 h[8],b[6]; u16 base;
    spiRead(UL_GADGET_DATA_BANK,UL_GADGET_DATA_ADDR,h,8u);
    if(index>=h[7]) return;
    base=(u16)(UL_GADGET_DATA_ADDR+8u+(u16)h[4]*5u+(u16)h[5]*4u+(u16)index*6u);
    b[0]=(u8)x; b[1]=(u8)(x>>8); b[2]=y; b[3]=cooldown;
    b[4]=(u8)lastFed; b[5]=(u8)(lastFed>>8);
    spiWrite(UL_GADGET_DATA_BANK,base,b,6u);
}
void World_HostSetSteel(u16 x,u16 y,u8 makeSolid){
    u16 ti; u8 solid[8],steel[8],bit;
    if(x>=worldW()||y>=worldH()) return;
    ti=tileIndexFor(x,y); bit=(u8)(0x80u>>(x&7u));
    solidReadTile(ti,solid); steelReadTile(ti,steel);
    steel[y&7u]|=bit;
    if(makeSolid) solid[y&7u]|=bit;
    solidWriteTile(ti,solid);
    spiWrite(UL_WORLD_STEEL_BANK,(u16)(UL_WORLD_STEEL_ADDR+ti*8u),steel,8u);
}
void World_HostResetPerf(void){
    hostSolidTileReads=0;
    hostTriggerReads=0;
    hostTriggerOccupancyReads=0;
    hostTriggeredOccurrenceReads=0;
    loadChunk[4]&=(u8)~DESC_TRIGGER_CACHE_MASK;
    loadChunk[5]=0xffu; loadChunk[7]=0;
}
const u8 *World_HostMemory(u8 bank){ return hostSpi[bank&1u]; }
u32 World_HostSolidTileReads(void){ return hostSolidTileReads; }
u32 World_HostTriggerReads(void){ return hostTriggerReads; }
u32 World_HostTriggerOccupancyReads(void){ return hostTriggerOccupancyReads; }
u32 World_HostTriggeredOccurrenceReads(void){ return hostTriggeredOccurrenceReads; }
#endif
