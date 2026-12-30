#include <stdio.h>
#include <stdint.h>
#include <string.h>
static unsigned long pc_count[65536]; static unsigned long pair_count[65536]; static unsigned char last_op; static int have_last;
#define PET_CPU_PROFILE_OPCODE(op, pc) do { pc_count[(uint16_t)(pc)]++; if(have_last) pair_count[((unsigned)last_op<<8)|(unsigned char)(op)]++; last_op=(unsigned char)(op);have_last=1; } while(0)
#define PET_CPU_IDLE_SKIP 0
#include "../Emulation.h"
#include "../UPETem.inc"
u8 vram[1024];u8 palette[4];static u8 spiram[32768];void SetBorderColor(u8 c){(void)c;}u8 SpiRamInitGetSize(void){return 1;}void SpiRamReadInto(u8 b,u16 a,void*d,u16 l){(void)b;memcpy(d,spiram+a,l);}void SpiRamWriteFrom(u8 b,u16 a,const void*s,u16 l){(void)b;memcpy(spiram+a,s,l);}const u8*PetGetRomImage(u8 r){(void)r;return pet_rom2;}const u8*PetGetCharsetImage(u8 c){(void)c;return 0;}
#include "../Emulation.c"
static u16 rw(PetEmu*e,u16 a){return PetRead(e,a)|((u16)PetRead(e,a+1)<<8);}static int ready(PetEmu*e,PetCpu*c){return c->pc>=0xE29D&&c->pc<=0xE2A1&&rw(e,0x28)==0x401&&rw(e,0x2A)==0x403;}static void init(PetEmu*e,PetCpu*c){memset(spiram,0,sizeof spiram);memset(vram,0,sizeof vram);PetStorageSetSpiRamState(1,1);PetEmuInit(e,c,PET_MAX_RAM_SIZE,PET_ROM_VERSION_2,PET_CHARSET_1);}
int main(){PetEmu e;PetCpu c;int f;unsigned k,i;init(&e,&c);for(f=0;f<120&&!ready(&e,&c);f++)PetEmuRunVBlank(&e);memset(pc_count,0,sizeof pc_count);memset(pair_count,0,sizeof pair_count);have_last=0;for(f=0;f<120;f++)PetEmuRunVBlank(&e);puts("TOP PCs");for(k=0;k<40;k++){unsigned best=0;for(i=1;i<65536;i++)if(pc_count[i]>pc_count[best])best=i;if(!pc_count[best])break;printf("%04X %10lu op=%02X\n",best,pc_count[best],PetRead(&e,(u16)best));pc_count[best]=0;}puts("TOP PAIRS");for(k=0;k<30;k++){unsigned best=0;for(i=1;i<65536;i++)if(pair_count[i]>pair_count[best])best=i;if(!pair_count[best])break;printf("%02X->%02X %10lu\n",best>>8,best&255,pair_count[best]);pair_count[best]=0;}return 0;}
