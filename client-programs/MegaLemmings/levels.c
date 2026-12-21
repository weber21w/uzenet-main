#include <string.h>
#include <stddef.h>
#include "levels.h"
#include "megalemmings_config.h"
#include "datafile.h"
#include "progress.h"
#ifndef MEGALEMMINGS_HOST
#include <spiram.h>
#include "game.h"
#endif

static u16 levelCount;
static u16 singleCount;
static u16 linkIndex;
/* Bit 0 is pack readiness; bit 1 records whether the solo selector directory
 * is resident in SPI RAM. Reusing this byte avoids spending another byte of
 * scarce AVR .bss merely for cache validity. */
#define LEVELS_READY_FLAG 0x01u
#define LEVELS_SELECTOR_CACHE_FLAG 0x02u
#define LEVELS_ERROR_SHIFT 4u
#define LEVELS_ERROR_MASK  0xf0u
static u8 ready;
static void levelsFail(u8 error){ ready=(u8)(error<<LEVELS_ERROR_SHIFT); }
#ifdef MEGALEMMINGS_HOST
/* Mirror the physical two-bank split on the host so the entry that straddles
 * Bank 0 -> Bank 1 exercises the same boundary arithmetic in regressions. */
static u8 hostSelectorBank0[UL_SELECTOR_CACHE_BANK0_BYTES];
static u8 hostSelectorBank1[65536u];
static u8 hostReplayCache[UL_REPLAY_CACHE_BYTES];
#endif
static u8 ioPos,ioCount;
static u32 streamRemain;

static u16 rd16(const u8 *p){ return (u16)p[0]|((u16)p[1]<<8); }
static u32 rd32(const u8 *p){ return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24); }
static u8 seekAbs(u32 packOffset){ return DataFile_Seek(packOffset); }
static u8 readExact(void *dst,u16 bytes){
    u8 *p=dst;
    while(bytes){
        u16 room=(u16)(512u-(u16)(DataFile_Position()&511u));
        u8 n=(u8)(bytes>255u?255u:bytes);
        if(n>room) n=(u8)room;
        if(!DataFile_ReadBlock(p,n)) return 0u;
        p+=n;bytes-=n;
    }
    return 1u;
}

u8 Levels_Init(void){
#ifdef MEGALEMMINGS_HOST
    u8 h[MEGALEMMINGS_PACK_HEADER_SIZE];
#else
    /* No render state exists during initialization. Reuse the same workspace
     * subsequently borrowed by the level loader, rather than deep stack RAM. */
    u8 *h=Game_LoadScratch();
#endif
    ready=0; levelCount=singleCount=0; linkIndex=0xffffu; ioPos=ioCount=0; streamRemain=0;
    if(!DataFile_Init() || !DataFile_Seek(0)){ levelsFail(LEVELS_ERROR_DATA_FILE); return 0; }
    if(!readExact(h,MEGALEMMINGS_PACK_HEADER_SIZE)){ levelsFail(LEVELS_ERROR_HEADER_READ); return 0; }
    if(h[0]!=MEGALEMMINGS_PACK_MAGIC0 || h[1]!=MEGALEMMINGS_PACK_MAGIC1 ||
       h[2]!=MEGALEMMINGS_PACK_MAGIC2 || h[3]!=MEGALEMMINGS_PACK_MAGIC3){ levelsFail(LEVELS_ERROR_MAGIC); return 0; }
    if(rd16(&h[4])!=MEGALEMMINGS_PACK_VERSION || rd16(&h[6])!=MEGALEMMINGS_PACK_HEADER_SIZE ||
       rd16(&h[8])!=MEGALEMMINGS_PACK_ENTRY_SIZE){ levelsFail(LEVELS_ERROR_VERSION); return 0; }
    levelCount=rd16(&h[10]);
    if(!levelCount || rd32(&h[12])!=MEGALEMMINGS_PACK_HEADER_SIZE){ levelsFail(LEVELS_ERROR_DIRECTORY); return 0; }
    singleCount=levelCount;
    {
        u8 sid[2];
        u32 pos=(u32)MEGALEMMINGS_PACK_HEADER_SIZE+(u32)(levelCount-1u)*MEGALEMMINGS_PACK_ENTRY_SIZE+106u;
        if(!seekAbs(pos) || !readExact(sid,2u)){
            levelCount=singleCount=0u; linkIndex=0xffffu;
            levelsFail(LEVELS_ERROR_DIRECTORY); return 0;
        }
        if(rd16(sid)==LEVEL_SOURCE_LINK){
            linkIndex=(u16)(levelCount-1u); singleCount=linkIndex;
        }
    }
    ready=LEVELS_READY_FLAG;
    return 1;
}

u8 Levels_Ready(void){ return (u8)((ready&LEVELS_READY_FLAG)!=0u); }
u8 Levels_Error(void){ return (u8)((ready&LEVELS_ERROR_MASK)>>LEVELS_ERROR_SHIFT); }
u16 Levels_Count(void){ return levelCount; }
u16 Levels_SingleCount(void){ return (ready&LEVELS_READY_FLAG)?singleCount:0u; }
u16 Levels_LinkIndex(void){ return (ready&LEVELS_READY_FLAG)?linkIndex:0xffffu; }

static u16 selectorProgressBytes(void){ return (u16)((singleCount+7u)>>3); }
static u32 selectorEntryBytes(void){ return (u32)singleCount*LEVEL_SELECTOR_CACHE_ENTRY_SIZE; }
static u32 selectorCacheBytes(void){ return selectorEntryBytes()+(u32)selectorProgressBytes(); }

static u8 selectorCacheRead(u32 logical,void *dst,u16 bytes){
    u8 *d=(u8 *)dst;
    if(logical+(u32)bytes>selectorCacheBytes()) return 0;
    if(logical<UL_SELECTOR_CACHE_BANK0_BYTES){
        u32 avail=UL_SELECTOR_CACHE_BANK0_BYTES-logical;
        u16 first=(avail<(u32)bytes)?(u16)avail:bytes;
#ifdef MEGALEMMINGS_HOST
        memcpy(d,&hostSelectorBank0[logical],first);
#else
        SpiRamReadInto(UL_SELECTOR_CACHE_BANK0,
            (u16)(UL_SELECTOR_CACHE_ADDR0+(u16)logical),d,first);
#endif
        logical+=(u32)first; d+=first; bytes=(u16)(bytes-first);
    }
    if(bytes){
        u32 off=logical-UL_SELECTOR_CACHE_BANK0_BYTES;
#ifdef MEGALEMMINGS_HOST
        memcpy(d,&hostSelectorBank1[off],bytes);
#else
        SpiRamReadInto(UL_SELECTOR_CACHE_BANK1,
            (u16)(UL_SELECTOR_CACHE_ADDR1+(u16)off),d,bytes);
#endif
    }
    return 1;
}

static u8 selectorCacheWrite(u32 logical,const void *src,u16 bytes){
    const u8 *s=(const u8 *)src;
    if(logical+(u32)bytes>selectorCacheBytes()) return 0;
    if(logical<UL_SELECTOR_CACHE_BANK0_BYTES){
        u32 avail=UL_SELECTOR_CACHE_BANK0_BYTES-logical;
        u16 first=(avail<(u32)bytes)?(u16)avail:bytes;
#ifdef MEGALEMMINGS_HOST
        memcpy(&hostSelectorBank0[logical],s,first);
#else
        SpiRamWriteFrom(UL_SELECTOR_CACHE_BANK0,
            (u16)(UL_SELECTOR_CACHE_ADDR0+(u16)logical),(void *)s,first);
#endif
        logical+=(u32)first; s+=first; bytes=(u16)(bytes-first);
    }
    if(bytes){
        u32 off=logical-UL_SELECTOR_CACHE_BANK0_BYTES;
#ifdef MEGALEMMINGS_HOST
        memcpy(&hostSelectorBank1[off],s,bytes);
#else
        SpiRamWriteFrom(UL_SELECTOR_CACHE_BANK1,
            (u16)(UL_SELECTOR_CACHE_ADDR1+(u16)off),(void *)s,bytes);
#endif
    }
    return 1;
}

u8 Levels_CacheSelector(void *scratch,u8 scratchBytes){
    u32 total,logical=0;
    u16 i;
    u8 *buf=(u8 *)scratch;
    /* SelectorWork is 152 bytes. Reading each 258-byte directory entry as
     * 152+106 bytes reduces the hardware SD path from five partial-sector
     * commands per entry to two while producing the identical compact cache:
     * metadata[112], preview[96], timer/proof[2]. */
    if(!(ready&LEVELS_READY_FLAG) || !buf || scratchBytes<152u) return 0;
    total=selectorEntryBytes();
    if(selectorCacheBytes()>UL_SELECTOR_CACHE_CAPACITY) return 0;
    ready&=(u8)~LEVELS_SELECTOR_CACHE_FLAG;
    if(!seekAbs(MEGALEMMINGS_PACK_HEADER_SIZE)) return 0;
    for(i=0;i<singleCount;i++){
        if(!readExact(buf,152u)) return 0;
        if(!selectorCacheWrite(logical,buf,LEVEL_SELECTOR_META_BYTES)) return 0;
        logical+=LEVEL_SELECTOR_META_BYTES;
        /* bytes 112..143 are stream descriptors; 144..151 begin preview */
        if(!selectorCacheWrite(logical,buf+144u,8u)) return 0;
        logical+=8u;

        if(!readExact(buf,106u)) return 0;
        /* This chunk is entry bytes 152..257: preview[88], palette[16], time[2]. */
        if(!selectorCacheWrite(logical,buf,88u)) return 0;
        logical+=88u;
        if(!selectorCacheWrite(logical,buf+104u,2u)) return 0;
        logical+=2u;
    }
    if(logical!=total) return 0;
    ready|=LEVELS_SELECTOR_CACHE_FLAG;
    return 1;
}

u8 Levels_SelectorCacheReady(void){
    return (u8)((ready&LEVELS_SELECTOR_CACHE_FLAG)!=0u);
}

u8 Levels_CacheCompletionBits(const u8 *sourceBits,u16 *completed){
    u32 base=selectorEntryBytes();
    u16 i,source,done=0u;
    u8 out=0u,bit=1u;
    if(!(ready&LEVELS_SELECTOR_CACHE_FLAG) || !sourceBits) return 0u;
    for(i=0u;i<singleCount;i++){
        if(!Levels_GetSourceIndex(i,&source)) return 0u;
        if(source<MEGALEMMINGS_PROGRESS_MAX_SOURCE &&
           (sourceBits[source>>3]&(u8)(1u<<(source&7u)))){ out|=bit; done++; }
        bit=(u8)(bit<<1);
        if(!bit || i==(u16)(singleCount-1u)){
            if(!selectorCacheWrite(base++,&out,1u)) return 0u;
            out=0u; bit=1u;
        }
    }
    if(completed) *completed=done;
    return 1u;
}

u8 Levels_CachedComplete(u16 index){
    u8 b=0u;
    if(!(ready&LEVELS_SELECTOR_CACHE_FLAG) || index>=singleCount) return 0u;
    if(!selectorCacheRead(selectorEntryBytes()+(u32)(index>>3),&b,1u)) return 0u;
    return (u8)((b&(u8)(1u<<(index&7u)))!=0u);
}

void Levels_InvalidateSelectorCache(void){ ready&=(u8)~LEVELS_SELECTOR_CACHE_FLAG; }

static u8 selectorCachedRead(u16 index,u16 offset,void *dst,u16 bytes){
    u32 base;
    if(index>=singleCount) return 0;
    base=(u32)index*LEVEL_SELECTOR_CACHE_ENTRY_SIZE;
    if((u32)offset+bytes<=LEVEL_SELECTOR_META_BYTES)
        return selectorCacheRead(base+offset,dst,bytes);
    if(offset>=144u && (u32)offset+bytes<=240u)
        return selectorCacheRead(base+LEVEL_SELECTOR_PREVIEW_CACHE_OFFSET+(offset-144u),dst,bytes);
    if(offset>=LEVEL_TIME_OFFSET && (u32)offset+bytes<=MEGALEMMINGS_PACK_ENTRY_SIZE)
        return selectorCacheRead(base+LEVEL_SELECTOR_TIME_CACHE_OFFSET+(offset-LEVEL_TIME_OFFSET),dst,bytes);
    return 0;
}

static u8 selectorRead(u16 index,u16 offset,void *dst,u16 bytes){
    u32 base;
    if(!(ready&LEVELS_READY_FLAG) || !dst || index>=levelCount) return 0;
    if((ready&LEVELS_SELECTOR_CACHE_FLAG) && index<singleCount &&
       selectorCachedRead(index,offset,dst,bytes)) return 1;
    base=(u32)MEGALEMMINGS_PACK_HEADER_SIZE+(u32)index*MEGALEMMINGS_PACK_ENTRY_SIZE+offset;
    return seekAbs(base) && readExact(dst,bytes);
}

u8 Levels_GetMeta(u16 index,LevelMeta *out){
#ifdef MEGALEMMINGS_HOST
    u8 b[34];
#else
    /* Callers transition out of title/selector/old gameplay before refreshing
     * metadata, and rebuild the render/preview union after this read. */
    u8 *b=Game_LoadScratch();
#endif
    u8 cached;
#ifndef __AVR__
    u8 i;
#endif
    u32 base;
    if(!(ready&LEVELS_READY_FLAG) || !out || index>=levelCount) return 0;
    cached=(u8)((ready&LEVELS_SELECTOR_CACHE_FLAG) && index<singleCount);
    base=(u32)MEGALEMMINGS_PACK_HEADER_SIZE+(u32)index*MEGALEMMINGS_PACK_ENTRY_SIZE;
    memset(out,0,sizeof(*out));
    /* Skip the 56 bytes of selector-only title/author text. Keeping those
     * strings out of resident LevelMeta returns 56 bytes of AVR SRAM. The
     * uncached path deliberately preserves the original one-seek sequential
     * 22+34-byte SD read; selector browsing uses the SPI cache instead. */
    if(cached){
        if(!selectorCachedRead(index,56u,b,22u)) return 0;
    }else if(!seekAbs(base+56u) || !readExact(b,22u)) return 0;
    out->width=rd16(&b[0]);
    out->height=b[2];
    out->initial=b[3]; out->required=b[4]; out->releaseTicks=b[5];
    memcpy(out->skills,&b[6],8);
    if(!b[14] || b[14]>63u || !b[15] || b[15]>31u) return 0;
    out->hatchMeta=(u8)((b[14]&0x3fu)|((b[16]&1u)<<6)|((b[16]&2u)?0x80u:0u));
    out->exitMeta=(u8)((b[15]&0x1fu)|((b[16]&4u)?0x20u:0u));
    memcpy(&out->skills[8],&b[17],5);

    if(cached){
        if(!selectorCachedRead(index,78u,b,34u)) return 0;
    }else if(!readExact(b,34u)) return 0;
#ifdef __AVR__
    /* These packed little-endian records have exactly the disk layout. */
    memcpy((u8 *)out+offsetof(LevelMeta,hatches),b,
           sizeof(out->hatches)+sizeof(out->exits));
#else
    for(i=0;i<LEVEL_MAX_HATCHES;i++){
        out->hatches[i].x=rd16(&b[i*4u]);
        out->hatches[i].yLo=b[i*4u+2u];
        out->hatches[i].dir=(s8)b[i*4u+3u];
    }
    for(i=0;i<LEVEL_MAX_EXITS;i++){
        u8 o=(u8)(16u+i*3u);
        out->exits[i].x=rd16(&b[o]);
        out->exits[i].yLo=b[o+2u];
    }
#endif
    out->sourceIndex=rd16(&b[28]);
    out->skills[13]=b[30];
    out->gadgetYHigh=rd16(&b[31]);
    out->height|=(u16)b[33]<<8;
    if(!out->width || !out->height || out->width>UL_WORLD_MAX_WIDTH || out->height>UL_WORLD_MAX_HEIGHT) return 0;
    return 1;
}

u8 Levels_GetText(u16 index,char *title,char *author){
    u32 base;
    u8 cached;
    if(!(ready&LEVELS_READY_FLAG) || !title || !author || index>=levelCount) return 0;
    cached=(u8)((ready&LEVELS_SELECTOR_CACHE_FLAG) && index<singleCount);
    if(cached){
        if(!selectorCachedRead(index,0u,title,40u) ||
           !selectorCachedRead(index,40u,author,16u)) return 0;
    }else{
        base=(u32)MEGALEMMINGS_PACK_HEADER_SIZE+(u32)index*MEGALEMMINGS_PACK_ENTRY_SIZE;
        if(!seekAbs(base) || !readExact(title,40u) || !readExact(author,16u)) return 0;
    }
    title[39]=0; author[15]=0;
    return 1;
}

u8 Levels_GetSourceIndex(u16 index,u16 *sourceIndex){
    u8 b[2];
    if(!sourceIndex || !selectorRead(index,106u,b,2u)) return 0u;
    *sourceIndex=rd16(b);
    return 1u;
}

/* Pass 39 stores the selector thumbnail directly in each level-directory
 * entry. Changing selection therefore performs one 96-byte read instead of
 * seeking to and decompressing the complete 60,800-byte resident visual
 * stream merely to sample 48x16 pixels. The bitmap format is deliberately the
 * same 1bpp format the selector already used, so this adds no AVR SRAM. */
u8 Levels_BuildPreview(u16 index,const LevelMeta *meta,u8 *dst){
    (void)meta;
    if(!(ready&LEVELS_READY_FLAG) || !dst || index>=levelCount) return 0;
    return selectorRead(index,144u,dst,LEVEL_PREVIEW_BYTES);
}

u8 Levels_GetPalette(u16 index,u8 *dst){
    if(!(ready&LEVELS_READY_FLAG) || !dst || index>=levelCount) return 0;
    return selectorRead(index,LEVEL_PALETTE_OFFSET,dst,LEVEL_PALETTE_BYTES);
}

u8 Levels_GetTimeLimit(u16 index,u16 *seconds){
    u8 b[2];
    if(!seconds || !selectorRead(index,LEVEL_TIME_OFFSET,b,2u)) return 0;
    *seconds=(u16)(rd16(b)&LEVEL_TIME_MASK);
    return 1;
}

u8 Levels_HasSolution(u16 index){
    u8 b[2];
    if(index>=singleCount || !selectorRead(index,LEVEL_TIME_OFFSET,b,2u)) return 0;
    return (u8)((rd16(b)&LEVEL_SOLUTION_FLAG)!=0u);
}

u8 __attribute__((noinline)) Levels_LoadSolution(u16 index){
    u8 p4[4],h[16],d[4];
    u32 off,dataoff,rel;
    u16 len;
    if(index>=singleCount || !Levels_HasSolution(index)) return 0;
    /* UZLP header bytes 20..23 point at the appended UZRS directory. */
    if(!seekAbs(20u) || !readExact(p4,4u)) return 0;
    off=rd32(p4);
    if(!off || !seekAbs(off) || !readExact(h,16u)) return 0;
    if(h[0]!='U'||h[1]!='Z'||h[2]!='R'||h[3]!='S'||h[4]!=1u||h[5]!=16u||
       h[6]!=MEGALEMMINGS_REPLAY_EVENT_SIZE||rd16(h+8)!=singleCount||rd16(h+10)!=4u) return 0;
    dataoff=rd32(h+12);
    if(!seekAbs(off+16u+(u32)index*4u) || !readExact(d,4u)) return 0;
    rel=rd16(d); len=rd16(d+2);
    if(!len || len>UL_REPLAY_CACHE_BYTES || (len%MEGALEMMINGS_REPLAY_EVENT_SIZE)!=0u) return 0;
    if(!seekAbs(off+dataoff+rel)) return 0;
#ifdef MEGALEMMINGS_HOST
    if(!readExact(hostReplayCache,len)) return 0;
#else
    { u16 done=0;
      while(done<len){
          u16 want=(u16)(len-done);
          if(want>DATAFILE_SCRATCH_BYTES) want=DATAFILE_SCRATCH_BYTES;
          if(!readExact(DataFile_Scratch(),want)) return 0;
          SpiRamWriteFrom(UL_REPLAY_CACHE_BANK,(u16)(UL_REPLAY_CACHE_ADDR+done),DataFile_Scratch(),want);
          done=(u16)(done+want);
      }
    }
#endif
    /* Level streaming is complete before this call; reuse its existing u32
     * byte count as replay-cache length instead of spending another AVR byte. */
    streamRemain=len;
    ioPos=ioCount=0;
    return 1;
}

u8 Levels_ReadSolutionEvent(u8 eventIndex,u8 *event4){
    u16 off=(u16)eventIndex*MEGALEMMINGS_REPLAY_EVENT_SIZE;
    if(!event4 || (u32)off+MEGALEMMINGS_REPLAY_EVENT_SIZE>streamRemain) return 0;
#ifdef MEGALEMMINGS_HOST
    memcpy(event4,hostReplayCache+off,MEGALEMMINGS_REPLAY_EVENT_SIZE);
#else
    SpiRamReadInto(UL_REPLAY_CACHE_BANK,(u16)(UL_REPLAY_CACHE_ADDR+off),event4,MEGALEMMINGS_REPLAY_EVENT_SIZE);
#endif
    return 1;
}

static u8 streamInfo(u16 level,u8 stream,u32 *off,u32 *len){
    u8 raw[8];
    u32 ent;
    if(!(ready&LEVELS_READY_FLAG) || level>=levelCount || stream>=LEVEL_STREAM_COUNT) return 0;
    ent=(u32)MEGALEMMINGS_PACK_HEADER_SIZE+(u32)level*MEGALEMMINGS_PACK_ENTRY_SIZE+112u+(u32)stream*8u;
    if(!seekAbs(ent) || !readExact(raw,sizeof(raw))) return 0;
    *off=rd32(raw); *len=rd32(raw+4);
    return 1;
}

u8 Levels_BeginStreamOffset(u16 level,u8 stream,u32 relativeOffset,u32 *remaining){
    u32 off,len;
    if(!streamInfo(level,stream,&off,&len) || relativeOffset>len) return 0;
    if(!seekAbs(off+relativeOffset)) return 0;
    ioPos=ioCount=0; streamRemain=len-relativeOffset;
    if(remaining) *remaining=streamRemain;
    return 1;
}

u8 Levels_BeginStream(u16 level,u8 stream,u32 *packedLength){
    return Levels_BeginStreamOffset(level,stream,0,packedLength);
}

u8 Levels_GetStreamTable(u16 level,u8 *table){
    u32 ent;
    if(!(ready&LEVELS_READY_FLAG) || !table || level>=levelCount) return 0;
    ent=(u32)MEGALEMMINGS_PACK_HEADER_SIZE+(u32)level*MEGALEMMINGS_PACK_ENTRY_SIZE+112u;
    return (u8)(seekAbs(ent) && readExact(table,LEVEL_STREAM_TABLE_BYTES));
}

u8 Levels_BeginStreamTable(const u8 *table,u8 stream,u32 *packedLength){
    const u8 *raw;
    u32 off,len;
    if(!table || stream>=LEVEL_STREAM_COUNT) return 0;
    raw=table+(u8)(stream*8u);
    off=rd32(raw); len=rd32(raw+4u);
    if(!len || !seekAbs(off)) return 0;
    ioPos=ioCount=0; streamRemain=len;
    if(packedLength) *packedLength=len;
    return 1;
}

u8 Levels_StreamRead(u8 *dst,u8 maxBytes,u8 *got){
    u16 want;
    if(got) *got=0;
    if(!dst || !maxBytes || !streamRemain) return 0;
    want=(streamRemain>(u32)maxBytes)?(u16)maxBytes:(u16)streamRemain;
    /* One refill should require at most one CMD17. Avoid crossing an SD-sector
     * boundary here; the next refill will pick up at the following sector. */
    {
        u16 room=(u16)(512u-(u16)(DataFile_Position()&511u));
        if(want>room) want=room;
    }
    if(!DataFile_ReadBlock(dst,(u8)want)) return 0;
    streamRemain-=want;
    if(got) *got=(u8)want;
    return 1;
}

u32 Levels_StreamRemaining(void){ return streamRemain; }

u8 Levels_StreamByte(u8 *out){
    if(!out || !streamRemain) return 0;
    if(ioPos>=ioCount){
        u16 want=(streamRemain>DATAFILE_SCRATCH_BYTES)?DATAFILE_SCRATCH_BYTES:(u16)streamRemain;
        u16 got=0;
        if(!DataFile_Read(DataFile_Scratch(),want,&got)) return 0;
        ioCount=(u8)got; ioPos=0;
        if(!ioCount) return 0;
    }
    *out=DataFile_Scratch()[ioPos++]; streamRemain--; return 1;
}
