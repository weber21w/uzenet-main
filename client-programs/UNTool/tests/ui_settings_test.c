#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "uzebox.h"
extern u8 ui_text_shift;
void UiSettingsLoad(void);u8 UiSettingsSave(u8 n);
static struct EepromBlockStruct disk;static u8 missing=1,fail;
char EepromReadBlock(u16 id,struct EepromBlockStruct* b){assert(id==0x1002);*b=disk;return missing;}
char EepromWriteBlock(struct EepromBlockStruct* b){assert(b->id==0x1002);if(fail)return 1;disk=*b;missing=0;return 0;}
int main(int argc,char** argv){
 if(argc>1){disk.data[0]='U';disk.data[1]='I';disk.data[2]=1;disk.data[3]=6;disk.data[4]=(u8)~6;missing=0;
 if(argv[1][0]=='b')disk.data[3]=7;
 if(argv[1][0]=='c')disk.data[4]^=1;
 UiSettingsLoad();assert(ui_text_shift==(argv[1][0]=='v'?6:3));return 0;}
 UiSettingsLoad();assert(ui_text_shift==3);assert(!UiSettingsSave(7));
 assert(UiSettingsSave(0)&&ui_text_shift==0);assert(UiSettingsSave(6)&&ui_text_shift==6);
 fail=1;assert(!UiSettingsSave(2)&&ui_text_shift==6);assert(disk.data[3]==6);
 puts("PASS: bounded saved inset, missing EEPROM default and write failure preservation");
}
