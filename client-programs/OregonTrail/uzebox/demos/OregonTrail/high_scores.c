#include "high_scores.h"
#include "resource_cache.h"
#include "data/generated/sd/runtime_cache.inc"
#include <string.h>
#ifdef __AVR__
#include <uzebox.h>
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
static uint8_t score_eeprom[218];
static int16_t write_budget=-1;
static uint8_t ReadEeprom(uint16_t address){return score_eeprom[address-OREGON_SCORES_EEPROM_BASE];}
static void WriteEeprom(uint16_t address,uint8_t value){
    if(!write_budget)return;
    if(write_budget>0)write_budget--;
    score_eeprom[address-OREGON_SCORES_EEPROM_BASE]=value;
}
#endif
typedef struct __attribute__((packed)) {char name[16];uint32_t score;uint8_t rating;} Score;
static uint8_t checked,valid;
#ifndef __AVR__
void OregonHighScoreNativeErase(void){memset(score_eeprom,255,sizeof(score_eeprom));checked=0;write_budget=-1;}
void OregonHighScoreNativeFault(int16_t count){write_budget=count;}
#endif
static uint16_t crc(uint16_t value,uint8_t byte){
    value^=(uint16_t)byte<<8;
    for(uint8_t i=0;i<8;i++)value=(value<<1)^((value&0x8000u)?0x1021u:0);
    return value;
}
static uint8_t persistent(void){
    if(checked)return valid;
    checked=1;valid=0;uint16_t base=OREGON_SCORES_EEPROM_BASE;
    if(ReadEeprom(base)!='H' || ReadEeprom(base+1u)!='S' || ReadEeprom(base+2u)!=1u || ReadEeprom(base+3u)!=10u)return 0;
    uint16_t checksum=0xffffu;
    for(uint16_t i=0;i<10u*sizeof(Score);i++)checksum=crc(checksum,ReadEeprom(base+8u+i));
    valid=(uint8_t)checksum==ReadEeprom(base+4u) && (uint8_t)(checksum>>8)==ReadEeprom(base+5u);
    return valid;
}
static void read_score(uint8_t row,Score *s){
    for(uint8_t i=0;i<sizeof(*s);i++)((uint8_t*)s)[i]=ReadEeprom(OREGON_SCORES_EEPROM_BASE+8u+(uint16_t)row*sizeof(*s)+i);
}

uint8_t OregonHighScoreReadField(uint8_t row, uint8_t field,
                                 char *dst, uint8_t capacity){
    if(!dst || !capacity) return 0;
    dst[0]=0;
    if(row>=10u || field>=3u) return 0;
    if(persistent()){
        Score score;read_score(row,&score);char text[16];const char *source=score.name;
        if(field==1u){
            uint8_t end=sizeof(text)-1u;text[end]=0;uint32_t n=score.score;
            do{text[--end]=(char)('0'+n%10u);n/=10u;}while(n);source=text+end;
        }else if(field==2u){
            static const char ratings[3][12] PROGMEM={"Trail guide","Adventurer","Greenhorn"};
            uint8_t rating=score.rating<3u?score.rating:2u;
            for(uint8_t i=0;i<12u;i++)text[i]=pgm_read_byte(&ratings[rating][i]);
            source=text;
        }
        uint8_t i=0;while(source[i] && i<capacity-1u){dst[i]=source[i];i++;}dst[i]=0;return 1;
    }

    const uint8_t target=(uint8_t)(row*3u+field);
    uint8_t current=0, used=0;
    uint8_t block[32];
    for(uint16_t offset=0;offset<OTCACHE_HISCORE_SEQ_LENGTH;){
        uint16_t remaining=(uint16_t)(OTCACHE_HISCORE_SEQ_LENGTH-offset);
        uint8_t count=remaining>sizeof(block)?sizeof(block):(uint8_t)remaining;
        OregonCacheRead((uint16_t)(OTCACHE_HISCORE_SEQ_OFFSET+offset),block,count);
        offset=(uint16_t)(offset+count);
        for(uint8_t i=0;i<count;i++){
            uint8_t c=block[i];
            if(c=='\r'){
                if(current==target) return 1;
                current++;
            }else{
                /* DOS sector padding is not another record. Stop before
                 * exposing NULs/control bytes or unbounded corrupt text. */
                if(c<0x20u || c>0x7eu){ dst[0]=0; return 0; }
                if(current==target && used<capacity-1u){
                    dst[used++]=(char)c;
                    dst[used]=0;
                }
            }
        }
    }
    dst[0]=0;
    return 0;
}
static uint32_t number(const char *text){
    while(*text==' ')text++;
    uint32_t value=0;while(*text>='0' && *text<='9')value=value*10u+(uint8_t)(*text++-'0');return value;
}
static uint32_t score_at(uint8_t row){char text[16];return OregonHighScoreReadField(row,1,text,sizeof(text))?number(text):0;}
uint8_t OregonHighScoreRank(uint32_t score){
    if(score<=score_at(9))return 255;
    for(uint8_t row=0;row<10u;row++)if(score>score_at(row))return row;
    return 255;
}
uint8_t OregonHighScoreInsert(uint32_t score,const char *name){
    uint8_t rank=OregonHighScoreRank(score);if(rank==255 || !name || !*name)return 255;
    Score records[10];char text[16];
    for(uint8_t row=0;row<10u;row++){
        memset(&records[row],0,sizeof(Score));
        OregonHighScoreReadField(row,0,records[row].name,16);
        records[row].score=score_at(row);OregonHighScoreReadField(row,2,text,sizeof(text));
        records[row].rating=text[0]=='T'?0:text[0]=='A'?1:2;
    }
    for(uint8_t row=9;row>rank;row--)records[row]=records[row-1u];
    strncpy(records[rank].name,name,15);records[rank].name[15]=0;
    records[rank].score=score;records[rank].rating=(score<6000u)+(score<3000u);
    uint16_t base=OREGON_SCORES_EEPROM_BASE,checksum=0xffffu;
    WriteEeprom(base,0);WriteEeprom(base+1u,'S');WriteEeprom(base+2u,1);WriteEeprom(base+3u,10);
    for(uint16_t i=0;i<sizeof(records);i++){
        uint8_t value=((const uint8_t*)records)[i];WriteEeprom(base+8u+i,value);checksum=crc(checksum,value);
    }
    WriteEeprom(base+4u,(uint8_t)checksum);WriteEeprom(base+5u,checksum>>8);WriteEeprom(base,'H');(void)ReadEeprom(base);
    checked=0;return rank;
}
