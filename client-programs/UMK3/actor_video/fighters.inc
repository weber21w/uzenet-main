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
    FT_AIR_GRAB=2,             /* Kano/Smoke: Block near a high airborne opponent. */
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
/* slot: the fighter's entry in the exported per-fighter tables.
   cast_tick: action tick the shot's cast object forms (air casts use 8).
   cast_dx/dy: where it forms from the root. walk_wrap: walk cycle length.
   run_sfx: native Run voice group. throw_sfx: throw grunt clip.
   shot: projectile kind (a bomb is kind+1). early_dx/dy: where a shot that
   connects while forming bursts. blood: the spray's palette ink in both
   nibbles (0 is red; the cyborgs bleed MK3's oil, MK_OIL_INK). */
typedef struct{
    u8 slot,cast_tick;s8 cast_dx,cast_dy;u8 walk_wrap,run_sfx,throw_sfx,shot;s8 early_dx,early_dy;u8 blood;
} FighterTraits;
#define FIGHTER(field) __builtin_offsetof(FighterTraits,field)
#define fighter_traits ((const FighterTraits *)(runtime_rules+MK_RULE_FIGHTERS))
static __attribute__((noinline)) u8 FighterByte(u8 i,u8 field){
    return *((const u8 *)&fighter_traits[mk_fighter[i]-1]+field);
}
/* This fixed roster has eight distinct behavior sets. Resolve a named
 * predicate directly, avoiding the per-field16-bit flag cache and table.
 * Keep the names at call sites; extend this selector if the roster grows.
 * Call sites pass one FT_* behavior, never a combined mask. */
#define FighterHas(i,flag) ({u8 fighter_id=mk_fighter[i]; \
    ((flag)==FT_FEMALE||(flag)==FT_RUN_LEAD_IN||(flag)==FT_RING_DRIFT)?fighter_id==3: \
    (flag)==FT_AIR_GRAB?(fighter_id==1||fighter_id==8): \
    ((flag)==FT_ZAP_STAMP||(flag)==FT_ROLL_RUSH)?fighter_id==1: \
    (flag)==FT_CLONE?fighter_id==2: \
    ((flag)==FT_HOMING||(flag)==FT_ARM_SOUNDS)?fighter_id==6: \
    (flag)==FT_TELEPORT_PUNCH?(fighter_id==6||fighter_id==8): \
    ((flag)==FT_BOMB||(flag)==FT_SLAM_JUMP||(flag)==FT_TELEPORT_BEHIND)?fighter_id==4: \
    ((flag)==FT_BIKE_CARRY||(flag)==FT_RANGED_FLIGHT||(flag)==FT_DRAGON)?fighter_id==5:0;})
static void FighterFlags(void){}
/* Extra roster-specific behavior: Stryker's shot is a lobbed grenade (shot kind 16) that
   bursts in the lineup explosion where it strikes. */
#define FighterGrenade(i) (mk_fighter[i]==7)
/* Smoke's spear (shot kind 17, projectile 18) pulls its victim in, and his
   up-up-run program turns him invisible. */
#define FighterSmoke(i) (mk_fighter[i]==8)
/* Each announcer and move-sound group keeps one clip per fighter after its
   base; Smoke's four follow the table, in base order (11, 18, 29, 36). */
static __attribute__((noinline)) u8 FighterSfx(u8 f,u8 base){return f==8?MK_SMOKE_SFX-1+(base>>3):base+f;}
