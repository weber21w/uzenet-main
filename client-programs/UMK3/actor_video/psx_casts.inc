/* Reuse the shared action clock/contact loop; MKZAP actor poses stay in SPI. */
#include "psx_cast_assets.h"
#include "psx_air_cast_assets.h"
extern u8 mk_prop_ready[2];
static u8 PsxAirCast(u8 i){return mk_action[i]==ACT_SHOT&&mk_strike_kind[i]==16;}
static u8 PsxLowCast(u8 i){return mk_strike_kind[i]==12;}
/* The 6-byte record keeps a low24 SPI body address and high8 forming kind,
 * followed by length/release. A zero forming kind allocates no draw object. */
typedef struct __attribute__((packed)){u32 frames;u8 length,release;} PsxCast;
PsxCast cast_rule[2];
static __attribute__((noinline)) PsxCast *PsxCastRule(u8 i){
    PsxCast *p=&cast_rule[i];
    if(!p->length){
        u8 kind=mk_strike_kind[i];
        u8 n=kind>=17?8:kind==16?9:kind==12?10:kind>=13?11:PsxOwnSlot(i);
        Read(PSX_CAST_TABLE+n*6,p,6);
    }
    return p;
}
#define PsxCastLength(i) (PsxCastRule(i)->length)
#define PsxCastRelease(i) (PsxCastRule(i)->release)
static s16 PsxRootX(u8),PsxRootY(u8);
static void PsxCastSlave(u8 i){
    /* Both callers are inside ACT_SHOT. Snapshot its subtype once. */
    u8 kind=mk_strike_kind[i],air=kind==16;
    /* Keep native SLADD/SLANI matching independent of an older free shot. */
    mk_cast_x[i]=PsxRootX(i);mk_cast_y[i]=PsxRootY(i);
    mk_cast_fraction[i]=NativeX(i);
    /* Sub-Zero's ice, Cyrax's net and Sektor's rocket form at an offset from the root. */
    const FighterTraits *traits=fighter_traits+mk_fighter[i]-1;
    s8 dx=traits->cast_dx,dy=traits->cast_dy;
    if(FighterHas(i,FT_BOMB)&&kind>=13){dx=0;dy=34;} /* bomb3: adjust_xy_a5(0,SCY(0x28)). */
    else if(kind>=17)dx=dy=0;
    mk_cast_x[i]+=attack_facing[i]?-dx:dx;mk_cast_y[i]+=dy;
    if(kind==12||air){u8 x=air?32:23;mk_cast_x[i]+=attack_facing[i]?-x:x;mk_cast_y[i]+=air?-34:40;}
}
static u16 PsxCastFrame(u8 i,u8 age){
    const PsxCast *rule=PsxCastRule(i);u8 length=rule->length;
    if(age>=length)age=length-1;
    if((mk_prop_ready[i]&32)&&age>=26)age+=4;
    /* Low24 bits are the SPI body stream; high8 tag its forming directory. */
    return LegacyWord((rule->frames&0xffffffUL)+(u16)age*2);
}
static void PsxCastFinish(u8 i){
    if(mk_action[i]==ACT_SHOT&&mk_action_tick[i]>=PsxCastLength(i)){
        NativeIdleStop(i);sample[i]=mk_idle_age[i]=0;oldmotion[i]=255;
    }
}
