#ifndef SFA2_SEQUENCE_MOVES_H
#define SFA2_SEQUENCE_MOVES_H
#include "super_moves.h"
#include "fighter_registry.h"
#ifdef __AVR__
#include "fighter_registry_assets.h"
#endif
#if SFA2_GAME_CORE
void FighterSelect(void);
#else
static inline void FighterSelect(void){
 if(game_opponent>=FIGHTER_COUNT)game_opponent=0;
 if(game_player>=FIGHTER_COUNT)game_player=0;
 for(uint8_t slot=0;slot<2;slot++){
  FighterDefinition d;uint8_t identity=FighterIdentity(slot);
#ifdef __AVR__
  AudioRead(FIGHTER_REGISTRY_OFFSET+(uint16_t)identity*sizeof d,&d,sizeof d);
#else
  d=fighter_definitions[identity];
#endif
  selected_fighters[slot]=(SelectedFighter){d.pose_base,d.bank,d.combat,d.shots,d.attributes,d.projectile,d.high_shot_height,d.low_shot_height};
 }
}
#endif
#ifdef __AVR__
/* combat.S shares the address setup and keeps the AudioRead raster guard. */
void SequenceRead(uint8_t slot,uint16_t offset,void *dst,uint8_t n);
#else
static __attribute__((noinline)) void SequenceRead(uint8_t slot,uint16_t offset,void *dst,uint8_t n){
 /* Native fixture bank; generated records are byte-identical to the SPI bank. */
 memcpy(dst,sequence_bank_data+selected_fighters[slot].bank-FIGHTER_SEQUENCE_BASE+offset,n);
}
#endif
typedef struct {uint8_t gain,cost,voice,level,shot,contacts;} SequenceAction;
/* Level bit 4 gates two optional {age,event} pairs after 98 action rows.
 * Actual attack level remains in bits 0..3; no live cue state is retained. */
enum {SEQUENCE_VOICE_CUE=16,SEQUENCE_ACTION_COUNT=98};
enum {TAUNT_MOVE=98,TAUNT_HEADER_OFFSET=98*6};
#ifdef __AVR__
void TauntRead(uint8_t slot,uint16_t offset,void *dst,uint8_t n);
#else
static inline void TauntRead(uint8_t slot,uint16_t offset,void *dst,uint8_t n){
 SequenceRead(slot,selected_fighters[slot].attributes+TAUNT_HEADER_OFFSET+offset,dst,n);
}
#endif
#if SFA2_SEQUENCE_EXEC
SequenceAction SequenceActionAt(uint8_t slot,uint8_t move);
#else
static inline SequenceAction SequenceActionAt(uint8_t slot,uint8_t move){SequenceAction a;SequenceRead(slot,selected_fighters[slot].attributes+(uint16_t)move*sizeof a,&a,sizeof a);return a;}
#endif
typedef struct {uint16_t first,count;} SequenceProfile;
#ifdef __AVR__
typedef char SequenceProfileSize[sizeof(SequenceProfile)==4?1:-1];
typedef char SequenceFrameSize[sizeof(SuperFrame)==5?1:-1];
typedef char SequenceScratchFits[COMBAT_SEQUENCE_OFFSET+sizeof(SuperFrame)<=COMBAT_SELECTED_OFFSET?1:-1];
SequenceProfile SequenceProfileAt(uint8_t slot,uint8_t move);
SuperFrame SequenceFrameAt(uint8_t slot,uint8_t move,uint16_t age);
#else
static inline SequenceProfile SequenceProfileAt(uint8_t slot,uint8_t move){
 uint8_t b[4];if(move==TAUNT_MOVE)TauntRead(slot,0,b,4);else SequenceRead(slot,(uint16_t)move*4,b,4);SequenceProfile p={b[0]|((uint16_t)b[1]<<8),b[2]|((uint16_t)b[3]<<8)};return p;
}
static inline SuperFrame SequenceFrameAt(uint8_t slot,uint8_t move,uint16_t age){
 SequenceProfile p=SequenceProfileAt(slot,move);if(age)age--;if(age>=p.count)age=p.count-1;
 SuperFrame f;SequenceRead(slot,392+(uint16_t)(p.first+age)*5,&f,5);return f;
}
#endif
#if SFA2_SEQUENCE_EXEC
void SequenceCombatRead(uint8_t slot,uint8_t index,void *dst,uint8_t n);
#else
static inline void SequenceCombatRead(uint8_t slot,uint8_t index,void *dst,uint8_t n){
 extern void SequenceCombatReadNative(uint8_t,uint8_t,void *,uint8_t);
 SequenceCombatReadNative(slot,index,dst,n);
}
#endif
#if SFA2_SEQUENCE_EXEC
void SequenceShotRead(uint8_t slot,uint8_t strength,uint8_t offset,void *dst,uint8_t n);
#else
static __attribute__((noinline)) void SequenceShotRead(uint8_t slot,uint8_t strength,uint8_t offset,void *dst,uint8_t n){
 uint16_t address=selected_fighters[slot].shots;
 if(FighterIdentity(slot)==12){
  uint8_t age=game.projectile[slot].life==255?0:254-game.projectile[slot].life;
  SequenceRead(slot,address+(uint16_t)strength*512+(uint16_t)age*2,&address,2);
 }else address+=(uint16_t)strength*23;
 SequenceRead(slot,address+offset,dst,n);
}
#endif
#if SFA2_SEQUENCE_EXEC
uint16_t SequenceShotWord(uint8_t slot,uint8_t strength,uint8_t offset);
#else
static __attribute__((noinline)) uint16_t SequenceShotWord(uint8_t slot,uint8_t strength,uint8_t offset){uint16_t v;SequenceShotRead(slot,strength,offset,&v,2);return v;}
#endif
static inline uint16_t SequenceShotSpeed(uint8_t slot,uint8_t strength){return (SequenceShotWord(slot,strength,17)*25UL+64)/128;}
static inline void SequenceShotImpactLoad(uint8_t slot,uint8_t strength,SpecialImpact *v){SequenceShotRead(slot,strength,0,v,sizeof *v);}
static __attribute__((noinline,unused)) SpecialImpact SequenceShotImpact(uint8_t slot,uint8_t strength){SpecialImpact v;SequenceShotImpactLoad(slot,strength,&v);return v;}
#if SFA2_SEQUENCE_EXEC
ProjectileFrame SequenceShotFrame(uint8_t slot,uint8_t strength);
#else
static __attribute__((noinline,unused)) ProjectileFrame SequenceShotFrame(uint8_t slot,uint8_t strength){ProjectileFrame f;f.impact=0;SequenceShotRead(slot,strength,13,&f.box,4);return f;}
#endif
#endif
