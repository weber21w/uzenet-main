#include "Radio.h"
static u8 scratch[64];
extern unsigned char sound_enabled;
void Radio_Init(u8 banks){ (void)banks; sound_enabled=0; }
void Radio_ServiceAudio(void){}
void Radio_RequestFavorites(void){}
u8 Radio_SuspendForUpdater(void){ sound_enabled=0; return 1; }
u8 *Radio_GetScratch(void){ return scratch; }
