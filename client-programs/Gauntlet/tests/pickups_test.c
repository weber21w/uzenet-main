#include <stdint.h>
#include <string.h>
#include "../nes-cache.h"
typedef uint8_t u8;typedef uint16_t u16;
typedef struct{u8 x,y,keys,bombs;u16 treasure;}Sack;
u8 interaction_work,player_upgrades,player_keys,player_bombs,player_attack,player_exit,player_transition,exit_next,gauntlet_level,collect_fraction,player_x,player_y,door_group,door_cursor;
u16 player_health,player_treasure,player_px,player_py;
u8 shots[12],s240_cache[640];
static u8 kind,state,group,upgrade,object_x,object_y,effect;
static Sack sack;
static u16 cap,seed;
static uint32_t trace;
volatile u8 passed;volatile u16 failure,cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static u8 random8(void){seed=seed*25173U+13849U;return seed>>8;}
static void logcall(u8 id,u16 a,u16 b){trace=(trace*33)^id;trace=(trace*33)^a;trace=(trace*33)^b;}
u8 SpiReadByte0(u16 a){if(a>=15808&&a<15936)return kind;if(a>=15936&&a<16064)return state;if(a>=15680&&a<15808)return group;CHECK(0);return 0;}
u8 SpiReadByte1(u16 a){CHECK(a==(u16)120212||a==(u16)120213);return upgrade;}
#define SpiRamReadU8(b,a) ((b)?SpiReadByte1(a):SpiReadByte0(a))
void SpiReadSmall1(u16 a,void *p,u8 n){CHECK(n==6);logcall(1,a,n);memcpy(p,&sack,6);}
void SpiWriteSmall1(u16 a,void *p,u8 n){CHECK(n==6);logcall(2,a,n);memcpy(&sack,p,6);}
#define Read1 SpiReadSmall1
#define Write1 SpiWriteSmall1
u8 GameBit(u8 v){return 1U<<v;}
u8 EffectPickup(u8 v){logcall(3,v,0);return effect;}
u16 HealthLimit(void){return cap;}
u8 ObjectX(u8 slot){logcall(4,slot,0);return object_x;}
u8 NesReadSlow(u16 a){logcall(5,a,0);return a>=0x500?object_y:state;}
#define NesRead NesReadSlow
#define NesWrite(a,v) (s240_cache[NES_CACHE_ZERO+(a)-0x60+8]=(v))
u8 DoorNeighbor(u8 slot,u8 *direction){logcall(6,slot,*direction);++*direction;return slot+*direction;}
void EraseObject(u8 slot){logcall(7,slot,0);}
void EraseDoor(u8 slot){logcall(8,slot,0);}
void ObjectUnlink(u8 slot,u8 x){logcall(9,slot,x);}
void GameSound(u8 id){logcall(10,id,0);}
#define LEVEL_OBJECT_KIND 15808U
#define LEVEL_OBJECT_STATE 15936U
#define LEVEL_DOOR_GROUP 15680U
#define SACK_BASE 120224UL
#define SACK_UPGRADES 120212UL
#define SFX_EQUIPMENT 17
#define SFX_STUN 36
#define SFX_KEY 26
#define SFX_POTION 15
#define SFX_TREASURE 22
#define SFX_FOOD 52
#define SFX_EXIT 34
#define SFX_DOOR 28
#include "reference/pickups.c"
extern void Touch(u8 object);
static void setup(u16 n){
 seed=n;trace=5381;kind=n%80;state=random8();group=random8();upgrade=random8();object_x=random8();object_y=random8();effect=n%13?0:n%11?16:255;
 interaction_work=(n&31)==0;player_upgrades=random8();player_keys=random8();player_bombs=random8();player_attack=random8();
 player_exit=random8();player_transition=random8();exit_next=random8();gauntlet_level=random8()%101;collect_fraction=random8();
 player_x=random8();player_y=random8();door_group=(n&1)?0:random8();door_cursor=random8();
 player_health=(u16)random8()*257;player_treasure=(u16)random8()*257;player_px=random8();player_py=random8();cap=(u16)random8()*257;
 memset(shots,0x5a,sizeof shots);memset(s240_cache,0xa5,sizeof s240_cache);memset(&sack,random8(),6);
}
static uint32_t digest(void){
 u8 values[]={interaction_work,player_upgrades,player_keys,player_bombs,player_attack,player_exit,player_transition,exit_next,gauntlet_level,collect_fraction,player_x,player_y,door_group,door_cursor};
 u16 words[]={player_health,player_treasure,player_px,player_py};
 uint32_t h=trace;for(u8 i=0;i<sizeof values;i++)h=(h*33)^values[i];for(u8 i=0;i<sizeof words;i++)h=(h*33)^((u8*)words)[i];
 for(u8 i=0;i<12;i++)h=(h*33)^shots[i];for(u8 i=0;i<6;i++)h=(h*33)^((u8*)&sack)[i];
 h=(h*33)^s240_cache[NES_CACHE_ZERO+19];h=(h*33)^s240_cache[NES_CACHE_ZERO+20];return h;
}
int main(void){for(cases=0;cases<16384;cases++){
 u8 object=(cases%5)?(cases/80)%128:0;
 setup(cases);TouchReference(object);uint32_t expected=digest();
 setup(cases);Touch(object);CHECK(digest()==expected);
}passed=1;test_done();for(;;);}
