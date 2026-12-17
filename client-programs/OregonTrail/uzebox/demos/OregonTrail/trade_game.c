/* TRADE.LIB/S$(0..6,1), including rounded BASIC expression nodes and Q. */
#include <string.h>
#include "trade_game.h"
#include "oregon_random.h"
#include "oregon_float.h"
#include "daily_sim.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define memcpy_P memcpy
#endif

static void draw(OregonPartyState *p){
    (void)OregonPartyRandomRange(p,1u);
}
static const uint8_t constants[][5] PROGMEM={
    {0x81,0x00,0x00,0x00,0x00}, /* 1 */
    {0x81,0x19,0x99,0x99,0x9a}, /* 1.2 */
    {0x80,0x73,0x33,0x33,0x33}, /* .95 */
    {0x80,0x2b,0x85,0x1e,0xb8}, /* .67 */
};
static void constant(uint8_t out[5],uint8_t index){memcpy_P(out,constants[index],5);}
static void price(uint8_t out[5],uint8_t item){
    OregonNumberInteger(out,item==0u?20:item==2u?2:item==6u?1:10);
    /* ZX/ZY use the original $2/20 bullet and $1/5 food prices. */
    if(item==2u || item==6u){
        uint8_t divisor[5];OregonNumberInteger(divisor,item==2u?20:5);
        OregonNumberOperation(out,out,divisor,3);
    }
}
static uint16_t floor_number(const uint8_t value[5]){
    OregonFloat f;OregonFloatLoad(&f,value);return (uint16_t)OregonFloatFloor(&f);
}
static uint8_t fits(const OregonPartyState *p,const OregonTradeOffer *o){
    if(o->give_item>6u || o->receive_item>6u) return 0;
    uint32_t total=(uint32_t)p->items[o->receive_item]+o->receive_count;
    if(o->receive_item>=3u && o->receive_item<=5u) return total<=3u;
    if(o->receive_item==6u) return total<=2000u;
    if(o->receive_item==0u) return total*2u+!!(p->simulation_flags&OREGON_OX_HALF)<=40u;
    return total<=65535u; /* Whole-item wire limit for clothing/ammunition. */
}
void OregonTradePrepare(OregonPartyState *p,OregonTradeOffer *o){
    memset(o,0,sizeof(*o));
    o->give_item=(uint8_t)OregonPartyRandomRange(p,7u);
    o->receive_item=(uint8_t)OregonPartyRandomRange(p,7u);
    if(o->receive_item==o->give_item) o->receive_item=(uint8_t)((o->receive_item+1u)%7u);
    uint8_t z[5],n[5],one[5];constant(one,0);constant(n,1);draw(p);
    OregonNumberOperation(z,n,p->random_state,2);
    OregonNumberOperation(z,one,z,0);price(n,o->receive_item);
    OregonNumberOperation(z,n,z,2);price(n,o->give_item);
    OregonNumberOperation(z,n,z,3);
    o->give_count=1u;o->receive_count=1u;
    if(OregonNumberCompare(z,one)>=0)o->receive_count=floor_number(z);
    else{
        OregonFloat f;
        /* Compute1/Z without storing before INT, as in the original
         * nested expression. */
        OregonFloatLoad(&f,one);OregonFloatDivide(&f,z);
        o->give_count=(uint16_t)OregonFloatFloor(&f);
    }
    if((o->give_item==2u && o->receive_item==6u) ||
       (o->give_item==6u && o->receive_item==2u)){
        o->give_count*=50u;o->receive_count*=50u;
    }
    /* OR evaluates the draw even when capacity already excludes the offer. */
    draw(p);constant(n,2);
    if(OregonNumberCompare(p->random_state,n)>0 || !fits(p,o)) return;
    o->status=OT_TRADE_INSUFFICIENT;
    if(p->items[o->give_item]+(o->give_item==0u && (p->simulation_flags&OREGON_OX_HALF))<o->give_count) return;
    o->status=OT_TRADE_OFFER;
    draw(p);constant(n,3);o->female=OregonNumberCompare(p->random_state,n)>0;
}
uint8_t OregonTradeAccept(OregonPartyState *p,const OregonTradeOffer *o){
    if(o->status!=OT_TRADE_OFFER || o->give_item>6u || o->receive_item>6u ||
       o->give_item==o->receive_item || !o->give_count || !o->receive_count ||
       p->items[o->give_item]+(o->give_item==0u && (p->simulation_flags&OREGON_OX_HALF))<o->give_count || !fits(p,o)) return 0;
    if(o->give_item==0u && (p->simulation_flags&OREGON_OX_HALF)){
        p->items[0]++;p->simulation_flags&=(uint8_t)~OREGON_OX_HALF;
    }
    p->items[o->give_item]-=o->give_count;
    p->items[o->receive_item]+=o->receive_count;
    OregonDailyRefreshFactors(p,0);
    return 1;
}
