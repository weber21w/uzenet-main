/* Capture actual HUD_Gameplay tilemaps for deterministic visual inspection.
 * HUD_SOURCE may point at the saved implementation for the before panel. */
#include <stdio.h>
#include <assert.h>
#ifndef HUD_SOURCE
#define HUD_SOURCE "../hud.c"
#endif
#include HUD_SOURCE

int main(void){
    u8 skills[14]={0,1,2,5,10,25,50,99,3,7,12,15,30,8};
    u8 test;
    HUD_Init();
    for(test=0;test<6;test++){
        u8 current=test==4?13:(test==2?2:5),window=test==4?6:0;
        HUD_Gameplay(531,12,25,skills,14,current,window,test==5,255,test==1,
                     test==3,9,12,test>=2,125);
        HUD_Publish();
        assert(fwrite(hudVram[hudFrontPage],1,HUD_PAGE_BYTES,stdout)==HUD_PAGE_BYTES);
    }
    return 0;
}
