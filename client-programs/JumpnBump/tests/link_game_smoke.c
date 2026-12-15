#define JNB_HOST_TEST 1
#define JNB_LINK_CABLE 1
#ifndef JNB_LINK_ROLE
#define JNB_LINK_ROLE 0
#endif
#include "../JumpnBump.c"
#include <stdio.h>
#include <string.h>

SpriteStruct sprites[MAX_SPRITES];
static u8 vram[SCREEN_TILES_V][SCREEN_TILES_H];

void SetTile(u8 x,u8 y,unsigned int tile){ if(x<SCREEN_TILES_H && y<SCREEN_TILES_V) vram[y][x]=(u8)tile; }
void ClearVram(void){ memset(vram,0,sizeof(vram)); }
void SetTileTable(const char *table){ (void)table; }
void SetSpritesTileBank(u8 bank,const char *table){ (void)bank; (void)table; }
void InitMusicPlayer(const void *patches){ (void)patches; }
void SetMasterVolume(u8 volume){ (void)volume; }
void TriggerFx(u8 patch,u8 volume,bool retrig){ (void)patch; (void)volume; (void)retrig; }
u16 ReadJoypad(u8 port){ (void)port; return 0u; }
void WaitVsync(u8 frames){ (void)frames; }

void JnbLink_Init(void){}
u8 JnbLink_Field(u8 rawPad,u8 *p0Pad,u8 *p1Pad){ (void)rawPad; *p0Pad=0u; *p1Pad=0u; return 1u; }
u8 JnbLink_LagFields(void){ return 0u; }

static int fail(int n,const char *s){ fprintf(stderr,"FAIL %d: %s\n",n,s); return n; }

int main(void){
    if(MAX_PLAYERS != 4u) return fail(1,"link build must retain four rabbits");
    JnbInitGame();
    if(player_enabled != 0x0fu) return fail(2,"all four rabbits enabled in link mode");
    if(bot_enabled != 0x0cu) return fail(3,"P2/P3 deterministic bots enabled in link mode");

    /* Keep all four rabbits in one camera view on known ground so the renderer
       must allocate all sixteen 8x8 sprite descriptors. */
    for(u8 i=0u;i<4u;++i){
        memset(&player[i],0,sizeof(player[i]));
        player[i].x=(s16)((96u + 32u*i) << JNB_FP_SHIFT);
        player[i].y=(s16)(208u << JNB_FP_SHIFT);
        player[i].state=STATE_GROUNDED;
    }
    JnbRenderGame();
    for(u8 s=0u;s<16u;++s)
        if(sprites[s].x==255u || sprites[s].y==255u) return fail(4,"all four rabbit metasprites rendered");

    /* The two non-wire rabbits still participate through deterministic AI. */
    if(!JnbStepGame()) return fail(5,"linked simulation step");
    if(player[2].pad==0u || player[3].pad==0u) return fail(6,"linked bots generated deterministic input");

    puts("JumpnBump four-rabbit link-game smoke: PASS");
    return 0;
}
