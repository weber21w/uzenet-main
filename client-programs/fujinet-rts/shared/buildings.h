#ifndef RTS_BUILDINGS_H
#define RTS_BUILDINGS_H
#include <stdint.h>
#include "roster.h"
enum {B_HALL,B_HOUSE,B_BARRACKS,B_RANGE,B_STABLE,B_WORKSHOP,B_DOCK,B_TYPES};
static uint8_t rBWidth(uint8_t t){return t==B_HALL?3:2;}
static uint8_t rBHeight(uint8_t t){(void)t;return 2;}
static uint8_t rBHp(uint8_t t){return t==B_HALL?50:t==B_HOUSE?24:40;}
static uint8_t rBCost(uint8_t t){return t==B_HOUSE?40:t==B_BARRACKS || t==B_RANGE?80:t==B_STABLE?100:t==B_WORKSHOP?140:t==B_DOCK?100:0;}
static uint8_t rBWork(uint8_t t){return t==B_HOUSE?4:t==B_BARRACKS || t==B_RANGE?8:t==B_STABLE?10:12;}
static uint8_t rBTile(uint8_t t){return t==B_HALL?11:7;}
static uint8_t rBKind(uint8_t t){return t==B_HALL?11:t==B_HOUSE?7:t+16;}
static uint8_t rBFromKind(uint8_t k){return k==11?B_HALL:k==7?B_HOUSE:k>=18 && k<=22?k-16:255;}
static uint8_t rTrainSite(uint8_t t){return rShip(t)?B_DOCK:t==VILLAGER?B_HALL:t==PIKEMAN?B_BARRACKS:t==ARCHER || t==SKIRMISHER?B_RANGE:t==SCOUT || t==KNIGHT?B_STABLE:B_WORKSHOP;}
#endif
