#include <stdio.h>
#include <stdint.h>
#include <string.h>
static unsigned long long opcount[256];
static unsigned long long pccount_rom, pccount_ram;
#define PET_CPU_PROFILE_OPCODE(op, pc) do { opcount[(unsigned char)(op)]++; if ((pc) < 0x8000) pccount_ram++; else pccount_rom++; } while (0)
#define PET_CPU_IDLE_SKIP 0
#include "../Emulation.h"
#include "../UPETem.inc"
u8 vram[1024]; u8 palette[4]; static u8 spiram[32768];
void SetBorderColor(u8 c){(void)c;} u8 SpiRamInitGetSize(void){return 1;}
void SpiRamReadInto(u8 b,u16 a,void*d,u16 l){(void)b;memcpy(d,spiram+a,l);} void SpiRamWriteFrom(u8 b,u16 a,const void*s,u16 l){(void)b;memcpy(spiram+a,s,l);}
const u8* PetGetRomImage(u8 r){(void)r;return pet_rom2;} const u8* PetGetCharsetImage(u8 c){(void)c;return 0;}
#include "../Emulation.c"
typedef struct{FILE*f;} FileCtx; static u8 read_at(void*ctx,u32 off,u8*dst,u16 len){FileCtx*c=ctx;if(fseek(c->f,(long)off,SEEK_SET))return 0;return fread(dst,1,len,c->f)==len;}
static u16 rw(PetEmu*e,u16 a){return PetRead(e,a)|((u16)PetRead(e,a+1)<<8);} static int ready(PetEmu*e,PetCpu*c){return c->pc>=0xE29D&&c->pc<=0xE2A1&&rw(e,0x28)==0x401&&rw(e,0x2A)==0x403;}
static void init(PetEmu*e,PetCpu*c){memset(spiram,0,sizeof spiram);memset(vram,0,sizeof vram);PetStorageSetSpiRamState(1,1);PetEmuInit(e,c,PET_MAX_RAM_SIZE,PET_ROM_VERSION_2,PET_CHARSET_1);}
static void clearprof(void){memset(opcount,0,sizeof opcount);pccount_rom=pccount_ram=0;}
static void dump(const char*name){unsigned i,j; unsigned long long total=0; printf("\n%s\n",name);for(i=0;i<256;i++)total+=opcount[i];printf("total=%llu rom=%llu ram=%llu\n",total,pccount_rom,pccount_ram);for(j=0;j<40;j++){unsigned best=0;for(i=1;i<256;i++)if(opcount[i]>opcount[best])best=i;if(!opcount[best])break;printf("%02X %12llu %6.2f%%\n",best,opcount[best],100.0*(double)opcount[best]/(double)total);opcount[best]=0;}}
int main(void){PetEmu e;PetCpu c;int f;FILE*fp;FileCtx ctx;PetD64 d;PetD64DirEntry en;u16 la,ea;long sz;
 init(&e,&c);for(f=0;f<120&&!ready(&e,&c);f++)PetEmuRunVBlank(&e);printf("ready frame %d pc=%04X\n",f,c.pc);
 clearprof();for(f=0;f<120;f++)PetEmuRunVBlank(&e);dump("BASIC idle 120 frames");
 fp=fopen("../default/petrobots-shareware v1.1.d64","rb");if(!fp)return 2;fseek(fp,0,SEEK_END);sz=ftell(fp);rewind(fp);ctx.f=fp;PetD64Init(&d,read_at,&ctx,(u32)sz);if(!PetD64ReadDirectoryEntry(&d,0,&en))return 3;if(!PetD64LoadPrgToEmu(&d,&en,&e,1,&la,&ea))return 4;
 PetKeyboardInjectAscii(&e,'r');for(f=0;f<4;f++)PetEmuRunVBlank(&e);PetKeyboardInjectAscii(&e,'u');for(f=0;f<4;f++)PetEmuRunVBlank(&e);PetKeyboardInjectAscii(&e,'n');for(f=0;f<4;f++)PetEmuRunVBlank(&e);PetKeyboardInjectAscii(&e,13);for(f=0;f<12;f++)PetEmuRunVBlank(&e);
 printf("after RUN pc=%04X screen0=%02X\n",c.pc,vram[0]);clearprof();for(f=0;f<300;f++)PetEmuRunVBlank(&e);dump("PETROBOTS after RUN 300 frames");fclose(fp);return 0;}
