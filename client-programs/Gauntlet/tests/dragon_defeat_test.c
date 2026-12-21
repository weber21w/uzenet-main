#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;
u8 dragon_scene,gauntlet_level,interaction_work;
static u8 heads[3],cursor,kinds[128],cache_valid;
static u8 sounds[256],music[256],step_number,erased,loaded,flushed;
static const u8 births[] PROGMEM={0,8,26,42,51,63,73,76,77,85,96,101,104,105,107,110,112,115,125};
volatile u16 failure,checks;
volatile u8 passed;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{++checks;if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
u8 DragonRead(u8 at){return at==0x8a?cursor:heads[at-0x80];}
void DragonWrite(u8 at,u8 value){if(at==0x8a)cursor=value;else heads[at-0x80]=value;}
void GameAudioStart(void){++music[step_number];}
void GameSound(u8 id){CHECK(id==0x15);++sounds[step_number];}
u8 TestRead(u16 at){
 CHECK(at>=(u16)(117746+441)&&at<(u16)(117746+457));
 u8 result=0;for(u8 i=0;i<19;i++){u8 b=pgm_read_byte(births+i);if((b>>3)==at-(u16)(117746+441))result|=1<<(b&7);}return result;
}
void NesCache(u8 mode){if(mode){CHECK(mode==1);cache_valid=1;++loaded;}else{CHECK(cache_valid);cache_valid=0;++flushed;}}
u8 NesReadSlow(u16 at){CHECK(cache_valid);return at>=0x500?200:kinds[at-0x400];}
u8 ObjectX(u8 slot){CHECK(cache_valid&&kinds[slot]==72);return 100;}
void LevelObject(u8 x,u8 y,u8 kind){CHECK(x==23&&y==50&&!kind);}
void EraseObject(u8 slot){CHECK(cache_valid&&(kinds[slot]==60||kinds[slot]==72));kinds[slot]=0;++erased;}
extern void DragonDefeatTick(void);
int main(void){
 static const u8 state[6]={0,127,128,191,192,255};
 /* Every alive/dead/latched combination, including unrelated lower bits. */
 for(u8 level=98;level<=99;level++)for(u8 busy=0;busy<2;busy++)
 for(u8 a=0;a<6;a++)for(u8 b=0;b<6;b++)for(u8 c=0;c<6;c++){
  gauntlet_level=level;interaction_work=busy;dragon_scene=0;
  heads[0]=state[a];heads[1]=state[b];heads[2]=state[c];
  sounds[0]=music[0]=0;
  u8 starts=level==99&&!busy&&!(heads[0]&64)&&(heads[0]&heads[1]&heads[2]&128);
  DragonDefeatTick();
  CHECK(dragon_scene==!!starts&&sounds[0]==!!starts&&music[0]==!!starts);
  if(starts)CHECK(heads[0]==192&&cursor==0);
 }
 dragon_scene=0;interaction_work=0;sounds[0]=music[0]=0;

 gauntlet_level=99;heads[0]=heads[1]=heads[2]=128;
 for(u8 i=0;i<128;i++)kinds[i]=i%5==0?60:i%7==0?72:18;
 u8 expected=0;for(u8 i=0;i<128;i++)expected+=kinds[i]!=18;
 interaction_work=1;DragonDefeatTick();CHECK(!dragon_scene&&!sounds[0]);interaction_work=0;
 gauntlet_level=98;DragonDefeatTick();CHECK(!dragon_scene);gauntlet_level=99;
 heads[1]=0;DragonDefeatTick();CHECK(!dragon_scene);heads[1]=128;
 DragonDefeatTick();CHECK(dragon_scene==1&&music[0]==1&&sounds[0]==1);
 for(step_number=1;step_number<=126;step_number++){
  cache_valid=0;DragonDefeatTick();CHECK(dragon_scene==step_number+1);CHECK(!loaded&&!flushed&&!erased);
  u8 sound=0;for(u8 i=1;i<19;i++)sound|=pgm_read_byte(births+i)==step_number;
  CHECK(sounds[step_number]==sound&&!music[step_number]);
 }
 for(;dragon_scene&&step_number<250;step_number++){cache_valid=0;DragonDefeatTick();}
 CHECK(!dragon_scene&&cursor==128&&erased==expected&&loaded==flushed);
 for(u8 i=0;i<128;i++)CHECK(kinds[i]==0||kinds[i]==18);
 for(u8 i=0;i<4;i++){DragonDefeatTick();CHECK(!sounds[step_number]&&!music[step_number]);}
 /* Empty body and a final-slot neck/tail must finish exactly once. */
 for(u8 layout=0;layout<4;layout++){
  memset(kinds,0,sizeof(kinds));
  if(layout)kinds[127]=layout==1?60:72;
  if(layout==3)kinds[0]=60;
  dragon_scene=127;cursor=0;erased=loaded=flushed=0;cache_valid=0;
  step_number=0;sounds[0]=music[0]=0;heads[0]=192;
  for(u8 i=0;i<3&&dragon_scene;i++)DragonDefeatTick();
  CHECK(!dragon_scene&&cursor==128&&loaded==flushed&&!cache_valid);
  CHECK(erased==(layout==3?2:!!layout)&&sounds[0]==1&&music[0]==1);
  DragonDefeatTick();CHECK(sounds[0]==1&&music[0]==1);
 }
 passed=1;test_done();for(;;);
}
