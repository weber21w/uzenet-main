#include <avr/io.h>
#include <stdint.h>
#include <string.h>
#include "../videoModeRcProAm/m18_collect.h"
typedef struct {int16_t x,y;uint8_t width,height,pixel_stride,mask_stride;const uint8_t *pixels,*mask,*palette;uint8_t flags,view_mask;} M18Sprite;
typedef char Layout[(sizeof(M18Sprite)==16)?1:-1];
#define M18_SPRITE_VIEW_MASKS 1
#define M18_SPARSE_COLUMN_LIST 1
#define M18_MAX_SPRITES 4
#define M18_SPARSE_COL_CAP 12
#define RCPROAM_VM_VISIBLE_W_PX 240
#define RCPROAM_VM_SCAN_COLS 31
uint8_t m18_sprite_overflow;
static uint8_t m18_sprite_visible_in_view(const M18Sprite *s,uint8_t view){return (s->view_mask&view)!=0;}
static uint8_t m18_sprite_supported(const M18Sprite *s){return s && s->pixels && s->width && s->height && s->width<=16 && s->height<=16;}
static uint8_t m18_sparse_add_col(uint8_t *cols,uint8_t n,uint8_t col){
    uint8_t i=0;while(i<n && cols[i]<col)i++;
    if(i<n && cols[i]==col)return n;
    if(n>=12){m18_sprite_overflow=1;return n;}
    for(uint8_t j=n;j>i;j--)cols[j]=cols[j-1];cols[i]=col;return n+1;
}
#include "../videoModeRcProAm/m18_collect_ref.inc"
M18Sprite collect_sprites[4];
uint8_t collect_active[6],collect_columns[14];
volatile uint8_t core_result;
volatile uint32_t core_cases,core_clocks[54];
extern uint8_t CheckCollectAbi(void);
static void setup(void){
    memset(collect_sprites,0,sizeof collect_sprites);
    for(uint8_t k=0;k<4;k++){
        collect_sprites[k].x=k*64;collect_sprites[k].y=k*32;
        collect_sprites[k].width=collect_sprites[k].height=16;
        collect_sprites[k].pixels=(void *)0x1234;collect_sprites[k].view_mask=255;
    }
}
static void check(uint8_t count,uint8_t view,uint8_t line,uint8_t run,uint8_t fine,uint8_t overflow){
    uint8_t ea[6],ec[14];M18Sprite saved[4];memcpy(saved,collect_sprites,sizeof saved);
    memset(collect_active,0xa5,sizeof collect_active);memset(collect_columns,0x5a,sizeof collect_columns);
    m18_sprite_overflow=overflow;
    uint16_t expected=m18_collect_sprite_columns_c(collect_sprites,count,view,line,run,fine,collect_active+1,collect_columns+1);
    uint8_t ef=m18_sprite_overflow;
    memcpy(ea,collect_active,sizeof ea);memcpy(ec,collect_columns,sizeof ec);
    memset(collect_active,0xa5,sizeof collect_active);memset(collect_columns,0x5a,sizeof collect_columns);
    m18_sprite_overflow=overflow;
    uint16_t actual=M18CollectSpriteColumns(collect_sprites,count,view,line,run,fine,collect_active+1,collect_columns+1);
    if(actual!=expected || ef!=m18_sprite_overflow || memcmp(ea,collect_active,sizeof ea) || memcmp(ec,collect_columns,sizeof ec) || memcmp(saved,collect_sprites,sizeof saved)){
        core_result=1;for(;;);
    }
    core_cases++;
}
int main(void){
    uint16_t v=0;
    do{
        setup();for(uint8_t k=0;k<4;k++){collect_sprites[k].x=v+k*257u;collect_sprites[k].y=k*32+((v>>9)&7);}
        uint8_t line=(v>>8)%168,run=8;if(line+run>168)run=168-line;
        check(4,255,line,run,v&7,v&1);
    }while(++v);
    do{
        setup();for(uint8_t k=0;k<4;k++){collect_sprites[k].x=k*64+(v&7);collect_sprites[k].y=v+k*257u;}
        uint8_t line=v%168,run=1+((v>>8)&7);if(line+run>168)run=168-line;
        check(4,255,line,run,v&7,v&1);
    }while(++v);
    for(uint8_t present=0;present<2;present++)do{
        /* Every width/height byte pair with both null and valid pixels. */
        memset(collect_sprites,0,sizeof collect_sprites);M18Sprite *s=collect_sprites;
        s->width=v;s->height=v>>8;s->pixels=present?(void*)0x1234:0;s->view_mask=255;
        check(4,255,0,8,v&7,v>>8);
    }while(++v);
    do{
        setup();for(uint8_t k=0;k<4;k++){
            collect_sprites[k].view_mask=(uint8_t)(v+k*37u);
            collect_sprites[k].x=(k&1)?192:0;collect_sprites[k].y=0;
        }
        check(v%5,v>>8,0,8,v&7,v&1);
    }while(++v);
    const int16_t edge[]={-32768,-32767,-17,-16,-15,-8,-1,0,1,7,8,15,16,223,224,225,239,240,241,32752,32766,32767};
    for(uint8_t x=0;x<22;x++)for(uint8_t y=0;y<22;y++)for(uint8_t fine=0;fine<8;fine++){
        setup();for(uint8_t k=0;k<4;k++){collect_sprites[k].x=edge[x];collect_sprites[k].y=edge[y];}
        check(4,255,(y%21)*8,8,fine,0);
    }
    uint16_t rng=0xace1;
    for(uint16_t n=0;n<4096;n++){
        setup();for(uint8_t k=0;k<4;k++){
            rng=rng*109u+173u;collect_sprites[k].x=(int16_t)(rng%280)-24;
            rng=rng*109u+173u;collect_sprites[k].y=(int16_t)(rng%200)-20;
            collect_sprites[k].width=1+(rng&15);collect_sprites[k].height=1+((rng>>4)&15);
        }
        check(4,255,n%21*8,8,n&7,n&1);
    }
    setup();for(uint8_t k=0;k<4;k++){collect_sprites[k].x=k*24;collect_sprites[k].y=0;collect_sprites[k].view_mask=1;}
    if(!CheckCollectAbi()){core_result=2;for(;;);}
    core_cases++;core_result=165;for(;;);
}
