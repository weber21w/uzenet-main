/* ROM command patterns and transition masks are resident SPI data.
 * Only progress lives in SRAM, covered by the existing rollback snapshot. */
#include "primalrage_command_fsm.h"
#include "primalrage_basic_input.h"
#include "primalrage_commands_assets.h"
/* Reuse pre-palette alignment space; clocks are still reset/rolled back. */
static PrimalCommandState primal_commands[2][12] __attribute__((section(".bss.primal_state")))={{{0}}};
static __attribute__((noinline,noclone,pure)) uint8_t PrimalSpecialChord(uint16_t input){return !!(input&(G_B|G_Y))&&!!(input&(G_A|G_X));}
/* All seven command banks occupy one SPI page. Keep loop offsets 16-bit;
 * widening happens only at the foreground SPI call boundary. */
typedef char PrimalCommandPageFits[(PRIMAL_COMMAND_BASE&65535UL)==0&&7UL*PRIMAL_COMMAND_FIGHTER_BYTES<=65536UL?1:-1];
static uint16_t PrimalCommandOffset(uint8_t identity){return (uint16_t)identity*PRIMAL_COMMAND_FIGHTER_BYTES;}
#ifdef __AVR__
uint8_t PrimalNativeInput(uint16_t input,uint8_t face);
#else
static uint16_t PrimalNativeInput(uint16_t input,uint8_t face){
    uint16_t native=(input&G_B?1:0)|(input&G_Y?2:0)|(input&G_A?4:0)|(input&G_X?8:0);
    if(input&(face?G_RIGHT:G_LEFT))native|=16;
    if(input&(face?G_LEFT:G_RIGHT))native|=32;
    if(input&G_DOWN)native|=64;if(input&G_UP)native|=128;
    return native;
}
#endif
PRIMAL_PHASE_OPT static uint16_t PrimalCommandsUpdate(uint8_t i,uint16_t input,uint16_t edge){
    static const uint8_t counts[7] FLASH=PRIMAL_COMMAND_COUNTS;
    uint8_t identity=FighterIdentity(i),count=BYTE(counts[identity]);
    uint16_t sample=(uint16_t)PrimalNativeInput(input,GAME_SLOT(game.fighter,i).face)<<8;
    sample|=PrimalNativeInput(edge,GAME_SLOT(game.fighter,i).face);
    if(i&&!game_mode)sample=primal_cpu.sample;
    /* qcf.step caches only the first ready index; native timers remain in
     * primal_commands. The inherited qcf.timer byte has no PR consumer. */
    uint8_t pending=0;
    uint16_t address=PrimalCommandOffset(identity);
    for(uint8_t k=0;k<count;k++,address+=64){
        PRIMAL_AUDIO_SERVICE();AudioRead(PRIMAL_COMMAND_BASE+address,walk_cache,64);
        if(primal_finish[0]==PRIMAL_FINISH_WINDOW?(walk_cache[7]<50):(walk_cache[7]>=50))continue;
        /* The native selector scans state8 after this field's matcher.
         * Expiry has already run; a new completed pattern is usable now. */
        PrimalCommandStep(&primal_commands[i][k],(const PrimalCommandUnit *)(walk_cache+8),sample);
        if(!pending&&primal_commands[i][k].step==8)pending=k+1;
    }
    GAME_SLOT(game.motion,i).qcf.step=pending;
    return sample;
}
static const uint8_t primal_normal_ids[18] FLASH={0,1,16,2,3,17,8,9,20,10,11,21,12,13,22,14,15,23};
static uint8_t PrimalNativeMove(uint8_t i){
    uint8_t move=sequence_move[i],identity=FighterIdentity(i);
    if(move>=157)return 45;
    if(identity==3&&(move==150||move==151))return 34;
    if(move==95&&identity==1)return 33;if(move==96&&identity==5)return 37;if(move==97&&identity==6)return 32;
    if(move>=82&&move<=94)return move-82+32;
    static const uint8_t signature[7] FLASH={36,32,36,32,35,37,37};
    if(PrimalJumpMove(move)){if(!GAME_SLOT(game.fighter,i).air_attack||GAME_SLOT(game.fighter,i).air_attack==255)return 255;move=game.normal_move[i];}
    if(move>=6&&move<=23)return GAME_SLOT(sequence_action,i).level&128?19:BYTE(primal_normal_ids[move-6]);
    if(move==30||move==31)return BYTE(signature[FighterIdentity(i)]);
    return move;
}
static uint8_t PrimalSpecialSelect(uint8_t i,uint8_t ready,uint8_t gate,uint8_t jumping){
    uint8_t *pending_at=&GAME_SLOT(game.motion,i).qcf.step;
    uint8_t pending=*pending_at;
    if(!pending)return 255;
    if(!ready&&!gate&&!(jumping&&(!GAME_SLOT(game.fighter,i).air_attack||GAME_SLOT(game.fighter,i).air_attack==255)))return 255;
    uint8_t identity=FighterIdentity(i);
    uint16_t base=PrimalCommandOffset(identity);
    uint8_t *record=walk_cache;
    AudioRead(PRIMAL_COMMAND_BASE+(uint16_t)(base+(uint16_t)(pending-1)*64),record,8);
    if(!(record[1]&(uint8_t)(PrimalAirborne(i)?2:1)))return 255;
    uint8_t move=record[0],native=record[7];
    if(identity==1&&native==38&&!game.combo_hits[i^1])return 255;
    uint8_t current=ready?255:PrimalNativeMove(i);
    if(current<64){
        uint16_t allowed;AudioRead(PRIMAL_COMMAND_BASE+(uint16_t)(base+PRIMAL_COMMAND_TABLE_BYTES+(uint16_t)current*2),&allowed,2);
        if(!(allowed&(1<<(pending-1))))return 255;
    }
    PrimalCommandState *s=(PrimalCommandState *)((uint8_t *)primal_commands+(uint8_t)((uint8_t)(i*48)+(uint8_t)((pending-1)*4)));
    /* The otherwise unused header bytes hold the exact first-stage match
     * and following state, derived from the two original ROM units. */
    uint16_t sample=tick_scratch.events[i];

    s->partial=0;s->step=0;s->timer=3;
    uint16_t required=*(uint16_t *)(record+2);uint8_t held=sample>>8;
    if(!(held&record[4])&&(sample&required)==required){s->step=record[5];s->timer=record[6];}

    *pending_at=0;
    return move;
}
