/* Production stream adapter with lost UART uploads/events and held remotes. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../Uzebox/SoccerNet.c"
NetworkWorkspace Network_workspace;
static uint16_t clock_fields;
static uint8_t incoming[4096],caps_sent,last_tag,seat,bad_mask,backend,stall,drop_upload,drop_event,hold;
static unsigned head,tail,uploads,duplicates,cancels;
static uint32_t accepted,consumed;
static uint16_t last_event_field;
static uint16_t history[2048];
static UnRx command;
uint16_t GetVsyncCounter(void){return clock_fields;}
void WaitVsync(int n){clock_fields+=n;}
void InitUartRxBuffer(void){head=tail=0;caps_sent=0;}
void InitUartTxBuffer(void){}
uint8_t UartUnreadCount(void){return tail-head>63?63:tail-head;}
void um_drive(uint8_t low){(void)low;}
uint8_t um_pin(void){return net.serial.phase!=UM_LOW_ACK;}
void un_put(uint8_t b){assert(tail-head<sizeof incoming);incoming[tail++%sizeof incoming]=b;}
static uint16_t remote(unsigned s,uint32_t frame){return (uint16_t)(0x7d00+s*113+frame);}
static void event(void){
 if(stall || drop_event){drop_event=0;return;}
 uint8_t p[24]={UM_OK};put32(p+1,accepted);put32(p+5,consumed);
 if(backend){p[0]=UM_ERROR;p[1]=4;assert(un_send(UN_INPUT_FRAME,p,2));return;}
 unsigned count=accepted-consumed;if(count>2)count=2;if(hold){count=0;hold--;}
 p[9]=count;unsigned at=10;
 for(unsigned i=0;i<count;i++)for(unsigned s=0;s<4;s++)if(s!=seat){uint16_t v=remote(s,consumed+i);memcpy(p+at,&v,2);at+=2;}
 assert(un_send(UN_INPUT_FRAME,p,at));
}
int16_t UartReadChar(void){
 if(net.serial.phase==UM_ENTRY&&!caps_sent){const uint8_t c[10]={'U','N',4,2,0xe5,0,0,7,6,40};assert(un_send(0x80,c,10));caps_sent=1;}
 if(net.stream==2 && head==tail && (uint16_t)(clock_fields-last_event_field)>=6){last_event_field=clock_fields;event();}
 return head==tail?-1:incoming[head++%sizeof incoming];
}
int8_t UartSendChar(uint8_t byte){
 unsigned n=un_receive(&command,byte);if(!n)return 0;const uint8_t*p=command.data;
 if(p[0]==UN_CANCEL){uint8_t yes=1;un_send(UN_CANCEL_REPLY,&yes,1);cancels++;return 0;}
 if(p[0]==UM_REQUEST){
  assert(p[1]==(uint8_t)(last_tag+1));last_tag=p[1];uint8_t r[10]={last_tag,UM_OK};unsigned len=2;
  if(p[2]==UM_START){assert(n==25&&p[19]==1&&p[20]==4&&p[21]==(0x80|UM_DEFER|2)&&!p[22]&&!p[23]&&p[24]==UM_START_OPT_INPUT_STREAM);r[2]=1u<<seat;r[3]=bad_mask?7:15;r[4]=2;memset(r+5,0x3a,4);len=9;}
  else assert(!"START arms the input stream; nothing else is requested");
  assert(un_send(UM_REPLY,r,len));return 0;
 }
 assert(p[0]==UN_INPUT_WRITE && n==10u+p[9]*2u);uploads++;
 if(drop_upload){drop_upload=0;return 0;}
 uint32_t release=get32(p+1),first=get32(p+5);unsigned count=p[9];assert(release<=accepted&&first<=accepted);consumed=release;
 for(unsigned i=0;i<count;i++){uint16_t v;memcpy(&v,p+10+i*2,2);unsigned frame=first+i;assert(frame<2048);if(frame<accepted){assert(v==history[frame]);duplicates++;}else{assert(frame==accepted);history[accepted++]=v;}}
 event();return 0;
}
static void begin(unsigned slot){
 memset(&command,0,sizeof command);seat=slot;last_tag=0;accepted=consumed=0;um_session_reusable=0;SoccerNet_Start();
 for(unsigned i=0;i<400&&SoccerNet_Status()==SOCCER_NET_CONNECTING;i++){SoccerNet_Service();clock_fields++;}
}
int main(void){
 for(unsigned s=0;s<4;s++){
  begin(s);assert(SoccerNet_Status()==SOCCER_NET_MATCHED&&SoccerNet_LocalPlayer()==s);
  unsigned frames=0;uint16_t output[4];
  for(unsigned i=0;i<5000&&frames<320;i++){
   if(i%31==7)drop_upload=1;
   if(i%37==11)drop_event=1;
   if(i%29==9)hold=2;
   SoccerNet_Queue(i&1?0x7d7e:0x1234);
   if(SoccerNet_Exchange(0xabcd,output)){
    assert(output[s]==history[frames]);for(unsigned j=0;j<4;j++)if(j!=s)assert(output[j]==remote(j,frames));frames++;
   }
   clock_fields++;
  }
  assert(frames==320&&accepted>=320&&duplicates>0);SoccerNet_Stop();
 }
 assert(cancels==4);bad_mask=1;begin(0);assert(SoccerNet_Status()==SOCCER_NET_ERROR);bad_mask=0;
 begin(1);backend=1;SoccerNet_Queue(7);SoccerNet_Service();assert(SoccerNet_Error()==SOCCER_NET_ERR_BACKEND);backend=0;
 begin(2);stall=1;for(unsigned i=0;i<500&&SoccerNet_Status()!=SOCCER_NET_ERROR;i++){SoccerNet_Queue(9);clock_fields++;}assert(SoccerNet_Error()==SOCCER_NET_ERR_TIMEOUT);
 printf("PASS full-duplex: four seats, 1280 consumed frames, immutable retries, dropped uploads/events, held remotes, roster/backend/timeout/cancel; %u uploads\n",uploads);
}
