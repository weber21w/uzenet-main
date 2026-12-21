/* Reference implementation of C1:EF44-EFDE. Coordinates retain the SNES's
 * 24-bit position (16-bit pixel coordinate plus 8-bit fraction). This is a
 * recovery/test model, not the AVR gameplay state representation. */
#ifndef SFA2_REACTION_PHYSICS_MODEL_H
#define SFA2_REACTION_PHYSICS_MODEL_H
#include <stdint.h>
typedef struct {
    uint32_t x,y;
    int16_t vx,vy,ax,ay;
} ReactionPhysics;
static inline int16_t ReactionSigned(uint16_t n){
    return n<=32767?(int16_t)n:(int16_t)((int32_t)n-65536);
}
static inline void ReactionAdvance(ReactionPhysics *r){
    r->x=(r->x+(uint32_t)(int32_t)r->vx)&0xffffffUL;
    r->y=(r->y-(uint32_t)(int32_t)r->vy)&0xffffffUL;
    r->vx=ReactionSigned((uint16_t)((int32_t)r->vx+r->ax));
    r->vy=ReactionSigned((uint16_t)((int32_t)r->vy+r->ay));
}
#endif
