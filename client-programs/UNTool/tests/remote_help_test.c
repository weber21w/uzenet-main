#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "remote_help.h"
#include "remote_help_state.h"
#include "../../uzenet-common/remote_help.h"
#include "esp_at_cmd.h"
#include "untool_version.h"
static int mode,fragment,key_used,op,frames,polls,events,at_calls,closes,escaped,resumed,rx_last,begins,resumes,detaches,resets,consents;
static u16 now;static u32 elapsed;
static u8 ram[65536],frame[20],used,rx[4096];static unsigned read_at,write_at;
static const char code[]="A123B456";
u8 esp_time_enabled;
u16 GetVsyncCounter(void){return now;}
void WaitVsync(int n){now+=n;elapsed+=n;}
u16 InputChooseAB(void){consents++;return mode==1?BTN_B:BTN_A;}
u16 InputPad(void){return 0;}
u16 InputMenu(void){
 if(!key_used&&((mode==4&&op==UH_TRACE)||(mode==7&&at_calls>=2))){key_used=1;return BTN_B;}
 if(!key_used&&mode==6&&events>=2){key_used=1;return BTN_X;}
 return 0;
}
u8 EspAtEnsureCommandMode(void){at_calls++;return 1;}
u8 EspAtFirmwareCurrent(void){return 1;}
u32 EspFirmwareBuild(void){return 0x1c2b813cUL;}
u8 UzenetResumeBootSsl(void){resumed++;return mode==7?0:1;}
u8 EspAtExitPassthrough(void){escaped++;return 1;}
u8 EspAtRun_P(PGM_P cmd,u16 n,EspAtResult* r){(void)n;(void)r;assert(!strcmp(cmd,"AT+CIPCLOSE"));closes++;return 1;}
void EspHwResetNormal(void){resets++;WaitVsync(120);}
void EspUartReopen(u32 baud){assert(baud==9600);}
void EspUartFlushRx(void){read_at=write_at=0;}
void SpiRamReadInto(u8 b,u16 a,void* p,u16 n){assert(b==1);memcpy(p,ram+a,n);}
void SpiRamWriteFrom(u8 b,u16 a,void* p,u16 n){assert(b==1);memcpy(ram+a,p,n);}
void SpiRamWriteU8(u8 b,u16 a,u8 v){assert(b==1);ram[a]=v;}
static void reply(u8 status){
 assert(write_at+19<sizeof(rx));u8 *p=rx+write_at;memcpy(p,"UH\2",3);p[3]=status;memcpy(p+4,code,8);
 u32 expiry=1700000600UL+(mode==9?1:0);for(u8 n=0;n<4;n++)p[12+n]=(u8)(expiry>>(8*n));
 unsigned rem=elapsed/60>=600?0:600-elapsed/60;p[16]=(u8)rem;p[17]=(u8)(rem>>8);p[18]=(u8)op;write_at+=19;
}
void EspUartPut(u8 b){
 assert(used<sizeof(frame));frame[used++]=b;if(used<6||used!=6+frame[5])return;
 assert(!memcmp(frame,"\x76UH\2",4));op=frame[4];frames++;
 switch(op){
  case UH_BEGIN:
   begins++;assert(frame[5]==8);assert(!memcmp(frame+6,(u8[]){(u8)UNTOOL_BUILD,(u8)(UNTOOL_BUILD>>8),(u8)(UNTOOL_BUILD>>16),(u8)(UNTOOL_BUILD>>24),0x3c,0x81,0x2b,0x1c},8));
   if(mode!=3)reply(mode==2?UH_LIMIT:UH_WAITING);break;
  case UH_RESUME:resumes++;assert(frame[5]==8&&!memcmp(frame+6,code,8));reply(mode==8?UH_EXPIRED:UH_CLAIMED);break;
  case UH_TRACE:{assert(frame[5]==8);u8 sum=0;for(unsigned i=6;i<14;i++)sum^=frame[i];assert(!sum);events++;reply(UH_CLAIMED);break;}
  case UH_POLL:assert(!frame[5]);polls++;if(!(mode==5&&polls==1))reply(polls>=2?UH_CLOSED:UH_CLAIMED);break;
  case UH_CLOSE:assert(!frame[5]);reply(UH_CLOSED);break;
  case UH_DETACH:detaches++;assert(!frame[5]);reply(UH_CLAIMED);break;
  default:assert(0);
 }
 used=0;
}
s16 EspUartGet(void){if(read_at==write_at)return -1;if(fragment&&rx_last==now)return -1;rx_last=now;return rx[read_at++];}
u16 DiagCount(void){return 2;}
u8 DiagRead(u16 index,u8* out){assert(index<2);u8 r[]={0,0,2,1,0,5,0,6};memcpy(out,r,8);return 1;}
void UiLogClear_P(PGM_P s){assert(strlen(s)<80);}
void UiLogAdd_P(PGM_P s){assert(strlen(s)<86);}
void UiLogWait(void){}
void UiClear(void){}
void UiPrint(u8 x,u8 y,const char* s){assert(x==2&&y<24&&strlen(s)<84);}
void UiPrint_P(u8 x,u8 y,PGM_P s){UiPrint(x,y,s);}
static void run(int m,int fresh){mode=m;now=65520;key_used=op=frames=polls=events=at_calls=closes=escaped=resumed=begins=resumes=detaches=resets=consents=0;rx_last=-1;used=0;read_at=write_at=0;if(fresh){elapsed=0;memset(ram,0,sizeof(ram));}RemoteHelpRun();assert(!used);}
static void seed(void){HelpState s={"A123B456",1700000600UL,590,2,0};HelpStateWrite(&s);elapsed=600;}
int main(void){
 run(0,1);assert(events==3&&polls==2&&escaped==1&&!closes&&!HelpStateEnabled());
 fragment=1;run(0,1);assert(events==3&&!closes&&!HelpStateEnabled());fragment=0;
 run(1,1);assert(!at_calls&&!frames&&!escaped);
 run(2,1);assert(frames==1&&!events&&!HelpStateEnabled());
 run(3,1);assert(frames==2&&!events&&!HelpStateEnabled());
 run(4,1);assert(events==1&&key_used&&!closes&&!HelpStateEnabled());
 run(5,1);assert(polls==2&&begins==1&&resumes==1&&resets==1&&!HelpStateEnabled());
 run(6,1);assert(HelpStateEnabled()&&detaches==1&&begins==1);
 HelpState saved;assert(HelpStateRead(&saved)&&saved.expires==1700000600UL&&saved.uploaded==1&&saved.tools_return);
 assert(HelpStateTakeToolsReturn());elapsed+=100*60;run(0,0);assert(resumes==1&&!begins&&!consents&&!HelpStateEnabled());
 seed();run(7,0);assert(key_used&&!begins&&!frames&&!HelpStateEnabled());
 seed();run(8,0);assert(resumes==1&&!begins&&!HelpStateEnabled());
 seed();run(9,0);assert(resumes==1&&!begins&&!HelpStateEnabled());
 puts("PASS: v2 actual ROM client, persistent consent, reset/reconnect without BEGIN or expiry extension, same-code resume, trace cursor, Tools detach, End clear, lost/fragmented replies, timer wrap, expiry and changed-deadline rejection");
}
