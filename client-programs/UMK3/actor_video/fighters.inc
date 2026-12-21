/* Fighters in the roster; the exported per-pair tables (throws, bike
   targets) are MK_FIGHTERS victims wide. */
#undef MK_FIGHTERS /* MK1's asset header counts its own seven. */
#define MK_FIGHTERS 8
#include "psx_assets.h"
/* What each fighter's shared mechanics do. Engine code tests these
 * behaviours instead of roster numbers, so a new fighter reuses a mechanic by
 * setting its flag and parameters here. Indexed by mk_fighter-1. */
enum{
    FT_FEMALE=1,               /* The announcer says FINISH HER. */
    FT_AIR_GRAB=2,             /* Kano: HP near an airborne opponent while airborne. */
    FT_ZAP_STAMP=4,            /* Kano: the shot stamps the knife-throw lockout. */
    FT_ROLL_RUSH=8,            /* Kano: the rush is a rolling flight_call away from the opponent. */
    FT_CLONE=16,               /* Sub-Zero: clone and ice gate each other; the ice's checks and blast. */
    FT_HOMING=32,              /* Sektor: the shot is a homing rocket, one at a time. */
    FT_TELEPORT_PUNCH=64,      /* Sektor: the rush is the teleport punch. */
    FT_ARM_SOUNDS=128,         /* Sektor: arm sounds at the throw's grab, swing and release. */
    FT_BOMB=256U,              /* Cyrax: net and lobbed bomb, one at a time. */
    FT_SLAM_JUMP=512U,         /* Cyrax: the slam throw jumps with the victim. */
    FT_TELEPORT_BEHIND=1024U,  /* Cyrax: the plain teleport lands next to the opponent. */
    FT_RUN_LEAD_IN=2048U,      /* Sonya: two run pictures before the loop. */
    FT_RING_DRIFT=4096U,       /* Sonya: the ring's break pictures keep drifting. */
    FT_BIKE_CARRY=8192U,       /* Liu Kang: the bicycle carries its victim. */
    FT_RANGED_FLIGHT=16384U,   /* Liu Kang: the flying kick's program follows the distance. */
    FT_DRAGON=32768U,          /* Liu Kang: the fireball has the dragon's checks and blast. */
};
static const u16 fighter_flag_table[MK_FIGHTERS] PROGMEM={
    FT_AIR_GRAB|FT_ZAP_STAMP|FT_ROLL_RUSH,     /* Kano */
    FT_CLONE,                                  /* Sub-Zero */
    FT_FEMALE|FT_RUN_LEAD_IN|FT_RING_DRIFT,    /* Sonya */
    FT_BOMB|FT_SLAM_JUMP|FT_TELEPORT_BEHIND,   /* Cyrax */
    FT_BIKE_CARRY|FT_RANGED_FLIGHT|FT_DRAGON,  /* Liu Kang */
    FT_HOMING|FT_TELEPORT_PUNCH|FT_ARM_SOUNDS, /* Sektor */
    0,                                         /* Stryker: see FighterGrenade */
    FT_TELEPORT_PUNCH,                         /* Smoke: see FighterSmoke */
};
/* slot: the fighter's entry in the exported per-fighter tables.
   cast_tick: action tick the shot's cast object forms (air casts use 8).
   cast_dx/dy: where it forms from the root. walk_wrap: walk cycle length.
   run_rate: fields per run picture. throw_sfx: throw grunt clip.
   shot: projectile kind (a bomb is kind+1). early_dx/dy: where a shot that
   connects while forming bursts. blood: the spray's palette ink in both
   nibbles (0 is red; the cyborgs bleed MK3's oil, MK_OIL_INK). */
typedef struct{
    u8 slot,cast_tick;s8 cast_dx,cast_dy;u8 walk_wrap,run_rate,throw_sfx,shot;s8 early_dx,early_dy;u8 blood;
} FighterTraits;
#define FIGHTER(field) __builtin_offsetof(FighterTraits,field)
static const FighterTraits fighter_traits[MK_FIGHTERS] PROGMEM={
    /* Kano */     {0,3,0,0,45,3,8,2,45,27},
    /* Sub-Zero */ {1,9,38,47,45,3,8,3,-13,0},
    /* Sonya */    {2,12,0,0,45,3,8,4,-13,0},
    /* Cyrax */    {5,8,-19,40,45,3,8,15,-13,0,MK_OIL_INK*17},
    /* Liu Kang */ {3,12,0,0,40,4,7,6,-13,0},
    /* Sektor */   {4,8,5,38,45,3,8,7,-13,0,MK_OIL_INK*17},
    /* Stryker */  {6,9,25,27,45,3,8,17,-13,0},
    /* Smoke */    {7,6,0,34,45,6,8,18,-13,0,MK_OIL_INK*17},
};
static __attribute__((noinline)) u8 FighterByte(u8 i,u8 field){
    return pgm_read_byte((const u8 *)&fighter_traits[mk_fighter[i]-1]+field);
}
/* Simulation refreshes these each field, so a test of a behaviour costs no
   more than the roster comparison it replaces. */
static u16 fighter_flags[2];
static __attribute__((noinline)) void FighterFlags(void){for(u8 i=0;i<2;i++)fighter_flags[i]=pgm_read_word(fighter_flag_table-1+mk_fighter[i]);}
#define FighterHas(i,flag) (fighter_flags[i]&(flag))
/* All sixteen flag bits are taken, and a wider word costs far more flash
   than this one test: Stryker's shot is a lobbed grenade (shot kind 16) that
   bursts in the lineup explosion where it strikes. */
#define FighterGrenade(i) (mk_fighter[i]==7)
/* Smoke's spear (shot kind 17, projectile 18) pulls its victim in, and his
   up-up-run program turns him invisible. */
#define FighterSmoke(i) (mk_fighter[i]==8)
/* Each announcer and move-sound group keeps one clip per fighter after its
   base; Smoke's four follow the table, in base order (11, 18, 29, 36). */
static __attribute__((noinline)) u8 FighterSfx(u8 f,u8 base){return f==8?MK_SMOKE_SFX-1+(base>>3):base+f;}
