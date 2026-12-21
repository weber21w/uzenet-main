#ifndef SFA2_SPECIAL_MOVES_H
#define SFA2_SPECIAL_MOVES_H
#include "motion_profiles.h"
#include "special_data.h"
#ifdef __AVR__
#include "special_assets.h"
#include "bus.h"
static inline uint8_t SpecialTableByte(uint32_t address){uint8_t v;AudioRead(address,&v,1);return v;}
#define SPECIAL_BYTE(table,index) SpecialTableByte(SPECIAL_TABLE_##table+(index))
#else
#define SPECIAL_BYTE(table,index) (table[index])
#endif
static inline void SpecialImpactLoad(uint8_t id,SpecialImpact *v){NormalRead(v,&special_impacts[id],sizeof *v);}
static inline SpecialImpact SpecialImpactId(uint8_t id){SpecialImpact v;SpecialImpactLoad(id,&v);return v;}
static inline void SpecialImpactAtLoad(uint8_t fighter,uint8_t move,uint8_t age,SpecialImpact *v){
    MotionProfile p=MotionProfileAt(fighter,move);
    if(age)age--;
    if(age>=p.count)age=p.count-1;
    SpecialImpactLoad(ImpactByte(&special_frame_impacts[p.first+age]),v);
}
static inline SpecialImpact SpecialImpactAt(uint8_t fighter,uint8_t move,uint8_t age){
    SpecialImpact v;SpecialImpactAtLoad(fighter,move,age,&v);return v;
}
static inline ProjectileProfile ShotProfile(uint8_t fighter,uint8_t strength){
    ProjectileProfile p;NormalRead(&p,&projectile_profiles[fighter*3+strength],sizeof p);return p;
}
static inline ProjectileFrame ShotFrame(uint8_t fighter,uint8_t strength,uint8_t age){
    if(strength>=3){ProjectileFrame f={ImpactByte(&super_shot_impacts[strength-3]),{16,0,21,10}};return f;}
    ProjectileProfile p=ShotProfile(fighter,strength);ProjectileFrame f;
    if(age)age--;
    if(age>=p.count)age=p.count-1;
    NormalRead(&f,&projectile_frames[p.first+age],sizeof f);return f;
}
static inline uint8_t SpecialDamageFrom(const SpecialImpact *v,uint8_t attacker_hp,uint8_t hp,uint8_t combo,uint8_t r1,uint8_t r2,uint8_t guard){
    int16_t base=v->impact.base+(int8_t)SPECIAL_BYTE(special_variance,(attacker_hp<48?v->impact.low_variance:v->impact.variance)*32+(r1&31));
    if(base<0)base=0;
    if(guard){if(!v->chip)return 0;base=(base+7)/8;}
    uint8_t defense=combo>=31?31:SPECIAL_BYTE(special_combo_defense,v->combo_bank*32+combo);
    if(hp<48)defense+=ImpactByte(&impact_low_health[r2&31]);
    if(defense>32)defense=32;
    return SPECIAL_BYTE(special_damage,(uint16_t)defense*SPECIAL_DAMAGE_COLUMNS+base);
}
static inline uint8_t SpecialDamage(SpecialImpact v,uint8_t attacker_hp,uint8_t hp,uint8_t combo,uint8_t r1,uint8_t r2,uint8_t guard){
    return SpecialDamageFrom(&v,attacker_hp,hp,combo,r1,r2,guard);
}
#endif
