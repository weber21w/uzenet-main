#pragma once
#include <stdint.h>
typedef struct {uint8_t type,x,y;} OregonHuntScenery;
typedef struct __attribute__((packed)) {
    uint16_t hunter_x;
    uint8_t hunter_y,aim,count;
    OregonHuntScenery scenery[8];
} OregonHuntField;
void OregonHuntFieldInitialize(OregonHuntField *field,uint8_t random[6],uint8_t region);
uint8_t OregonHuntSceneryHeight(uint8_t type);
uint16_t OregonHuntSceneryOffset(uint8_t type);
typedef struct {int16_t x,y,x2,y2;} OregonHuntBox;
uint8_t OregonHuntFieldCollision(const OregonHuntField *field,const OregonHuntBox *candidate,OregonHuntBox *obstacle);
uint8_t OregonHuntSceneryCollision(const OregonHuntField *field,const OregonHuntBox *candidate,OregonHuntBox *obstacle);

uint16_t OregonHuntCorpseOffset(uint8_t type);
