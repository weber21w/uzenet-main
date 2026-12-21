/* Reuse complete hero packets only over clean, unoccupied floor. Cached codes
 * remain valid until ComposeReset retires their dictionary; that reset clears
 * all tags. Packet writes preserve the same camera copy and opaque footprint
 * as the general compositor. Other backgrounds and clipped/overlapping/partial
 * sprites use that compositor. Page-five scratch is borrowed only by lifetime. */
#include <stdint.h>
#include <string.h>
#include "word-compose.h"
#include "word-layout.h"
#include "word-scratch.h"
extern uint8_t SpiRamReadU8(uint8_t,uint16_t);
extern void SpiRamWriteU8(uint8_t,uint16_t,uint8_t);
extern void SpiRamReadInto(uint8_t,uint16_t,void *,uint16_t);
extern void SpiRamWriteFrom(uint8_t,uint16_t,const void *,uint16_t);
#define DATA ((uint8_t *)FC_WORD_SOURCE)

void FullColorWordHeroCacheReset(void){
    memset(DATA,0,FC_WORD_HERO_CACHE_SLOTS);
    SpiRamWriteFrom(3,(uint16_t)FC_WORD_HERO_CACHE_BASE,DATA,FC_WORD_HERO_CACHE_SLOTS);
}

/* Low byte:0 hit/no work,1 eligible miss,2 fallback. An eligible miss
 * carries the proven floor ID in the high byte until the immediate Store. */
uint16_t FullColorWordHeroCacheProbe(uint16_t x,uint16_t y,uint16_t frame,FullColorWordContext *c){
    uint8_t columns=2+!!(x&7),rows=2+!!(y&7),tx=(x>>3)&63,ty=y>>3;
    uint8_t cx=c->camera_x>>3,cy=c->camera_y>>3,width=columns*3;
    uint8_t row,n,first,floor,slot,column,physical;
    uint8_t key[4],stored[6],ids[3];
    uint16_t mask,required=(1<<columns)-1,destination,source,packets;
    if(!(c->last_valid&32)||(c->last_valid&16)||y>464||
       ((tx-cx)&63)+columns>32||ty<cy||ty-cy+rows>25)
        return 2;
    required|=required<<3;
    if(rows==3)required|=(required&7)<<6;
    if(c->last_valid&128){
        mask=FullColorWordPatchFootprint(x,y);
        if(!mask)return 0;
        if((mask&required)!=required)return 2;
    }
    floor=SpiRamReadU8(3,(uint16_t)FC_WORD_SCENE_BASE+FC_WORD_INFO_OFFSET+2);
    first=64-tx;if(first>columns)first=columns;
    for(row=0;row<rows;++row){
        if(columns==3?FullColorWordOccupiedTriple(tx,ty+row):
                      FullColorWordOccupiedPair(tx,ty+row))
            return 2;
        source=(uint16_t)FC_WORD_SCENE_BASE+(uint16_t)(ty+row)*64+tx;
        SpiRamReadInto(3,source,ids,first);
        if(first<columns)SpiRamReadInto(3,source-tx,ids+first,columns-first);
        for(n=0;n<columns;++n)if(ids[n]!=floor)return 2;
    }
    slot=(frame*17+(x&7)*7+(y&7)*19)&63;
    key[0]=frame;key[1]=frame>>8;key[2]=(x&7)|((y&7)<<3);key[3]=floor;
    source=(uint16_t)FC_WORD_HERO_CACHE_KEYS+(uint16_t)slot*6;
    if(SpiRamReadU8(3,(uint16_t)FC_WORD_HERO_CACHE_BASE+slot)){
        SpiRamReadInto(3,source,stored,6);
        if(!memcmp(stored,key,4)){
            asm volatile(".global fc_hero_cache_hit\nfc_hero_cache_hit:" ::: "memory");
            /* A miss returns to alpha composition. Only a proven hit needs
             * packet addresses and the physical-row division. */
            packets=(uint16_t)FC_WORD_HERO_CACHE_DATA+(uint16_t)slot*144;
            column=tx&31;
            if(column<(cx&31))column+=32;
            physical=FullColorWordPhysicalRow(y);
            destination=FC_WORD_VIEW_BASE+(uint16_t)physical*189+(uint16_t)column*3;
            SpiRamReadInto(3,packets,DATA,(uint16_t)width*16);
            for(row=0;row<16;++row){
                SpiRamWriteFrom(0,destination,DATA+(uint16_t)row*width,width);
                destination+=189;
                if(++physical==200){physical=0;destination-=37800;}
            }
            FullColorWordRememberFootprint(x,y,(uint16_t)stored[4]|((uint16_t)stored[5]<<8));
            return 0;
        }
    }
    return ((uint16_t)floor<<8)|1;
}

/* The miss path returns before the general compositor runs. Keeping this
 * store separate avoids nesting its cache frame over the compositor's stack. */
void FullColorWordHeroCacheStore(uint16_t x,uint16_t y,uint16_t frame,FullColorWordContext *c,uint8_t floor){
    uint8_t key[6],columns=2+!!(x&7),width=columns*3,column=(x>>3)&31;
    /* Probe returned an eligible miss, so Y is already bounded to0..464. */
    uint8_t slot=(frame*17+(x&7)*7+(y&7)*19)&63,physical=FullColorWordPhysicalRow(y);
    uint16_t mask=*(uint16_t *)(void *)FC_WORD_ROW_SPAN;
    uint16_t source=(uint16_t)FC_WORD_HERO_CACHE_KEYS+(uint16_t)slot*6;
    uint16_t packets=(uint16_t)FC_WORD_HERO_CACHE_DATA+(uint16_t)slot*144;
    uint16_t destination;
    key[0]=frame;key[1]=frame>>8;key[2]=(x&7)|((y&7)<<3);
    key[3]=floor; /* Proven by the matching eligible Probe; no scene load intervenes. */
    key[4]=mask;key[5]=mask>>8;
    if(column<((c->camera_x>>3)&31))column+=32;
    destination=FC_WORD_VIEW_BASE+(uint16_t)physical*189+(uint16_t)column*3;
    /* Byte cursor fits0..144; packet rows need no repeated multiply. */
    uint8_t offset,bytes=width*16;
    for(offset=0;offset<bytes;offset+=width){
        SpiRamReadInto(0,destination,DATA+offset,width);
        destination+=189;
        if(++physical==200){physical=0;destination-=37800;}
    }
    SpiRamWriteFrom(3,packets,DATA,bytes);
    SpiRamWriteFrom(3,source,key,6);
    SpiRamWriteU8(3,(uint16_t)FC_WORD_HERO_CACHE_BASE+slot,1);
}
