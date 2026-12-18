#include <assert.h>
#include <stdio.h>
#include <string.h>
#define ESP_ENROLL_STANDALONE
#define main unused_tool_main
#include "../UNTool.c"
#undef main
static u8 accepted,clears;static u16 choice;static char screen[24][87];
void UzenetEnrollSetAgreement(u8 value){accepted=value;}
void UiClear(void){memset(screen,0,sizeof(screen));clears++;}
void UiPrint_P(u8 x,u8 y,PGM_P value){assert(y<24 && x+strlen(value)<82);strcpy(screen[y]+x,value);}
u16 InputChooseAB(void){assert(!accepted);return choice;}
int main(void){
 accepted=1;choice=BTN_B;assert(!enrollment_agreement() && !accepted && clears==1);
 choice=BTN_A;assert(enrollment_agreement() && accepted && clears==2);
 choice=BTN_B;assert(!enrollment_agreement() && !accepted && clears==3);
 for(u8 y=0;y<24;y++){for(u8 x=0;x<86;x++)if(!screen[y][x])screen[y][x]=' ';screen[y][86]=0;puts(screen[y]);}
 puts("PASS: exact disclaimer visible, explicit A acceptance, B cancellation clears prior acceptance");
}
