/* Exercise production event/queue code; mock only the SPI bus and audio ISR. */
#include <assert.h>
#include <stdio.h>
#define SFA2_PLAYABLE 1
#include "../fifo_display/audio.c"
u8 SREG,OCR2A,GPIOR0,GPIOR1,GPIOR2;
Game game;
SelectedFighter selected_fighters[2];
u8 game_sfx[2],game_meter_flash[2],game_super_ko;
u8 game_voice[2],game_meter_event,game_opponent,game_player,game_menu,game_pause;
u8 game_seconds,game_mode,game_fight_voice,game_gui_sound;
u16 game_prefight;
static u8 cue,super_pause=1,mapped_event=255;
u16 ReadJoypad(u8 pad){(void)pad;return 0;}
u8 GameRoundBanner(void){return cue;}
u8 GameSuperPause(void){return super_pause;}
void AudioRead(u32 address,void *dst,u16 count){
 memset(dst,0,count);
 if(address>=AUDIO_DESCRIPTOR_OFFSET&&address<AUDIO_DESCRIPTOR_OFFSET+AUDIO_SFX_COUNT*8UL){
  Effect e={123,16,0,0};assert(count==8);memcpy(dst,&e,8);
 }else if(address>=AUDIO_VOICE_OFFSET&&address<AUDIO_VOICE_OFFSET+FIGHTER_COUNT*VOICE_COUNT){
  *(u8 *)dst=(address-AUDIO_VOICE_OFFSET)%VOICE_COUNT==mapped_event?1:255;
 }
}
static void reset(void){
 AudioStop();memset(&game,0,sizeof game);game.fighter[0].hp=game.fighter[1].hp=144;
 game_voice[0]=game_voice[1]=255;game_sfx[0]=game_sfx[1]=0;game_meter_event=game_menu=game_pause=game_mode=0;
 game_gui_sound=0;game_seconds=99;cue=0;mapped_event=255;audio_effects=0;audio_sfx_last=255;
}
static void finish(void){AudioCancel(0);AudioCancel(1);}
static void expect(u8 id){u16 before=audio_effects;AudioTick();assert(audio_effects==before+1);assert(audio_sfx_last==id);assert(spiram_adpcm_sfx_active[audio_sfx_lane]==2);finish();}
int main(void){
 assert(sizeof(Effect)==8);
 for(u8 n=1;n<=3;n++){
  reset();spiram_adpcm_sfx_active[0]=1;cue=n;AudioGameEvents();AudioGameEvents();
  cue=4;AudioGameEvents();assert(game_fight_voice==1);
  for(u8 t=0;t<60;t++)AudioTick();assert(!audio_effects);
  finish();expect(ANNOUNCER_ROUND);expect(ANNOUNCER_ROUND+n);
  assert(game_fight_voice==1);expect(ANNOUNCER_FIGHT);assert(game_fight_voice==2);
  AudioTick();assert(!game_fight_voice&&audio_effects==3);
 }
 reset();game.fighter[1].hp=0;game_voice[1]=mapped_event=VOICE_DEFEAT;
 AudioGameEvents();expect(1); /* Defeat voice gets the grace period. */
 for(u8 t=0;t<28;t++)AudioTick();assert(audio_effects==1);
 expect(ANNOUNCER_KO);AudioGameEvents();AudioTick();assert(audio_effects==2);
 reset();game.fighter[0].hp=game.fighter[1].hp=0;AudioGameEvents();
 for(u8 t=0;t<29;t++)AudioTick();expect(ANNOUNCER_KO);expect(ANNOUNCER_DRAW_GAME);
 reset();game_seconds=0;AudioGameEvents();expect(ANNOUNCER_TIME_OVER);expect(ANNOUNCER_DRAW_GAME);
 reset();game_seconds=0;game.fighter[1].hp=10;game_voice[0]=mapped_event=VOICE_VICTORY;
 game.round_delay=1;AudioGameEvents();assert(game.round_delay==2);
 expect(ANNOUNCER_TIME_OVER);expect(ANNOUNCER_YOU_WIN);expect(1);
 game.round_delay=1;spiram_adpcm_sfx_active[1]=2;AudioGameEvents();assert(game.round_delay==2);
 game.round_delay=1;finish();AudioGameEvents();assert(game.round_delay==1);
 reset();game_voice[0]=VOICE_VICTORY;AudioGameEvents();expect(ANNOUNCER_YOU_WIN);
 reset();game_mode=1;game_voice[1]=VOICE_VICTORY;AudioGameEvents();expect(ANNOUNCER_YOU_WIN);
 reset();game_voice[1]=VOICE_VICTORY;AudioGameEvents();AudioTick();assert(!audio_effects);
 reset();game.match_over=2;game_voice[1]=VOICE_VICTORY;AudioGameEvents();expect(ANNOUNCER_GAME_OVER);
 reset();cue=1;game_pause=1;AudioGameEvents();AudioTick();assert(!audio_effects);
 game_pause=0;AudioGameEvents();expect(ANNOUNCER_ROUND);AudioStop();AudioTick();assert(audio_effects==1);
 reset();mapped_event=VOICE_SUPER;game_voice[0]=VOICE_SUPER;game_sfx[0]=SFX_SUPER_CHARGE;
 game_sfx[1]=SFX_BLOCK_HARD;AudioGameEvents();AudioTick();
 assert(audio_effects==2&&spiram_adpcm_sfx_active[0]==2&&spiram_adpcm_sfx_active[1]==2);
 assert(audio_sfx_lane==1&&audio_sfx_last==MISC_BLOCK_HARD&&voice_request[0]==1);
 super_pause=0;expect(1);assert(audio_sfx_lane==0);super_pause=1;
 reset();game_sfx[1]=SFX_HIT_HARD2;game_meter_event=2;AudioGameEvents();
 expect(MISC_HIT_HARD2);assert(audio_sfx_lane==1);expect(MISC_SUPER_LEVEL);assert(audio_sfx_lane==1);
 reset();spiram_adpcm_sfx_active[0]=spiram_adpcm_sfx_active[1]=1;
 game_sfx[1]=SFX_DIZZY;AudioGameEvents();expect(MISC_DIZZY);assert(audio_sfx_lane==1);
 reset();game_sfx[0]=SFX_SUPER_KO;AudioGameEvents();expect(MISC_SUPER_KO);
 reset();cue=4;AudioGameEvents();AudioTick();assert(announcer_playing);
 game_sfx[0]=SFX_HIT_LIGHT;game_sfx[1]=SFX_HIT_MED;AudioGameEvents();AudioTick();
 assert(audio_sfx_lane==1&&audio_sfx_last==MISC_HIT_MED&&effect_request[0]==SFX_HIT_LIGHT);
 finish();expect(MISC_HIT_LIGHT);
 reset();game_pause=1;game_gui_sound=1;AudioGameEvents();
 assert(!game_gui_sound);expect(MISC_GUI_MOVE);AudioGameEvents();AudioTick();assert(audio_effects==1);
 reset();game_gui_sound=2;AudioStop();AudioGameEvents();expect(MISC_GUI_SELECT);
 AudioGameEvents();AudioTick();assert(audio_effects==1);
 /* Repeated menu movement restarts immediately, without waiting for EOF. */
 for(u8 menu=1;menu<=2;menu++){
  reset();game_menu=menu;game_gui_sound=1;AudioGameEvents();AudioTick();
  assert(audio_effects==1&&spiram_adpcm_sfx_active[0]);
  sfx_left[0]=1;game_gui_sound=1;AudioGameEvents();
  assert(!spiram_adpcm_sfx_active[0]&&sfx_left[0]==0);
  AudioTick();assert(audio_effects==2&&audio_sfx_last==MISC_GUI_MOVE);
 }
 puts("PASS: pause navigation, consumed menu events, confirmation survives asset AudioStop");
 puts("PASS: independent fighter lanes, contact preemption, charge then voice, level gain queue, dizzy, super KO, announcer ownership");
 puts("PASS: ROUND+1/2/3 ordering under busy SFX, FIGHT lock, KO/defeat grace, double KO, TIME OVER, DRAW GAME, YOU WIN for either human, CPU GAME OVER, pause and abort");
}
