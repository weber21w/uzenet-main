/* Independent build-132 behavioral C, compiled only into the fixture. */
#define JOUST_NATIVE_VIDEO 0
#define JOUST_COMPACT_RAM 1
#define JOUST_PACKED_BIRD_FLAGS 1
#define JOUST_TRIM_TITLE_RAM 0
#define JOUST_C_PACKED_CODE_REFERENCE 1
#define ram reference_ram
#define JoustRam_Translate ReferenceTranslate
#define JoustReadPackedRam ReferenceReadPacked
#define JoustWritePackedRam ReferenceWritePacked
#define UpdatePlayerLivesDisplayed ReferenceLegacyLives
#define ClearHudDisplayStringBuffer ReferenceClear
#define ManageMessageTimers ReferenceManage
#define DisplayGameMessage ReferenceDisplay
#define ProcessScorePopups ReferencePopups
#include "../src/hud_messages.c"
u8 reference_ram[JOUST7800_RAM_SIZE];
u16 ReferenceTranslate(u16 a){
#define REGION(b,n,o) if((u16)(a-b)<n)return o+a-b;
 JOUST_COMPACT_RAM_REGIONS(REGION)
#undef REGION
 return 0;
}
u8 ReferenceReadPacked(u16 a){u8 c=JoustPackedLocation(a);return c!=255?JoustPackedReadCode(c):reference_ram[ReferenceTranslate(a)];}
void ReferenceWritePacked(u16 a,u8 v){u8 c=JoustPackedLocation(a);if(c!=255)JoustPackedWriteCode(c,v);else reference_ram[ReferenceTranslate(a)]=v;}
void ReferenceSeed(u8 line,u8 pending,u8 timer,u8 level){
 ReferenceClear();
 static const u8 ids[4]={0,3,1,2};
 for(u8 i=0;i<4;i++){
  u8 id=ids[i];UpdateDLWithMessageString(i,id);
  W8(MessageLine0Timer+i,255);W8(MessageLine0Enable+i,255);
 }
 W8(HudWaveNumberDigit1,17);W8(HudWaveNumberDigit2,23);
 W8(MessageLine0Timer+line,timer);W8(MessageLine0Enable+line,pending);W8(LevelBCD,level);
}
u8 ReferenceByte(u8 type,u8 i){
 if(type==0)return RP(MessageLine0Enable)[i];
 if(type==1)return RP(MessageLine0Timer)[i];
 return RP(HudDisplayStringBuffer)[24+i];
}
