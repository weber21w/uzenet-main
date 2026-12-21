/* Reuse the shared action clock/contact loop; MKZAP actor poses stay in SPI. */
#include "psx_cast_assets.h"
#include "psx_air_cast_assets.h"
static u8 PsxAirCast(u8 i){return mk_action[i]==ACT_SHOT&&mk_strike_kind[i]==16;}
static u8 PsxLowCast(u8 i){return mk_strike_kind[i]==12;}
/* PSX_CAST_TABLE records are {u32 frames;u8 length,release}. */
static __attribute__((noinline)) u32 PsxCastField(u8 i,u8 offset){
    u8 kind=mk_strike_kind[i];
    u8 n=kind>=17?8:kind==16?9:kind==12?10:kind>=13?11:PsxOwnSlot(i);
    return SpiLong(PSX_CAST_TABLE+n*6+offset,0);
}
#define PsxCastLength(i) ((u8)PsxCastField(i,4))
#define PsxCastRelease(i) ((u8)PsxCastField(i,5))
static s16 PsxRootX(u8),PsxRootY(u8);
static void PsxCastSlave(u8 i){
    /* Keep native SLADD/SLANI matching independent of an older free shot. */
    mk_cast_x[i]=PsxRootX(i);mk_cast_y[i]=PsxRootY(i);
    mk_cast_fraction[i]=NativeX(i);
    /* Sub-Zero's ice, Cyrax's net and Sektor's rocket form at an offset from the root. */
    s8 dx=FighterByte(i,FIGHTER(cast_dx)),dy=FighterByte(i,FIGHTER(cast_dy));
    if(FighterHas(i,FT_BOMB)&&mk_strike_kind[i]>=13){dx=0;dy=34;} /* bomb3: adjust_xy_a5(0,SCY(0x28)). */
    mk_cast_x[i]+=attack_facing[i]?-dx:dx;mk_cast_y[i]+=dy;
    if(PsxLowCast(i)||PsxAirCast(i)){u8 air=PsxAirCast(i),x=air?32:23;mk_cast_x[i]+=attack_facing[i]?-x:x;mk_cast_y[i]+=air?-34:40;}
}
static u16 PsxCastFrame(u8 i,u8 age){
    u8 length=PsxCastLength(i);
    if(age>=length)age=length-1;
    return LegacyWord(PsxCastField(i,0)+(u16)age*2);
}
static void PsxCastFinish(u8 i){
    if(mk_action[i]==ACT_SHOT&&mk_action_tick[i]>=PsxCastLength(i)){
        NativeIdleStop(i);sample[i]=mk_idle_age[i]=0;oldmotion[i]=255;
    }
}
