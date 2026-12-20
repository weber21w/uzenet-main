#include <assert.h>
#include <stdio.h>
#include <string.h>
#define POOL_HOST_RENDER_DEFER 1
#include "../mode13_renderer.c"

struct SpriteStruct sprites[MAX_SPRITES];
u8 vram[24*17];
struct ScreenType Screen;
u8 free_tile_index;
void ProcessSprites(void){}

int main(void){
    Pool_RenderInit();
    for(u8 i=0;i<16;i++){
        Pool_LoadBallFrame4bpp(i,i?BALL_SOLID:BALL_CUE,i%8,0,8,8);
        Pool_StampBallBlock(i,9+(i%8)*20,9+(i/8)*32,8);
        Pool_SetBallMotionPriority(i,1);
    }
    Pool_RenderBegin();commit_sprites();
    assert(sprites[0].x==OFF_SCREEN);
    Pool_RenderEnd();
    assert(sprites[0].x==OFF_SCREEN); /* no partial publication */
    commit_sprites();
    for(u8 i=0;i<16;i++)assert(sprites[i].x!=OFF_SCREEN);
    assert(predicted_tiles<=32 && rejected_sprites==0);
    struct SpriteStruct stable[MAX_SPRITES];memcpy(stable,sprites,sizeof stable);
    for(u8 frame=0;frame<40;frame++){
        Pool_RenderBegin();Pool_RenderEnd();commit_sprites();
        assert(!memcmp(stable,sprites,sizeof stable));
    }
    for(u8 i=1;i<16;i++)Pool_HideBall(i);
    for(u8 x=9;x<25;x++){
        Pool_RenderBegin();Pool_StampBallBlock(0,x,25,8);
        u8 old=sprites[0].x;commit_sprites();assert(sprites[0].x==old);
        Pool_RenderEnd();assert(sprites[0].x==old);
        commit_sprites();assert(sprites[0].x==x+1 && sprites[0].y==26);
    }
    puts("iteration49 atomic sprite commit, pixel motion, stable full rack and RAM budget: PASS");
    return 0;
}
