#include "esp_hw.h"
#include "ui_log.h"

static void wait_a(void){
	while(ReadJoypad(0)&BTN_A) WaitVsync(1);
	while(!(ReadJoypad(0)&BTN_A)) WaitVsync(1);
	while(ReadJoypad(0)&BTN_A) WaitVsync(1);
}

void EspHwInit(void){
}

void EspBootNormal(void){
	UI_PRINT(2,4,"GPIO0 high/released");
	UI_PRINT(2,5,"Reset ESP, press A");
	wait_a();
	WaitVsync(120);
}

void EspBootFlash(void){
	UI_PRINT(2,4,"Hold GPIO0 low");
	UI_PRINT(2,5,"Reset ESP");
	UI_PRINT(2,6,"Release GPIO0");
	UI_PRINT(2,7,"Press A");
	wait_a();
	WaitVsync(60);
}
