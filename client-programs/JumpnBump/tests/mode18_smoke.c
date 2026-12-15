#define JNB_HOST_TEST 1
#define JNB_MODE18 1
#define M18_DISPLAY_LIST 1
#define M18_SPRITE_VIEW_MASKS 1
#define M18_SPRITE_FLIPS 1
#define M18_ROW_VRAM16 1
#define M18_MAX_SPLITS 2
#define M18_MAX_SPRITES 4
#define M18_MAX_SPRITE_WIDTH 16
#define M18_MAX_SPRITE_HEIGHT 16
#define M18_VISIBLE_LINES 168
#include "spiram.h"
#include "../rcproam_spivram_mode.h"
void RcProAmVmSetReady(uint8_t ready);
void RcProAmVmSetDiagnostic(uint8_t color);
#include "../JumpnBump.c"
#include <stdio.h>
#include <string.h>

RcProAmVmState rcproam_vm;
volatile u8 rcproam_vm_ready;
uint16_t m18_exact_edge_ptrs[M18_VISIBLE_LINES * 2u];
uint8_t m18_edge_patch_first = 0xffu, m18_edge_patch_end = 0u;
SpriteStruct sprites[MAX_SPRITES];

static M18Sprite captured[MAX_PLAYERS];
static const M18DisplayListEntry *captured_dl;
static u16 captured_cam_x,captured_cam_y;
static struct { u8 bank; u16 addr; u8 value; } writes[160];
static u16 write_count;
static u8 seq_bank; static u16 seq_addr;
static u8 fake_spi[2][65536];

void SetTile(u8 x,u8 y,unsigned int tile){(void)x;(void)y;(void)tile;}
void ClearVram(void){}
void SetTileTable(const char *table){(void)table;}
void SetSpritesTileBank(u8 bank,const char *table){(void)bank;(void)table;}
void InitMusicPlayer(const void *patches){(void)patches;}
void SetMasterVolume(u8 volume){(void)volume;}
void TriggerFx(u8 patch,u8 volume,bool retrig){(void)patch;(void)volume;(void)retrig;}
u16 ReadJoypad(u8 port){(void)port;return 0;}
void WaitVsync(u8 frames){(void)frames;}
void ReadControllers(void){}
u8 GetVsyncFlag(void){return 1;}
void ClearVsyncFlag(void){}

void SpiRamWriteU8(u8 bank,u16 addr,u8 value){
    fake_spi[bank & 1u][addr]=value;
    if(write_count<160){ writes[write_count].bank=bank; writes[write_count].addr=addr; writes[write_count].value=value; } write_count++;
}
u8 SpiRamReadU8(u8 bank,u16 addr){return fake_spi[bank & 1u][addr];}
void SpiRamSeqWriteStart(u8 bank,u16 addr){seq_bank=bank;seq_addr=addr;}
void SpiRamSeqWriteU8(u8 value){SpiRamWriteU8(seq_bank,seq_addr,value); seq_addr++; if(!seq_addr) seq_bank++;}
void SpiRamSeqWriteEnd(void){}
void SpiRamSeqReadStart(u8 bank,u16 addr){(void)bank;(void)addr;}
u8 SpiRamSeqReadU8(void){return 0;}
void SpiRamSeqReadEnd(void){}

u8 RcProAmVmSetMap(uint32_t spi_base,uint16_t width,uint16_t height){rcproam_vm.spi_base=spi_base;rcproam_vm.width=width;rcproam_vm.height=height;return 1;}
void M18SetStaticMap(const uint8_t *map,uint16_t width,uint16_t height){(void)map;(void)width;(void)height;}
void RcProAmVmSetFlashTilesBase(uint16_t base){(void)base;}
void RcProAmVmSetReady(u8 ready){rcproam_vm_ready=ready;}
void RcProAmVmSetDiagnostic(u8 color){(void)color;}
void M18PrepareCamera(uint16_t x,uint16_t y){captured_cam_x=x;captured_cam_y=y;rcproam_vm.camera_x_px=x;rcproam_vm.camera_y_px=y;rcproam_vm.fine_x=(u8)(x&7u);rcproam_vm.fine_y=(u8)(y&7u);}
void M18SetDisplayList(const M18DisplayListEntry *list){captured_dl=list;}
const M18DisplayListEntry *M18GetDisplayList(void){return captured_dl;}
u8 M18ProcessSprites(const M18Sprite *s,u8 count){memset(captured,0,sizeof(captured)); for(u8 i=0;i<count && i<MAX_PLAYERS;i++) captured[i]=s[i]; return 1;}

static int req(int c,int n,const char *m){if(c)return 0;fprintf(stderr,"FAIL %d: %s\n",n,m);return n;}

int main(void){
    int r; u16 cx,cy;
    rcproam_vm.spi_base=0;
    rcproam_vm.width=JNB_BG_WIDTH;
    rcproam_vm.height=JNB_VIDEO_MAP_HEIGHT;
    if((r=req(jnb_init_mode18_video()!=0,0,"Mode18 SPI/map initialization"))) return r;
    WaitFreshVsync();
    player_enabled=0x0f; bot_enabled=0;
    memset(player,0,sizeof(player));

    player[0].x=(s16)(176<<JNB_FP_SHIFT);
    player[0].y=(s16)(128<<JNB_FP_SHIFT);
    camera_for_player(&cx,&cy);
    if((r=req(cx==56 && cy==48,1,"pixel camera centers focus in 240x160 arena"))) return r;
    player[0].x=(s16)(336<<JNB_FP_SHIFT);
    player[0].y=(s16)(240<<JNB_FP_SHIFT);
    camera_for_player(&cx,&cy);
    if((r=req(cx==112 && cy==96,2,"camera clamps to 352x256 playfield"))) return r;

    if((r=req(jnb_m18_display_list[1].scanline==160 && jnb_m18_display_list[2].camera_y_px==256,3,"HUD split/camera"))) return r;
    if((r=req(jnb_m18_display_list[0].view_mask==JNB_ARENA_VIEW_BIT && jnb_m18_display_list[1].view_mask==JNB_HUD_VIEW_BIT,4,"HUD view separation"))) return r;

    JnbInitGame();
    player[0].x=(s16)(120<<JNB_FP_SHIFT);
    player[0].y=(s16)(88<<JNB_FP_SHIFT);
    player[0].bumps=37;
    player[1].bumps=4;
    write_count=0;
    JnbRenderGame();
    if((r=req(captured_dl==jnb_m18_display_list,5,"render installs split list"))) return r;
    if((r=req(captured[0].width==16 && captured[0].height==16 && captured[0].view_mask==JNB_ARENA_VIEW_BIT,6,"rabbit uses one 16x16 Mode18 sprite"))) return r;
    if((r=req(captured_cam_x<=112 && captured_cam_y<=96,7,"render camera bounds"))) return r;
    if((r=req(write_count==128,8,"initial exact HUD patches 8 row pointers x 2 digits x 4 players"))) return r;
    {
        const uint32_t base=(((uint32_t)JNB_BG_HEIGHT*8u)*JNB_BG_WIDTH+JNB_HUD_SCORE_X0)*2u;
        const u16 ptr=jnb_exact_row_ptr1(pgm_read_word(&jnb_exact_hud_digit_tiles[3u]),0u);
        if((r=req(writes[0].addr==(u16)base && writes[0].value==(u8)ptr,9,"HUD tens row-pointer low byte"))) return r;
        if((r=req(writes[1].addr==(u16)(base+1u) && writes[1].value==(u8)(ptr>>8),10,"HUD tens row-pointer high byte"))) return r;
    }

    /* Pass 22 spring board: the initial VRAM holds the resting frame and a
     * frame change rewrites exactly its 16 lines x 3 cells of row pointers. */
    {
        const uint32_t cell0=((uint32_t)JNB_SPRING_TY*8u*JNB_BG_WIDTH+JNB_SPRING_TX)*2u;
        for(u8 f=0; f<6; ++f){
            jnb_spring_frame=f;
            write_count=0;
            JnbRenderGame();
            if(f!=SPRING_REST_FRAME || 1){
                for(u8 line=0; line<16; ++line)
                    for(u8 cx=0; cx<3; ++cx){
                        const u16 tile=pgm_read_word(&jnb_spring_tile_ids[f*6u+(line>>3)*3u+cx]);
                        const u16 p=jnb_exact_row_ptr1(tile,(u8)(line&7u));
                        const uint32_t a=cell0+((uint32_t)line*JNB_BG_WIDTH+cx)*2u;
                        if((r=req(fake_spi[0][(u16)a]==(u8)p && fake_spi[0][(u16)(a+1u)]==(u8)(p>>8),11,"spring row pointers"))) return r;
                    }
            }
            if(f>0 && (r=req(write_count==96,12,"spring frame change writes 96 bytes"))) return r;
            /* Edge-pointer and sprite-restore lookups see the same frame. */
            if((r=req(jnb_bg_tile((u16)(JNB_SPRING_TY*JNB_BG_WIDTH+JNB_SPRING_TX))==pgm_read_word(&jnb_spring_tile_ids[f*6u]),13,"spring tile override"))) return r;
        }
        write_count=0;
        JnbRenderGame();
        if((r=req(write_count==0,14,"unchanged spring frame costs no SPI writes"))) return r;
    }

    puts("JumpnBump Mode 18 split-HUD smoke test: PASS");
    return 0;
}
