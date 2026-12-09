#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "remote_help_state.h"
static u8 ram[65536];
void SpiRamReadInto(u8 b,u16 a,void* p,u16 n){assert(b==1);memcpy(p,ram+a,n);}
void SpiRamWriteFrom(u8 b,u16 a,void* p,u16 n){assert(b==1);memcpy(ram+a,p,n);}
void SpiRamWriteU8(u8 b,u16 a,u8 v){assert(b==1);ram[a]=v;}
int main(void){
 HelpState a={"A123B456",1700000600,600,12,0},b;
 assert(!HelpStateRead(&b));HelpStateWrite(&a);assert(HelpStateRead(&b)&&!strcmp(b.code,a.code)&&b.expires==a.expires&&b.uploaded==12);
 for(u32 n=0;n<131072;n+=3989)if(n>=65536)ram[n-65536]=(u8)n;
 assert(HelpStateRead(&b)); /* Presence probes never overlap the reserved record. */
 a.tools_return=1;HelpStateWrite(&a);assert(HelpStateTakeToolsReturn());assert(!HelpStateTakeToolsReturn());
 HelpStateNewBoot();assert(HelpStateRead(&b)&&!b.uploaded&&!b.tools_return&&b.expires==a.expires);
 for(unsigned n=0;n<HELP_STATE_BYTES;n++){HelpStateWrite(&a);ram[HELP_STATE_ADDR+n]^=1;assert(!HelpStateRead(&b));}
 HelpStateWrite(&a);HelpStateClear();assert(!HelpStateEnabled());
 puts("PASS: persistent help signature/version/CRC, probe-safe address, reset trace cursor, one-shot Tools return, corruption/torn record rejection and explicit clear");
}
