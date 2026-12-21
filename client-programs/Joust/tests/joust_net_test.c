#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "un_minimal.h"
#include "joust7800_ram.h"
#include "joust_uzebox_input.h"
u8 ram[JOUST7800_RAM_SIZE];
u8 joust_buttons[2],joust_pressed[2];
u8 joust_frontend_mode,joust_title_option;
static u8 carry,joins;
u8 Cpu_GetCarry(void){return carry;}
void Cpu_SetCarry(u8 value){carry=value;}
bool JoustFrontend_JoinPlayer2(void){joins++;return true;}
uint8_t UCSR0B,UCSR0A,UBRR0H,UBRR0L,UCSR0C,PORTD,DDRD,SREG;
static u16 tick;
static u8 pin=1,low,rx[32],rh,rt,tx[2048],quota;
static unsigned tn;
static u8 physical;
static u8 workspace[MAX_SPRITES*4];
u8 *JoustNet_Workspace(void){return workspace;}
u16 GetVsyncCounter(void){return tick;}
void WaitVsync(int n){assert(!low);tick+=n;}
void um_drive(u8 value){low=value;}
u8 um_pin(void){return pin;}
void InitUartRxBuffer(void){rh=rt=0;}
void InitUartTxBuffer(void){tn=0;}
u8 UartUnreadCount(void){return (rh-rt)&31;}
int16_t UartReadChar(void){if(rh==rt)return -1;u8 b=rx[rt];rt=(rt+1)&31;return b;}
int8_t UartSendChar(u8 b){if(!quota)return -1;quota--;assert(tn<sizeof tx);tx[tn++]=b;return 0;}
UzeboxRawInput UzeboxInput_ReadRaw(void){UzeboxRawInput v={physical,0};return v;}
void un_put(u8 b){u8 next=(rh+1)&31;assert(next!=rt);rx[rh]=b;rh=next;low=0;}
#include "../joust_net.c"
static void pump(void){quota=7;JoustNet_Pump();}
static void drain(void){for(int i=0;i<30 && net.serial.length;i++)pump();assert(!net.serial.length);}
static void reply(u8 status,const u8 *body,u8 n){
 u8 p[24]={net.serial.tag,status};if(n)memcpy(p+2,body,n);
 un_send(UM_REPLY,p,n+2);pump();
}
static void enter(void){
 pin=1;tick=0;joust_frontend_mode=JLOBBY;joust_title_option=0;JoustNet_Start(workspace);
 tick=6;pump();tick=8;pump();pin=0;pump();pin=1;pump();
 const u8 entered[]={'U','N',4,2,0xe5,0,0,13,12,40};
 un_send(0x80,entered,sizeof entered);pump();pump();drain();
 assert(joust_network_phase==JNET_INFO);
}
static void start(u8 slot){
 enter();
 const u8 info[]={4,255,24,4,8};reply(UM_OK,info,5);drain();
 assert(joust_network_phase==JNET_FORMAT && net.request[3]==UM_NAME_CUSTOM_MAP && net.request[4]==' ');
 reply(UM_OK,0,0);drain();
 for(u8 offset=0;offset<95;offset+=16){
  assert(joust_network_phase==JNET_MAP && workspace[3]==offset);
  u8 count=95-offset;if(count>16)count=16;
  for(u8 i=0;i<count;i++){
   u8 c=32+offset+i;if(c>='a'&&c<='z')c-=32;
   assert(workspace[4+i]==(((c>='A'&&c<='Z')||(c>='0'&&c<='9'))?c:' '));
  }
  if(offset+16>=95)tn=0;
  reply(UM_OK,0,0);drain();
 }
 UnRx decoded={0};unsigned count=0;
 for(unsigned i=0;i<tn;i++)if(un_receive(&decoded,tx[i]))count++;
 assert(count==1 && decoded.data[2]==UM_START && !memcmp(decoded.data+3,"JOUST780",8));
 assert(decoded.data[19]==1 && decoded.data[20]==2 && decoded.data[21]==0x11);
 assert(decoded.data[22]==2 && decoded.data[23]==0);
 reply(0,0,0);drain();assert(joust_network_phase==JNET_STATUS_LOBBY);
 const u8 waiting[]={UM_STATUS_WAIT_PLAYERS,0,0,0};reply(UM_OK,waiting,4);drain();
 assert(joust_network_phase==JNET_WAITING && net.request[2]==UM_POLL && JoustNet_Status()==UM_STATUS_WAIT_PLAYERS);
 const u8 room[]={1u<<slot,3,1,0x12,0x34,0x56,0x78};reply(UM_OK,room,7);
 assert(JoustNet_Phase()==JNET_ROOM && JoustNet_Seed()==(0x3412^0x7856) && JoustNet_Players()==1);
 JoustNet_Begin();drain();assert(joust_network_phase==JNET_BARRIER);
 reply(0,0,0);drain();assert(joust_network_phase==JNET_BARRIER && net.request[3]==1);
 joust_frontend_mode=JGAME;reply(UM_OK,0,0);drain();assert(joust_network_phase==JNET_WAIT);
}
int main(void){
 for(u8 slot=0;slot<2;slot++){
  start(slot);
  for(unsigned frame=0;frame<520;frame++){
   tn=0;physical=0x7d;u8 pads[]={0x7e,(u8)frame},a,b;
   assert(!JoustNet_Inputs(physical,&a,&b));drain();
   if(frame==2){u8 old[8];memcpy(old,net.request,8);tick+=16;pump();drain();assert(!memcmp(old,net.request,8));}
   reply(UM_OK,pads,2);assert(JoustNet_Inputs(0,&a,&b));assert(a==pads[0] && b==pads[1]);
   assert(!JoustNet_Inputs(0,&a,&b));
   ram[frame%JOUST7800_RAM_SIZE]^=(u8)(a+b);JoustNet_Complete();
   if(!((frame+1)&63)){
    for(unsigned i=0;i<JOUST7800_RAM_SIZE/16+2 && joust_network_phase!=JNET_CHECK;i++)pump();
    assert(joust_network_phase==JNET_CHECK);drain();
    u8 old[8];memcpy(old,net.request,8);reply(0,0,0);pump();drain();assert(!memcmp(old+2,net.request+2,5));
    reply(UM_OK,0,0);
   }
   pump();drain();assert(joust_network_phase==JNET_WAIT && joust_network_frame==frame+1);
  }
  u8 pads[2]={0,0},a,b;reply(UM_OK,pads,2);assert(JoustNet_Inputs(0,&a,&b));
  JoustNet_End();drain();assert(joust_network_phase==JNET_FINISH);reply(UM_OK,0,0);drain();assert(joust_network_phase==JNET_END);
  reply(0,0,0);drain();assert(joust_network_phase==JNET_END);
  u8 ended=9;reply(slot?UM_ERROR:UM_OK,slot?&ended:0,slot?1:0);
  assert(JoustNet_Phase()==JNET_OFF && !low && !UCSR0B);
 }
 start(0);reply(UM_REPAIR,0,0);assert(JoustNet_Phase()==JNET_ERROR && !low);
 JoustNet_Stop();start(0);tick+=900;pump();assert(JoustNet_Phase()==JNET_ERROR);
 /* Real 1,213-byte layout: upload/download all game bytes, carry and the
  * cartridge's completed-step counter without a second AVR state buffer. */
 for(u8 guest=0;guest<2;guest++){
  JoustNet_Stop();start(guest);carry=guest?0:1;joust_network_frame=guest?0:0x1234;
  for(u16 i=0;i<JOUST7800_RAM_SIZE;i++)ram[i]=(u8)((i*37)^(guest?255:0));
  u8 role=guest?2:1;reply(UM_JOINING,&role,1);pump();drain();
  assert(joust_network_phase==(guest?JNET_DOWNLOAD:JNET_UPLOAD));
  if(guest)assert(joust_frontend_mode==JLOBBY);
  for(u16 offset=0;offset<JOUST7800_RAM_SIZE+3u;offset+=16){
   tn=0; /* Each chunk has already drained; discard its captured wire bytes. */
   const u8 *request_body=guest?net.request:workspace;
   assert(net.cursor==offset && request_body[2]==UM_JOIN);
   assert(request_body[3]==(u8)offset && request_body[4]==offset>>8);
   u8 bytes[16];
   for(u8 i=0;i<16;i++){
    u16 at=offset+i;
    bytes[i]=at<JOUST7800_RAM_SIZE?(u8)(at*37):at==JOUST7800_RAM_SIZE?1:at==JOUST7800_RAM_SIZE+1?0x34:0x12;
   }
   if(guest && !offset){reply(0,0,0);pump();drain();assert(!net.cursor);}
   if(!guest)assert(!memcmp(workspace+5,bytes,16));
   reply(UM_OK,guest?bytes:0,guest?16:0);pump();drain();
  }
  assert(joust_network_phase==JNET_JOIN_COMMIT && carry==1 && joust_network_frame==0x1234);
  assert(net.request[3]==255 && net.request[4]==255);
  reply(0,0,0);pump();drain();assert(joust_network_phase==JNET_JOIN_COMMIT);
  reply(UM_OK,0,0);pump();drain();assert(joust_network_phase==JNET_WAIT);
  assert(joust_frontend_mode==JGAME);
  for(u16 i=0;i<JOUST7800_RAM_SIZE;i++)assert(ram[i]==(u8)(i*37));
 }
 assert(joins==1);
 /* Names borrow only the protected command tail, after a consumed grant. */
 JoustNet_Stop();start(0);u8 pads[2]={0x7e,0x7d},a,b;
 reply(UM_OK,pads,2);pump();assert(joust_network_phase==JNET_RUN);
 assert(net.serial.rx.data[3]==pads[0] && net.serial.rx.data[4]==pads[1]);
 assert(JoustNet_Inputs(0,&a,&b));joust_frontend_mode=JPAUSE;
 JoustNet_Complete();pump();drain();assert(joust_network_phase==JNET_NAME0);
 assert(!memcmp(JoustNet_Name(0),"PLAYER 1PLAYER 2",16));
 const u8 name0[]={0,8,'D','3','T','H',' ','A','D','D'};
 reply(UM_OK,name0,sizeof name0);drain();assert(joust_network_phase==JNET_NAME1);
 reply(0,0,0);drain();assert(joust_network_phase==JNET_WAIT);
 assert(!memcmp(JoustNet_Name(0),"D3TH ADDPLAYER 2",16));
 reply(UM_OK,pads,2);assert(JoustNet_Inputs(0,&a,&b));
 JoustNet_Complete();pump();drain();assert(joust_network_phase==JNET_NAME0);
 assert(!memcmp(JoustNet_Name(0),"D3TH ADDPLAYER 2",16));
 reply(0,0,0);drain();reply(0,0,0);drain();
 assert(!memcmp(JoustNet_Name(0),"D3TH ADDPLAYER 2",16));
 /* Status interleaving retains the first local sample and the deadline. */
 u8 sample=(u8)net.cursor;u16 since=net.serial.started;
 reply(0,0,0);drain();assert(joust_network_phase==JNET_STATUS_INPUT);
 const u8 missing[]={UM_STATUS_WAIT_INPUT,0,0,2};physical^=255;
 reply(UM_OK,missing,4);drain();assert(joust_network_phase==JNET_WAIT);
 assert(net.request[3]==sample && net.serial.started==since);
 const u8 desync[]={UM_STATUS_FAILED,3,6,0};
 reply(0,0,0);drain();reply(UM_OK,desync,4);
 assert(JoustNet_Phase()==JNET_ERROR && JoustNet_Reason()==0x36 && !JoustNet_Playing());
 JoustNet_Stop();enter();const u8 old_info[]={2,31,24,4,8};reply(UM_OK,old_info,5);
 assert(JoustNet_Phase()==JNET_ERROR && JoustNet_Reason()==255);
 JoustNet_Stop();start(1);u8 role=2;reply(UM_JOINING,&role,1);pump();drain();
 tick+=900;pump();assert(JoustNet_Phase()==JNET_ERROR && !low);
 puts("Joust UART v4: 1040 confirmed grants, escaped bytes, delayed-local input, checks, retry, timeout and teardown passed");
 puts("Joust late join: complete state/carry/frame upload and download, partial-read WAIT and two-console commit passed");
}
