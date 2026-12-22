/* One 30-byte active table, borrowed tile memory, no persistent SRAM. */
#include "joust_local_scores.h"
#include <string.h>
#include "joust7800_ram.h"
#include "joust_frontend.h"
#include "joust_uzebox_input.h"
#ifndef __AVR__
/* Host reference models the four SD tables; production storage is AVR code. */
static u8 host_tables[4][30];
u8 *JoustLocalScores_Load(void){
 u8 *p=JoustLocalScores_Workspace();p[0]=1;
 memcpy(p+2,host_tables[R8(Difficulty)&3],30);return p+2;
}
void JoustLocalScores_Save(void){
 memcpy(host_tables[R8(Difficulty)&3],JoustLocalScores_Workspace()+2,30);
}
u8 JoustLocalScores_Insert(const u8 *score,u8 seat){
 u8 initials[3]={38,(u8)(2+seat),0};
 if(!(score[0]|score[1]|score[2]))return 255;
 u8 *table=JoustLocalScores_Load();
 if(!*JoustLocalScores_Workspace())return 255;
 u8 row=0;while(row<5 && memcmp(score,table+row*6,3)<=0)row++;
 if(row==5)return 255;
 u8 pos=row*6;
 for(u8 i=24;i>pos;i--)table[i+5]=table[i-1];
 memcpy(table+pos,score,3);memcpy(table+pos+3,initials,3);
 JoustLocalScores_Save();return row;
}

u8 JoustLocalScores_Record(u8 seats){
 u8 pending=0;
 for(u8 seat=0;seat<=(R8(PlayerCount)&1u);seat++)if(seats&(1u<<seat)){
  u8 row=JoustLocalScores_Insert(RP(P0Score)+seat*(P1Score-P0Score),seat);
  if(row<5){u8 bit=1u<<row,lower=bit-1u;pending=(pending&lower)|((pending&~lower)<<1)|bit;}
 }
 return pending&31u;
}
void JoustScoreNextInitials(void){
 u8 pending=R8(PrevPausedState),row=0;
 while(pending && !(pending&1)){pending>>=1;row++;}
 if(!pending){joust_frontend_mode=JHIGH;W8(MenuResetTimer,R8(TimerHi)+3);return;}
 W8(PrevResetState,row);W8(PrevSelectState,0);
 memset(RP(MenuJoyDebounceTimer),23,3);joust_frontend_mode=JENTRY;
}
void JoustScoreEntryInput(u8 pressed){
 u8 row=R8(PrevResetState),cursor=R8(PrevSelectState),*c=RP(MenuJoyDebounceTimer)+cursor;
 if(pressed&JOUST_UZEBOX_BTN_UP)*c=*c==48?0:*c==0?23:*c+1;
 if(pressed&JOUST_UZEBOX_BTN_DOWN)*c=*c==0?48:*c==23?0:*c-1;
 if((pressed&JOUST_UZEBOX_BTN_LEFT) && cursor)cursor--;
 if(pressed&(JOUST_UZEBOX_BTN_RIGHT|JOUST_UZEBOX_BTN_A))cursor++;
 if((pressed&JOUST_UZEBOX_BTN_START) || cursor==3){
  memcpy(JoustLocalScores_Load()+row*6+3,RP(MenuJoyDebounceTimer),3);JoustLocalScores_Save();
  W8(PrevPausedState,R8(PrevPausedState)&~(1u<<row));JoustScoreNextInitials();return;
 }
 W8(PrevSelectState,cursor);
}
#endif
