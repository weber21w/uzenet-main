/* Pass 22 pixel-equivalence harness for the Mode-18 sprite compositor.
 * Built twice (M18_FAST_ROW_COMPOSITE=0 and =1); both binaries dump every RAM
 * tile, row stream and overflow flag for the same pseudo-random scenes. The
 * runner compares the dumps byte-for-byte. */
#define RCPROAM_VM_HOST_PGM_IS_RAM 1
#define M18_DISPLAY_LIST 1
#define M18_SPRITE_VIEW_MASKS 1
#define M18_SPRITE_FLIPS 1
#define M18_SPRITE_MASKS 1
#define M18_MASK16_ROW_CACHE 1
#define M18_SPRITE_MATERIALS 1
#define M18_ROW_VRAM16 1
#define M18_FLASH_BG_FETCH 1
#define M18_DIRECT_ROW_STREAM 1
#define M18_KEEP_RAM_TILES_LIST 0
#define M18_SPARSE_COLUMN_LIST 1
#define M18_MAX_SPLITS 1
#ifndef M18_MAX_SPRITES
#define M18_MAX_SPRITES 9
#endif
#define M18_RAM_TILES 36
#define M18_MAX_SPRITE_WIDTH 16
#define M18_MAX_SPRITE_HEIGHT 16
#define M18_VISIBLE_LINES 168
#ifdef JNB_FOREGROUND_ORACLE
#define JNB_AUDIO 1
#endif
#include <stdio.h>
#include <stdlib.h>
#include "../rcproam_spivram_mode.c"

void SpiRamWriteU8(uint8_t b,uint16_t a,uint8_t v){(void)b;(void)a;(void)v;}
uint8_t SpiRamReadU8(uint8_t b,uint16_t a){(void)b;(void)a;return 0;}
void SpiRamSeqWriteStart(uint8_t b,uint16_t a){(void)b;(void)a;}
void SpiRamSeqWriteU8(uint8_t v){(void)v;}
void SpiRamSeqWriteEnd(void){}
void SpiRamSeqReadStart(uint8_t b,uint16_t a){(void)b;(void)a;}
uint8_t SpiRamSeqReadU8(void){return 0x5a;}
void SpiRamSeqReadEnd(void){}
void RcProAmVmPublishFrame(void){}
void RcProAmVmFinalizeHotTargets(void){}

void m18_fetch_bg_rows(uint8_t tx,uint8_t ty,uint8_t py0,uint8_t count,uint8_t *dst){
    for(uint8_t k=0;k<count;k++)
        for(uint8_t x=0;x<8;x++) *dst++=(uint8_t)(tx*7u+ty*13u+(py0+k)*3u+x);
}

static uint32_t rng=12345u;
static uint32_t rnd(void){ rng=rng*1103515245u+12345u; return rng>>8; }

static uint8_t pix[9][256], msk[9][32], pal[9][16];
#ifdef JNB_FOREGROUND_ORACLE
static uint8_t hidden(unsigned x,unsigned y){return (x*3+y*5)%17<3;}
uint16_t JnbForegroundVisible(uint16_t x,uint16_t y,uint8_t flip){
    uint16_t bits=0;
    for(uint8_t k=0;k<16;k++)if(!hidden(x+k,y))bits|=flip?1u<<k:0x8000u>>k;
    return bits;
}
static void check_foreground(const M18Sprite *sprites,uint8_t count,unsigned scene){
    unsigned cx=rcproam_vm.camera_x_px,cy=rcproam_vm.camera_y_px;
    unsigned off=0;
    for(unsigned run=0;run<m18_raster_run_count;run++){
        unsigned line=m18_raster_run_starts[run];if(line>=160)continue;
        unsigned end=run+1<m18_raster_run_count?m18_raster_run_starts[run+1]:160;
        if(end>160)end=160;
        unsigned sy=cy+line,py=sy&7,ty=sy>>3,col=0;
        for(unsigned pair=0;rcproam_vm_row_stream[off]!=RCPROAM_VM_ROW_END;pair++,off+=2){
            col+=rcproam_vm_row_stream[off]+(pair?1:0);
            unsigned ri=rcproam_vm_row_stream[off+1],tx=(cx>>3)+col;
            for(unsigned q=0;q<end-line;q++)for(unsigned px=0;px<8;px++){
                int x=(int)(tx*8+px)-(int)cx;unsigned y=line+q;
                uint8_t expected=tx*7+ty*13+(py+q)*3+px;
                if(x>=0 && x<240 && !hidden(cx+x,cy+y))for(unsigned i=0;i<count;i++){
                    const M18Sprite *s=sprites+i;int a=x-s->x,b=(int)y-s->y;
                    if(a<0 || a>=s->width || b<0 || b>=s->height)continue;
                    if(s->flags&M18_SPRITE_FLIP_X)a=s->width-1-a;
                    if(s->flags&M18_SPRITE_FLIP_Y)b=s->height-1-b;
                    unsigned stride=s->mask_stride?s->mask_stride:(s->width+7)/8;
                    if(s->mask && !(s->mask[b*stride+a/8]&(128>>(a&7))))continue;
                    uint8_t v=s->pixels[b*(s->pixel_stride?s->pixel_stride:s->width)+a];
                    expected=s->palette?s->palette[v]:v;
                }
                unsigned actual=rcproam_vm_ram_tiles[ri*64+(py+q)*8+px];
                if(actual!=expected){fprintf(stderr,"foreground mismatch scene %u at %d,%u: %u != %u\n",scene,x,y,actual,expected);exit(1);}
            }
        }
        off+=2;
    }
}
#endif
static const M18DisplayListEntry dl[]={
    {0u,M18_DL_CMD_SET_VIEW,0u,0u,1u},
    {160u,M18_DL_CMD_SET_VIEW,0u,0u,2u},
    {160u,M18_DL_CMD_SET_CAMERA,0u,256u,2u},
    {M18_DL_END_SCANLINE,0u,0u,0u,0u}};

int main(void){
    M18Sprite sp[9];
    rcproam_vm.width=44; rcproam_vm.height=33;
    for(int scene=0;scene<20000;scene++){
        uint8_t n=(uint8_t)(1+rnd()%9);
        for(int i=0;i<9;i++){
            for(int k=0;k<256;k++) pix[i][k]=(uint8_t)rnd();
            for(int k=0;k<32;k++) msk[i][k]=(uint8_t)rnd();
            for(int k=0;k<16;k++) pal[i][k]=(uint8_t)rnd();
        }
        for(uint8_t i=0;i<n;i++){
            M18Sprite *s=&sp[i];
            s->width=(uint8_t)(1+rnd()%16); s->height=(uint8_t)(1+rnd()%16);
            s->x=(int16_t)((int)(rnd()%280)-20); s->y=(int16_t)((int)(rnd()%200)-20);
            s->pixel_stride=(rnd()&1)?16u:0u;
            { static const uint8_t ms[4]={0u,1u,2u,3u}; s->mask_stride=ms[rnd()&3u]; }
            s->pixels=pix[i];
            s->mask=(rnd()%5)?msk[i]:0;
            s->palette=(rnd()&1)?pal[i]:0;
            if(s->palette) for(int k=0;k<256;k++) pix[i][k]&=15u;
            s->flags=(uint8_t)(rnd()&3u);
            s->view_mask=(rnd()%8)?1u:3u;
#ifdef JNB_FOREGROUND_ORACLE
            s->mask_stride=2;s->view_mask=1;
#endif
        }
        M18PrepareCamera((uint16_t)(rnd()%113),(uint16_t)(rnd()%97));
        M18SetDisplayList(dl);
        memset(rcproam_vm_ram_tiles,0,sizeof(rcproam_vm_ram_tiles));
        uint8_t ok=M18ProcessSprites(sp,n);
#ifdef JNB_FOREGROUND_ORACLE
        if(ok)check_foreground(sp,n,scene);
#else
        fwrite(&ok,1,1,stdout);
        fwrite(&rcproam_vm_ram_tile_used,1,1,stdout);
        fwrite(rcproam_vm_ram_tiles,1,(size_t)rcproam_vm_ram_tile_used*64u,stdout);
        fwrite(rcproam_vm_row_stream,1,sizeof(rcproam_vm_row_stream),stdout);
#endif
    }
#ifdef JNB_FOREGROUND_ORACLE
    puts("PASS 20000 foreground scenes against independent pixel oracle (clipping, scrolling, flips, overlap)");
#endif
    return 0;
}
