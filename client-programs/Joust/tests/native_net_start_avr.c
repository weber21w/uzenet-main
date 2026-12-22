#include <avr/io.h>
#include <string.h>
#include "joust7800_types.h"
#include "joust_asm_offsets.h"
typedef char native_map[(JO_RAM_BYTES==1037)?1:-1];
struct {u8 before,data[JO_RAM_BYTES],after;} game __attribute__((nocommon));
struct {u8 before,data[57],after;} state __attribute__((nocommon));
struct {u8 before,data[26],after;} chat __attribute__((nocommon));
__asm__(".global net\n.set net,state+1\n.global joust_chat\n.set joust_chat,chat+1");
u8 joust_network_phase;
u16 joust_network_frame;
volatile u8 uart_rx_tail,uart_rx_head,uart_tx_tail,uart_tx_head;
extern u8 JoustNet_SessionReusable;
volatile u8 start_result,start_error,start_marker,start_zero;
volatile u32 start_case;
static u8 expected_game[sizeof game],expected_state[sizeof state],expected_chat[sizeof chat];
static u8 trace[3][105],saved_trace[3][105],count,policy;
static u16 tick;
extern void JoustNet_Start(void),RefStart(void);
static void io_read(u8 *p){p[0]=DDRA;p[1]=PORTA;p[2]=UCSR0A;p[3]=UCSR0B;p[4]=UCSR0C;p[5]=UBRR0H;p[6]=UBRR0L;}
static void event(u8 id,u16 time,u8 tail,u8 hardware){
 if(count>=3){start_error=1;return;}
 u8 *p=trace[count++];p[0]=id;memcpy(p+1,state.data,57);memcpy(p+58,chat.data,26);
 p[84]=joust_network_phase;p[85]=joust_network_frame;p[86]=joust_network_frame>>8;p[87]=JoustNet_SessionReusable;
 p[88]=uart_rx_tail;p[89]=uart_rx_head;p[90]=uart_tx_tail;p[91]=uart_tx_head;io_read(p+92);
 p[99]=time;p[100]=time>>8;p[101]=tail;p[102]=hardware;p[103]=game.data[23];p[104]=policy;
 if(policy&1){for(u8 i=0;i<57;i++)state.data[i]^=count*37+i*13;for(u8 i=0;i<26;i++)chat.data[i]^=count*61+i*19;joust_network_phase=count*83;joust_network_frame^=count*2137;game.data[23]^=count*73;}
 if(policy&2)JoustNet_SessionReusable=count*91;
 if(policy&4){uart_rx_tail=count*11;uart_rx_head=count*19;uart_tx_tail=count*23;uart_tx_head=count*31;DDRA^=37;PORTA^=91;UCSR0B=0;}
 __asm__ volatile("ldi r18,171\nldi r19,192\nldi r20,221\nldi r21,98\nldi r22,37\nldi r23,184\nldi r24,19\nldi r25,255\nldi r26,143\nldi r27,72\nldi r30,187\nldi r31,6":::"r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
void JoustNet_Stop(void){event(0,0,0,0);}
u16 GetVsyncCounter(void){event(1,0,0,0);return tick;}
void um_start(void *s,u16 time,u8 tail,u8 hardware){if(s!=state.data)start_error=2;event(2,time,tail,hardware);}
static void reset(void){
 u16 c=start_case;count=0;memset(trace,0,sizeof trace);
 for(u16 i=0;i<sizeof game;i++)((u8*)&game)[i]=c+i*37;
 memset(&state,0xa5,sizeof state);memset(&chat,0xa5,sizeof chat);
 for(u8 i=0;i<57;i++)state.data[i]=c+i*53;
 for(u8 i=0;i<26;i++)chat.data[i]=c+i*71;
 policy=(c>>5)&7;joust_network_phase=c;joust_network_frame=c*139+0x9876;
 uart_rx_tail=c*13;uart_rx_head=c*17;uart_tx_tail=c*19;uart_tx_head=c*23;
 DDRA=c*73;PORTA=c*137;UCSR0A=2;UCSR0B=0;UCSR0C=6;UBRR0H=0;UBRR0L=c;
#if START_BATCH==0
 state.data[54]=c>>8;JoustNet_SessionReusable=c*73;tick=c*109+(c>>3)*71;
#elif START_BATCH==1
 state.data[54]=c>>8;JoustNet_SessionReusable=c*73;tick=c*109;
#else
 state.data[54]=c*137;joust_network_phase=c>>8;JoustNet_SessionReusable=c>>8;tick=c;
#endif
}
#define MARK(n) do{__asm__ volatile("":::"memory");start_marker=n;__asm__ volatile("":::"memory");}while(0)
int main(void){
 for(start_case=START_FIRST;start_case<START_FIRST+8192UL;start_case++){
  reset();MARK(1);JoustNet_Start();MARK(2);
  __asm__ volatile("mov %0,r1":"=r"(start_zero));
  memcpy(expected_game,&game,sizeof game);memcpy(expected_state,&state,sizeof state);memcpy(expected_chat,&chat,sizeof chat);memcpy(saved_trace,trace,sizeof trace);
  u8 saved_count=count,saved_phase=joust_network_phase,saved_reuse=JoustNet_SessionReusable,saved_io[7],rings[]={uart_rx_tail,uart_rx_head,uart_tx_tail,uart_tx_head};u16 frame=joust_network_frame;io_read(saved_io);
  reset();MARK(3);RefStart();MARK(4);
  u8 io[7];io_read(io);
  if(start_zero || start_error || saved_count!=count || saved_phase!=joust_network_phase || frame!=joust_network_frame || saved_reuse!=JoustNet_SessionReusable || memcmp(saved_io,io,7) || rings[0]!=uart_rx_tail || rings[1]!=uart_rx_head || rings[2]!=uart_tx_tail || rings[3]!=uart_tx_head || memcmp(expected_game,&game,sizeof game) || memcmp(expected_state,&state,sizeof state) || memcmp(expected_chat,&chat,sizeof chat) || memcmp(saved_trace,trace,sizeof trace)){start_error=3;start_result=0x5a;for(;;){}}
 }
 start_result=0xa5;for(;;){}
}
