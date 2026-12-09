#include "uzebox.h"
#include "ui_layout.h"
#include <string.h>
u8 ui_text_shift=UI_TEXT_SHIFT;
static u8 loaded;
void UiSettingsLoad(void){
 if(loaded)return;
 loaded=1;struct EepromBlockStruct b;
 if(!EepromReadBlock(0x1002,&b)&&b.data[0]=='U'&&b.data[1]=='I'&&b.data[2]==1&&b.data[3]<=6&&(u8)(b.data[3]^b.data[4])==255)ui_text_shift=b.data[3];
}
u8 UiSettingsSave(u8 shift){
 if(shift>6)return 0;
 struct EepromBlockStruct b;memset(&b,0,sizeof(b));b.id=0x1002;
 b.data[0]='U';b.data[1]='I';b.data[2]=1;b.data[3]=shift;b.data[4]=~shift;
 if(EepromWriteBlock(&b))return 0;
 ui_text_shift=shift;loaded=1;return 1;
}
