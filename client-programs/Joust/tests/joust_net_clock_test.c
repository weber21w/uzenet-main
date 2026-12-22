/* Force VSYNC between the pump's clock read and a new request timestamp. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "un_minimal.h"
#include "joust7800_ram.h"
#include "joust_uzebox_input.h"
u8 ram[JOUST7800_RAM_SIZE],joust_buttons[2],joust_pressed[2];
u8 joust_frontend_mode,joust_title_option;
uint8_t UCSR0B,UCSR0A,UBRR0H,UBRR0L,UCSR0C,PORTD,DDRD,SREG;
static u16 tick;
static unsigned reads;
static u8 workspace[MAX_SPRITES*4];
u16 GetVsyncCounter(void){if(reads++==1)tick++;return tick;}
void WaitVsync(int n){tick+=n;}
u8 *JoustNet_Workspace(void){return workspace;}
u8 Cpu_GetCarry(void){return 0;}
void Cpu_SetCarry(u8 v){(void)v;}
bool JoustFrontend_JoinPlayer2(void){return false;}
UzeboxRawInput UzeboxInput_ReadRaw(void){UzeboxRawInput v={0,0};return v;}
u8 UartUnreadCount(void){return 0;}
int16_t UartReadChar(void){return -1;}
int8_t UartSendChar(u8 b){(void)b;return 0;}
void InitUartRxBuffer(void){}
void InitUartTxBuffer(void){}
void um_drive(u8 v){(void)v;}
u8 um_pin(void){return 1;}
void um_start(UnMinimal *s,u16 t,u8 tail,u8 hardware){(void)s;(void)t;(void)tail;(void)hardware;}
void um_flow(UnMinimal *s,u8 n){(void)s;(void)n;}
void um_poll(UnMinimal *s,u16 t,u8 n){(void)s;(void)t;(void)n;}
u8 um_request(UnMinimal *s,u8 *body,u8 n){(void)body;s->pending=1;s->length=n+4;return 1;}
u8 um_retry(UnMinimal *s){(void)s;return 0;}
u8 um_cancel(UnMinimal *s,u8 b[2]){(void)s;(void)b;return 0;}
u8 um_byte(UnMinimal *s,u8 b){(void)s;(void)b;return 0;}
void um_abort(UnMinimal *s){s->phase=UM_IDLE;}
#ifndef JOUST_NET_SOURCE
#define JOUST_NET_SOURCE "../joust_net.c"
#endif
#include JOUST_NET_SOURCE
int main(void){
 const u16 starts[]={100,3855,65535};
 for(unsigned i=0;i<sizeof starts/sizeof starts[0];i++){
  memset(&net,0,sizeof net);tick=starts[i];reads=0;
  net.serial.phase=UM_READY;joust_network_phase=JNET_CONNECT;
  JoustNet_Pump();
  assert(joust_network_phase==JNET_INFO && net.reason!=254);
  assert(net.serial.started==(u16)(tick*17u));
  /* Real expiration still works, including across either counter wrap. */
  tick+=884;JoustNet_Pump();
  assert(joust_network_phase==JNET_ERROR && net.reason==254);
 }
 puts("Joust network clock: in-pump VSYNC and counter wraps pass; real timeout retained");
}
