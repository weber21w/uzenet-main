#include "raft_dialog_time.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#define pgm_read_dword(p) (*(const uint32_t *)(p))
#endif
#include "data/generated/raft/dialog_coefficients.inc"
const char oregon_raft_plural[7][19] PROGMEM={"oxen","sets of clothing","bullets","wagon wheels","wagon axles","wagon tongues","pounds of food"};
const char oregon_raft_singular[7][19] PROGMEM={"ox","set of clothing","bullet","wagon wheel","wagon axle","wagon tongue","pound of food"};
uint8_t OregonRaftDialogAdvance(uint8_t ch){return pgm_read_byte(raft_dialog_advance+ch-32u);}
const char oregon_raft_dialog_spaces[] PROGMEM="   ";
const char oregon_raft_dialog_drowned[] PROGMEM=" (drowned)";
const char oregon_raft_footer[] PROGMEM="Press SPACE BAR to continue";
const char oregon_raft_loss_suffix[] PROGMEM="  You have lost:";
const char *OregonRaftDialogHeader(uint8_t type,uint8_t destroyed){
    return destroyed?PSTR("The raft is destroyed, everything has been lost."):
        (type==2u?PSTR("The raft has missed the landing."):
        (type?PSTR("The raft has hit a rock."):PSTR("The raft has hit the shore.")));
}
typedef struct {int32_t cycles;uint16_t chars,x;uint8_t wraps;} DialogText;
static void character(DialogText *text,uint8_t ch){
    if(ch<32u || ch>127u)ch='?';
    ch-=32u;uint8_t advance=pgm_read_byte(raft_dialog_advance+ch);
    if(text->x+advance>223u){text->x=36u;text->wraps++;}
    uint8_t row=pgm_read_byte(raft_dialog_character_map+ch);
    text->cycles+=(int16_t)pgm_read_word(&raft_dialog_character[row][text->x%7u]);
    text->chars++;text->x+=advance+2u;
}
static void literal(DialogText *text,const char *str){
    uint8_t ch;while((ch=pgm_read_byte(str++)))character(text,ch);
}
static void quantity(DialogText *text,uint16_t n){
    char buf[5];uint8_t size=0;
    do{buf[size++]=(char)('0'+n%10u);n/=10u;}while(n);
    while(size)character(text,buf[--size]);
    character(text,' ');
}
uint32_t OregonRaftDialogEstimate(uint8_t variables,const OregonPartyState *party,
    uint8_t type,const OregonRaftLoss *loss){
    uint8_t records=0;
    if(!loss->destroyed){
        for(uint8_t i=0;i<5u;i++)records+=!!(loss->drowned&(1u<<i));
        for(uint8_t i=0;i<7u;i++)records+=loss->items[i]!=0;
    }
    DialogText text={0,0,36,0};
    literal(&text,OregonRaftDialogHeader(type,loss->destroyed));
    if(records)literal(&text,oregon_raft_loss_suffix);
    uint8_t header=text.chars;
    if(!loss->destroyed){
        for(uint8_t i=0;i<5u;i++)if(loss->drowned&(1u<<i)){
            text.x=36;literal(&text,oregon_raft_dialog_spaces);
            const char *name=party->names[i];while(*name)character(&text,*name++);
            literal(&text,oregon_raft_dialog_drowned);
        }
        for(uint8_t i=0;i<7u;i++)if(loss->items[i]){
            text.x=36;literal(&text,oregon_raft_dialog_spaces);quantity(&text,loss->items[i]);
            literal(&text,loss->items[i]==1u?oregon_raft_singular[i]:oregon_raft_plural[i]);
        }
    }
    uint16_t values[10]={1,variables,records,(uint16_t)variables*records,
        (uint16_t)records*records,records!=0,header,text.chars,
        (uint16_t)(variables*text.chars),text.wraps};
    int32_t base=0;
    for(uint8_t i=0;i<10u;i++)base+=(int32_t)pgm_read_dword(raft_dialog_base+i)*values[i];
    text.cycles+=(base+128)/256;
    /* The shared full-dialog fit leaves a13,406..14,009 cycle residual for
     * the950 header in original full-GUI measurements. Retain the measured
     * header-specific correction; it remains a calibrated clock. */
    if(type==2u)text.cycles+=13664;
    return text.cycles>0?(uint32_t)text.cycles:1u;
}
