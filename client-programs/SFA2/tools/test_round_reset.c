/* Compare the compact reset with the preceding release, byte for byte.
 * Packed native structs mirror the AVR layout, including persistent bytes. */
#pragma pack(push,1)
#include "../fifo_display/game.c"
#pragma pack(pop)
#include <assert.h>
#include <stdio.h>
static void PreviousRound(void){
    game_cpu_defer=cpu_due=shot_super=game_super_ko=0;
    memset(game_sfx,0,sizeof game_sfx);memset(game_meter_flash,0,sizeof game_meter_flash);
    game_seconds=99;round_subsecond=60;round_timeout=0;
    memset(command_motion,0,sizeof command_motion);memset(sequence_age_high,0,sizeof sequence_age_high);memset(sequence_air_bias,0,sizeof sequence_air_bias);
    memset(game.dizzy,0,sizeof game.dizzy);memset(game.dizzy_timer,0,sizeof game.dizzy_timer);
    game.dizzy_pending=game.throw_flags=0;
    memset(roll_motion,0,sizeof roll_motion);memset(roll_buffer,0,sizeof roll_buffer);
#if SFA2_FULL_ROSTER
    memset(gen_countdown,0,sizeof gen_countdown);
#endif
    presentation_mode=presentation_mask=0;
    for(uint8_t i=0;i<2;i++){
        uint8_t wins=game.fighter[i].wins;
        game_display_wins[i]=wins;
        memset(&game.fighter[i],0,sizeof(Fighter));
        game.fighter[i].wins=wins;game.fighter[i].hp=G_MAX_HP;
        game.fighter[i].x=i?160:64;game.fighter[i].face=i;
        game.dizzy_threshold[i]=InteractionAt(i).threshold;
    }
    game.round_delay=game.hitstop=ko_slow=ko_divider=0;
    memset(super_motion,0,sizeof(super_motion));
    memset(sequence_move,0,sizeof(sequence_move));
    memset(sequence_action,0,sizeof(sequence_action));
    memset(super_frame,0,sizeof(super_frame));
    memset(game.jump_dx,0,sizeof(game.jump_dx));
    memset(game.pending_special,0,sizeof(game.pending_special));
    memset(game.pending_normal,0,sizeof(game.pending_normal));
    memset(game.projectile,0,sizeof(game.projectile));
    memset(game.motion,0,sizeof(game.motion));
    game.motion[0].random=FighterIdentity(0)>=3?0:37;game.motion[1].random=FighterIdentity(1)>=3?0:83;
    memset(game.special_strength,0,sizeof(game.special_strength));
    memset(game.qcb,0,sizeof(game.qcb));
    memset(game.shot_fraction,0,sizeof(game.shot_fraction));
    memset(shot_wait,0,sizeof(shot_wait));shot_released=game_meter_event=0;
    memset(game.shot_strength,0,sizeof(game.shot_strength));
    memset(game.special_contacts,0,sizeof(game.special_contacts));
    memset(game.knockdown_ticks,0,sizeof(game.knockdown_ticks));
    memset(game.special_push,0,sizeof(game.special_push));
    memset(game.special_hurt,0,sizeof(game.special_hurt));
    memset(game.air_guard,0,sizeof(game.air_guard));
    memset(game.hit_age,0,sizeof(game.hit_age));
    memset(game.air,0,sizeof(game.air));
    memset(game.juggle_hits,0,sizeof(game.juggle_hits));
    memset(game.reaction,0,sizeof(game.reaction));
    memset(game.combo_hits,0,sizeof(game.combo_hits));
}
int main(void){
 unsigned cases=0;
 for(unsigned id=0;id<FIGHTER_COUNT;id++)if(FighterEnabled(id))for(unsigned seed=1;seed<5;seed++){
  game_player=id;game_opponent=0;game_campaign=0;game_menu=0;GameReset();
  memset(&game,seed*37,sizeof game);memset(&round_trackers,seed*11,sizeof round_trackers);
  PreviousRound();Game expected=game;struct RoundTrackers trackers=round_trackers;
  memset(&game,seed*37,sizeof game);memset(&round_trackers,seed*11,sizeof round_trackers);
  Round();assert(!memcmp(&game,&expected,sizeof game));assert(!memcmp(&round_trackers,&trackers,sizeof trackers));cases++;
 }
 printf("PASS: %u round resets match the previous release; wins, meter, RNG and persistent fractions retained\n",cases);
}
