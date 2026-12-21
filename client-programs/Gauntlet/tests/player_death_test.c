#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
typedef struct {u8 x,y,keys,bombs;u16 treasure;} Sack;
#define SACK_BASE 120224UL
#define SACK_UPGRADES 120212UL
#define LEVEL_OBJECT_KIND 15808UL
#define LEVEL_INTERACTION 11840UL
#define LEVEL_BLOCKED 88384UL
#define SFX_DEATH 0x2f
u16 player_px,player_py,player_treasure;
u8 player_keys,player_bombs,player_rank,player_upgrades;
u8 player_repellent,player_repellent_time,player_effects[4],player_attack;
u8 dead_players,interaction_work;
typedef struct {u8 bank;u16 address;u8 size,data[2];} Row;
typedef struct {Sack sacks[2];u8 kind[2],upgrades[2],rows;Row row[4];u8 x,y,tile,sound;} Output;
static Output out,expected;
static u8 inventory[4],effects[7],mask;
volatile u16 checks,failure;volatile u8 passed;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{++checks;if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
void SpiReadSmall1(u16 at,void *dst,u8 count){memcpy(dst,(u8 *)out.sacks+(u16)(at-(u16)SACK_BASE),count);}
u8 SpiReadByte0(u16 at){return out.kind[at-(u16)LEVEL_OBJECT_KIND];}
void Read0(u16 at,void *dst,u8 count){CHECK(count==1);*(u8 *)dst=SpiReadByte0(at);}
void Store(u8 bank,u16 at,const void *src,u8 count){
 if(bank && at>=(u16)SACK_BASE && at<(u16)SACK_BASE+12){memcpy((u8 *)out.sacks+at-(u16)SACK_BASE,src,count);return;}
 if(bank && at>=(u16)SACK_UPGRADES && at<(u16)SACK_UPGRADES+2){out.upgrades[at-(u16)SACK_UPGRADES]=*(u8 *)src;return;}
 if(!bank && at>=(u16)LEVEL_OBJECT_KIND && at<(u16)LEVEL_OBJECT_KIND+2){out.kind[at-(u16)LEVEL_OBJECT_KIND]=*(u8 *)src;return;}
 CHECK(count==2 && out.rows<4);Row *r=out.row+out.rows++;r->bank=bank;r->address=at;r->size=count;memcpy(r->data,src,2);
}
void SpiWriteSmall0(u16 a,const void *p,u8 n){Store(0,a,p,n);}
void SpiWriteSmall1(u16 a,const void *p,u8 n){Store(1,a,p,n);}
void SpiWriteByte0(u16 a,u8 v){Store(0,a,&v,1);}
void SpiWriteByte1(u16 a,u8 v){Store(1,a,&v,1);}
void SpiRamWriteU8(u8 bank,u16 a,u8 v){Store(bank,a,&v,1);}
void LevelObject(u8 x,u8 y,u8 kind){out.x=x;out.y=y;out.tile=kind;}
u8 GameBit(u8 n){return 1<<n;}
void GameSound(u8 id){out.sound=id;}
#define Read1 SpiReadSmall1
#define Write0 SpiWriteSmall0
#define Write1 SpiWriteSmall1
#include "player_death_reference.inc"
extern void PlayerDeath(u8 who);
static void Seed(u16 n){
 memset(&out,0,sizeof(out));
 static const u16 coords[]={0,7,8,15,16,495,496,511,463,464,65528,65535};
 player_px=coords[n%12];player_py=coords[(n/12)%12];
 for(u8 i=0;i<2;i++){
  out.kind[i]=(n&1)?74:0;out.sacks[i]=(Sack){9,11,(u8)(n%12),(u8)(n%9),(u16)(65530+n)};
 }
 player_keys=n%11;player_bombs=(n+3)%11;player_treasure=n+13;player_rank=5;player_upgrades=23;
 player_repellent=2;player_repellent_time=7;memset(player_effects,0xff,4);player_attack=240;
 dead_players=4;interaction_work=0;
}
int main(void){
 for(u16 n=0;n<576;n++){
  Seed(n);PlayerDeathReference(n&1);expected=out;
  memcpy(inventory,&player_treasure,4);memcpy(effects,&player_repellent,7);mask=dead_players;
  Seed(n);PlayerDeath(n&1);
  CHECK(!memcmp(&out,&expected,sizeof(out)));
  CHECK(!memcmp(inventory,&player_treasure,4)&&!memcmp(effects,&player_repellent,7));
  CHECK(dead_players==mask&&interaction_work==1&&player_rank==5&&!player_upgrades);
 }
 passed=1;test_done();for(;;);
}
