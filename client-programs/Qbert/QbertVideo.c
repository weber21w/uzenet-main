/* Original PICO-8 sprite rectangles, palette and colour-change masks. */
#include "QbertVideo.h"
#include "QbertCoproc.h"
#include "data/QbertCoprocAssets.h"
#include <string.h>
static u8 cube_top,cube_from;
static u8 cache_enabled,board_valid,board_building;
static struct {s16 x,y;u8 valid,mode,layout,level,round,clear,colours[3];} scene;
static void Rect(s16 x,s16 y,u16 w,u16 h,u8 colour) {
    struct __attribute__((packed)){u8 op,c;s16 x,y;u16 w,h;} p={2,colour,x,y,w,h};
    QbertCoprocCommand(&p,sizeof(p));
}
static void Mask(u8 slot,u8 glyph,s16 x,s16 y,u8 colour) {
    struct __attribute__((packed)){u8 op,slot,fg,bg,w,h,advance,first,bytes,flags;
        s16 x,y;u8 n,ch;} p={15,slot,colour,0,slot==3?72:16,16,0,0,slot==3?144:32,0,x,y,1,glyph};
    QbertCoprocCommand(&p,sizeof(p));
}
static void Art(u8 id,s16 x,s16 y,u8 full_w,u8 flags) {
    u16 off=pgm_read_word(cp_art_offsets+id);
    if(off==65535)return;
    u8 flip=flags&1;
    struct __attribute__((packed)){u8 op,slot,flags,res;s16 x,y;u16 w,h,off,stride;} p;
    p.op=5;p.slot=0;p.flags=5|(flip?2:0);p.res=0;
    p.w=pgm_read_byte(cp_art_width+id);p.h=pgm_read_byte(cp_art_height+id);
    u8 dx=pgm_read_byte(cp_art_dx+id);
    p.x=x+(flip?full_w-dx-p.w:dx);p.y=y+pgm_read_byte(cp_art_dy+id);
    p.off=off;p.stride=p.w/2;
    if(flags&2) {
        u16 blue=pgm_read_word(cp_p2_offsets+id);
        if(blue!=65535)p.off=blue;
    }
    QbertCoprocCommand(&p,sizeof(p));
    u8 black=pgm_read_byte(cp_black_glyph+id);
    if(black!=255)Mask(2,black+flip,x,y,0);
}
static void Text(s16 x,s16 y,const char *s,u8 c,u8 flash) {
    struct __attribute__((packed)){u8 op,slot,fg,bg,w,h,advance,first,bytes,flags;
        s16 x,y;u8 n;char text[30];} p={15,1,c,0,3,5,4,32,3,2,x,y,0,{0}};
    while(p.n<sizeof(p.text)) {
        char ch=flash?pgm_read_byte(s++):*s++;
        if(!ch)break;
        p.text[p.n++]=ch;
    }
    QbertCoprocCommand(&p,15+p.n);
}
void QbertVideoText(u8 x,u8 y,const char *s,u8 c){Text(x,y,s,c,0);}
void QbertVideoTextFlash(u8 x,u8 y,const char *s,u8 c){Text(x,y,s,c,1);}
void QbertVideoNumber(u8 x,u8 y,u16 v,u8 c) {
    char b[11];u8 i=10;b[i]=0;
    do{b[--i]='0'+v%10;v/=10;}while(v&&i);
    Text(x,y,b+i,c,0);
}
void QbertVideoInit(void) {
    QbertHardwareInit();WaitVsync(120);QbertCoprocBegin(0);
}
void QbertPlatformClear(u8 c){
    QbertGame *g=QbertGetGame();c&=15;
    u8 full=!scene.valid||g->state!=QBERT_GS_GAME||scene.x!=g->camerax||scene.y!=g->cameray||
        scene.mode!=g->mode||scene.layout!=g->layout_index||scene.level!=g->level||
        scene.round!=g->round||scene.clear!=c||memcmp(scene.colours,g->colours,3);
    if(full || !cache_enabled)board_valid=0;
    scene.x=g->camerax;scene.y=g->cameray;scene.mode=g->mode;scene.layout=g->layout_index;
    scene.level=g->level;scene.round=g->round;scene.clear=c;scene.valid=1;
    memcpy(scene.colours,g->colours,3);QbertCoprocFrameStart(full);
    u8 p[2]={1,c};QbertCoprocCommand(p,2);
}
void QbertPlatformTileChanged(s16 world_y) {
    (void)world_y;
    board_valid=0;
}
u8 QbertPlatformMeasuring(void){return 0;}
u8 QbertPlatformTilesBegin(void) {
    if(!cache_enabled)return 1;
    if(board_valid){QbertCoprocBoardReplay();return 0;}
    board_building=1;QbertCoprocBoardBegin();return 1;
}
void QbertPlatformTilesEnd(void) {
    if(board_building){board_valid=QbertCoprocBoardEnd();board_building=0;}
}
void QbertPlatformPixel(s16 x,s16 y,u8 c){Rect(x,y,1,1,c&15);}
void QbertPlatformRectFill(s16 x0,s16 y0,s16 x1,s16 y1,u8 c) {
    if(x1>=x0&&y1>=y0)Rect(x0,y0,x1-x0+1,y1-y0+1,c&15);
}
void QbertPlatformOvalFill(s16 x0,s16 y0,s16 x1,s16 y1,u8 c) {
    s16 w=x1-x0+1,h=y1-y0+1;
    if(w<1||h<1)return;
    Rect(x0+1,y0,w>2?w-2:1,h,c&15);
    if(h>2)Rect(x0,y0+1,w,h-2,c&15);
}
void QbertPlatformCircleFill(s16 x,s16 y,s16 r,u8 c) {
    struct __attribute__((packed)){u8 op,c,flags,r;s16 x,y;} p={9,c&15,0,r,x,y};
    QbertCoprocCommand(&p,sizeof(p));
}
void QbertPlatformPrint(s16 x,s16 y,const char *s,u8 c,u8 shadow) {
    if(x< -120||y< -8||x>127||y>127)return;
    if(shadow)Text(x+1,y+1,s,shadow,0);
    Text(x,y,s,c,0);
}
void QbertPlatformPalette(u8 index,u8 c) {
    if(index==11)cube_top=c&15;
    if(index==8)cube_from=c&15;
}
void QbertPlatformSprite(u16 id,s16 x,s16 y,u8 w,u8 h,u8 flags) {
    if(id>255||!w||!h||x>=128||y>=128||x+(s16)w*8<=0||y+(s16)h*8<=0)return;
    if(id==192){QbertVideoLogo(x,y);return;}
    if((id==128||id==130||id==132||(id>=160&&id<=166&&!(id&1)))&&w==2&&h==2) {
            u16 cube_offset=pgm_read_word(cp_cube_offsets+cube_top);
        if(id==128 && cube_offset!=65535) {
            struct __attribute__((packed)){u8 op,slot,flags,res;s16 x,y;u16 w,h,off,stride;}
                p={5,0,5,0,x,y,16,16,cube_offset,8};
            QbertCoprocCommand(&p,sizeof(p));return;
        }
        u8 frame=id>=160?1+(id-160)/2:id==130?5:id==132?6:0;
        Art(id>=160?128:id,x,y,16,0);
        u8 old=frame*2,new=old+1;
        if(pgm_read_byte(cp_cube_mask_has+old))Mask(2,old,x,y,cube_from);
        if(pgm_read_byte(cp_cube_mask_has+new))Mask(2,new,x,y,cube_top);
        return;
    }
    Art(id,x,y,w*8,flags);
    if(id==139)Mask(2,CP_SCORE_GLYPH,x,y,QbertGetGame()->colours[QbertGetGame()->maxcolour]);
    if(id==224)Mask(3,1,x,y,QbertGetGame()->colours[0]);
}
void QbertVideoStatus(const char *text,u8 seat) {
    (void)text;
    QbertGame *g=QbertGetGame();
    if(g->gamestate==QBERT_S_LEVELINTRO)return;
    /* Retain the original score, target-colour icon and life sprites. */
    if(seat)Text(56,2,seat==1?"NET1":"NET2",seat==1?9:12,0);
    else Text(56,2,"COOP",6,0);
    QbertVideoNumber(80,2,g->level,7);
    if(g->mode==QBERT_GM_CLASSIC){Text(84,2,"-",7,0);QbertVideoNumber(88,2,g->round,7);}
}
void QbertVideoLogo(s16 x,s16 y){Mask(3,0,x+1,y+1,13);Mask(3,0,x,y,10);}
void QbertVideoDrawScene(const char *status,u8 seat) {
    cache_enabled=1;QbertDraw();QbertVideoStatus(status,seat);
    cache_enabled=0;
}
void QbertPlatformSfx(u8 id){(void)id;}
void QbertPlatformMusic(s8 id){(void)id;}
u16 QbertPlatformLoadHiscore(u8 i){(void)i;return 0;}
void QbertPlatformSaveHiscore(u8 i,u16 s){(void)i;(void)s;}
