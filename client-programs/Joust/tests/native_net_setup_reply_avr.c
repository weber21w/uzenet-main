#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
u8 ram[JOUST7800_RAM_SIZE],net[57],joust_network_phase;
struct {u8 before[4],data[24],after[4];} packet;
struct {u8 before[4],data[16],after[4];} profiles;
volatile u8 setup_result,setup_error,setup_marker;
volatile u16 setup_case;
static u8 expected_ram[JOUST7800_RAM_SIZE],expected_net[57],expected_packet[sizeof packet],expected_profiles[sizeof profiles],trace[8],saved_trace[8];
static u8 count,status,n;
extern bool JoustNet_SetupReply(u8,u8,u8*),RefSetup(u8,u8,u8*);
static void event(u8 kind,u8 arg){
 if(count){setup_error=1;return;}count++;
 trace[0]=kind;trace[1]=arg;trace[2]=net[52];trace[3]=net[53];trace[4]=joust_network_phase;trace[5]=R8(PlayerCount);trace[6]=packet.data[4];trace[7]=0;
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
void JoustNet_Fail(void){event(1,0);net[53]^=165;joust_network_phase=net[54]&8?0:11;}
u8 JoustNet_Status(void){return net[52]&15;}
const u8 *JoustNet_Name(u8 seat){
 event(2,seat);
 if(setup_case&256){packet.data[4]=(packet.data[4]+1)%9;W8(PlayerCount,R8(PlayerCount)^1);}
 return profiles.data+seat*8;
}
static void reset(void){
 const u8 phases[]={18,19,23,25,27,28,0,39},statuses[]={0,128,16,32,255,128};
 u16 v=setup_case>>3;
 joust_network_phase=phases[setup_case&7];status=statuses[(v>>4)%6];n=v&15;
 count=0;memset(trace,0,sizeof trace);
 for(u16 i=0;i<sizeof ram;i++)ram[i]=(u8)(i*37+setup_case);
 for(u8 i=0;i<sizeof net;i++)net[i]=(u8)(i*13+setup_case);
 memset(&packet,165,sizeof packet);memset(&profiles,90,sizeof profiles);
 for(u8 i=0;i<sizeof packet.data;i++)packet.data[i]=(u8)(i*17+setup_case);
 packet.data[3]=v>>7;packet.data[4]=v>>3;packet.data[5]=v*13;
 if((setup_case&7)==4 || (setup_case&7)==5){packet.data[3]=(v>>7)%4;packet.data[4]=(v>>5)%12;}
 W8(PlayerCount,(v>>1)&1);
}
int main(void){
 for(setup_case=0;setup_case<16384;setup_case++){
  reset();setup_marker=1;u8 a=JoustNet_SetupReply(status,n,packet.data);setup_marker=2;
  u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  memcpy(expected_ram,ram,sizeof ram);memcpy(expected_net,net,sizeof net);memcpy(expected_packet,&packet,sizeof packet);memcpy(expected_profiles,&profiles,sizeof profiles);memcpy(saved_trace,trace,sizeof trace);
  u8 phase=joust_network_phase,saved_count=count;
  reset();setup_marker=3;u8 b=RefSetup(status,n,packet.data);setup_marker=4;
  if(setup_error || zero || a!=b || phase!=joust_network_phase || saved_count!=count || memcmp(expected_ram,ram,sizeof ram) || memcmp(expected_net,net,sizeof net) || memcmp(expected_packet,&packet,sizeof packet) || memcmp(expected_profiles,&profiles,sizeof profiles) || memcmp(saved_trace,trace,sizeof trace)){
   setup_error=2;setup_result=0x5a;for(;;){}
  }
 }
 setup_result=0xa5;for(;;){}
}
