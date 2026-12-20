#define UFORACE_SERIES_TEST_ONLY 1
#include "ufo_game_logic_host.c"
#include <assert.h>
static void ref_pixel(u8* dst,int x,int y,u8 on){
    if(x<0 || x>=128 || y<0 || y>=64)return;
    unsigned index=x+(y>>3)*128;u8 mask=1u<<(y&7);
    if(on)dst[index]|=mask;else dst[index]&=(u8)~mask;
}
static void ref_text(u8* dst,int x,int y,const char* text){
    while(*text){unsigned glyph=UfFontIndex(*text++);
        for(int row=0;row<8;row++)for(int col=0;col<6;col++)
            ref_pixel(dst,x+col,y+row,col<5 && row<7 && (uforace_font5x7[glyph*7+row]&(16>>col)));
        x+=6;
    }
}
int main(void){
    u8 background[1024],expected[1024];for(unsigned i=0;i<1024;i++)background[i]=i*37+91;
    static const int positions[]={-140,-18,-8,-7,-1,0,1,7,8,9,31,55,63,64,120,127,128,140};
    static const int sizes[]={-1,0,1,2,7,8,9,18,64,128,150};
    unsigned rectangles=0,glyphs=0;
    for(unsigned n=0;n<15000;n++){
        int x=positions[n%18],y=positions[(n/18)%18],w=sizes[(n/324)%11],h=sizes[(n*7/29)%11];u8 color=n&1;
        memcpy(sBuffer,background,1024);memcpy(expected,background,1024);
        for(int yy=y;yy<y+h;yy++)for(int xx=x;xx<x+w;xx++)ref_pixel(expected,xx,yy,color);
        UfFillRect(x,y,w,h,color);assert(!memcmp(sBuffer,expected,1024));rectangles++;
    }
    static const char alphabet[]=" ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-/>?";
    static const int text_x[]={-12,-6,-5,-1,0,1,7,65,121,122,123,127,128};
    for(unsigned glyph=0;glyph<41;glyph++)for(int y=-8;y<=64;y++)for(unsigned pos=0;pos<13;pos++){
        char text[2]={alphabet[glyph],0};memcpy(sBuffer,background,1024);memcpy(expected,background,1024);
        ref_text(expected,text_x[pos],y,text);UfPrintAt(text_x[pos],y,text);
        assert(!memcmp(sBuffer,expected,1024));glyphs++;
    }
    for(int y=-7;y<64;y++){
        memcpy(sBuffer,background,1024);memcpy(expected,background,1024);
        ref_text(expected,-5,y,"P4 L3/3 R3/3 0123456789");UfPrintAt(-5,y,"P4 L3/3 R3/3 0123456789");
        assert(!memcmp(sBuffer,expected,1024));
    }
    printf("Packed renderer OK: %u clipped rectangles and %u glyph placements plus HUD strings match pixel references exactly\n",rectangles,glyphs);
    return 0;
}
