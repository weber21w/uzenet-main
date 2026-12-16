#include <stdio.h>
#include <uzebox.h>
#include "pool_render_hooks.h"
#include "uze_billiards.h"

struct SpriteStruct sprites[MAX_SPRITES];
u8 vram[24*17];
struct ScreenType Screen;
u8 free_tile_index;
void ProcessSprites(void){}

static int fail(const char* msg){
    fprintf(stderr,"FAIL: %s\n",msg);
    return 1;
}

int main(void){
    u8 i;
    Pool_RenderInit();
    Pool_RenderBegin();
    for(i=0;i<16;i++){
        u8 kind=(i==0)?BALL_CUE:((i==8)?BALL_EIGHT:((i>=9)?BALL_STRIPE:BALL_SOLID));
        u8 number=i;
        s16 sx=(s16)(7+(i&7)*16);
        s16 sy=(s16)(39+(i>>3)*16);
        if(!Pool_LoadBallFrame4bpp(i,kind,number,(u8)(i*3),8,8))
            return fail("could not load full-size ball frame");
        Pool_StampBallBlock(i,sx,sy,8);
        Pool_SetBallMotionPriority(i,1);
    }
    Pool_RenderEnd();
    if(Pool_RenderRejectedSprites()!=0)
        return fail("16 full-size balls exceeded a 16-tile budget");
    for(i=0;i<16;i++){
        if(sprites[i].x==OFF_SCREEN)
            return fail("a full-size ball was omitted");
        if((sprites[i].x&7) || (sprites[i].y&7))
            return fail("a full-size ball descriptor was not tile-aligned");
    }
    puts("iteration46 sixteen one-RAM-tile balls: PASS");
    return 0;
}
