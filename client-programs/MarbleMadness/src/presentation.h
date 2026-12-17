#pragma once
#include <stdint.h>
typedef struct __attribute__((packed)) {
    uint8_t xy[2][16],angle[2];
    uint16_t last[2],frame;
    uint8_t active,visible,clock,frozen;
} MmParticlePresentation;
extern MmParticlePresentation direct_particles;
void MmParticlePositions(uint8_t *,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
void MmParticlesReset(void);
void MmParticlesBegin(uint16_t,uint8_t,uint8_t);
void MmParticlesPlayer(uint8_t,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
void MmParticlesEnd(void);
uint8_t MmParticlesEmit(uint8_t *,uint8_t,uint8_t);
