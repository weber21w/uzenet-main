/* Apple IIe ROM $EFAE, constants $EFA6/$EFAA. Byte arithmetic retains the
 * original 32-bit mantissa plus guard byte, swap and final rounding. */
#include "oregon_random.h"

static void left(uint8_t v[5]){
    uint8_t carry=0;
    for(uint8_t i=0;i<5u;i++){
        uint8_t next=v[i]>>7;v[i]=(uint8_t)((v[i]<<1)|carry);carry=next;
    }
}
static void right(uint8_t v[5],uint8_t carry){
    for(uint8_t i=5u;i;i--){
        uint8_t next=v[i-1u]&1u;v[i-1u]=(uint8_t)((v[i-1u]>>1)|(carry<<7));carry=next;
    }
}
static void shuffle(uint8_t state[5],uint8_t v[5],uint8_t exponent){
    uint8_t t=v[4];v[4]=v[1];v[1]=t;v[0]=exponent;
    exponent=128;
    while(!(v[4]&128u)){left(v);exponent--;}
    if(v[0]&128u){
        uint8_t carry=1;
        for(uint8_t i=1;i<5u;i++){
            uint16_t sum=(uint16_t)v[i]+carry;v[i]=(uint8_t)sum;carry=sum>>8;
        }
        if(carry){v[4]=128u;exponent++;}
    }
    state[0]=exponent;state[1]=v[4]&127u;state[2]=v[3];state[3]=v[2];state[4]=v[1];
}
void OregonRandomSeed(uint8_t state[5],uint16_t magnitude){
    if(!magnitude)return; /* RND(-0) is RND(0), retaining the existing seed. */
    uint8_t v[5]={0,(uint8_t)magnitude,(uint8_t)(magnitude>>8),0,0};
    uint8_t exponent=160;
    while(!(v[4]&128u)){left(v);exponent--;}
    shuffle(state,v,exponent);
}
void OregonRandomNext(uint8_t state[5]){
    static const uint8_t multiplier[4]={0x68,0x7a,0x44,0xb5};
    uint8_t v[5]={0},b[5]={0,0x20,0x46,0xb1,0xa8};
    uint8_t exponent=(uint8_t)(state[0]+24u);
    uint8_t previous_carry=0;
    for(uint8_t i=0;i<4u;i++){
        uint8_t a=state[4u-i];if(i==3u)a|=128u;
        if(!a){
            uint8_t shifts=previous_carry?8u:9u;
            while(shifts--)right(v,0);
            previous_carry=0;continue;
        }
        previous_carry=1;
        for(uint8_t bit=0;bit<8u;bit++){
            uint16_t carry=0;
            if(a&1u) for(uint8_t j=0;j<4u;j++){
                uint16_t sum=(uint16_t)v[j+1u]+multiplier[j]+carry;
                v[j+1u]=(uint8_t)sum;carry=sum>>8;
            }
            right(v,(uint8_t)carry);a>>=1;
        }
    }
    /* The ROM truncates to 40 bits BEFORE this normalization shift. */
    if(!(v[4]&128u)){left(v);exponent--;}
    if(!state[0])for(uint8_t i=0;i<5u;i++)v[i]=0;
    if(!state[0]||exponent<104u){
        uint8_t shift=!state[0]?40u:104u-exponent;
        while(shift--)right(v,0);
        exponent=104;
    }else{
        uint8_t shift=exponent-104u;
        while(shift--)right(b,0);
    }
    uint16_t carry=0;
    for(uint8_t i=0;i<5u;i++){
        uint16_t sum=(uint16_t)v[i]+b[i]+carry;v[i]=(uint8_t)sum;carry=sum>>8;
    }
    if(carry){right(v,1);exponent++;}
    shuffle(state,v,exponent);
}
uint32_t OregonRandomFraction(const uint8_t state[5]){
    if(!state[0])return 0;
    if(state[0]>=129u)return UINT32_MAX;
    uint32_t result=128u|state[1];
    for(uint8_t i=2;i<5u;i++)result=(result<<8)|state[i];
    uint8_t shift=128u-state[0];
    return shift>=32u?0:result>>shift;
}
uint16_t OregonRandomRange(uint8_t state[5],uint16_t scale){
    OregonRandomNext(state);
    if(!state[0])return 0;
    uint32_t mantissa=128u|state[1];
    for(uint8_t i=2;i<5u;i++)mantissa=(mantissa<<8)|state[i];
    uint8_t shift=160u-state[0];
    /* INT is applied before storing/rounding the multiplication result.
     * Keep the stored float's full significand; a Q32 fraction loses low
     * bits for small draws and can undershoot an integer boundary. */
    return shift>=64u?0u:(uint16_t)(((uint64_t)mantissa*scale)>>shift);
}
void OregonPartyRandomReset(OregonPartyState *p){
    /* MENU 1015: RND(-(PEEK(78)+256*PEEK(79))). The original MECC
     * menu input leaves that word at 7; confirmed by the TAS call trace. */
    p->random_state[0]=0x68;p->random_state[1]=0x60;
    p->random_state[2]=0x83;p->random_state[3]=0;p->random_state[4]=0;
    p->random_ready=1;
}
static void ready(OregonPartyState *p){if(!p->random_ready)OregonPartyRandomReset(p);}
uint16_t OregonPartyRandom16(OregonPartyState *p){
    ready(p);OregonRandomNext(p->random_state);
    return (uint16_t)(OregonRandomFraction(p->random_state)>>16);
}
uint16_t OregonPartyRandomRange(OregonPartyState *p,uint16_t scale){
    ready(p);return OregonRandomRange(p->random_state,scale);
}
