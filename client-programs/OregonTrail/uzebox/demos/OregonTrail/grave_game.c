/* OREGON450/455 and TOMB.LIB. Defaults retain both disk-specific records. */
#include "grave_game.h"
#include "oregon_float.h"
#include <string.h>
#ifdef __AVR__
#include <uzebox.h>
#include "resource_cache.h"
#include "data/generated/runtime/runtime_blob.inc"
#include "data/generated/sd/runtime_cache.inc"
#else
#include "data/generated/graves/graves_native.inc"
static uint8_t grave_eeprom[528];
static int16_t write_budget=-1;
static uint8_t ReadEeprom(uint16_t address){return grave_eeprom[address-OREGON_GRAVE_EEPROM_BASE];}
static void WriteEeprom(uint16_t address,uint8_t value){
    if(!write_budget)return;
    if(write_budget>0)write_budget--;
    grave_eeprom[address-OREGON_GRAVE_EEPROM_BASE]=value;
}
void OregonGraveNativeErase(void){memset(grave_eeprom,255,sizeof(grave_eeprom));write_budget=-1;}
void OregonGraveNativeFault(int16_t count){write_budget=count;}
#endif
typedef struct __attribute__((packed)){uint16_t route;uint8_t remaining[5];} GraveLocation;
static GraveLocation locations[4];
static uint16_t cursor_route;
static uint8_t initialized,selected=255;
static uint16_t crc(uint16_t value,uint8_t byte){
    value^=(uint16_t)byte<<8;
    for(uint8_t i=0;i<8;i++)value=(value<<1)^((value&0x8000u)?0x1021u:0);
    return value;
}
static void read_file(uint8_t side,uint8_t raw[256]){
#ifdef __AVR__
    OregonCacheRead(OTCACHE_UZEBLOB_OFFSET+OTBLOB_GRAVES_OFFSET+(uint16_t)side*256u,raw,256);
#else
    memcpy(raw,grave_defaults+(uint16_t)side*256u,256);
#endif
    uint16_t base=OREGON_GRAVE_EEPROM_BASE+264u*side;
    if(ReadEeprom(base)!='G' || ReadEeprom(base+1u)!=2u || ReadEeprom(base+2u)!=side)return;
    uint16_t checksum=0xffffu;
    for(uint16_t i=0;i<256u;i++)checksum=crc(checksum,ReadEeprom(base+6u+i));
    if((uint8_t)checksum!=ReadEeprom(base+4u) || (uint8_t)(checksum>>8)!=ReadEeprom(base+5u))return;
    for(uint16_t i=0;i<256u;i++)raw[i]=ReadEeprom(base+6u+i);
}
static void read_field(const uint8_t raw[256],uint16_t *position,char *out,uint8_t capacity){
    uint8_t length=0;
    while(*position<256u){
        uint8_t byte=raw[(*position)++]&127u;
        if(byte==13u)break;
        if(!byte){*position=256;break;}
        if(length<capacity-1u)out[length++]=byte;
    }
    out[length]=0;
}
void OregonGraveRead(uint8_t side,uint8_t slot,OregonGrave *g){
    uint8_t raw[256];read_file(side,raw);uint16_t position=(uint16_t)slot*49u;
    char field[32];uint8_t n[5],limit[5];read_field(raw,&position,field,sizeof(field));OregonNumberFromText(n,field);
    g->route=65535u;
    /* Routes outside16-bit range can never match NM*100+LM. Check the
     * exponent before narrowing, then retain the exact-integer requirement. */
    if(!(n[1]&128u) && n[0]<=144u){
        OregonFloat f;OregonFloatLoad(&f,n);uint16_t route=(uint16_t)OregonFloatFloor(&f);
        OregonNumberInteger(limit,route);if(!OregonNumberCompare(n,limit))g->route=route;
    }
    read_field(raw,&position,field,sizeof(field));OregonNumberFromText(g->remaining,field);
    memset(g->name,0,sizeof(g->name));memset(g->epitaph,0,sizeof(g->epitaph));
    read_field(raw,&position,g->name,sizeof(g->name));read_field(raw,&position,g->epitaph,sizeof(g->epitaph));
}
void OregonGraveInitialize(void){
    OregonGrave g;
    for(uint8_t i=0;i<4;i++){OregonGraveRead(i>>1,i&1,&g);memcpy(&locations[i],&g,sizeof(GraveLocation));}
    initialized=1;selected=255;cursor_route=65535u;
}
void OregonGraveBegin(const OregonPartyState *p){
    if(!initialized)OregonGraveInitialize();
    cursor_route=(uint16_t)p->next_landmark*100u+p->landmark;selected=255;
    uint8_t first=p->landmark<5u?0:2;
    for(uint8_t i=first;i<first+2u;i++)if(locations[i].route==cursor_route &&
        OregonNumberCompare(locations[i].remaining,p->simulation[5])<0 &&
        (selected==255 || OregonNumberCompare(locations[selected].remaining,locations[i].remaining)<0))selected=i;
}
uint8_t OregonGravePassed(const OregonPartyState *p){
    if(!initialized || cursor_route!=(uint16_t)p->next_landmark*100u+p->landmark)OregonGraveBegin(p);
    return selected!=255 && OregonNumberCompare(p->simulation[5],locations[selected].remaining)<0;
}
uint8_t OregonGraveCurrent(void){return selected;}
static void write_field(uint8_t raw[256],uint8_t *position,const char *text){
    while(*text)raw[(*position)++]=(uint8_t)*text++;
    raw[(*position)++]=13;
}
void OregonGraveSave(const OregonPartyState *p,const char *epitaph){
    uint8_t side=p->landmark>=5u,raw[256],position=0,n[5];char text[16];read_file(side,raw);
    OregonNumberInteger(n,(uint16_t)p->next_landmark*100u+p->landmark);OregonNumberToText(text,n);write_field(raw,&position,text);
    if(p->simulation_flags&OREGON_SIM_READY)memcpy(n,p->simulation[5],5);
    else{OregonNumberInteger(n,(uint32_t)p->leg_remaining*256u+p->leg_frac);if(n[0])n[0]-=8u;}
    OregonNumberToText(text,n);write_field(raw,&position,text);write_field(raw,&position,p->names[0]);write_field(raw,&position,epitaph);
    uint16_t base=OREGON_GRAVE_EEPROM_BASE+264u*side,checksum=0xffffu;
    WriteEeprom(base,0);WriteEeprom(base+1u,2);WriteEeprom(base+2u,side);
    for(uint16_t i=0;i<256u;i++){WriteEeprom(base+6u+i,raw[i]);checksum=crc(checksum,raw[i]);}
    WriteEeprom(base+4u,(uint8_t)checksum);WriteEeprom(base+5u,checksum>>8);
    WriteEeprom(base,'G');(void)ReadEeprom(base);initialized=0;
}
