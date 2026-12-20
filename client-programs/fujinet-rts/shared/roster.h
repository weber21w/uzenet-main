#ifndef RTS_ROSTER_H
#define RTS_ROSTER_H
#include <stdint.h>
/* Stable type IDs; costs and timing are server rules, shared with menu previews. */
enum {VILLAGER,PIKEMAN,ARCHER,KNIGHT,RAM,SKIRMISHER,SCOUT,TREBUCHET,FISHING_SHIP,GALLEY,FIRE_SHIP,CANNON_GALLEY,R_TYPES};
static uint8_t rShip(uint8_t t){return t>=FISHING_SHIP && t<R_TYPES;}
static uint8_t rWorker(uint8_t t){return t==VILLAGER || t==FISHING_SHIP;}
static uint8_t rHp(uint8_t t){switch(t){case VILLAGER:return 12;case PIKEMAN:return 20;case ARCHER:return 14;case KNIGHT:return 32;case RAM:return 60;case SKIRMISHER:return 16;case SCOUT:return 22;case FISHING_SHIP:return 24;case GALLEY:return 36;case FIRE_SHIP:return 44;case CANNON_GALLEY:return 40;default:return 35;}}
static uint8_t rCostWood(uint8_t t){switch(t){case VILLAGER:return 0;case PIKEMAN:return 25;case ARCHER:return 45;case KNIGHT:return 40;case RAM:return 100;case SKIRMISHER:return 35;case SCOUT:return 30;case FISHING_SHIP:return 60;case GALLEY:return 90;case FIRE_SHIP:return 80;case CANNON_GALLEY:return 160;default:return 140;}}
static uint8_t rCostFood(uint8_t t){switch(t){case VILLAGER:return 50;case PIKEMAN:return 35;case ARCHER:return 25;case KNIGHT:return 100;case RAM:return 50;case SKIRMISHER:return 15;case SCOUT:return 45;case FISHING_SHIP:return 0;case GALLEY:return 30;case FIRE_SHIP:return 40;case CANNON_GALLEY:return 80;default:return 80;}}
static uint8_t rTrainTime(uint8_t t){switch(t){case VILLAGER:case SKIRMISHER:case SCOUT:return 6;case PIKEMAN:return 8;case ARCHER:return 10;case KNIGHT:return 16;case RAM:return 20;case FISHING_SHIP:return 8;case GALLEY:return 12;case FIRE_SHIP:return 14;case CANNON_GALLEY:return 30;default:return 28;}}
static uint8_t rMoveTime(uint8_t t){return t==SCOUT || t==KNIGHT?1:t==RAM || t==CANNON_GALLEY?3:t==TREBUCHET?4:2;}
static uint8_t rRange(uint8_t t){return t==CANNON_GALLEY?8:t==TREBUCHET?9:t==GALLEY?5:t==ARCHER?4:t==SKIRMISHER?3:1;}
static uint8_t rMinRange(uint8_t t){return t==CANNON_GALLEY?3:t==TREBUCHET?4:t==SKIRMISHER?2:0;}
static uint8_t rRanged(uint8_t t){return t==ARCHER || t==SKIRMISHER || t==TREBUCHET || t==GALLEY || t==CANNON_GALLEY;}
static uint8_t rNeedsSight(uint8_t t){return t==ARCHER || t==SKIRMISHER || t==GALLEY || t==CANNON_GALLEY;}
static uint8_t rCooldown(uint8_t t){return t==TREBUCHET || t==CANNON_GALLEY?6:t==RAM?4:2;}
static uint8_t rDamage(uint8_t a,uint8_t d,uint8_t building){
 uint8_t hit;
 if(rWorker(a))return 0;
 if(a==CANNON_GALLEY)return building?22:2;
 if(a==FIRE_SHIP)return !building && rShip(d)?12:1;
 if(a==GALLEY)return building?2:d==FIRE_SHIP?3:6;
 if(building)return a==TREBUCHET?20:a==RAM?15:a==KNIGHT?3:a==PIKEMAN?2:1;
 if(a==RAM || a==TREBUCHET)return 1;
 hit=a==PIKEMAN && (d==SCOUT || d==KNIGHT)?12:a==SKIRMISHER?(d==ARCHER?9:2):a==KNIGHT?((d==ARCHER || d==SKIRMISHER)?9:5):a==VILLAGER?1:3;
 if(rRanged(a) && (d==KNIGHT || d==RAM)){uint8_t armor=d==RAM?3:2;hit=hit>armor?hit-armor:1;}
 return hit;
}
#endif
