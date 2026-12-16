#include "actor_cells.h"
#include "spring_overlay.h"
#include "world.h"
#include "spi_history.h"
#include "crc_xmodem.h"
#include <string.h>
#include <stddef.h>
#ifdef MM_WORLD_SHARED_WORK
#include "frame_work.h"
#define RECORD_WORK uint8_t *record=frame_work
typedef char MmSharedRecordFits[sizeof(mm_frame_work)>=MM_WORLD_CORE_BYTES+5?1:-1];
#else
#define RECORD_WORK uint8_t record[RECORD_BYTES]
#endif
#ifndef MM_WORLD_VERSIONED
#error Versioned world history requires MM_WORLD_VERSIONED
#endif
/* A core record pins an immutable actor image. The generation detects a stale
   reference; CRC16 protects core/reference bytes and Adler-32 checks all actor
   bytes on rollback. A confirmed view pins the verified, immutable image;
   it does not reread the actor body. No reference enters deterministic state. */
#define RECORD_BYTES (MM_WORLD_CORE_BYTES+5)
typedef char MmVersionCoreAbi[sizeof(Simulation)==MM_WORLD_CORE_BYTES?1:-1];
typedef char MmVersionRecordFits[RECORD_BYTES<=MM_HISTORY_STRIDE?1:-1];
uint8_t mm_world_confirmed=255;
static uint8_t valid,bank_refs[MM_HISTORY_SLOTS];
void MmWorldHistoryReset(void){valid=0;mm_world_confirmed=255;}
uint8_t MmWorldAllocate(void){
    uint16_t used=1u<<mm_world_live;
    if(mm_world_confirmed<MM_WORLD_VERSION_BANKS)used|=1u<<mm_world_confirmed;
    const uint8_t *ref=bank_refs;
    for(uint8_t bits=valid;bits;bits>>=1,++ref)
        if(bits&1)used|=1u<<*ref;
    /* Eight records plus live and confirmed pin at most ten images. With
       eleven valid image IDs there is always a free bit before the end. */
    for(uint8_t bank=0;;++bank,used>>=1)
        if(!(used&1))return bank;
}
#ifdef __AVR__
/* Bounded bank-zero history reads overlap CRC work with SPI transfers. */
extern uint8_t MmSpiRecordSave(uint8_t *data,uint16_t address);
extern uint8_t MmSpiRecordCheck(uint8_t *data,uint16_t address);
extern uint8_t MmSpiVerify(uint8_t bank,uint16_t address,const uint8_t *data,uint16_t bytes);
typedef char MmRecordCrcAbi[RECORD_BYTES==136?1:-1];
#else
static uint16_t Crc(const uint8_t *data){
    uint16_t crc=0xffff;
    for(uint8_t n=0;n<RECORD_BYTES-2;++n)crc=MmCrcXmodemUpdate(crc,data[n]);
    return crc;
}
#endif
static uint8_t ImageCheck(uint8_t bank,uint32_t expected){
    uint16_t a=1;uint32_t b=0;uint8_t block[32];
    for(uint8_t at=0;at<MM_WORLD_BYTES;){
        uint8_t n=MM_WORLD_BYTES-at;if(n>sizeof block)n=sizeof block;
        if(!MmHistoryRead(MmWorldImageAddress(bank,at),block,n))return 0;
        for(uint8_t i=0;i<n;++i){a+=block[i];b+=a;}at+=n;
    }
    /* At most255 bytes: B's high word is <=127, so the folded correction is
       <=1905. Narrow after accumulating, accounting for the one possible
       16-bit carry before reducing modulo Adler's prime. */
    uint16_t low=b,reduced=low+(uint16_t)(b>>16)*15u;
    if(reduced<low || reduced>=65521u)reduced-=65521u;
    return (a|((uint32_t)reduced<<16))==expected;
}
uint8_t MmWorldHistorySave(uint8_t slot,const Simulation *s){
    if(slot>=MM_HISTORY_SLOTS)return 0;
    valid&=~(1u<<slot);
    RECORD_WORK;memcpy(record,s,sizeof *s);
    record[sizeof *s]=mm_world_live;
    if(!MmHistoryRead(MmWorldImageAddress(mm_world_live,MM_WORLD_BYTES),record+sizeof *s+1,2))return 0;
    uint16_t address=MM_HISTORY_BASE+(uint16_t)slot*MM_HISTORY_STRIDE;
#ifdef __AVR__
    /* Compute CRC while writing, then verify every byte against the retained
       record before publishing either the slot reference or its valid bit. */
    if(!MmSpiRecordSave(record,address))return 0;
#else
    uint16_t crc=Crc(record);record[RECORD_BYTES-2]=crc;record[RECORD_BYTES-1]=crc>>8;
    if(!MmHistoryWrite(address,record,RECORD_BYTES))return 0;
#endif
    bank_refs[slot]=mm_world_live;valid|=1u<<slot;return 1;
}
static uint8_t Load(uint8_t slot,uint16_t frame,void *out,uint8_t confirmed,uint8_t bytes){
    if(slot>=MM_HISTORY_SLOTS || !(valid&(1u<<slot)))return 0;
    RECORD_WORK;
#ifdef __AVR__
    if(!MmSpiRecordCheck(record,MM_HISTORY_BASE+(uint16_t)slot*MM_HISTORY_STRIDE))return 0;
#else
    if(!MmHistoryRead(MM_HISTORY_BASE+(uint16_t)slot*MM_HISTORY_STRIDE,record,RECORD_BYTES))return 0;
    uint16_t computed_crc=Crc(record);
#endif
    uint16_t stored_frame;memcpy(&stored_frame,record+offsetof(Simulation,frame),2);
#ifdef __AVR__
    if(stored_frame!=frame)return 0;
#else
    uint16_t stored_crc=record[RECORD_BYTES-2]|(uint16_t)record[RECORD_BYTES-1]<<8;
    if(stored_frame!=frame || computed_crc!=stored_crc)return 0;
#endif
    uint8_t bank=record[sizeof(Simulation)];uint16_t tag,expected_tag;
    memcpy(&expected_tag,record+sizeof(Simulation)+1,2);
    /* A valid slot's bank reference was published from a valid live image. */
    if(bank!=bank_refs[slot] ||
       !MmHistoryRead(MmWorldImageAddress(bank,MM_WORLD_BYTES),(uint8_t *)&tag,2) ||
       tag!=expected_tag)return 0;
    uint32_t hash;memcpy(&hash,record+offsetof(Simulation,world_hash),4);
    if(!confirmed && !ImageCheck(bank,hash))return 0;
    memcpy(out,record,bytes);
    if(confirmed)mm_world_confirmed=bank;
    else{MmWorldSelect(bank);MmWorldAbort();}
    return 1;
}
uint8_t MmWorldHistoryLoad(uint8_t slot,uint16_t frame,Simulation *out,uint8_t confirmed){
    return Load(slot,frame,out,confirmed,sizeof *out);
}
#ifdef MM_WORLD_SHARED_WORK
#ifdef MM_MARKER_RENDER
uint8_t mm_world_view_fractions[2];
#endif
uint8_t MmWorldHistoryView(uint8_t slot,uint16_t frame,MmSimulationView *out){
    uint8_t ok=Load(slot,frame,out,1,sizeof *out);
    if(ok && out->course==3 && !MmActorCellsStageState((const MmSprings *)(const void *)(frame_work+offsetof(Simulation,springs))))return 0;
#ifdef MM_MARKER_RENDER
    /* Load leaves the full checked record in shared scratch. Publish the
       fractions only after CRC, frame, bank reference and generation pass. */
    if(ok)for(uint8_t seat=0;seat<2;++seat)
        mm_world_view_fractions[seat]=frame_work[offsetof(Simulation,motion)+
            seat*sizeof(MmPlayerMotion)+offsetof(MmPlayerMotion,fractions)];
#endif
    return ok;
}
#endif
