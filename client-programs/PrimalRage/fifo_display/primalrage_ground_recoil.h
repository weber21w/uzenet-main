/* Ordinary arcade $15B78/$16118 seed and $1FF40 friction, in native Q6.
 * Grounded contacts only. The caller supplies the pre-contact combo count,
 * attack attribute byte 3 and actual source facing. Animation completion
 * clears the velocity; body separation and wall transfer are separate work.
 * No persistent state, drawing metadata, IRQ masking or waiting. */
#ifndef PRIMAL_GROUND_RECOIL_H
#define PRIMAL_GROUND_RECOIL_H
#include <stdint.h>

static uint8_t PrimalGroundRecoilAllowed(uint8_t identity,uint8_t prior_hits,uint8_t guarded){
    return guarded||prior_hits||(identity!=1&&identity!=2&&identity!=6);
}
static int16_t PrimalGroundRecoilSeed(uint8_t identity,uint8_t prior_hits,
                                    uint8_t guarded,uint8_t modifier,uint8_t face){
    if(!PrimalGroundRecoilAllowed(identity,prior_hits,guarded))return 0;
    int16_t velocity=200+(uint16_t)modifier;
    return face?-velocity:velocity;
}

static int16_t PrimalGroundRecoilStep(int16_t *velocity){
    int16_t step=*velocity;
    *velocity=step>0?(step>10?step-10:0):(step< -10?step+10:0);
    return step;
}

/* Reachable attack modifiers are 0/20/30/40/100. A nonzero byte stores
 * modifier+1 and facing, so existing rollback bytes can hold the motion.
 * Contact age zero includes the initial integration field. */
static int16_t PrimalGroundRecoilAt(uint8_t encoded,uint8_t age){
    int16_t velocity=199+(encoded&127)-(uint16_t)age*10;
    if(velocity<0)velocity=0;
    return encoded&128?-velocity:velocity;
}
#endif
