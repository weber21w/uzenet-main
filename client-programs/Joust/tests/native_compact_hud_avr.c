#include "joust7800_ram.h"
#include "joust_asm_offsets.h"
#include <avr/pgmspace.h>
#include <string.h>
u8 storage[JOUST7800_RAM_SIZE+2] __attribute__((nocommon));
__asm__(".global ram\n.set ram,storage+1\n");
volatile u8 hud_result,hud_error,hud_marker,hud_zero;
volatile u32 hud_case;
static u8 callbacks;
extern void ReferenceSeed(u8,u8,u8,u8),ReferenceManage(void);
extern u8 ReferenceByte(u8,u8);
extern void JoustHudChar(u8),ClearHudDisplayStringBuffer(void),ManageMessageTimers(void);
extern void SetPlayersSpawnPalette(u8),SetPlayerPaletteInRam(u8),SetPlayerSpawnInvulnerablePalette(u8);
extern const u8 JoustMessageText[] PROGMEM;
void UpdatePlayerLivesDisplayed(void){callbacks++;__asm__ volatile("ldi r18,99\nldi r19,88\nldi r20,77\nldi r21,66\nldi r22,55\nldi r23,44\nldi r24,33\nldi r25,22\nldi r30,11\nldi r31,0":::"r18","r19","r20","r21","r22","r23","r24","r25","r30","r31");}
static u8 read_char(u8 line,u8 col){
 u8 id=ram[JO_MessageIds+line];
 if(col>=16 || !id)return 0;
 if(id==1 && (col==11 || col==12))return ram[JO_MessageIds+4+col-11];
 return pgm_read_byte(JoustMessageText+(id-1)*16+col);
}
#define MARK(n) do{__asm__ volatile("":::"memory");hud_marker=n;__asm__ volatile("":::"memory");}while(0)
static void check(void){
#if HUD_BATCH == 0
 u8 slot=hud_case%24,value=(hud_case/24)%23,raw=hud_case/(24*23);
 u8 *p=ram+JO_HudDisplayStringBuffer+slot/2;*p=raw;ram[JO_Temp5E]=slot;
 MARK(1);JoustHudChar(value);MARK(2);
 u8 v=value>=12?value-11:value,shift=4*(slot&1),want=(raw&~(15<<shift))|(v<<shift);
 if(*p!=want || ram[JO_Temp5E]!=slot+1)hud_error=1;
 *p=0xa5;ram[JO_Temp5E]=0xa5;
#elif HUD_BATCH <= 4 || HUD_BATCH == 6
 const u8 line=HUD_BATCH==6?0:HUD_BATCH-1;u8 pending=HUD_BATCH==6?0:hud_case,timer=hud_case>>8,level=HUD_BATCH==6?hud_case:hud_case*137;
 ClearHudDisplayStringBuffer();
 const u8 ids[4]={1,4,2,3};memcpy(ram+JO_MessageIds,ids,4);
 ram[JO_MessageIds+4]=17;ram[JO_MessageIds+5]=23;
 ram[JO_MessageLine0Enable+line]=pending;ram[JO_MessageLine0Timer+line]=timer;ram[JO_LevelBCD]=level;
 ReferenceSeed(line,pending,timer,level);
 MARK(1);ManageMessageTimers();MARK(2);
 MARK(3);ReferenceManage();MARK(4);
 for(u8 i=0;i<4;i++)if(ram[JO_MessageLine0Enable+i]!=ReferenceByte(0,i) || ram[JO_MessageLine0Timer+i]!=ReferenceByte(1,i))hud_error=2;
 for(u8 i=0;i<80;i++)if(read_char(i/20,i%20)!=ReferenceByte(2,i))hud_error=3;
#else
 u8 slot=hud_case,mode=hud_case>>8;callbacks=0;
 ram[JO_P5C2_Ram]=0xa5;ram[JO_P5C2_Ram+1]=0xa5;
 MARK(1);
 if(mode==0)SetPlayersSpawnPalette(slot);
 else if(mode==1)SetPlayerPaletteInRam(slot);
 else SetPlayerSpawnInvulnerablePalette(slot);
 MARK(2);
 u8 want=mode==0?(slot?0x1c:0xa9):mode==1?(slot?0xbc:0x1e):0x0d;
 for(u8 i=0;i<2;i++)if(ram[JO_P5C2_Ram+i]!=(slot==i?want:0xa5))hud_error=4;
 if(callbacks!=((mode==1 && slot<2)?1:0))hud_error=5;
 ram[JO_P5C2_Ram]=ram[JO_P5C2_Ram+1]=0xa5;
#endif
#if HUD_BATCH==0 || HUD_BATCH==5
 MARK(3);MARK(4);
#endif
 __asm__ volatile("mov %0,r1":"=r"(hud_zero));
 if(hud_zero || storage[0]!=0xa5 || storage[sizeof storage-1]!=0xa5)hud_error=6;
}
int main(void){
 memset(storage,0xa5,sizeof storage);
 for(hud_case=HUD_FIRST;hud_case<HUD_FIRST+HUD_COUNT;hud_case++){check();if(hud_error)goto bad;}
#if HUD_BATCH==0 || HUD_BATCH==5
 for(u16 i=0;i<sizeof ram;i++)if(ram[i]!=0xa5){hud_error=7;goto bad;}
#endif
#if (HUD_BATCH>=1 && HUD_BATCH<=4) || HUD_BATCH==6
 for(u16 i=0;i<sizeof ram;i++){
  if((i>=JO_HudDisplayStringBuffer && i<JO_HudDisplayStringBuffer+12) || (i>=JO_MessageIds && i<JO_MessageIds+6) || (i>=JO_MessageLine0Enable && i<JO_MessageLine0Enable+4) || (i>=JO_MessageLine0Timer && i<JO_MessageLine0Timer+4) || (i>=JO_ScorePopup_ActiveTimerBase && i<JO_ScorePopup_ActiveTimerBase+12) || i==JO_LevelBCD)continue;
  if(ram[i]!=0xa5){hud_error=8;goto bad;}
 }
#endif
 hud_result=0xa5;for(;;){}
bad:hud_result=0x5a;for(;;){}
}
