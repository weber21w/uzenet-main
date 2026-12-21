#ifndef SFA2_FIGHTER_REGISTRY_H
#define SFA2_FIGHTER_REGISTRY_H
#include <stdint.h>
#include <stddef.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#endif
#include "combat_scratch.h"
typedef struct __attribute__((packed)) {
 uint16_t pose_base;
 uint32_t bank;
 uint16_t frames,combat,shots,attributes;
 uint32_t projectile;
 uint8_t engine,voice,high_shot_height,low_shot_height;
} FighterDefinition;
typedef char FighterDefinitionSize[sizeof(FighterDefinition)==22?1:-1];
/* Runtime keeps both selected banks; the canonical 98-profile directory is 392 bytes. */
typedef struct __attribute__((packed)) {
 uint16_t pose_base;
 uint32_t bank;
 uint16_t combat,shots,attributes;
 uint32_t projectile;
 uint8_t high_shot_height,low_shot_height;
} SelectedFighter;
typedef char SelectedFighterSize[sizeof(SelectedFighter)==COMBAT_SELECTED_BYTES?1:-1];
#ifdef __AVR__
extern uint8_t walk_cache[];
typedef char SelectedFighterBankOffset[offsetof(SelectedFighter,bank)==2?1:-1];
/* Row compositor [0,200), both selected banks [200,236), table cache [240,256). */
#define selected_fighters ((SelectedFighter *)(walk_cache+COMBAT_SELECTED_OFFSET))
#else
extern SelectedFighter selected_fighters[2];
#endif
extern uint8_t game_opponent;
extern uint8_t game_player;
#include "fighter_registry_data.h"
#include "roster_config.h"
#include "campaign_order.h"
extern uint8_t game_campaign,game_mode;
/* Reserve the original final opponent for the end of a solo campaign. */
static inline uint8_t FighterOpponent(uint8_t match){
    if(game_campaign&&!game_mode&&match<18&&game_player<18){
#ifdef __AVR__
        static const uint8_t finals[] PROGMEM={SFA2_CAMPAIGN_FINALS};
        uint8_t final=pgm_read_byte(finals+game_player);
#else
        static const uint8_t finals[]={SFA2_CAMPAIGN_FINALS};
        uint8_t final=finals[game_player];
#endif
        if(final!=255){
            if(match==17)return final;
            uint8_t index=final<3?(final+2)%3:final;
            if(match>=index)match++;
        }
    }
    if(match>=3)return match;
    return ++match==3?0:match;
}
/* Share the roster lookup instead of expanding it at every combat call site. */
uint8_t FighterIdentity(uint8_t slot) __attribute__((pure));
static inline uint8_t FighterStyle(uint8_t slot){return FighterIdentity(slot)!=0;}
static inline uint8_t SequenceFighter(uint8_t slot){return FighterIdentity(slot)>=2;}
static inline uint8_t FighterVoiceBank(uint8_t slot){return FighterIdentity(slot);}
static inline uint8_t FighterShotHeight(uint8_t slot,uint8_t shot){return shot>=3&&shot<6?selected_fighters[slot].low_shot_height:selected_fighters[slot].high_shot_height;}
#endif
