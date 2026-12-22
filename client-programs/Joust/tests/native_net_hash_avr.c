#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
struct __attribute__((packed)) {
 struct __attribute__((packed)) {u8 prefix[30];u16 started;u8 rest[13];} serial;
 u16 sum1,sum2;u8 gap;u16 cursor;u8 tail[5];
} net;
struct {u8 before[4],bytes[JOUST7800_RAM_SIZE],after[4];} world __attribute__((section(".bss.hash_world")));
__asm__(".global ram\n.set ram,world+4");
volatile u8 hash_result,hash_error,hash_marker;
volatile u16 hash_case;
static u8 expected_world[sizeof world],expected_net[sizeof net],trace[2][15],saved_trace[2][15],count,carry;
static u8 phase,saved_phase;
extern void JoustNet_HashBatch(void),RefHash(void);
static void event(u8 kind,u8 a,u8 b,u8 c){
 if(count>=2){hash_error=1;return;}
 u8 *p=trace[count++];p[0]=kind;p[1]=a;p[2]=b;p[3]=c;
 memcpy(p+4,&net.sum1,4);memcpy(p+8,&net.cursor,2);memcpy(p+10,&net.serial.started,2);
 p[12]=phase;p[13]=carry;p[14]=0;
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
u8 Cpu_GetCarry(void){event(1,0,0,0);return carry;}
bool JoustNet_Request(u8 next,u8 op,u8 n){
 event(2,next,op,n);net.serial.started=hash_case*3+0xa5a5;
 if(hash_case&1){phase=next;return true;}return false;
}
static void reset(void){
 count=0;memset(trace,0,sizeof trace);memset(world.before,165,4);memset(world.after,90,4);
 for(u16 i=0;i<sizeof ram;i++)ram[i]=(u8)(i*37+hash_case);
 for(u8 i=0;i<sizeof net;i++)((u8*)&net)[i]=(u8)(i*13+hash_case);
 net.sum1=hash_case*257;net.sum2=65535-hash_case*43;
 switch(hash_case&7){
  case 0:net.cursor=0;break;
  case 1:net.cursor=JOUST7800_RAM_SIZE-16;break;
  case 2:net.cursor=JOUST7800_RAM_SIZE-1;break;
  case 3:net.cursor=JOUST7800_RAM_SIZE;break;
  case 4:net.cursor=JOUST7800_RAM_SIZE+1;break;
  case 5:net.cursor=65535;break;
  default:net.cursor=hash_case%(JOUST7800_RAM_SIZE+64);break;
 }
 carry=hash_case>>4;phase=12;
}
int main(void){
 for(hash_case=0;hash_case<8192;hash_case++){
  reset();hash_marker=1;JoustNet_HashBatch();hash_marker=2;
  u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  memcpy(expected_world,&world,sizeof world);memcpy(expected_net,&net,sizeof net);memcpy(saved_trace,trace,sizeof trace);
  u8 saved_count=count;saved_phase=phase;
  reset();hash_marker=3;RefHash();hash_marker=4;
  if(hash_error || zero || saved_count!=count || saved_phase!=phase || memcmp(expected_world,&world,sizeof world) || memcmp(expected_net,&net,sizeof net) || memcmp(saved_trace,trace,sizeof trace)){
   hash_error=2;hash_result=0x5a;for(;;){}
  }
 }
 hash_result=0xa5;for(;;){}
}
