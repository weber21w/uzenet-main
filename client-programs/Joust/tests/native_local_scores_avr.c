#include <string.h>
#include "joust_local_scores.h"
u8 sprites[33];
volatile u8 local_score_result,local_score_error;
volatile u16 local_score_case;
static u8 expected[30];
static u8 stored[4][30],difficulty,available=1,fail_write;
u8 *JoustLocalScores_Workspace(void){return sprites;}
u8 *JoustLocalScores_Load(void){sprites[0]=available;memcpy(sprites+2,stored[difficulty],30);return sprites+2;}
void JoustLocalScores_Save(void){if(fail_write){sprites[0]=0;return;}memcpy(stored[difficulty],sprites+2,30);}
static u8 model(const u8 *score,const u8 *name){
 if(!(score[0]|score[1]|score[2]))return 255;
 u8 row=0;while(row<5 && memcmp(score,expected+row*6,3)<=0)row++;
 if(row==5)return 255;
 memmove(expected+(row+1)*6,expected+row*6,(4-row)*6);
 memcpy(expected+row*6,score,3);memcpy(expected+row*6+3,name,3);return row;
}
#define CHECK(v,e) do{if(!(v)){local_score_error=(e);goto fail;}}while(0)
int main(void){
 u8 zero[3]={0},name[3]={38,2,0};u16 seed=7800;
 for(difficulty=0;difficulty<4;difficulty++){
  memset(expected,0,30);memset(sprites,165,sizeof sprites);
  CHECK(JoustLocalScores_Insert(zero,0)==255,1);
  for(local_score_case=0;local_score_case<96;local_score_case++){
   u8 score[3];
   for(u8 i=0;i<3;i++){seed=seed*109+89;u8 n=(seed>>8)%100;score[i]=(n/10<<4)|(n%10);}
   u8 want=model(score,name),got=JoustLocalScores_Insert(score,0);CHECK(got==want,2);
   CHECK(!memcmp(JoustLocalScores_Load(),expected,30),3);CHECK(sprites[32]==165,4);
  }
  memcpy(zero,expected,3);CHECK(JoustLocalScores_Insert(zero,0)==model(zero,name),5);
  CHECK(!memcmp(stored[difficulty],expected,30),6);
  memset(zero,0,3);
 }
 difficulty=0;u8 maximum[3]={0x99,0x99,0x99};available=0;
 CHECK(JoustLocalScores_Insert(maximum,0)==255,7);
 available=1;fail_write=1;CHECK(JoustLocalScores_Insert(maximum,0)==255,8);
 local_score_result=0xa5;for(;;){}
fail:local_score_result=0x5a;for(;;){}
}
