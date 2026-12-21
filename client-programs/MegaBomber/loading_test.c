#include <avr/pgmspace.h>
#include <uzebox.h>
#include "data/loading_mode1.inc"

static void LoadingTestBar(u8 pixels){
    for(u8 i=0;i<LOADING_MODE1_W;i++){
        u8 fill=0U;
        u8 start=(u8)(i*8U);
        if(pixels>start){
            fill=(u8)(pixels-start);
            if(fill>8U) fill=8U;
        }
        SetTile((char)(LOADING_MODE1_X+i),(char)0,(u16)(LOADING_MODE1_BAR_BASE+fill));
    }
}

int main(void){
    u8 pixels=0U;
    SetTileTable((const char *)LoadingMode1Tiles);
    for(u8 y=0;y<LOADING_MODE1_H;y++){
        for(u8 x=0;x<30U;x++){
            SetTile((char)x,(char)y,pgm_read_word(&LoadingMode1Map[(u16)y*30U+x]));
        }
    }
    LoadingTestBar(0U);
    FadeIn(0,false);
    for(;;){
        WaitVsync(2);
        if(pixels<(u8)(LOADING_MODE1_W*8U)) pixels++;
        LoadingTestBar(pixels);
    }
    return 0;
}
