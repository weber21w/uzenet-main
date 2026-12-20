#include "spi_terrain.h"
#include "terrain.h"
#include "spi_layout.h"
#ifdef MM_SIM_CAMPAIGN
#include "campaign_rules.h"
#endif
#include <string.h>
#ifdef MM_BACKGROUND_TILES
#include "background_tile_assets.h"
typedef char MmPracticeCellsAfterTileMap[MM_BACKGROUND_TILE_MAP_BASE+MM_BACKGROUND_TILE_MAP_BYTES==0x7800?1:-1];
typedef char MmPracticeCellsBeforeAudio[0x7800u+75u*105u<=MM_AUDIO_AUX_BASE?1:-1];
#endif
#define COPY MM_TERRAIN_COPY_BASE
#ifndef MM_BACKGROUND_TILES
#define CELLS 0x5000UL
#endif
#ifdef MM_TERRAIN_TYPED
#define TERRAIN_MAGIC "MHT2"
#define ROW_BYTES 10
#else
#define TERRAIN_MAGIC "MHT1"
#define ROW_BYTES 8
#endif
static uint16_t world,shape_at;
static uint8_t shape_count;
#if defined(MM_CAMPAIGN_LOCAL) && !defined(MM_CAMPAIGN_NET)
#define TERRAIN_CACHE 8
#else
#define TERRAIN_CACHE 4
#endif
#if defined(MM_WORLD_SHARED_WORK) && defined(MM_CAMPAIGN_NET)
#define TERRAIN_ROW_CACHE 4
#else
#if defined(MM_CAMPAIGN_LOCAL) && DIRECT_COURSE == 2
/* Keep recovery's nested terrain lookup above the64-byte stack reserve. */
#define TERRAIN_ROW_CACHE 8
#else
#define TERRAIN_ROW_CACHE TERRAIN_CACHE
#endif
#endif
static uint16_t cell_tag[TERRAIN_CACHE],row_tag[TERRAIN_ROW_CACHE];
static int16_t cell_base[TERRAIN_CACHE];
static uint8_t cell_shape[TERRAIN_CACHE];
#ifdef MM_SIM_CAMPAIGN
static uint8_t cell_checkpoint[TERRAIN_CACHE];
static uint16_t checkpoint_at;
static uint8_t checkpoint_count,checkpoint_course,checkpoint_initial[2];
#ifdef MM_BACKGROUND_TILES
/* Practice's new immutable tile map owns5000..77ff. The complete terrain
   source is copied to1c000 before expansion, so7800..96c2 may then replace
   its retired bank-zero source. All other courses keep their original cells. */
static __attribute__((noinline,noclone)) uint16_t cells_base(void){return checkpoint_course?0x5000u:0x7800u;}
#define CELLS cells_base()
#endif
static uint16_t physics_force_at,physics_raw_at;
static uint8_t physics_phases;
#define CELL_READ_BYTES 3
#else
#define CELL_READ_BYTES 2
#endif
#ifndef MM_CAMPAIGN_LOCAL
static uint8_t cell_next,row_next;
#endif
static int8_t row_data[TERRAIN_ROW_CACHE][ROW_BYTES];
volatile uint8_t mm_terrain_status=MM_TERRAIN_SOURCE;
static uint16_t word(const uint8_t *b){return b[0]|(uint16_t)b[1]<<8;}
static uint8_t fail(uint8_t status){mm_terrain_status=status;return status;}
/* The relocated source is bounded to 8 KiB before these reads. Keep its
   checked file offsets narrow instead of repeatedly adding 32-bit pointers. */
static __attribute__((unused)) uint8_t copy_read(uint16_t at,uint8_t *data,uint8_t bytes){
#ifdef MM_TERRAIN_READY
    return MmTerrainCachedRead(1,0xc000u+at,data,bytes);
#else
    return MmTerrainRead(0x10000UL+(uint16_t)(0xc000U+at),data,bytes);
#endif
}
#ifdef MM_SIM_CAMPAIGN
static uint8_t force_alias(uint8_t type){return type==14 || type==15 || (type>=23 && type<=25);}
#endif
#ifndef MM_TERRAIN_READY
#ifdef MM_SIM_CAMPAIGN
/* MHT4 runs retain an ID until a flagged run changes it. Expanded rows are a
   fixed 35-cell diagonal strip; padding cells are explicit voids. Work remains
   within the loader's existing 128-byte borrowed buffer. */
static uint8_t checkpoint_row(uint8_t row,uint8_t side,uint16_t at,uint16_t end,
                              uint16_t runs,uint16_t base,uint8_t bases,uint8_t shapes,uint8_t *work){
    memset(work,0,105);
    for(uint8_t i=2;i<105;i+=3)work[i]=255;
    uint8_t column=0,checkpoint=255;
    while(at<end){
        if(end-at<3)return fail(MM_TERRAIN_FORMAT);
        uint8_t bytes=end-at<4?3:4;
        if(!copy_read(runs+at,work+112,bytes))return fail(MM_TERRAIN_IO);
        uint8_t flags=work[112],n=flags&127,b=work[113],s=work[114];
        if(!n)n=128;
        at+=3;
        if(flags&128){
            if(bytes!=4)return fail(MM_TERRAIN_FORMAT);
            checkpoint=work[115];++at;
            if(checkpoint!=255 && checkpoint>=checkpoint_count)return fail(MM_TERRAIN_FORMAT);
        }
        if(n>side-column || (bases && b>=bases) || s>shapes)return fail(MM_TERRAIN_FORMAT);
        int16_t value=(int16_t)b-32;
        if(bases){
            if(!copy_read(base+(uint16_t)b*2,work+116,2))return fail(MM_TERRAIN_IO);
            value=(int16_t)word(work+116);
        }
        if(value< -256 || value>767)return fail(MM_TERRAIN_FORMAT);
        uint16_t descriptor=(uint16_t)(value+256)|((uint16_t)s<<10);
        while(n--){
            int16_t slot=(int16_t)column-row+17;
            if(slot>=0 && slot<35){
                uint8_t out=slot*3;
                work[out]=descriptor;work[out+1]=descriptor>>8;work[out+2]=checkpoint;
            }
            ++column;
        }
    }
    if(column!=side)return fail(MM_TERRAIN_FORMAT);
    if(!MmTerrainWrite(CELLS+(uint16_t)row*105,work,105))return fail(MM_TERRAIN_IO);
    return MM_TERRAIN_OK;
}
#endif
/* This decoder runs behind the unpublished loading barrier. A separate
   frame keeps its row/header temporaries out of the campaign loader. */
#ifdef __AVR__
__attribute__((noinline,noclone))
#endif
uint8_t MmTerrainPrepare(const MmAssetRange *source,uint8_t *work){
    world=0;mm_terrain_status=MM_TERRAIN_SOURCE;
#ifdef MM_SIM_CAMPAIGN
    physics_force_at=0;
    physics_phases=0;
#endif
    memset(cell_tag,255,sizeof cell_tag);memset(row_tag,255,sizeof row_tag);
#ifndef MM_CAMPAIGN_LOCAL
    cell_next=row_next=0;
#endif
    if(source->target<0x8000UL || source->target>0xb000UL || source->bytes<28 ||
       source->bytes>8192 || source->bytes>0xb000UL-source->target)return MM_TERRAIN_SOURCE;
    /* The range above is wholly in bank zero and at most 8 KiB. Keep the
       validated bounds narrow throughout decoding instead of widening every
       offset comparison and source read back to the archive's 32-bit type. */
    const uint16_t source_bytes=source->bytes,source_target=source->target;
    for(uint16_t at=0;at<source_bytes;){
        uint8_t n=source_bytes-at<64?source_bytes-at:64;
        if(!MmTerrainRead((uint16_t)(source_target+at),work,n) || !MmTerrainWrite(COPY+at,work,n))return fail(MM_TERRAIN_IO);
        at+=n;
    }
    if(!copy_read(0,work,28))return fail(MM_TERRAIN_IO);
    uint16_t size=word(work+4),rows=word(work+6),shapes=word(work+8),bases=word(work+10);
    /* All wire offsets fit the checked <=8192-byte copy. Reject their high
       words before decoding the bounded low words; never truncate malformed
       32-bit offsets into an apparently valid header. */
    if(word(work+14) || word(work+18) || word(work+22) || word(work+26))return fail(MM_TERRAIN_FORMAT);
    uint16_t offsets=word(work+12),runs=word(work+16),base=word(work+20),shape=word(work+24);
#ifdef MM_SIM_CAMPAIGN
    /* Immediate words avoid copying a five-byte magic string into AVR SRAM;
       crossing .bss alignment here otherwise costs another 32 bytes. */
    uint8_t magic_bad=word(work)!=0x484d || word(work+2)!=0x3454;
    if(magic_bad || !size || size>1024 || (size&7) || rows!=size/8+1 ||
#else
    if(memcmp(work,TERRAIN_MAGIC,4) || !size || size>1024 || (size&7) || rows!=size/8+1 ||
#endif
       !shapes || shapes>63 || bases>255 || offsets!=28 || runs!=28U+rows*2 ||
       base<runs || base>source_bytes || shape>source_bytes || shape!=base+bases*2U ||
#ifdef MM_SIM_CAMPAIGN
       shape+shapes*(8U*ROW_BYTES)+4>source_bytes)return fail(MM_TERRAIN_FORMAT);
#else
       shape+shapes*(8U*ROW_BYTES)!=source_bytes)return fail(MM_TERRAIN_FORMAT);
#endif
#ifdef MM_SIM_CAMPAIGN
    uint16_t shape_end=shape+shapes*(8U*ROW_BYTES);
    if(!copy_read(shape_end,work,4))return fail(MM_TERRAIN_IO);
    checkpoint_course=work[0];checkpoint_count=work[1];
#ifdef MM_BACKGROUND_TILES
    /* rows==size/8+1 and size<=1024 were proved above, so the checked row
       count is narrow. Practice's75 cell rows must fit its retired source. */
    if(!checkpoint_course && (uint8_t)rows!=76)return fail(MM_TERRAIN_FORMAT);
#endif
    checkpoint_initial[0]=work[2];checkpoint_initial[1]=work[3];
    if(checkpoint_course>=MM_COURSE_COUNT || !checkpoint_count || checkpoint_count>128 ||
       checkpoint_initial[0]>=checkpoint_count || checkpoint_initial[1]>=checkpoint_count ||
       shape_end+4+(uint16_t)checkpoint_count*3!=source_bytes)return fail(MM_TERRAIN_FORMAT);
    checkpoint_at=shape_end+4;
    for(uint8_t i=0;i<checkpoint_count;++i){
        if(!copy_read(checkpoint_at+(uint16_t)i*3,work,3))return fail(MM_TERRAIN_IO);
        if(work[0]>=size/8 || work[1]>=size/8 || work[2]>=checkpoint_count)return fail(MM_TERRAIN_FORMAT);
    }
#endif
    for(uint8_t row=0;row<size/8;++row){
        if(!copy_read(28+(uint16_t)row*2,work,4))return fail(MM_TERRAIN_IO);
        uint16_t at=word(work),end=word(work+2);
        if((!row && at) || at>end || end>base-runs ||
#ifndef MM_SIM_CAMPAIGN
           (end-at)%3 ||
#endif
           (row==size/8-1 && end!=base-runs))return fail(MM_TERRAIN_FORMAT);
#ifdef MM_SIM_CAMPAIGN
        if(checkpoint_row(row,size/8,at,end,runs,base,bases,shapes,work))return mm_terrain_status;
#else
        uint16_t first=0,limit=0;
        uint8_t column=0;
        for(;at<end;at+=3){
            if(at>=limit){
                uint8_t n=end-at<63?end-at:63;first=at;limit=at+n;
                if(!copy_read(runs+at,work,n))return fail(MM_TERRAIN_IO);
            }
            const uint8_t *record=work+at-first;
            uint8_t n=record[0],b=record[1],s=record[2];
            if(!n || n>size/8-column || (bases && b>=bases) || s>shapes)return fail(MM_TERRAIN_FORMAT);
            int16_t value=(int16_t)b-32;
            if(bases){
                uint8_t encoded[2];
                if(!copy_read(base+(uint16_t)b*2,encoded,2))return fail(MM_TERRAIN_IO);
                value=(int16_t)word(encoded);
            }
            if(value< -256 || value>767)return fail(MM_TERRAIN_FORMAT);
            uint16_t descriptor=(uint16_t)(value+256)|((uint16_t)s<<10);
            while(n--){
                uint8_t out=(column&31)*2;work[64+out]=descriptor;work[65+out]=descriptor>>8;++column;
                if(!(column&31) && !MmTerrainWrite(CELLS+(uint16_t)row*256+(column-32)*2,work+64,64))return fail(MM_TERRAIN_IO);
            }
        }
        if(column!=size/8)return fail(MM_TERRAIN_FORMAT);
        if((column&31) && !MmTerrainWrite(CELLS+(uint16_t)row*256+(column&~31)*2,work+64,(column&31)*2))return fail(MM_TERRAIN_IO);
#endif
    }
#ifdef MM_TERRAIN_TYPED
    /* Validate types and undefined masks before any typed surface can publish. */
    for(uint16_t at=shape;at<
#ifdef MM_SIM_CAMPAIGN
        shape_end
#else
        source_bytes
#endif
        ;at+=ROW_BYTES){
        if(!copy_read(at,work,ROW_BYTES))return fail(MM_TERRAIN_IO);
        if(work[8]&128)return fail(MM_TERRAIN_FORMAT);
        for(uint8_t x=0,mask=work[9];mask;++x,mask>>=1)if((mask&1) && work[x]!=127)return fail(MM_TERRAIN_FORMAT);
    }
#endif
    world=size;shape_at=shape;shape_count=shapes;
    return fail(MM_TERRAIN_OK);
}
#ifdef MM_SIM_CAMPAIGN
uint8_t MmTerrainPhysicsPrepare(const MmAssetRange *source,uint8_t *work){
    physics_force_at=0;
    if(mm_terrain_status)return mm_terrain_status;
    if(!world)return fail(MM_TERRAIN_SOURCE);
    uint16_t grip_bytes=((world/8)*35+7)/8;
    if(source->target!=0x1e800UL || source->bytes>6144 || source->bytes<12)
        return fail(MM_TERRAIN_FORMAT);
    const uint16_t source_bytes=source->bytes;
    if(!MmTerrainRead(0x1e800UL,work,12))return fail(MM_TERRAIN_IO);
    if(word(work)!=0x4d4d || word(work+2)!=0x3450 || work[4]!=checkpoint_course ||
       work[5]!=world/8 || work[6]!=shape_count)return fail(MM_TERRAIN_FORMAT);
    uint8_t phases=work[7];uint16_t bases=word(work+8),points=word(work+10);
    uint16_t phase_at=12U+grip_bytes+(uint16_t)shape_count*32;
    uint16_t base_at=phase_at+(uint16_t)phases*4U;
    if(bases>1228 || points>1536)return fail(MM_TERRAIN_FORMAT);
    uint16_t raw_at=base_at+bases*5U+points*4U;
    if(source_bytes!=raw_at+(uint16_t)shape_count*32)return fail(MM_TERRAIN_FORMAT);
    uint16_t at=0xe80cU+grip_bytes;
    /* A corrected base may only belong to a wholly void shape. Keep this
       loader-only shape bitset in the existing borrowed work buffer. */
    memset(work+112,0,8);
    /* Effective types must agree with the decoded shape, including void and
       undefined pixels. Reject incompatible metadata even with a valid CRC. */
    for(uint16_t row=0;row<(uint16_t)shape_count*8;++row){
        if(!MmTerrainRead(0x10000UL+(uint16_t)(0xc000U+shape_at+row*ROW_BYTES),work,ROW_BYTES) ||
           !MmTerrainRead(0x10000UL+(uint16_t)(at+row*4U),work+ROW_BYTES,4) ||
           !MmTerrainRead(0x10000UL+(uint16_t)(0xe800U+raw_at+row*4U),work+14,4))return fail(MM_TERRAIN_IO);
        for(uint8_t x=0;x<8;++x){
            if(work[x]!=127)work[112+(row/8)/8]|=1<<((row/8)&7);
            uint8_t raw=(work[14+x/2]>>(x&1?4:0))&15;
            if((work[x]!=127 || (work[9]&(1<<x)))?raw!=0:raw>8)return fail(MM_TERRAIN_FORMAT);
            uint8_t value=(work[ROW_BYTES+x/2]>>(x&1?4:0))&15;
            uint8_t alias=force_alias(work[8]) && work[x]!=127 && !(work[9]&(1<<x));
            if(alias?value>=14:value!=15)return fail(MM_TERRAIN_FORMAT);
        }
    }
    uint16_t count=(world/8)*35,run_at=base_at;
    for(uint8_t mode=0;mode<2;++mode){
        uint16_t end=0,runs=mode?points:bases;uint8_t bytes=mode?4:5;
        while(runs--){
            if(!MmTerrainRead(0x10000UL+(uint16_t)(0xe800U+run_at),work,bytes))return fail(MM_TERRAIN_IO);
            run_at+=bytes;
            uint16_t cell=word(work);uint8_t n=work[2];int16_t value=mode?work[3]:(int16_t)word(work+3);
            if(cell<end || cell>=count || !n || n>count-cell ||
               (mode?value>=checkpoint_count:(value< -256 || value>767)))return fail(MM_TERRAIN_FORMAT);
            end=cell+n;
            while(n--){
                uint16_t address=CELLS+cell*3U;++cell;
                if(!MmTerrainRead(address,work,3))return fail(MM_TERRAIN_IO);
                uint16_t descriptor=word(work);uint8_t shape=descriptor>>10;
                if(!shape || shape>shape_count || (work[112+(shape-1)/8]&(1<<((shape-1)&7))))return fail(MM_TERRAIN_FORMAT);
                if(mode){
                    if(work[2]!=255)return fail(MM_TERRAIN_FORMAT);
                    work[2]=value;address+=2;
                    if(!MmTerrainWrite(address,work+2,1))return fail(MM_TERRAIN_IO);
                }else{
                    descriptor=(descriptor&0xfc00)|(uint16_t)(value+256);
                    work[0]=descriptor;work[1]=descriptor>>8;
                    if(!MmTerrainWrite(address,work,2))return fail(MM_TERRAIN_IO);
                }
            }
        }
    }
    if(phases){
        memset(work,255,64);
        for(uint16_t offset=0;offset<count;offset+=64)
            if(!MmTerrainWrite(0x9800UL+offset,work,count-offset<64?count-offset:64))return fail(MM_TERRAIN_IO);
        uint16_t end=0;
        for(uint8_t i=0;i<phases;++i){
            if(!MmTerrainRead(0x10000UL+(uint16_t)(0xe800U+phase_at+(uint16_t)i*4),work,4))return fail(MM_TERRAIN_IO);
            uint16_t cell=word(work);uint8_t n=work[2],id=work[3];
            if(cell<end || cell>=count || !n || n>count-cell ||
               (id<21?checkpoint_course!=5:(id<64 || id>=100 || checkpoint_course!=3)))return fail(MM_TERRAIN_FORMAT);
            end=cell+n;
            memset(work,id,64);
            while(n){uint8_t take=n>64?64:n;if(!MmTerrainWrite(0x9800UL+cell,work,take))return fail(MM_TERRAIN_IO);cell+=take;n-=take;}
        }
    }
    memset(cell_tag,255,sizeof cell_tag);
    physics_raw_at=0xe800U+raw_at;
    physics_phases=phases;physics_force_at=at;return MM_TERRAIN_OK;
}
#endif /* MM_SIM_CAMPAIGN: legacy physics preparation */
#else
#include "terrain_ready.inc"
#endif /* MM_TERRAIN_READY */
#ifdef MM_SIM_CAMPAIGN
uint8_t SurfaceDynamicCell(int16_t u,int16_t v){
    if(mm_terrain_status || !physics_force_at || !physics_phases || u<0 || v<0 || u>=world || v>=world || u-v< -136 || u-v>135)return 255;
    uint8_t phase;uint16_t cell=(uint16_t)(v>>3)*35+(u>>3)-(v>>3)+17;
    if(!MmTerrainCachedRead(0,0x9800U+cell,&phase,1)){fail(MM_TERRAIN_IO);return 255;}
    if(phase!=255 && (phase<21?checkpoint_course!=5:(phase<64 || phase>=100 || checkpoint_course!=3))){fail(MM_TERRAIN_FORMAT);return 255;}
    return phase;
}
uint8_t SurfacePhase(int16_t u,int16_t v){uint8_t id=SurfaceDynamicCell(u,v);return id<21?id:255;}
int16_t SurfacePlayerContact(int16_t u,int16_t v,uint8_t *type,uint8_t *checkpoint,
                              uint8_t *grip,uint8_t *force){
    if(type)*type=255;
    if(checkpoint)*checkpoint=255;
    if(grip)*grip=0;
    if(force)*force=255;
    if(mm_terrain_status)return SURFACE_VOID;
    if(!physics_force_at){fail(MM_TERRAIN_SOURCE);return SURFACE_VOID;}
    uint8_t raw,point;
    int16_t depth=SurfaceContact(u,v,&raw,&point);
    if(mm_terrain_status)return SURFACE_VOID;
    if(raw==255)return SURFACE_VOID;
    uint16_t cell=(uint16_t)(v>>3)*35+(u>>3)-(v>>3)+17;
    uint8_t bits,effective=raw;
    if(!MmTerrainCachedRead(1,0xe80cU+cell/8,&bits,1)){fail(MM_TERRAIN_IO);return SURFACE_VOID;}
    uint8_t native_grip=(bits>>(cell&7))&1;
    if((raw&128) || force_alias(raw)){
        /* Reuse the validated descriptor from the existing cell cache. */
        uint16_t tag=((uint16_t)v>>3)*128+((uint16_t)u>>3);
#ifdef MM_CAMPAIGN_LOCAL
        uint8_t slot=((uint8_t)tag*5+(uint8_t)(tag>>7)*11)&(TERRAIN_CACHE-1);
#else
        uint8_t slot=0;while(slot<TERRAIN_CACHE && cell_tag[slot]!=tag)++slot;
        if(slot==TERRAIN_CACHE){fail(MM_TERRAIN_FORMAT);return SURFACE_VOID;}
#endif
        uint8_t shape=cell_shape[slot];
        if(!shape || shape>shape_count){fail(MM_TERRAIN_FORMAT);return SURFACE_VOID;}
        uint16_t offset=(uint16_t)(shape-1)*32+(v&7)*4+((u&7)>>1);
        if(!MmTerrainCachedRead(1,(raw&128?physics_raw_at:physics_force_at)+offset,&bits,1)){fail(MM_TERRAIN_IO);return SURFACE_VOID;}
        bits=(bits>>(u&1?4:0))&15;
        if(raw&128){
            if(bits>8){fail(MM_TERRAIN_FORMAT);return SURFACE_VOID;}
            depth=cell_base[slot]+bits-16;point=cell_checkpoint[slot];effective=255;
        }else{
            effective=bits;
            if(effective>=14){fail(MM_TERRAIN_FORMAT);return SURFACE_VOID;}
        }
    }
    if(type)*type=raw;
    if(checkpoint)*checkpoint=point;
    if(grip)*grip=native_grip;
    if(force)*force=effective;
    return depth;
}
int16_t SurfacePhysicsContact(int16_t u,int16_t v,uint8_t *type,uint8_t *checkpoint,
                              uint8_t *grip,uint8_t *force){
    uint8_t raw;int16_t depth=SurfacePlayerContact(u,v,&raw,checkpoint,grip,force);
    if(type)*type=raw;
    if(raw&128){
        if(checkpoint)*checkpoint=255;
        if(grip)*grip=0;
        if(force)*force=255;
        return SURFACE_VOID;
    }
    return depth;
}
uint8_t MmCheckpointRead(uint8_t course,uint8_t checkpoint,MmCheckpoint *point){
    if(!point || mm_terrain_status || course!=checkpoint_course || checkpoint>=checkpoint_count)return 0;
    MmCheckpoint next;
    if(!MmTerrainCachedRead(1,0xc000+checkpoint_at+(uint16_t)checkpoint*3,(uint8_t *)&next,sizeof next)){
        fail(MM_TERRAIN_IO);return 0;
    }
    if(next.u>=world/8 || next.v>=world/8 || next.fallback>=checkpoint_count){fail(MM_TERRAIN_FORMAT);return 0;}
    *point=next;return 1;
}
uint8_t MmCheckpointInitial(uint8_t course,uint8_t seat){
    return !mm_terrain_status && course==checkpoint_course && seat<2?checkpoint_initial[seat]:255;
}
#endif
#ifdef __AVR__
#ifdef MM_SIM_CAMPAIGN
__attribute__((optimize("Os")))
#else
__attribute__((optimize("O3")))
#endif
#endif
#ifdef MM_TERRAIN_TYPED
#ifdef MM_SIM_CAMPAIGN
int16_t SurfaceContact(int16_t u,int16_t v,uint8_t *type,uint8_t *checkpoint){
    if(checkpoint)*checkpoint=255;
#else
int16_t SurfaceQuery(int16_t u,int16_t v,uint8_t *type){
#endif
    if(type)*type=255;
#else
int16_t SurfaceDepth(int16_t u,int16_t v){
#endif
    if(mm_terrain_status || !world || u<0 || v<0 || u>=world || v>=world || u-v< -136 || u-v>135)return SURFACE_VOID;
    uint16_t tag=((uint16_t)v>>3)*128+((uint16_t)u>>3);
#ifdef MM_CAMPAIGN_LOCAL
    uint8_t slot=((uint8_t)tag*5+(uint8_t)(tag>>7)*11)&(TERRAIN_CACHE-1);
    if(cell_tag[slot]!=tag){
        uint8_t pair[CELL_READ_BYTES];
#else
    uint8_t slot=0;while(slot<TERRAIN_CACHE && cell_tag[slot]!=tag)++slot;
    if(slot==TERRAIN_CACHE){
        uint8_t pair[CELL_READ_BYTES];slot=cell_next;cell_next=(slot+1)&(TERRAIN_CACHE-1);
#endif
#ifdef MM_SIM_CAMPAIGN
        uint16_t address=CELLS+((uint16_t)(v>>3)*35+(u>>3)-(v>>3)+17)*3;
#else
        uint16_t address=0x5000U+tag*2U;
#endif
        if(!MmTerrainCachedRead(0,address,pair,CELL_READ_BYTES)){fail(MM_TERRAIN_IO);return SURFACE_VOID;}
        uint16_t descriptor=word(pair);uint8_t shape=descriptor>>10;
        if(shape>shape_count){fail(MM_TERRAIN_FORMAT);return SURFACE_VOID;}
        cell_base[slot]=(int16_t)(descriptor&1023)-256;cell_shape[slot]=shape;cell_tag[slot]=tag;
#ifdef MM_SIM_CAMPAIGN
        cell_checkpoint[slot]=pair[2];
        if(cell_checkpoint[slot]!=255 && cell_checkpoint[slot]>=checkpoint_count){fail(MM_TERRAIN_FORMAT);return SURFACE_VOID;}
#endif
    }
    uint8_t shape=cell_shape[slot];if(!shape)return SURFACE_VOID;
    tag=(uint16_t)(shape-1)*8+(v&7);
#ifdef MM_CAMPAIGN_LOCAL
    uint8_t row=(tag^(tag>>5))&(TERRAIN_ROW_CACHE-1);
    if(row_tag[row]!=tag){
#else
    uint8_t row=0;while(row<TERRAIN_ROW_CACHE && row_tag[row]!=tag)++row;
    if(row==TERRAIN_ROW_CACHE){
        row=row_next;row_next=(row+1)&(TERRAIN_ROW_CACHE-1);
#endif
        if(!MmTerrainCachedRead(1,(uint16_t)(0xc000U+shape_at+tag*ROW_BYTES),(uint8_t *)row_data[row],ROW_BYTES)){fail(MM_TERRAIN_IO);return SURFACE_VOID;}
#ifdef MM_TERRAIN_TYPED
        if(row_data[row][8]&128){fail(MM_TERRAIN_FORMAT);return SURFACE_VOID;}
        /* Most rows have no undefined columns. Walk only the set-mask range
           instead of rebuilding eight variable shifts for every cache miss. */
        for(uint8_t x=0,mask=(uint8_t)row_data[row][9];mask;++x,mask>>=1)if((mask&1) && row_data[row][x]!=127){
            fail(MM_TERRAIN_FORMAT);return SURFACE_VOID;
        }
#endif
        row_tag[row]=tag;
    }
    int8_t offset=row_data[row][u&7];
#ifdef MM_SIM_CAMPAIGN
    if(checkpoint && offset!=127)*checkpoint=cell_checkpoint[slot];
#endif
#ifdef MM_TERRAIN_TYPED
    if(type && !((uint8_t)row_data[row][9]&(1<<(u&7))))
        *type=(uint8_t)row_data[row][8]|(offset==127?128:0);
#endif
    return offset==127?SURFACE_VOID:cell_base[slot]+offset;
}

#ifdef MM_TERRAIN_TYPED
#ifdef MM_SIM_CAMPAIGN
int16_t SurfaceQuery(int16_t u,int16_t v,uint8_t *type){return SurfaceContact(u,v,type,0);}
#endif
int16_t SurfaceDepth(int16_t u,int16_t v){return SurfaceQuery(u,v,0);}
uint8_t SurfaceType(int16_t u,int16_t v){uint8_t type;SurfaceQuery(u,v,&type);return type;}
#endif
