#include "remote_help_state.h"
#include "spiram.h"
#include <string.h>
#include <avr/pgmspace.h>
static u16 crc(const u8 *p){
    u16 v=0xffff;
    for(u8 n=4;n<30;n++){v^=(u16)p[n]<<8;for(u8 b=0;b<8;b++)v=v&0x8000?(v<<1)^0x1021:v<<1;}
    return v;
}
static u16 get16(const u8 *p){return (u16)p[0]|(u16)p[1]<<8;}
static void put16(u8 *p,u16 n){p[0]=(u8)n;p[1]=(u8)(n>>8);}
u8 HelpStateRead(HelpState* s){
    u8 r[HELP_STATE_BYTES];SpiRamReadInto(HELP_STATE_BANK,HELP_STATE_ADDR,r,sizeof(r));
    if(memcmp_P(r,PSTR("UZRH"),4)||r[4]!=1||(r[5]&~HELP_TOOLS_RETURN)||get16(r+30)!=crc(r))return 0;
    for(u8 n=6;n<14;n++)if(!((r[n]>='0'&&r[n]<='9')||(r[n]>='A'&&r[n]<='F')))return 0;
    memcpy(s->code,r+6,8);s->code[8]=0;s->expires=0;
    for(u8 n=0;n<4;n++)s->expires|=(u32)r[14+n]<<(n*8);
    s->remaining=get16(r+18);s->uploaded=get16(r+20);s->tools_return=r[5];
    return s->expires&&s->remaining&&s->remaining<=600&&s->uploaded<=360;
}
void HelpStateWrite(const HelpState* s){
    u8 r[HELP_STATE_BYTES]={0};memcpy_P(r,PSTR("UZRH"),4);r[4]=1;r[5]=s->tools_return;
    memcpy(r+6,s->code,8);for(u8 n=0;n<4;n++)r[14+n]=(u8)(s->expires>>(n*8));
    put16(r+18,s->remaining);put16(r+20,s->uploaded);put16(r+30,crc(r));
    HelpStateClear(); /* Publish only after all fields and checksum are written. */
    SpiRamWriteFrom(HELP_STATE_BANK,HELP_STATE_ADDR+4,r+4,sizeof(r)-4);
    SpiRamWriteFrom(HELP_STATE_BANK,HELP_STATE_ADDR,r,4);
}
void HelpStateClear(void){SpiRamWriteU8(HELP_STATE_BANK,HELP_STATE_ADDR,0);}
u8 HelpStateEnabled(void){HelpState s;return HelpStateRead(&s);}
void HelpStateNewBoot(void){HelpState s;if(HelpStateRead(&s)){s.uploaded=0;s.tools_return=0;HelpStateWrite(&s);}}
u8 HelpStateTakeToolsReturn(void){HelpState s;if(!HelpStateRead(&s)||!s.tools_return)return 0;s.tools_return=0;HelpStateWrite(&s);return 1;}
