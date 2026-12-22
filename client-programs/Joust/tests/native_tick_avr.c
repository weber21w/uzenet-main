#include <string.h>
#include "joust_uzebox_input.h"
#include "tools/native_net_queries_avr.h"
u8 net[JN_STATE_SIZE],joust_network_phase;
volatile u8 tick_result,tick_error,tick_marker;
volatile u32 tick_case;
u8 joust_buttons[2],joust_pressed[2];
InputState joust_native_input;
static u8 variant,p0,p1,game_state,reference,setters,count;
struct Record {u8 event,buttons[2],pressed[2];InputState input;u8 game;};
static struct Record trace[2][6];
struct Snapshot {u8 count,buttons[2],pressed[2],game;InputState input;u8 phase,network[JN_STATE_SIZE];};
extern void joust_native_tick(void),RefTick(void),ActualReadApply(void);
static void clobber(void){
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
static void event(u8 code){
 if(count>=6){tick_error=1;return;}
 struct Record *r=&trace[reference][count++];r->event=code;
 memcpy(r->buttons,joust_buttons,2);memcpy(r->pressed,joust_pressed,2);r->input=joust_native_input;r->game=game_state;
}
bool JoustNet_Playing(void){event(1);if(variant&4)joust_buttons[0]^=0x5a;clobber();return variant&1;}
static void admission_event(void){
 event(2);if(variant&4){joust_buttons[0]^=0xa5;joust_buttons[1]+=37;joust_pressed[0]^=p1;}
 net[JN_RX_INPUT0]=p0;net[JN_RX_INPUT1]=p1;
 net[JN_SERIAL_PENDING]=net[JN_SERIAL_LENGTH]=0;
 joust_network_phase=(variant&2)?JN_RUN:0;
}
void JoustNet_Pump(void){admission_event();clobber();}
bool JoustNet_Inputs(u8 local,u8 *a,u8 *b){
 if(local!=joust_buttons[0] || !a || !b || a==b)tick_error=2;
 admission_event();clobber();
 if(joust_network_phase!=JN_RUN)return false;
 *a=net[JN_RX_INPUT0];*b=net[JN_RX_INPUT1];joust_network_phase=JN_STEP;return true;
}
UzeboxRawInput UzeboxInput_ReadRaw(void){
 event(4);UzeboxRawInput raw={p0|((variant&8)?0x0100:0xf200),p1|((variant&8)?0xfe00:0)};clobber();return raw;
}
void UzeboxInput_ReadAndApply(void){event(3);ActualReadApply();clobber();}
void Platform_SetInput(const InputState *input){if(input)joust_native_input=*input;setters++;clobber();}
void JoustScores_Observe(void){event(5);game_state+=3;clobber();}
void Frame(void){event(6);game_state+=joust_native_input.swcha+17;joust_buttons[1]^=variant;clobber();}
void NmiProcessNormalGame(void){event(7);game_state^=0xa5;joust_pressed[1]+=11;clobber();}
void JoustNet_Complete(void){event(8);joust_native_input.console_switches^=game_state;clobber();}
static void init(void){
 count=setters=0;game_state=p0^p1;joust_buttons[0]=p1^0x55;joust_buttons[1]=p0^0xaa;
 memset(net,0,sizeof net);joust_network_phase=0;
 joust_pressed[0]=p0+37;joust_pressed[1]=p1+91;
 joust_native_input=(InputState){p0,p1,(u8)(p0^0x5a),(u8)(p1^0xa5)};
}
static void capture(struct Snapshot *s){memset(s,0,sizeof *s);s->count=count;memcpy(s->buttons,joust_buttons,2);memcpy(s->pressed,joust_pressed,2);s->game=game_state;s->input=joust_native_input;s->phase=joust_network_phase;memcpy(s->network,net,sizeof net);}
static u8 run(void){
 struct Snapshot actual,expected;reference=0;init();tick_marker=1;joust_native_tick();tick_marker=2;
 u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero)tick_error=3;if(setters)tick_error=4;capture(&actual);
 reference=1;init();tick_marker=3;RefTick();tick_marker=4;capture(&expected);
 if(memcmp(&actual,&expected,sizeof actual) || memcmp(trace[0],trace[1],count*sizeof trace[0][0]))tick_error=5;
 if(setters!=(WITH_UZENET && (variant&3)==3))tick_error=6;
 tick_case++;return !tick_error;
}
int main(void){
#if WITH_UZENET
 variant=3;for(u16 a=0;a<256;a++)for(u16 b=0;b<256;b++){p0=a;p1=b;if(!run())goto bad;}
#endif
 for(u8 v=0;v<(WITH_UZENET?16:4);v++)for(u16 seed=0;seed<256;seed++){
  variant=WITH_UZENET?v:v*4;p0=seed;p1=seed*73;if(!run())goto bad;
 }
 tick_result=0xa5;for(;;){}
bad:tick_result=0x5a;for(;;){}
}
