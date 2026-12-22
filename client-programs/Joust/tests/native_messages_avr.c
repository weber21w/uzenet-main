/* Real AVR assembly versus the retained C, including every game RAM byte. */
#include <string.h>
#include <avr/io.h>
#include "joust7800_config.h"
#include "joust7800_game.h"
#include "joust7800_ram.h"
struct {u8 before[4],bytes[JOUST7800_RAM_SIZE],after[4];}
 world __attribute__((section(".bss.fixture_world")));
__asm__(".global ram\n.set ram,world+4");
u8 CpuCarryFlag;
#define ClearHudDisplayStringBuffer ReferenceClearHudDisplayStringBuffer
#define DisplayGameMessage ReferenceDisplayGameMessage
#define ManageMessageTimers ReferenceManageMessageTimers
#define ProcessScorePopups ReferenceProcessScorePopups
#include "../src/hud_messages.c"
#undef ClearHudDisplayStringBuffer
#undef DisplayGameMessage
#undef ManageMessageTimers
#undef ProcessScorePopups
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 enemy_result,enemy_marker;
volatile u16 enemy_case,enemy_difference;
static u16 seed;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static void run(u8 reference,u8 argument){
#if defined(ENEMY_CLEAR_TEST)
 (void)argument;
 if(reference)ReferenceClearHudDisplayStringBuffer();else ClearHudDisplayStringBuffer();
#elif defined(ENEMY_SCHEDULE_TEST)
 if(reference)ReferenceDisplayGameMessage(argument);else DisplayGameMessage(argument);
#elif defined(ENEMY_POPUPS_TEST)
 (void)argument;
 if(reference)ReferenceProcessScorePopups();else ProcessScorePopups();
#else
 (void)argument;
 if(reference)ReferenceManageMessageTimers();else ManageMessageTimers();
#endif
}
int main(void){
 static const u8 pending[] PROGMEM={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,63,127,128,255};
 static const u8 timer[] PROGMEM={0,1,2,3,60,127,128,240,254,255};
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  u16 pass=enemy_case+ENEMY_CASE_START;seed=pass+7;
  for(u16 n=0;n<sizeof ram;n++)ram[n]=next();
  for(u8 line=0;line<4;line++){
   W8(MessageLine0Enable+line,255);W8(MessageLine0Timer+line,255);
  }
  W8(LevelBCD,pass>>3);
#if defined(ENEMY_MANAGE_TEST)
  u8 line=pass/6144;
  W8(MessageLine0Enable+line,pgm_read_byte(pending+pass%24));
  W8(MessageLine0Timer+line,(pass/24)&255);
#elif defined(ENEMY_COMBINED_TEST)
  for(u8 line=0;line<4;line++){
   W8(MessageLine0Enable+line,pgm_read_byte(pending+(pass+line*13)%24));
   W8(MessageLine0Timer+line,pgm_read_byte(timer+((pass>>(2*line))+line)%10));
  }
#elif defined(ENEMY_IDLE_TEST)
  for(u8 line=0;line<4;line++)W8(MessageLine0Timer+line,128|((pass+line*17)&127));
#elif defined(ENEMY_EXPIRY_TEST)
  for(u8 line=0;line<4;line++)W8(MessageLine0Timer+line,(pass&(1u<<line))?1:0);
#elif defined(ENEMY_POPUPS_TEST)
  W8(ScorePopup_ActiveTimerBase+pass/256,pass&255);
#endif
  memset(world.before,0x5c,4);memset(world.after,0xc5,4);
  memcpy(expected,ram,sizeof ram);CpuCarryFlag=(pass>>8)&1;
  enemy_marker=1;run(0,pass);enemy_marker=2;
  u8 zero;__asm__ volatile("mov %0,r1\nclr r1":"=r"(zero));
  if(zero || CpuCarryFlag!=((pass>>8)&1)){enemy_difference=65535;goto fail;}
  for(u8 n=0;n<4;n++)if(world.before[n]!=0x5c || world.after[n]!=0xc5){enemy_difference=65534;goto fail;}
  for(u16 n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  enemy_marker=3;run(1,pass);enemy_marker=4;
  for(u16 n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){enemy_difference=n;goto fail;}
  for(u8 n=0;n<4;n++)if(world.before[n]!=0x5c || world.after[n]!=0xc5){enemy_difference=65534;goto fail;}
 }
 enemy_result=0xa5;for(;;){}
fail:enemy_result=0x5a;for(;;){}
}
