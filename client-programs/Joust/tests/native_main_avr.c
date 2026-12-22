#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "joust_asm_offsets.h"
typedef uint8_t u8;
typedef uint16_t u16;
enum {JTITLE=0,JGAME=2,JPAUSE=3};
u8 ram[1165],vram[460],free_tile_index,joust_frontend_mode;
volatile u8 joust_native_prepare_stage,joust_native_stream_phase,joust_native_compositor_busy;
const u8 TitlePalette[15] PROGMEM={1},JoustUzeboxMode13Palette[15] PROGMEM={2};
volatile u8 main_result,main_error,main_marker;
volatile u16 main_case;
static u8 trace[120],saved[120],count,variant,waits;
extern u8 RefMain(u8),JoustNativeRun(u8);
static void event(u8 n){
 if(count+4>sizeof trace){main_error=1;return;}
 trace[count++]=n;trace[count++]=joust_native_prepare_stage;
 trace[count++]=joust_native_stream_phase;trace[count++]=joust_native_compositor_busy;
 __asm__ volatile("ldi r18,165\n mov r0,r18\n ldi r19,61\n ldi r20,237\n ldi r21,116\n ldi r22,31\n ldi r23,186\n ldi r24,205\n ldi r25,53\n ldi r26,218\n ldi r27,72\n ldi r30,242\n ldi r31,24":::"r0","r18","r19","r20","r21","r22","r23","r24","r25","r26","r27","r30","r31","cc","memory");
}
void JoustAudio_Service(void){event(1);}
void joust_native_tick(void){event(2);}
u8 JoustBlankLinesRemaining(void){event(3);return variant&15;}
void JoustWaitFreshVsync(void){waits++;event(4);}
void joust_native_build_view(void){event(5);}
void JoustBuildScoreBitmap(void){event(6);}
bool JoustNet_Playing(void){event(7);return variant&16;}
void UzeboxInput_ReadAndApply(void){event(8);}
void NmiProcessNormalGame(void){event(9);}
void JoustWaitCompositorWindow(void){event(10);}
void JoustChat_Frame(void){event(11);}
void SetPalette(const u8 *p,u8 n){if(n!=15 || (p!=TitlePalette && p!=JoustUzeboxMode13Palette))main_error=2;event(p==TitlePalette?12:13);}
void JoustDecodeTitle(void){event(14);}
bool JoustFrontend_Title(void){event(15);return joust_frontend_mode!=JGAME && joust_frontend_mode!=JPAUSE && joust_frontend_mode!=5;}
bool FrontendIsGameMode(void){event(15);return joust_frontend_mode==JGAME || joust_frontend_mode==JPAUSE || joust_frontend_mode==5;}
void JoustPutBackgroundTile(void *ctx,u8 x,u8 y,u8 t){(void)ctx;(void)x;(void)y;(void)t;}
void JoustShiftBackground(void *ctx,u8 l,u8 r,u8 y,int8_t s){(void)ctx;(void)l;(void)r;(void)y;(void)s;}
void JoustView_VisitBackground(void (*f)(void*,u8,u8,u8),void *ctx){if(f!=JoustPutBackgroundTile || ctx)main_error=3;event(16);}
void JoustView_VisitShakeSpans(void (*f)(void*,u8,u8,u8,int8_t),void *ctx){if(f!=JoustShiftBackground || ctx)main_error=4;event(17);}
void JoustPackScoreRow(const u8 *p,u8 n){if(p!=ram+JO_HudDisplayStringBuffer || n!=ram[JO_PlayerCount])main_error=5;event(18);}
void JoustFrontend_Draw(void (*f)(void*,u8,u8,u8)){if(f!=JoustPutBackgroundTile)main_error=6;event(19);if(variant&32)joust_frontend_mode=(variant>>6)%4;}
void JoustNativeDrawFrontend(void){JoustFrontend_Draw(JoustPutBackgroundTile);}
void JoustDrawTitleArt(void){event(20);}
void ProcessSprites(void){event(21);if(variant&64)joust_frontend_mode=(variant>>2)%4;}
static void reset(void){
 memset(trace,0,sizeof trace);count=waits=0;
 memset(vram,37,sizeof vram);free_tile_index=9;
 joust_native_prepare_stage=7;joust_native_stream_phase=0;joust_native_compositor_busy=0;
 joust_frontend_mode=main_case%10;ram[JO_PlayerCount]=variant&1;
}
int main(void){
 for(main_case=0;main_case<1024;main_case++){
  variant=main_case;reset();main_marker=1;
  u8 a=JoustNativeRun((main_case>>8)%3);main_marker=2;
  u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  memcpy(saved,trace,sizeof trace);u8 sc=count,sw=waits,sm=joust_frontend_mode;
  if(zero || free_tile_index || joust_native_prepare_stage!=5 || joust_native_stream_phase || joust_native_compositor_busy)main_error=7;
  for(u16 i=0;i<sizeof vram;i++)if(vram[i]!=128)main_error=8;
  reset();main_marker=3;u8 b=RefMain((main_case>>8)%3);main_marker=4;
  if(main_error || a!=b || sc!=count || sw!=waits || sm!=joust_frontend_mode || memcmp(saved,trace,sizeof trace)){main_result=0x5a;for(;;){}}
 }
 main_result=0xa5;for(;;){}
}


