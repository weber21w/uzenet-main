/* Course images and their physics/art payload share one padded UZE.
 * Boot5's documented embedded-image request programs application flash only.
 * A CRC-checked SPI handoff carries canonical scores, clocks and native RNG. */
#include "campaign.h"
#include "config.h"
#include "sim.h"
#include "world.h"
#include <uzebox.h>
#include <spiram.h>
#include <string.h>
#include <avr/io.h>

extern uint8_t ram_tiles[];
typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint8_t target,carry;
    Simulation state;
    uint8_t rng[10];
    uint32_t crc;
} Carry;
#define packet ((Carry *)(void *)ram_tiles)
#define CARRY_MAGIC 0x3150434dUL
typedef char CarryFits[sizeof(Carry)<=256?1:-1];
uint8_t direct_campaign_target,direct_campaign_carry;
uint8_t SimAdvanceSaved(Simulation *,uint8_t,uint8_t *);

static uint32_t checksum(void){
    return MmArchiveCrc32Update(0xffffffffUL,(const uint8_t *)packet,sizeof(Carry)-4)^0xffffffffUL;
}
static uint8_t save(void){
    packet->crc=checksum();
    SpiRamWriteFrom(1,MM_CAMPAIGN_CARRY_ADDRESS,packet,sizeof *packet);
    extern uint8_t MmSpiVerify(uint8_t,uint16_t,const uint8_t *,uint16_t);
    return MmSpiVerify(1,MM_CAMPAIGN_CARRY_ADDRESS,(const uint8_t *)packet,sizeof *packet);
}
void MmCampaignChoose(uint16_t pad){
    if(!(pad&BTN_SELECT))return;
    uint8_t course=pad&BTN_LEFT?0:pad&BTN_RIGHT?1:pad&BTN_UP?2:
        pad&BTN_DOWN?3:pad&BTN_A?4:pad&BTN_B?5:255;
    if(course>=6)return;
    memset(packet,0,sizeof *packet);packet->magic=CARRY_MAGIC;packet->target=course;
    if(save()){direct_campaign_target=course;direct_campaign_carry=0;}
}
void MmCampaignRead(void){
    /* The first read must also work after reset, before SD changes SPI speed. */
    PORTA|=_BV(PA4);DDRA|=_BV(PA4);PORTD|=_BV(PD6);DDRD|=_BV(PD6);
    DDRB|=_BV(PB7)|_BV(PB5);SPCR=_BV(SPE)|_BV(MSTR);SPSR=_BV(SPI2X);
    (void)SPSR;(void)SPDR;
    SpiRamReadInto(1,MM_CAMPAIGN_CARRY_ADDRESS,packet,sizeof(Carry));
    direct_campaign_target=0;direct_campaign_carry=0;
    if(packet->magic!=CARRY_MAGIC || packet->target>=6 || packet->carry>1 || packet->crc!=checksum())return;
    if(packet->carry && packet->target!=SimNextCourse(&packet->state))return;
    direct_campaign_target=packet->target;direct_campaign_carry=packet->carry;
}
uint8_t MmCampaignInit(void){
    MmCampaignRead();
    if(direct_campaign_target!=DIRECT_COURSE)return 0;
    uint8_t ok;
    if(direct_campaign_carry){
        game=packet->state;
        ok=SimAdvanceSaved(&game,DIRECT_COURSE,packet->rng);
    }else ok=SimInitCourse(&game,DIRECT_COURSE,2);
    if(ok)SpiRamWriteU8(1,MM_CAMPAIGN_CARRY_ADDRESS,0);
    return ok;
}
uint8_t MmCampaignLeave(uint8_t advance){
    memset(packet,0,sizeof *packet);packet->magic=CARRY_MAGIC;
    uint8_t next=advance?SimNextCourse(&game):SIM_COURSE_NONE;
    if(next!=SIM_COURSE_NONE){
        packet->target=next;packet->carry=1;packet->state=game;
        for(uint8_t seat=0;seat<2;++seat){
            Marble *p=packet->state.player+seat;
            p->previous=(p->previous&~PAD_MASK)|(ReadJoypad(seat)&PAD_MASK);
        }
        if(!MmWorldRngRead(&game,packet->rng))return 0;
    }
    return save();
}
