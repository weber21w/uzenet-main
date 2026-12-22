/* Actual AVR leaves versus portable C, with shared RAM and boundary guards. */
#include <string.h>
#include <avr/io.h>
#include "joust7800_config.h"
#include "joust7800_ram.h"
#include "joust_prediction.h"
struct {u8 before[4],bytes[JOUST7800_RAM_SIZE],after[4];} world __attribute__((section(".bss.fixture_world")));
__asm__(".global ram\n.set ram,world+4");
u8 CpuCarryFlag;
#define JoustPreview_Supported ReferenceSupported
#define JoustPreview_Shallow ReferenceShallow
#define JoustPreview_Bounce ReferenceBounce
#define JoustPreview_Probe ReferenceProbe
#define JoustPreview_Advance ReferenceAdvance
#define JoustPreview_Input ReferenceInput
#define JoustPreview_Load ReferenceLoad
#define JoustPreview_Ground ReferenceGround
#define JoustPreview_Step ReferenceStep
#define JoustPreview_Build ReferenceBuild
#include "../joust_prediction.c"
#undef JoustPreview_Supported
#undef JoustPreview_Shallow
#undef JoustPreview_Bounce
#undef JoustPreview_Probe
#undef JoustPreview_Advance
#undef JoustPreview_Input
#undef JoustPreview_Load
#undef JoustPreview_Ground
/* Compile the existing pure physics helpers as independent AVR C. Other
 * gameplay sections are discarded by gc-sections. */
#undef JOUST_NATIVE_VIDEO
#define JOUST_NATIVE_VIDEO 0
#include "../src/physics.c"
struct {u8 before[4];JoustPreviewMotion value;u8 after[4];} pose;
static JoustPreviewMotion expected_pose;
struct {u8 before[4];JoustPreviewCollision value;u8 after[4];} collision;
static JoustPreviewCollision expected_collision;
static JoustPreviewCollision actual_collision;
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 enemy_result,enemy_marker;
volatile u16 enemy_case,enemy_difference;
static u16 seed;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static u8 run(u8 reference,u8 slot){
#if defined(ENEMY_SUPPORTED_TEST)
 (void)slot;return reference?ReferenceSupported(&pose.value):JoustPreview_Supported(&pose.value);
#elif defined(ENEMY_SHALLOW_TEST)
 return reference?ReferenceShallow(&pose.value,slot,&collision.value):JoustPreview_Shallow(&pose.value,slot,&collision.value);
#elif defined(ENEMY_BOUNCE_TEST)
 if(reference)ReferenceBounce(&pose.value,slot,&collision.value);else JoustPreview_Bounce(&pose.value,slot,&collision.value);
#elif defined(ENEMY_PROBE_TEST) || defined(ENEMY_PROBE_EDGES_TEST)
 return reference?ReferenceProbe(&pose.value,slot,&collision.value):JoustPreview_Probe(&pose.value,slot,&collision.value);
#elif defined(ENEMY_ADVANCE_TEST)
 return reference?ReferenceAdvance(&pose.value,slot):JoustPreview_Advance(&pose.value,slot);
#elif defined(ENEMY_INPUT_TEST)
 if(reference)ReferenceInput(&pose.value,slot);else JoustPreview_Input(&pose.value,slot);
#elif defined(ENEMY_LOAD_TEST)
 if(reference)ReferenceLoad(&pose.value,slot);else JoustPreview_Load(&pose.value,slot);
#else
 (void)slot;
 if(reference)ReferenceGround(&pose.value);else JoustPreview_Ground(&pose.value);
#endif
 return 1;
}
int main(void){
 for(enemy_case=0;enemy_case<ENEMY_CASE_COUNT;enemy_case++){
  u16 pass=enemy_case+ENEMY_CASE_START;seed=pass+7;
  for(u16 n=0;n<sizeof ram;n++)ram[n]=next();
  for(u8 n=0;n<sizeof pose.value;n++)((u8*)&pose.value)[n]=next();
  pose.value.air=(pass&0x1000)?255:0;
  pose.value.skid=(pass&0x200)?((pass&0x400)?255:1):0;
  pose.value.charge=(pass&0x800)?0:next();
  pose.value.xv=pass;
  pose.value.foot_timer=(pass&0x100)?0:next();
  /* Include byte wrap and invalid-looking animation states, too. */
  pose.value.foot=pass>>5;
#ifdef ENEMY_INPUT_TEST
  pose.value.xv=pass>>4;
  pose.value.air=(pass&0x1000)?1:0;
  pose.value.joydelay=(pass&0x2000)?0:(pass>>6)&7;
  pose.value.skid=(pass&0x800)?((pass&0x400)?255:1):0;
  static const u8 fire_states[] PROGMEM={0,128,255,1};
  pose.value.fire=pgm_read_byte(fire_states+((pass>>4)&3));
  pose.value.last_fire=pgm_read_byte(fire_states+((pass>>6)&3));
  pose.value.current_fire=pgm_read_byte(fire_states+((pass>>8)&3));
  pose.value.direction=(pass&0x4000)?255:1;
#endif
#ifdef ENEMY_ADVANCE_TEST
  static const u8 xs[] PROGMEM={0,25,26,27,189,190,191,255};
  static const u8 ys[] PROGMEM={0,15,16,17,130,174,175,176,187,188,255};
  static const u8 limits[] PROGMEM={0,5,10,11,127,128,255};
  pose.value.xv=pass;
  pose.value.yvhi=pass>>6;
  pose.value.x=pgm_read_byte(xs+((pass>>8)&7));
  pose.value.y=pgm_read_byte(ys+((pass>>9)%11));
  pose.value.air=(pass&0x1000)?1:0;
  W8(BirdPhysicsIndexMinByType+3,(pass&0x4000)?pgm_read_byte(limits+((pass>>5)%7)):10);
  W8(BirdPhysicsIndexMaxByType+3,(pass&0x4000)?pgm_read_byte(limits+((pass>>8)%7)):0);
#endif
#if defined(ENEMY_PROBE_TEST) || defined(ENEMY_PROBE_EDGES_TEST)
  pose.value.x=pass;pose.value.y=pass>>8;
  W8(PlatformPresentBitmask,(pass&3)==0?0:(pass&3)==1?(1u<<((pass>>2)%7)):127);
  W8(BridgeBurningWidth,pass>>3);
#ifdef ENEMY_PROBE_EDGES_TEST
  u8 platform=(pass/11)%7;
  pose.value.x=pgm_read_byte((pass&0x2000)?PlatformXRightEdge+platform:PlatformXLeftEdge+platform)-12+((pass/77)%24);
  pose.value.y=pgm_read_byte(PlatformYTop+platform)-16+((pass/88)%24);
  W8(PlatformPresentBitmask,(pass&1)?127:1u<<(6-platform));
#endif
#endif
#ifdef ENEMY_SUPPORTED_TEST
  u8 platform=(pass>>9)&7,point=(pass&256)?10:0;
  pose.value.x=pass;pose.value.skid=point?255:0;
  u8 top=platform==7?0xb0:pgm_read_byte(PlatformYTop+platform);
  pose.value.y=top-pgm_read_byte(PlatformCollisionCheckPointYLUT+point)-2+(pass>>12);
  W8(PlatformPresentBitmask,platform==7?0:(pass&3)==0?0:(pass&3)==1?127:1u<<(6-platform));
  W8(BridgeBurningWidth,pass>>3);
#endif
#ifdef ENEMY_SHALLOW_TEST
  pose.value.x=pass;pose.value.y=0x5c+((pass>>8)&15);
  pose.value.xv=(pass&0x1000)?255:1;
  W8(PlatformPresentBitmask,(pass&3)?127:0);W8(BridgeBurningWidth,pass>>3);
#endif
#ifdef ENEMY_BOUNCE_TEST
  static const u8 velocity[] PROGMEM={0,1,127,128,129,254,255};
  pose.value.xv=(pass&63)<7?pgm_read_byte(velocity+(pass&63)):((pass&63)*4+((pass>>6)&3));
#endif
  memset(collision.before,0x71,4);memset(collision.after,0x17,4);
  memset(&collision.value,0x9d,sizeof collision.value);
#if defined(ENEMY_SHALLOW_TEST) || defined(ENEMY_BOUNCE_TEST)
  for(u8 n=0;n<sizeof collision.value;n++)((u8*)&collision.value)[n]=next();
#endif
  expected_collision=collision.value;
  memset(world.before,0x5c,4);memset(world.after,0xc5,4);
  memset(pose.before,0x3a,4);memset(pose.after,0xa3,4);
  memcpy(expected,ram,sizeof ram);expected_pose=pose.value;
  CpuCarryFlag=(pass>>8)&1;
  u8 argument=
#if defined(ENEMY_BOUNCE_TEST)
 pass>>6;
#elif defined(ENEMY_SHALLOW_TEST)
 (pass>>13)&1;
#elif defined(ENEMY_PROBE_TEST) || defined(ENEMY_PROBE_EDGES_TEST)
 pass%11;
#elif defined(ENEMY_INPUT_TEST)
 pass&15;
#else
 pass&1;
#endif
  /* Complete argument selection before timing either implementation. */
  __asm__ volatile("":"+r"(argument)::"memory");
  enemy_marker=1;u8 actual_result=run(0,argument);enemy_marker=2;
  u8 zero;__asm__ volatile("mov %0,r1\nclr r1":"=r"(zero));
  if(zero || CpuCarryFlag!=((pass>>8)&1)){enemy_difference=65535;goto fail;}
  JoustPreviewMotion actual=pose.value;pose.value=expected_pose;
  actual_collision=collision.value;collision.value=expected_collision;
  enemy_marker=3;u8 reference_result=run(1,argument);enemy_marker=4;
  if(actual_result!=reference_result || memcmp(&actual,&pose.value,sizeof actual) || memcmp(&actual_collision,&collision.value,sizeof actual_collision)){enemy_difference=65533;goto fail;}
  for(u16 n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){enemy_difference=n;goto fail;}
  for(u8 n=0;n<4;n++)if(world.before[n]!=0x5c || world.after[n]!=0xc5 || pose.before[n]!=0x3a || pose.after[n]!=0xa3 || collision.before[n]!=0x71 || collision.after[n]!=0x17){enemy_difference=65534;goto fail;}
 }
 enemy_result=0xa5;for(;;){}
fail:enemy_result=0x5a;for(;;){}
}
