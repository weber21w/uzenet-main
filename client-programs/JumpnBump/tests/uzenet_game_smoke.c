#define JNB_HOST_TEST 1
#define JNB_UZENET 1
#include "../JumpnBump.c"
#include <stdio.h>
#include <string.h>

SpriteStruct sprites[MAX_SPRITES];
static u8 vram[SCREEN_TILES_V][SCREEN_TILES_H];
u8 jnb_un_active=1u, jnb_un_seed=9u, jnb_un_network_mask=0x05u, jnb_un_local_mask=0x01u;

void SetTile(u8 x,u8 y,unsigned int tile){ if(x<SCREEN_TILES_H && y<SCREEN_TILES_V) vram[y][x]=(u8)tile; }
void ClearVram(void){ memset(vram,0,sizeof(vram)); }
void SetTileTable(const char *table){ (void)table; }
void SetSpritesTileBank(u8 bank,const char *table){ (void)bank;(void)table; }
void InitMusicPlayer(const void *patches){ (void)patches; }
void SetMasterVolume(u8 volume){ (void)volume; }
void TriggerFx(u8 patch,u8 volume,bool retrig){ (void)patch;(void)volume;(void)retrig; }
u16 ReadJoypad(u8 port){ (void)port; return 0u; }
void WaitVsync(u8 frames){ (void)frames; }
void JnbUzeNet_Init(void){}
u8 JnbUzeNet_Connect(void){ return 1u; }
u8 JnbUzeNet_Ready(void){ return 1u; }
u8 JnbUzeNet_GameLoaded(void){ return 1u; }
u8 JnbUzeNet_LagFields(void){ return 0u; }
void JnbUzeNet_Leave(void){}
u8 JnbUzeNet_Field(u8 rawPad,u8 outPads[4]){
    (void)rawPad;
    outPads[0]=BTN_LEFT; outPads[1]=0u; outPads[2]=BTN_RIGHT; outPads[3]=0u;
    return 1u;
}

static int fail(int n,const char *s){ fprintf(stderr,"FAIL %d: %s\n",n,s); return n; }

int main(void){
    if(MAX_PLAYERS!=4u) return fail(1,"UzeNet must retain four rabbits");
    JnbInitGame();
    if(player_enabled!=0x0fu) return fail(2,"all rabbits active");
    if(bot_enabled!=0x0au) return fail(3,"only unnetworked seats are bots");

    for(u8 i=0;i<4u;i++){
        memset(&player[i],0,sizeof(player[i]));
        player[i].x=(s16)((96u+32u*i)<<JNB_FP_SHIFT);
        player[i].y=(s16)(208u<<JNB_FP_SHIFT);
        player[i].state=STATE_GROUNDED;
    }
    JnbRenderGame();
    for(u8 s=0;s<16u;s++) if(sprites[s].x==255u || sprites[s].y==255u)
        return fail(4,"UzeNet build did not render all four rabbit metasprites");

    if(!JnbStepGame()) return fail(5,"UzeNet synchronized step");
    if(player[0].pad!=BTN_LEFT || player[2].pad!=BTN_RIGHT) return fail(6,"network pad slots");
    if(player[1].pad==0u || player[3].pad==0u) return fail(7,"unclaimed seats did not run deterministic bots");

    puts("JumpnBump four-rabbit UzeNet game smoke: PASS");
    return 0;
}
