#include <stdio.h>
#include <string.h>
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

    /* The live list must survive the long physics portion of GameTick. */
    sprites[0].x=37;
    sprites[0].y=19;
    Pool_RenderBegin();
    if(sprites[0].x!=37 || sprites[0].y!=19)
        return fail("Pool_RenderBegin cleared the live sprite list");

    for(i=0;i<16;i++) Pool_HideBall(i);
    Pool_LoadBallFrame4bpp(1,BALL_SOLID,1,0,8,8);
    Pool_StampBallBlock(1,9,9,8);
    Pool_SetBallMotionPriority(1,1);

    Pool_LoadBallFrame4bpp(2,BALL_SOLID,2,0,8,8);
    Pool_StampBallBlock(2,41,9,8);
    Pool_SetBallMotionPriority(2,0);

    Pool_RenderEnd();
#if POOL_LOW_FLICKER_BALLS
    if(sprites[0].x!=8 || sprites[0].y!=8)
        return fail("low-flicker ball was not tile-aligned");
    if((sprites[0].tileIndex&3)!=3)
        return fail("low-flicker ball did not select the 3,3 internal offset");
#else
    if(sprites[0].x!=9 || sprites[0].y!=9)
        return fail("moving ball did not receive first RAM-tile admission");
#endif
    if(sprites[1].x!=OFF_SCREEN)
        return fail("inactive ball exceeded the test RAM-tile budget");

    puts("persistent sprite list, moving-ball priority, and one-tile ball mode: PASS");
    return 0;
}
