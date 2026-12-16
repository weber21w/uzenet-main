#pragma once
#include "sim.h"

/* Native states 30/11; the caller supplies projected center coordinates
   relative to the deterministic shared camera. Begin retains the world pose. */
void MmRespawnBegin(Simulation *s,uint8_t seat,uint8_t debit);
/* Native A8/B6/B7 transport entry. Reuses E0/DE in attempt/timer. */
void MmTransportBegin(Simulation *s,uint8_t seat,uint8_t type);
void MmRespawnTick(Simulation *s,uint8_t seat,int16_t y,int16_t other_y);
uint8_t MmRespawnOffscreen(uint8_t course,int16_t y);
uint8_t MmRespawnOverlap(const Simulation *s,uint8_t seat);
int8_t MmCameraDirection(uint8_t course,int16_t a,int16_t b,uint8_t active);
void MmCameraInit(Simulation *s,uint16_t height);
void MmCameraStep(Simulation *s,uint16_t height);
uint8_t SimVisible(const MmSimulationView *s,uint8_t seat);
