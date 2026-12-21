#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef uint32_t u32;
#define GAUNTLET_BL5 1
#define GAUNTLET_TAS_COMPAT 0
#define SAVE_STORAGE_ONLY
#define PSTR(x) (x)
#define PROGMEM
#define memcmp_P memcmp
#define memcpy_P memcpy
#define ASSET_SAVES 11
static u8 s240_lut[1024],disk[3072],staging[22],profiles[18];
static u8 gauntlet_level,link_state,player_count,view_player,swapped,password_key[2];
static int fs,sector,fault,operation,partial;
static unsigned cases;
static int fail(void){return ++operation==fault;}
static int pf_mount(void *p){(void)p;return fail();}
static int BootFsOpen(int i){if(i!=11)abort();return fail();}
static int pf_lseek(u32 at){if(at>=3072||at%512)abort();memset(s240_lut,0xa5,512);sector=at/512;return fail();}
static int BootFsReadSector(void){if(fail())return 1;memcpy(s240_lut,disk+sector*512,512);return 0;}
static int BootFsWriteSector(void){if(fail())return 1;memcpy(disk+sector*512,s240_lut,partial>=0?partial:512);return partial>=0;}
static void PlayerSwap(void){swapped^=1;}
void PlayerViewSwap(void){if(view_player)PlayerSwap();}
static void SavePlayers(u8 load,u8 *p){if(load)abort();memcpy(p,profiles+swapped*9,9);memcpy(p+9,profiles+(swapped^1)*9,9);}
static void Write1(u16 at,void *p,u8 n){if(at!=(u16)130560||n!=22)abort();memcpy(staging,p,n);}
static u16 BlockCrc(u16 crc,const u8 *p,u16 n){while(n--){crc^=(u16)*p++<<8;for(int b=0;b<8;b++)crc=crc&32768?(crc<<1)^0x1021:crc<<1;}return crc;}
#include "../saves.inc"
#define CHECK(x) do{++cases;if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void reset(void){password_key[0]=7;password_key[1]=29;fault=operation=0;partial=-1;memset(disk,255,sizeof disk);memset(profiles,0,sizeof profiles);profiles[0]=1;profiles[9]=3;player_count=2;gauntlet_level=42;link_state=view_player=swapped=0;}
static int access_slot(u8 slot,u8 write){operation=0;return SaveAccess(slot,write);}
int main(void){
 reset();CHECK(!access_slot(3,1));
 for(int slot=0;slot<3;slot++){
  CHECK(access_slot(slot,0)==1);CHECK(access_slot(slot,1)==2);CHECK(!swapped);
  CHECK(access_slot(slot,0)==2);CHECK(staging[0]==42&&staging[1]==2&&!memcmp(staging+2,profiles,18)&&staging[20]==7&&staging[21]==29);
 }
 u8 previous[3072];memcpy(previous,disk,sizeof disk);
 for(int f=1;f<=10;f++){
  memcpy(disk,previous,sizeof disk);fault=f;gauntlet_level=43;int r=access_slot(0,1);fault=0;
  CHECK(r==0||r==2);CHECK(access_slot(0,0)==2);CHECK(staging[0]==42||staging[0]==43);
  CHECK(!memcmp(disk+1024,previous+1024,2048));
 }
 for(int cut=0;cut<512;cut++){
  memcpy(disk,previous,sizeof disk);partial=cut;CHECK(access_slot(0,1)==0);partial=-1;
  CHECK(access_slot(0,0)==2);CHECK(staging[0]==42);CHECK(!memcmp(disk,previous,512));
 }
 reset();
 for(int n=0;n<600;n++){gauntlet_level=n%100;CHECK(access_slot(1,1)==2);CHECK(access_slot(1,0)==2);CHECK(staging[0]==n%100);}
 /* Newest copy is the second sector. Every single-bit corruption falls back. */
 memcpy(previous,disk,sizeof disk);
 for(int bit=0;bit<4096;bit++){
  memcpy(disk,previous,sizeof disk);disk[1536+bit/8]^=1<<(bit&7);CHECK(access_slot(1,0)==2);CHECK(staging[0]==98);
 }
 reset();link_state=3;CHECK(access_slot(2,1)==2);CHECK(!swapped);CHECK(access_slot(2,0)==2);CHECK(staging[1]==2&&!memcmp(staging+2,profiles,18)&&staging[20]==7&&staging[21]==29);
 reset();disk[0]=1;CHECK(access_slot(0,0)==0);CHECK(access_slot(0,1)==2);CHECK(access_slot(0,0)==2);
 printf("PASS %u checks\n",cases);return 0;
}
